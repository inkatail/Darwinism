#include "report.hpp"

#include "session.hpp"
#include "report_text.hpp"

#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QMap>
#include <QNetworkAddressEntry>
#include <QNetworkInterface>
#include <QRegularExpression>
#include <QScreen>
#include <QSet>
#include <QProcess>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QSysInfo>

#include <algorithm>
#include <functional>
#include <cmath>

namespace
{

// --- Reading the machine ---------------------------------------------------

QString file_text(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
    {
        return QString();
    }
    return QString::fromUtf8(file.readAll()).trimmed();
}

QStringList file_lines(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
    {
        return QStringList();
    }
    return QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'));
}

// /proc/mounts escapes whitespace and backslashes in its whitespace-separated
// fields. Decode those fields before showing a mount point or device name.
QString mount_field(QString value)
{
    value.replace(QLatin1String("\\040"), QLatin1String(" "));
    value.replace(QLatin1String("\\011"), QLatin1String("\t"));
    value.replace(QLatin1String("\\012"), QLatin1String("\n"));
    value.replace(QLatin1String("\\134"), QLatin1String("\\"));
    return value;
}

// A file of lines "KEY<separator>VALUE" as a table. Of a key that comes more
// than once the first value is kept (/proc/cpuinfo repeats its keys for every
// core). Quotes around a value are taken off.
QMap<QString, QString> key_value_file(const QString& path, QChar separator)
{
    QMap<QString, QString> table;
    for (const QString& line : file_lines(path))
    {
        const int at = line.indexOf(separator);
        if (at < 0)
        {
            continue;
        }
        const QString key = line.left(at).trimmed();
        QString value = line.mid(at + 1).trimmed();
        if (value.size() >= 2 && value.startsWith(QLatin1Char('"')) && value.endsWith(QLatin1Char('"')))
        {
            value = value.mid(1, value.size() - 2);
        }
        if (!table.contains(key))
        {
            table.insert(key, value);
        }
    }
    return table;
}

// The names of the folders inside a folder; none if it cannot be read.
QStringList folder_names(const QString& path)
{
    QDir folder(path);
    return folder.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
}

// What the board's own description says, by key: udev reads it at boot (it
// needs root for that) and leaves notes any user may read. Empty on a board
// without that description.
QMap<QString, QString> board_notes()
{
    QMap<QString, QString> notes;
    for (const QString& line : file_lines(QStringLiteral("/run/udev/data/+dmi:id")))
    {
        if (line.startsWith(QLatin1String("E:")))
        {
            const QString pair = line.mid(2);
            const int at = pair.indexOf(QLatin1Char('='));
            if (at > 0)
            {
                notes.insert(pair.left(at), pair.mid(at + 1));
            }
        }
    }
    return notes;
}

// Whether a text from the board's description says something. Makers of
// boards sold without a computer around them leave placeholders in.
bool says_something(const QString& text)
{
    static const char* empty_words[] = {"default string", "to be filled", "system product name", "system manufacturer",
        "system version", "not specified", "not applicable", "not applicable", "o.e.m", "none"};
    if (text.isEmpty())
    {
        return false;
    }
    for (const char* words : empty_words)
    {
        if (text.contains(QLatin1String(words), Qt::CaseInsensitive))
        {
            return false;
        }
    }
    return true;
}

// A value that means something; the placeholders boards and udev write
// instead of one read as nothing.
QString said(const QString& value)
{
    return says_something(value) ? value : QString();
}

QString board_fact(const char* key)
{
    const QString said = file_text(QStringLiteral("/sys/class/dmi/id/") + QLatin1String(key));
    return says_something(said) ? said : QString();
}

// The computer's model, as a Mac names it: the maker and the model, without
// the words a board sold on its own carries instead of them.
QString computer_name()
{
    const QString maker = file_text(QStringLiteral("/sys/class/dmi/id/sys_vendor"));
    QString model = file_text(QStringLiteral("/sys/class/dmi/id/product_name"));
    // Lenovo writes a number of its own as the name and the name people know
    // as the version.
    const QString version = file_text(QStringLiteral("/sys/class/dmi/id/product_version"));
    if (maker.compare(QLatin1String("LENOVO"), Qt::CaseInsensitive) == 0 && says_something(version))
    {
        model = version;
    }
    QStringList parts;
    if (says_something(maker))
    {
        parts.append(maker);
    }
    if (says_something(model))
    {
        parts.append(model.startsWith(maker, Qt::CaseInsensitive) ? model.mid(maker.size()).trimmed() : model);
    }
    return parts.join(QLatin1Char(' '));
}

// A size in bytes as OS X writes one. Memory and DIMMs use binary units;
// disks and mounted volumes use the decimal units Apple uses for storage.
// Keeping the two bases separate avoids calling a 1 TB disk 931.51 GB and
// avoids rounding a 512 MB device to 0 GB.
QString size_text(qint64 bytes, bool decimal = false)
{
    if (bytes <= 0)
    {
        return QString();
    }
    const double base = decimal ? 1000.0 : 1024.0;
    const double kilobytes = double(bytes) / base;
    const double megabytes = kilobytes / base;
    const double gigabytes = megabytes / base;
    const double terabytes = gigabytes / base;
    double value = double(bytes);
    QString unit = QStringLiteral(" B");
    if (terabytes >= 1.0)
    {
        value = terabytes;
        unit = QStringLiteral(" TB");
    }
    else if (gigabytes >= 1.0)
    {
        value = gigabytes;
        unit = QStringLiteral(" GB");
    }
    else if (megabytes >= 1.0)
    {
        value = megabytes;
        unit = QStringLiteral(" MB");
    }
    else if (kilobytes >= 1.0)
    {
        value = kilobytes;
        unit = QStringLiteral(" KB");
    }
    const int precision = value >= 1000.0 ? 1 : 2;
    QString text = QString::number(value, 'f', precision);
    text.remove(QRegularExpression(QStringLiteral("\\.?0+$")));
    return text + unit;
}

// The displays reporter gets VRAM from IORegistry as VRAM,totalMB. Mavericks
// prints that number in MB rather than promoting it to GB.
QString vram_text(qint64 bytes)
{
    if (bytes <= 0)
    {
        return QString();
    }
    return QString::number((bytes + 512 * 1024) / (1024 * 1024)) + QLatin1String(" MB");
}

// The energy a battery holds, in watt hours, from the microwatt hours the
// kernel reports.
QString watt_hours(const QString& micro_watt_hours)
{
    const qint64 value = micro_watt_hours.toLongLong();
    if (value <= 0)
    {
        return QString();
    }
    const double hours = double(value) / 1000000.0;
    QString text = QString::number(hours, 'f', hours < 10.0 ? 2 : 1);
    text.remove(QRegularExpression(QStringLiteral("\\.?0+$")));
    return text + QLatin1String(" Wh");
}

// A small size (a cache) in kilobytes or megabytes, as a Mac writes one.
QString cache_text(qint64 bytes)
{
    if (bytes <= 0)
    {
        return QString();
    }
    const qint64 kilobytes = bytes / 1024;
    if (kilobytes % 1024 == 0 && kilobytes >= 1024)
    {
        return QString::number(kilobytes / 1024) + QLatin1String(" MB");
    }
    return QString::number(kilobytes) + QLatin1String(" KB");
}

// A speed in gigahertz or megahertz: 2.8 GHz, 1600 MHz.
QString speed_text(double gigahertz)
{
    if (gigahertz <= 0.0)
    {
        return QString();
    }
    if (gigahertz >= 1.0)
    {
        QString text = QString::number(gigahertz, 'f', 2);
        text.remove(QRegularExpression(QStringLiteral("\\.?0+$")));
        return text + QLatin1String(" GHz");
    }
    return QString::number(std::lround(gigahertz * 1000.0)) + QLatin1String(" MHz");
}

// The name of a PCI device from its maker's and its own number (four hex
// digits each, as /sys gives them without the "0x"), looked up in the list of
// the `hwdata` package. The maker's name alone if the device is not among its
// entries, empty if the list or the device is not there.
QString pci_name(const QString& maker_number, const QString& device_number)
{
    static QStringList lines = [] {
        for (const char* path : {"/usr/share/hwdata/pci.ids", "/usr/share/misc/pci.ids"})
        {
            QStringList read = file_lines(QLatin1String(path));
            if (!read.isEmpty())
            {
                return read;
            }
        }
        return QStringList();
    }();

    QString maker;
    bool in_maker = false;
    for (const QString& line : lines)
    {
        if (line.isEmpty() || line.startsWith(QLatin1Char('#')))
        {
            continue;
        }
        if (!line.startsWith(QLatin1Char('\t')))
        {
            if (in_maker)
            {
                // The next maker begins: the device was not among this one's.
                return maker;
            }
            if (line.startsWith(maker_number + QLatin1Char(' ')))
            {
                const QString whole = line.mid(maker_number.size()).trimmed();
                const QRegularExpressionMatch bracket =
                    QRegularExpression(QStringLiteral("\\[([^\\]/]+)")).match(whole);
                maker = bracket.hasMatch() ? bracket.captured(1).trimmed() : whole;
                in_maker = true;
            }
            continue;
        }
        if (in_maker && line.startsWith(QLatin1String("\t") + device_number + QLatin1Char(' ')))
        {
            const QString whole = line.mid(device_number.size() + 1).trimmed();
            const QRegularExpressionMatch bracket =
                QRegularExpression(QStringLiteral("\\[([^\\]]+)\\]")).match(whole);
            return bracket.hasMatch() ? bracket.captured(1).trimmed() : whole;
        }
    }
    return maker;
}

// The class names used by the PCI and Ethernet reporters for the common
// classes Linux exposes. Unknown classes stay descriptive rather than being
// collapsed into a generic "PCI Device" row.
QString pci_class_name(const QString& class_number)
{
    QString number = class_number;
    number.remove(QLatin1String("0x"));
    number = number.left(2).toLower();
    static const QMap<QString, QString> names = {
        {QStringLiteral("00"), QStringLiteral("Unclassified Device")},
        {QStringLiteral("01"), QStringLiteral("Storage Controller")},
        {QStringLiteral("02"), QStringLiteral("Network Controller")},
        {QStringLiteral("03"), QStringLiteral("Display Controller")},
        {QStringLiteral("04"), QStringLiteral("Multimedia Controller")},
        {QStringLiteral("05"), QStringLiteral("Memory Controller")},
        {QStringLiteral("06"), QStringLiteral("Bridge")},
        {QStringLiteral("07"), QStringLiteral("Communication Controller")},
        {QStringLiteral("08"), QStringLiteral("Generic System Peripheral")},
        {QStringLiteral("09"), QStringLiteral("Input Device Controller")},
        {QStringLiteral("0a"), QStringLiteral("Docking Station")},
        {QStringLiteral("0b"), QStringLiteral("Processor")},
        {QStringLiteral("0c"), QStringLiteral("Serial Bus Controller")},
        {QStringLiteral("0d"), QStringLiteral("Wireless Controller")},
        {QStringLiteral("0e"), QStringLiteral("Intelligent Controller")},
        {QStringLiteral("0f"), QStringLiteral("Satellite Communication Controller")},
        {QStringLiteral("10"), QStringLiteral("Encryption Controller")},
        {QStringLiteral("11"), QStringLiteral("Signal Processing Controller")},
        {QStringLiteral("12"), QStringLiteral("Processing Accelerator")},
        {QStringLiteral("13"), QStringLiteral("Non-Essential Instrumentation")},
        {QStringLiteral("40"), QStringLiteral("Co-Processor")},
        {QStringLiteral("ff"), QStringLiteral("Unassigned Class")},
    };
    return names.value(number, QStringLiteral("PCI Device"));
}

QString pci_slot_name(const QString& address)
{
    for (const QString& slot : folder_names(QStringLiteral("/sys/bus/pci/slots")))
    {
        if (file_text(QStringLiteral("/sys/bus/pci/slots/%1/address").arg(slot)) == address)
        {
            return slot;
        }
    }
    return QString();
}

// Four hex digits as /sys gives them, "0x" and all, for a report's row.
QString hex_number(QString number)
{
    if (number.isEmpty())
    {
        return QString();
    }
    if (number.startsWith(QLatin1String("0x")))
    {
        number = number.mid(2);
    }
    return QStringLiteral("0x") + number.toLower();
}

// USB device releases are binary-coded decimal (0x0100 means 1.00), not the
// USB specification version exposed by sysfs' version file.
QString bcd_text(const QString& number)
{
    bool ok = false;
    const uint value = number.toUInt(&ok, 16);
    if (!ok)
    {
        return QString();
    }
    return QStringLiteral("%1.%2").arg((value >> 8) & 0xff).arg(value & 0xff, 2, 10, QLatin1Char('0'));
}

// --- Facts about the processor ---------------------------------------------

QString processor_name()
{
    const QMap<QString, QString> cpu = key_value_file(QStringLiteral("/proc/cpuinfo"), QLatin1Char(':'));
    QString name = cpu.value(QStringLiteral("model name"));
    if (name.isEmpty())
    {
        name = cpu.value(QStringLiteral("Model"));
    }
    // The maker's long form, "Intel(R) Core(TM) i5-8400 CPU @ 2.80GHz", as a
    // Mac names it: "Intel Core i5-8400".
    name.remove(QRegularExpression(QStringLiteral("\\(R\\)")));
    name.remove(QRegularExpression(QStringLiteral("\\(TM\\)")));
    name.remove(QRegularExpression(QStringLiteral("\\s+CPU\\b")));
    name.remove(QRegularExpression(QStringLiteral("@.*$")));
    return name.simplified();
}

// The speed the maker wrote into the processor's name or, failing that, the
// highest speed the kernel reports for its first core.
double processor_gigahertz()
{
    const QMap<QString, QString> cpu = key_value_file(QStringLiteral("/proc/cpuinfo"), QLatin1Char(':'));
    const QRegularExpressionMatch written =
        QRegularExpression(QStringLiteral("@\\s*([0-9.]+)\\s*GHz")).match(cpu.value(QStringLiteral("model name")));
    if (written.hasMatch())
    {
        return written.captured(1).toDouble();
    }
    for (const char* path : {"/sys/devices/system/cpu/cpu0/cpufreq/base_frequency",
             "/sys/devices/system/cpu/cpu0/cpufreq/cpuinfo_max_freq"})
    {
        const double kilohertz = file_text(QLatin1String(path)).toDouble();
        if (kilohertz > 0.0)
        {
            return kilohertz / 1000000.0;
        }
    }
    return cpu.value(QStringLiteral("cpu MHz")).toDouble() / 1000.0;
}

int processor_sockets()
{
    int sockets = 0;
    QStringList seen;
    for (const QString& line : file_lines(QStringLiteral("/proc/cpuinfo")))
    {
        if (line.startsWith(QLatin1String("physical id")))
        {
            const QString id = line.section(QLatin1Char(':'), 1).trimmed();
            if (!seen.contains(id))
            {
                seen.append(id);
                ++sockets;
            }
        }
    }
    return sockets > 0 ? sockets : 1;
}

// Mavericks' platform reporter multiplies packages by machdep.cpu.core_count;
// hw.logicalcpu is used only to decide whether hyperthreading is present. Count
// physical (package, core) pairs here rather than reporting logical CPUs.
int processor_cores()
{
    QStringList pairs;
    QString package;
    QString core;
    int logical = 0;
    int cores_per_package = 0;
    const auto finish_cpu = [&]() {
        if (!package.isEmpty() && !core.isEmpty())
        {
            const QString pair = package + QLatin1Char('/') + core;
            if (!pairs.contains(pair))
            {
                pairs.append(pair);
            }
        }
        package.clear();
        core.clear();
    };
    for (const QString& line : file_lines(QStringLiteral("/proc/cpuinfo")))
    {
        if (line.trimmed().isEmpty())
        {
            finish_cpu();
            continue;
        }
        if (line.startsWith(QLatin1String("processor")))
        {
            ++logical;
        }
        else if (line.startsWith(QLatin1String("physical id")))
        {
            package = line.section(QLatin1Char(':'), 1).trimmed();
        }
        else if (line.startsWith(QLatin1String("core id")))
        {
            core = line.section(QLatin1Char(':'), 1).trimmed();
        }
        else if (line.startsWith(QLatin1String("cpu cores")) && cores_per_package == 0)
        {
            cores_per_package = line.section(QLatin1Char(':'), 1).trimmed().toInt();
        }
    }
    finish_cpu();
    if (!pairs.isEmpty())
    {
        return pairs.size();
    }
    if (cores_per_package > 0)
    {
        return cores_per_package * processor_sockets();
    }
    // ARM and a few virtual CPUs expose no x86 topology. In that case each
    // processor entry is the best physical-count information available.
    return logical > 0 ? logical : 1;
}

// A cache level's size and the number of logical processors sharing it, as
// SPPlatformReporter reads them from the processor's own cache description
// (its hw.cachesize and hw.cacheconfig sysctls). Linux exposes the same two
// facts in sysfs: the size and the shared_cpu_list of cpu0's cache indexes
// at that level.
struct CacheFacts
{
    qint64 size = 0;
    qint64 sharing = 0;
};

// shared_cpu_list lists the sharing processors as ranges, like "0-3,8-11".
int shared_cpu_count(const QString& list)
{
    int count = 0;
    for (const QString& part : list.split(QLatin1Char(','), Qt::SkipEmptyParts))
    {
        const int dash = part.indexOf(QLatin1Char('-'));
        if (dash < 0)
        {
            ++count;
        }
        else
        {
            count += part.mid(dash + 1).toInt() - part.left(dash).toInt() + 1;
        }
    }
    return count;
}

CacheFacts cache_facts(const QString& level)
{
    CacheFacts facts;
    for (const QString& index : folder_names(QStringLiteral("/sys/devices/system/cpu/cpu0/cache")))
    {
        const QString base = QStringLiteral("/sys/devices/system/cpu/cpu0/cache/") + index;
        if (file_text(base + QStringLiteral("/level")) != level)
        {
            continue;
        }
        QString size = file_text(base + QStringLiteral("/size"));
        qint64 multiplier = 1;
        if (size.endsWith(QLatin1Char('K')))
        {
            size.chop(1);
            multiplier = 1024;
        }
        else if (size.endsWith(QLatin1Char('M')))
        {
            size.chop(1);
            multiplier = 1024 * 1024;
        }
        const qint64 bytes = size.toLongLong() * multiplier;
        if (bytes > facts.size)
        {
            facts.size = bytes;
            // The sharing count belongs to the same cache description the
            // size came from.
            facts.sharing = shared_cpu_count(file_text(base + QStringLiteral("/shared_cpu_list")));
        }
    }
    return facts;
}

// The memory installed in the machine, as the platform reporter prints it.
// udev's DMI notes describe the DIMMs themselves; MemTotal is only a fallback
// for firmware that does not expose them, since the kernel reserves some RAM.
QString total_memory()
{
    qint64 installed = 0;
    const QMap<QString, QString> notes = board_notes();
    for (auto it = notes.constBegin(); it != notes.constEnd(); ++it)
    {
        if (QRegularExpression(QStringLiteral("^MEMORY_DEVICE_[0-9]+_SIZE$")).match(it.key()).hasMatch())
        {
            installed += it.value().toLongLong();
        }
    }
    if (installed > 0)
    {
        return size_text(installed);
    }
    const QMap<QString, QString> facts = key_value_file(QStringLiteral("/proc/meminfo"), QLatin1Char(':'));
    const double kilobytes = facts.value(QStringLiteral("MemTotal")).section(QLatin1Char(' '), 0, 0).toDouble();
    return size_text(qint64(kilobytes * 1024.0));
}

// How long the machine has been up, as a Mac writes it: "3 days 4:05",
// "1 day", "20 minutes".
QString uptime_text()
{
    const double seconds = file_text(QStringLiteral("/proc/uptime")).section(QLatin1Char(' '), 0, 0).toDouble();
    const int whole = int(seconds);
    const int days = whole / 86400;
    const int hours = (whole % 86400) / 3600;
    const int minutes = (whole % 3600) / 60;
    if (days > 1)
    {
        return QStringLiteral("%1 days %2:%3").arg(days).arg(hours).arg(minutes, 2, 10, QLatin1Char('0'));
    }
    if (days == 1)
    {
        return QStringLiteral("1 day %1:%2").arg(hours).arg(minutes, 2, 10, QLatin1Char('0'));
    }
    if (hours > 0)
    {
        return QStringLiteral("%1:%2").arg(hours).arg(minutes, 2, 10, QLatin1Char('0'));
    }
    if (minutes == 1)
    {
        return QStringLiteral("1 minute");
    }
    if (minutes > 1)
    {
        return QStringLiteral("%1 minutes").arg(minutes);
    }
    return QStringLiteral("%1 seconds").arg(whole);
}

// The name of the system as /etc/os-release gives it: "Arch Linux", "Debian
// GNU/Linux 12 (bookworm)".
QString system_name()
{
    for (const char* path : {"/etc/os-release", "/usr/lib/os-release"})
    {
        const QMap<QString, QString> release = key_value_file(QLatin1String(path), QLatin1Char('='));
        const QString pretty = release.value(QStringLiteral("PRETTY_NAME"));
        if (!pretty.isEmpty())
        {
            return pretty;
        }
    }
    return QSysInfo::prettyProductName();
}

// Default gateways, kept per interface so one service does not inherit another
// service's router. The kernel's flags matter: an entry that is down or is not
// a gateway is not a router merely because its destination is zero.
QMap<QString, QStringList> gateway_map()
{
    QMap<QString, QStringList> found;
    bool header = true;
    for (const QString& line : file_lines(QStringLiteral("/proc/net/route")))
    {
        if (header)
        {
            header = false;
            continue;
        }
        const QStringList fields = line.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
        if (fields.size() < 8)
        {
            continue;
        }
        const quint32 flags = fields[3].toUInt(nullptr, 16);
        const quint32 gateway_number = fields[2].toUInt(nullptr, 16);
        if ((flags & 0x3) != 0x3 || gateway_number == 0 || fields[1].toUInt(nullptr, 16) != 0
            || fields[7].toUInt(nullptr, 16) != 0)
        {
            continue;
        }
        const auto dotted = [](quint32 address) {
            return QStringLiteral("%1.%2.%3.%4")
                .arg(address & 0xff)
                .arg((address >> 8) & 0xff)
                .arg((address >> 16) & 0xff)
                .arg((address >> 24) & 0xff);
        };
        const QString gateway = dotted(gateway_number);
        QStringList& routers = found[fields[0]];
        if (!routers.contains(gateway))
        {
            routers.append(gateway);
        }
    }
    return found;
}

QStringList gateways()
{
    QStringList found;
    const QMap<QString, QStringList> by_interface = gateway_map();
    for (auto it = by_interface.constBegin(); it != by_interface.constEnd(); ++it)
    {
        for (const QString& router : it.value())
        {
            if (!found.contains(router))
            {
                found.append(router);
            }
        }
    }
    return found;
}

QStringList name_servers()
{
    QStringList servers;
    // systemd-resolved's /etc/resolv.conf often names only its 127.0.0.53
    // stub. Its own resolv.conf contains the upstream servers a report should
    // show; use it when it is available and has a non-stub entry.
    const auto read_servers = [&servers](const QString& path, bool skip_stub) {
        for (const QString& line : file_lines(path))
        {
            if (!line.startsWith(QLatin1String("nameserver")))
            {
                continue;
            }
            const QString server = line.section(QRegularExpression(QStringLiteral("\\s+")), 1, 1).trimmed();
            if (server.isEmpty() || servers.contains(server) || (skip_stub && server == QLatin1String("127.0.0.53")))
            {
                continue;
            }
            servers.append(server);
        }
    };
    read_servers(QStringLiteral("/run/systemd/resolve/resolv.conf"), true);
    if (servers.isEmpty())
    {
        read_servers(QStringLiteral("/etc/resolv.conf"), true);
    }
    return servers;
}

// Whether swap is actually encrypted. zram is compressed RAM, not secure
// virtual memory; a dm-crypt device is identified by its kernel dm uuid.
bool secure_virtual_memory()
{
    for (const QString& line : file_lines(QStringLiteral("/proc/swaps")))
    {
        const QStringList fields = line.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
        if (fields.size() < 2 || fields[0] == QLatin1String("Filename"))
        {
            continue;
        }
        QString device = fields[0];
        if (device.contains(QLatin1String("zram"), Qt::CaseInsensitive))
        {
            continue;
        }
        if (device.contains(QLatin1String("crypt"), Qt::CaseInsensitive))
        {
            return true;
        }
        const QString canonical = QFileInfo(device).canonicalFilePath();
        const QString name = canonical.section(QLatin1Char('/'), -1);
        if (name.startsWith(QLatin1String("dm-"))
            && file_text(QStringLiteral("/sys/block/") + name + QStringLiteral("/dm/uuid")).contains(
                QLatin1String("CRYPT"), Qt::CaseInsensitive))
        {
            return true;
        }
    }
    return false;
}

// A .desktop file's keys, as the desktop's own library reads them.
QMap<QString, QString> desktop_entry(const QString& path)
{
    QMap<QString, QString> keys;
    bool in_entry = false;
    for (const QString& line : file_lines(path))
    {
        const QString trimmed = line.trimmed();
        if (trimmed.startsWith(QLatin1Char('[')))
        {
            in_entry = trimmed == QLatin1String("[Desktop Entry]");
            continue;
        }
        if (!in_entry || trimmed.startsWith(QLatin1Char('#')))
        {
            continue;
        }
        const int at = trimmed.indexOf(QLatin1Char('='));
        if (at > 0)
        {
            keys.insert(trimmed.left(at).trimmed(), trimmed.mid(at + 1).trimmed());
        }
    }
    return keys;
}

// Every folder the desktop keeps .desktop entries in, the user's own first
// and each once.
QStringList desktop_folders()
{
    QStringList folders = QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation);
    const QString data_dirs = qEnvironmentVariable("XDG_DATA_DIRS").isEmpty()
        ? QStringLiteral("/usr/local/share:/usr/share") : qEnvironmentVariable("XDG_DATA_DIRS");
    for (const QString& data_dir : data_dirs.split(QLatin1Char(':'), Qt::SkipEmptyParts))
    {
        folders.append(data_dir + QLatin1String("/applications"));
    }
    folders.removeDuplicates();
    return folders;
}

// The folders whose .desktop entries the session starts with the desktop.
QStringList startup_folders()
{
    QStringList folders;
    const QString own = QString::fromLocal8Bit(qgetenv("XDG_CONFIG_HOME"));
    folders.append((own.isEmpty() ? QDir::homePath() + QStringLiteral("/.config") : own) + QStringLiteral("/autostart"));
    folders.append(QStringLiteral("/etc/xdg/autostart"));
    return folders;
}

// The interface's kind, in the words a report uses.
QString interface_kind(QNetworkInterface::InterfaceType type)
{
    switch (type)
    {
        case QNetworkInterface::Ethernet:
            return QStringLiteral("Ethernet");
        case QNetworkInterface::Wifi:
            return QStringLiteral("Wi-Fi");
        case QNetworkInterface::Loopback:
            return QStringLiteral("Loopback");
        case QNetworkInterface::Virtual:
            return QStringLiteral("Virtual");
        case QNetworkInterface::CanBus:
            return QStringLiteral("CAN Bus");
        default:
            return QStringLiteral("Other");
    }
}

// One row, unless the machine had nothing to say.
void add_row(QList<ReportRow>& rows, const QString& label, const QString& value)
{
    if (!value.isEmpty())
    {
        rows.append({label, value, false});
    }
}

// hw.logicalcpu: the number of logical processors.
int logical_processors()
{
    int logical = 0;
    for (const QString& line : file_lines(QStringLiteral("/proc/cpuinfo")))
    {
        if (line.startsWith(QLatin1String("processor")))
        {
            ++logical;
        }
    }
    return logical > 0 ? logical : 1;
}

// machdep.cpu.core_count: the physical cores in one package.
int cores_per_package()
{
    for (const QString& line : file_lines(QStringLiteral("/proc/cpuinfo")))
    {
        if (line.startsWith(QLatin1String("cpu cores")))
        {
            const int cores = line.section(QLatin1Char(':'), 1).trimmed().toInt();
            if (cores > 0)
            {
                return cores;
            }
        }
    }
    const int sockets = processor_sockets();
    return sockets > 0 ? qMax(1, processor_cores() / sockets) : 1;
}

// The L2/L3 cache rows exactly as SPPlatformReporter's cpuDictionary sets
// them (verified against the 10.9.5 binary): with X logical processors
// sharing the cache, B logical processors per package (hw.logicalcpu divided
// by hw.packages), C packages and D cores per package, the L2 row is
//   X == B*C            "L2 Cache"              (size as measured)
//   X == B              "L2 Cache (per Processor)"
//   X == 1 or B/X == D  "L2 Cache (per Core)"
//   otherwise, C >= 2   "L2 Cache (per Processor)", size scaled by B/X
//   otherwise, C < 2    "L2 Cache",              size scaled by B*C/X
// and the L3 row chooses between "L3 Cache" (Y == B*C, or the C < 2
// fallback) and "L3 Cache (per Processor)" the same way, with no per-Core
// variant. The original's integer arithmetic does the scaling, and the rows
// appear only when both the size and the sharing count are known, as its
// sysctl gates require.
void add_cache_row(QList<ReportRow>& rows, const Session& session, int level)
{
    const CacheFacts facts = cache_facts(QString::number(level));
    if (facts.size <= 0 || facts.sharing <= 0)
    {
        return;
    }
    const qint64 sharing = facts.sharing;
    const qint64 packages = processor_sockets();
    const qint64 logical_per_package = qMax<qint64>(1, logical_processors() / packages);
    const qint64 cores_in_package = qMax<qint64>(1, cores_per_package());
    qint64 value = facts.size;
    const char* key = nullptr;
    const char* fallback = nullptr;
    if (level == 2)
    {
        if (sharing == logical_per_package * packages)
        {
            key = "l2_cache";
            fallback = "L2 Cache";
        }
        else if (sharing == logical_per_package)
        {
            key = "l2_cache_share";
            fallback = "L2 Cache (per Processor)";
        }
        else if (sharing == 1 || logical_per_package / sharing == cores_in_package)
        {
            key = "l2_cache_core";
            fallback = "L2 Cache (per Core)";
        }
        else if (packages >= 2)
        {
            key = "l2_cache_share";
            fallback = "L2 Cache (per Processor)";
            value = facts.size * logical_per_package / sharing;
        }
        else
        {
            key = "l2_cache";
            fallback = "L2 Cache";
            value = facts.size * logical_per_package * packages / sharing;
        }
    }
    else if (sharing == logical_per_package * packages)
    {
        key = "l3_cache";
        fallback = "L3 Cache";
    }
    else if (sharing == logical_per_package || packages >= 2)
    {
        key = "l3_cache_processor";
        fallback = "L3 Cache (per Processor)";
        if (sharing != logical_per_package)
        {
            value = facts.size * logical_per_package / sharing;
        }
    }
    else
    {
        key = "l3_cache";
        fallback = "L3 Cache";
        value = facts.size * logical_per_package * packages / sharing;
    }
    add_row(rows, session.word(key, fallback), cache_text(value));
}

// The outline uses the reporter order shown by Mavericks (including PCI Cards
// before Parallel SCSI and Printer Software before Profiles). Keep that order
// explicitly; a localized name not in the table falls back to locale collation.
void sort_parts(ReportSection& section)
{
    static const QStringList hardware = {
        QStringLiteral("ATA"), QStringLiteral("Audio"), QStringLiteral("Bluetooth"), QStringLiteral("Camera"),
        QStringLiteral("Card Reader"), QStringLiteral("Diagnostics"), QStringLiteral("Disc Burning"),
        QStringLiteral("Ethernet Cards"), QStringLiteral("Fibre Channel"), QStringLiteral("FireWire"),
        QStringLiteral("Graphics/Displays"), QStringLiteral("Hardware RAID"), QStringLiteral("Memory"),
        QStringLiteral("PCI Cards"), QStringLiteral("Parallel SCSI"), QStringLiteral("Power"),
        QStringLiteral("Printers"), QStringLiteral("SAS"), QStringLiteral("SATA/SATA Express"),
        QStringLiteral("SPI"), QStringLiteral("Storage"), QStringLiteral("Thunderbolt"), QStringLiteral("USB"),
    };
    static const QStringList network = {
        QStringLiteral("Firewall"), QStringLiteral("Locations"), QStringLiteral("Volumes"),
        QStringLiteral("WWAN"), QStringLiteral("Wi-Fi"),
    };
    static const QStringList software = {
        QStringLiteral("Accessibility"), QStringLiteral("Applications"), QStringLiteral("Components"),
        QStringLiteral("Developer"), QStringLiteral("Disabled Software"), QStringLiteral("Extensions"),
        QStringLiteral("Fonts"), QStringLiteral("Frameworks"), QStringLiteral("Installations"),
        QStringLiteral("Logs"), QStringLiteral("Managed Client"), QStringLiteral("Preference Panes"),
        QStringLiteral("Printer Software"), QStringLiteral("Profiles"), QStringLiteral("Startup Items"),
        QStringLiteral("Sync Services"),
    };
    const QStringList* order = section.name == QLatin1String("Hardware") ? &hardware
        : section.name == QLatin1String("Network") ? &network
        : section.name == QLatin1String("Software") ? &software : nullptr;
    std::sort(section.parts.begin(), section.parts.end(), [order](const ReportPart& left, const ReportPart& right) {
        if (order)
        {
            const int left_rank = order->indexOf(left.name);
            const int right_rank = order->indexOf(right.name);
            if (left_rank != right_rank)
            {
                if (left_rank < 0)
                {
                    return false;
                }
                if (right_rank < 0)
                {
                    return true;
                }
                return left_rank < right_rank;
            }
        }
        return left.name.localeAwareCompare(right.name) < 0;
    });
}

} // namespace


// --- The parts a Mac keeps for hardware this machine may not have ------------
//
// A Mac's System Profiler holds a category for every kind of device it knows how
// to ask about, and each of its reporters says so when the machine has none of
// them ("No FireWire ports were found.", SPFireWireReporter's no_info_found).
// These parts read what the kernel itself notes in /sys, and say the Mac's own
// line where there is nothing to read.

// The words of the report: a key, and the English to fall back on.
using Words = std::function<QString(const char*, const char*)>;

// NSLocalizedFileSizeDescription(size, 0, 0) exactly as OS X 10.9.5
// Foundation computes it (verified by decompilation of
// __NSLocalizedFileSizeDescription @0xb2914 and of the call sites): decimal
// base 1000, fraction-digit table [0,0,1,2,2,2,2,2,2] for
// bytes/KB/MB/GB/TB/PB/EB/ZB/YB, the unit chosen as the first whose value
// rounded at that unit's precision falls below 1000, NSNumberFormatter
// decimal style with maximumFractionDigits only (trailing zeros dropped),
// rounding half-up, grouping separator, and "Zero KB" for nothing. The
// report properties flagged _isByteSize (SPLogsReporter's byteSize and
// SPHardwareRAIDReporter's capacities) are formatted exactly this way by
// SPWindowController's outlineView:objectValueForTableColumn:byItem:.
QString file_size_description(qint64 bytes, const Words& word)
{
    static const char* const units[] = {"bytes", "KB", "MB", "GB", "TB", "PB", "EB", "ZB", "YB"};
    static const int fraction_digits[] = {0, 0, 1, 2, 2, 2, 2, 2, 2};
    if (bytes <= 0)
    {
        return word("zero_kb", "Zero KB");
    }
    const double value = static_cast<double>(bytes);
    int unit = 0;
    double divisor = 1.0;
    while (unit < 8)
    {
        const double in_unit = value / divisor;
        const double scale = std::pow(10.0, fraction_digits[unit]);
        // C round(): half away from zero; the values here are positive.
        const double rounded = std::round(in_unit * scale) / scale;
        if (rounded < 1000.0)
        {
            break;
        }
        divisor *= 1000.0;
        ++unit;
    }
    const double in_unit = value / divisor;
    const int digits = fraction_digits[unit];
    const double scale = std::pow(10.0, digits);
    const double rounded = std::round(in_unit * scale) / scale;
    QString text = QString::number(rounded, 'f', digits);
    if (text.contains(QLatin1Char('.')))
    {
        while (text.endsWith(QLatin1Char('0')))
        {
            text.chop(1);
        }
        if (text.endsWith(QLatin1Char('.')))
        {
            text.chop(1);
        }
    }
    // Grouping separator every three integer digits (the displayed value is
    // always below 1000 by the unit choice, so this never fires in practice).
    const int dot = text.indexOf(QLatin1Char('.'));
    const int integer_digits = dot < 0 ? text.size() : dot;
    for (int i = integer_digits - 3; i > 0; i -= 3)
    {
        text.insert(i, QLatin1Char(','));
    }
    return text + QLatin1Char(' ') + (unit == 0 ? word("bytes", "bytes") : QString::fromLatin1(units[unit]));
}

// A part named and headed as a Mac names and heads it, with the line it says
// when it has nothing to list.
ReportPart mac_part(const QString& name, const QString& column, const QString& note)
{
    ReportPart part;
    part.name = name;
    part.column = column;
    part.note = note;
    return part;
}

QString reportItemIdentifier(const ReportItem& item)
{
    return item.identifier.isEmpty() ? item.name : item.identifier;
}

QStringList reportItemTrailIdentifiers(const ReportItem& item)
{
    return item.trail_identifiers.size() == item.trail.size() ? item.trail_identifiers : item.trail;
}

QString reportItemKey(const ReportItem& item)
{
    return reportItemTrailIdentifiers(item).join(QChar(0x1f)) + QChar(0x1e) + reportItemIdentifier(item);
}

QList<ReportItem> rooted_report_items(const QStringList& device_names,
    const QMap<QString, ReportItem>& items, const QMap<QString, QString>& parent_names)
{
    QSet<QString> known;
    for (const QString& device : device_names)
    {
        if (items.contains(device))
        {
            known.insert(device);
        }
    }

    QSet<QString> emitted;
    QList<ReportItem> roots;
    std::function<void(const QString&, const QStringList&, const QStringList&, QList<ReportItem>&)> append =
        [&](const QString& device, const QStringList& trail, const QStringList& identifier_trail,
            QList<ReportItem>& destination) {
            if (emitted.contains(device) || !known.contains(device))
            {
                return;
            }
            // Mark before descending so a cyclic parent map cannot recurse
            // forever or attach the same device through two paths.
            emitted.insert(device);
            ReportItem item = items.value(device);
            item.group_row = -1;
            item.identifier = device;
            item.trail = trail;
            item.trail_identifiers = identifier_trail;
            for (const ReportItem& child : item.children)
            {
                if (child.group_row < 0)
                {
                    item.has_items = true;
                    break;
                }
            }
            QStringList deeper = trail;
            deeper.append(item.name);
            QStringList deeper_identifiers = identifier_trail;
            deeper_identifiers.append(device);
            for (const QString& child_name : device_names)
            {
                if (emitted.contains(child_name) || parent_names.value(child_name) != device)
                {
                    continue;
                }
                const int before = item.children.size();
                append(child_name, deeper, deeper_identifiers, item.children);
                if (item.children.size() > before)
                {
                    // Only final _items children select the recursive outline
                    // path. Existing array-of-dictionaries group properties do
                    // not affect this flag.
                    item.has_items = true;
                }
            }
            destination.append(item);
        };

    // Missing parents are roots. A separate pass below handles cycles, which
    // have no natural root and must not make their incoming branches orphans.
    for (const QString& device : device_names)
    {
        if (known.contains(device) && !known.contains(parent_names.value(device)))
        {
            append(device, QStringList(), QStringList(), roots);
        }
    }
    for (const QString& device : device_names)
    {
        if (emitted.contains(device) || !known.contains(device))
        {
            continue;
        }
        QString cursor = device;
        QSet<QString> chain;
        while (known.contains(cursor) && !emitted.contains(cursor) && !chain.contains(cursor))
        {
            chain.insert(cursor);
            cursor = parent_names.value(cursor);
        }
        if (chain.contains(cursor))
        {
            // Break at the repeated device. Branches leading into the cycle
            // remain attached when that device is assembled recursively.
            append(cursor, QStringList(), QStringList(), roots);
        }
    }
    // Defensive fallback for an inconsistent map: never drop a listed item.
    for (const QString& device : device_names)
    {
        append(device, QStringList(), QStringList(), roots);
    }
    return roots;
}

// Finds the nearest known canonical sysfs ancestor for each device. The path
// component check avoids treating names such as "0-1" and "0-10" as related.
QMap<QString, QString> canonical_sysfs_parents(const QStringList& device_names, const QString& bus_path)
{
    QMap<QString, QString> paths;
    for (const QString& device : device_names)
    {
        const QString path = QFileInfo(bus_path + QLatin1Char('/') + device).canonicalFilePath();
        if (!path.isEmpty())
        {
            paths.insert(device, QDir::cleanPath(path));
        }
    }

    QMap<QString, QString> parents;
    for (const QString& device : device_names)
    {
        const QString path = paths.value(device);
        if (path.isEmpty())
        {
            continue;
        }
        QString nearest;
        int nearest_size = -1;
        for (const QString& candidate : device_names)
        {
            const QString ancestor = paths.value(candidate);
            if (candidate == device || ancestor.isEmpty() || ancestor.size() <= nearest_size
                || path.size() <= ancestor.size() || !path.startsWith(ancestor))
            {
                continue;
            }
            if (!ancestor.endsWith(QLatin1Char('/')) && path.at(ancestor.size()) != QLatin1Char('/'))
            {
                continue;
            }
            nearest = candidate;
            nearest_size = ancestor.size();
        }
        if (!nearest.isEmpty())
        {
            parents.insert(device, nearest);
        }
    }
    return parents;
}

QString block_size(const QString& name)
{
    return size_text(file_text(QStringLiteral("/sys/block/") + name + QStringLiteral("/size")).toLongLong() * 512, true);
}

// Linux exposes SATA, USB, virtio and other disks through the same sd* name.
// Only a device whose canonical path belongs to an ATA host belongs in the
// Serial-ATA reporter; the other buses have their own reporters (or Storage).
bool is_serial_ata_disk(const QString& name)
{
    if (!name.startsWith(QLatin1String("sd")))
    {
        return false;
    }
    const QString path = QFileInfo(QStringLiteral("/sys/block/") + name + QStringLiteral("/device")).canonicalFilePath();
    return path.contains(QLatin1String("/ata")) || path.contains(QLatin1String("/ata_port"));
}

// Bluetooth: the controller the kernel holds, under the words a Mac's own
// Bluetooth reporter keeps for it.
ReportPart bluetooth_part(const Words& word)
{
    ReportPart part = mac_part(word("bluetooth", "Bluetooth"), word("bluetooth_device_tree", "Bluetooth Device Tree"), word("no_information", "No information found."));
    for (const QString& controller : folder_names(QStringLiteral("/sys/class/bluetooth")))
    {
        const QString base = QStringLiteral("/sys/class/bluetooth/") + controller;
        ReportItem radio;
        radio.name = file_text(base + QStringLiteral("/name"));
        if (radio.name.isEmpty())
        {
            radio.name = controller;
        }
        add_row(radio.rows, word("address", "Address"), file_text(base + QStringLiteral("/address")));
        const int before_type = radio.rows.size();
        add_row(radio.rows, word("type", "Type"), file_text(base + QStringLiteral("/type")));
        // SPBluetoothReporter marks general_type_complete_string as level 1;
        // Show Less Information (level 0) leaves this row out.
        if (radio.rows.size() > before_type)
        {
            radio.rows.last().detail_level = 1;
        }
        add_row(radio.rows, word("bus", "Bus"), file_text(base + QStringLiteral("/bus")));
        // The switch the kernel keeps for the radio says whether it is on.
        for (const QString& entry : folder_names(base))
        {
            if (!entry.startsWith(QLatin1String("rfkill")))
            {
                continue;
            }
            const QString state = file_text(base + QLatin1Char('/') + entry + QStringLiteral("/state"));
            if (!state.isEmpty())
            {
                add_row(radio.rows, word("bluetooth_power", "Bluetooth Power"),
                    state == QLatin1String("1") ? word("on", "On") : word("off", "Off"));
            }
        }
        part.items.append(radio);
    }
    return part;
}

// Card readers, the cards in them under the words of a Mac's own reporter.
ReportPart card_reader_part(const Words& word)
{
    ReportPart part = mac_part(word("card_reader", "Card Reader"), word("apple_card_readers", "Apple Internal Card Readers"), word("card_reader_note", "This computer doesn't contain any Apple Internal Memory Card Readers."));
    for (const QString& device : folder_names(QStringLiteral("/sys/block")))
    {
        if (!device.startsWith(QLatin1String("mmcblk")))
        {
            continue;
        }
        const QString base = QStringLiteral("/sys/block/") + device + QStringLiteral("/device");
        ReportItem card;
        card.name = file_text(base + QStringLiteral("/name"));
        if (card.name.isEmpty())
        {
            card.name = device;
        }
        add_row(card.rows, word("manufacturer_id", "Manufacturer ID"), file_text(base + QStringLiteral("/manfid")));
        add_row(card.rows, word("application_id", "Application ID"), file_text(base + QStringLiteral("/oemid")));
        add_row(card.rows, word("serial_number", "Serial Number"), file_text(base + QStringLiteral("/serial")));
        add_row(card.rows, word("manufacturing_date", "Manufacturing Date"), file_text(base + QStringLiteral("/date")));
        add_row(card.rows, word("revision", "Revision"), file_text(base + QStringLiteral("/fwrev")));
        add_row(card.rows, word("capacity", "Capacity"), block_size(device));
        part.items.append(card);
    }
    return part;
}

// The diagnostics a Mac runs before the system comes up; a desktop keeps no such
// suite, so the part says what a Mac says when it has nothing.
ReportPart diagnostics_part(const Words& word)
{
    return mac_part(word("diagnostics", "Diagnostics"), word("diagnostic_name", "Diagnostic Name"), word("no_information", "No information found."));
}

// Disc burning: the optical drives the kernel drives.
ReportPart disc_burning_part(const Words& word)
{
    ReportPart part = mac_part(word("disc_burning", "Disc Burning"), word("burning_device", "Burning Device"), word("disc_burning_note", "No disc burning device was found. If the device is external, make sure it\u2019s connected and turned on."));
    for (const QString& drive : folder_names(QStringLiteral("/sys/block")))
    {
        if (!drive.startsWith(QLatin1String("sr")))
        {
            continue;
        }
        const QString base = QStringLiteral("/sys/block/") + drive + QStringLiteral("/device");
        ReportItem one;
        one.name = file_text(base + QStringLiteral("/model"));
        if (one.name.isEmpty())
        {
            one.name = drive;
        }
        add_row(one.rows, word("vendor", "Vendor"), file_text(base + QStringLiteral("/vendor")));
        add_row(one.rows, word("firmware_version", "Firmware Version"), file_text(base + QStringLiteral("/rev")));
        part.items.append(one);
    }
    return part;
}

// Fibre Channel: the host adapters the kernel knows.
ReportPart fibre_channel_part(const Words& word)
{
    ReportPart part = mac_part(word("fibre_channel", "Fibre Channel"), word("fibre_channel_device_tree", "Fibre Channel Device Tree"), word("fibre_channel_note", "This computer doesn't contain any Fibre Channel devices. If you installed Fibre Channel adapters, make sure "
        "they are seated properly and that any devices, hubs, and switches are connected properly and powered on."));
    for (const QString& host : folder_names(QStringLiteral("/sys/class/fc_host")))
    {
        const QString base = QStringLiteral("/sys/class/fc_host/") + host;
        ReportItem one;
        one.name = host;
        add_row(one.rows, word("node_world_wide_name", "Node World Wide Name"), file_text(base + QStringLiteral("/node_name")));
        add_row(one.rows, word("port_world_wide_name", "Port World Wide Name"), file_text(base + QStringLiteral("/port_name")));
        add_row(one.rows, word("port_identifier", "Port Identifier"), file_text(base + QStringLiteral("/port_id")));
        add_row(one.rows, word("speed", "Speed"), file_text(base + QStringLiteral("/speed")));
        add_row(one.rows, word("status", "Status"), file_text(base + QStringLiteral("/port_state")));
        part.items.append(one);
    }
    return part;
}

void apply_firewire_unit_properties(QList<ReportItem>& items, const QString& units_label)
{
    static const QRegularExpression unit_name(QStringLiteral("^fw[0-9]+\\.[0-9]+$"));
    for (ReportItem& item : items)
    {
        int units_row = -1;
        bool has_final_items = false;
        for (ReportItem& child : item.children)
        {
            // Linux's stable ABI calls fwN a node and fwN.M a unit. The
            // shipped SPFireWireDevice/Unit split is exactly the dictionary's
            // _isUnitDirectory key: units go to the separate units property;
            // other children remain in final _items.
            if (child.group_row < 0 && unit_name.match(child.identifier).hasMatch())
            {
                if (units_row < 0)
                {
                    ReportRow heading;
                    heading.label = units_label;
                    heading.heading = true;
                    units_row = item.rows.size();
                    item.rows.append(heading);
                }
                child.group_row = units_row;
            }
            if (child.group_row < 0)
            {
                has_final_items = true;
            }
        }
        // Both shipped dictionary builders add _items only when their final
        // array is nonempty; a units-only dictionary therefore has no key.
        item.has_items = has_final_items;
        apply_firewire_unit_properties(item.children, units_label);
    }
}

// FireWire: the devices on the bus, under the words of a Mac's own reporter.
ReportPart firewire_part(const Words& word)
{
    ReportPart part = mac_part(word("firewire", "FireWire"), word("firewire_device_tree", "FireWire Device Tree"), word("firewire_note", "No FireWire ports were found."));
    const QString bus_path = QStringLiteral("/sys/bus/firewire/devices");
    const QStringList order = folder_names(bus_path);
    QMap<QString, ReportItem> devices;
    for (const QString& device : order)
    {
        const QString base = bus_path + QLatin1Char('/') + device;
        ReportItem one;
        one.name = device;
        add_row(one.rows, word("guid", "GUID"), file_text(base + QStringLiteral("/guid")));
        add_row(one.rows, word("vendor_id", "Vendor ID"), file_text(base + QStringLiteral("/vendor")));
        add_row(one.rows, word("product_id", "Product ID"), file_text(base + QStringLiteral("/product")));
        add_row(one.rows, word("connection_speed", "Connection Speed"), file_text(base + QStringLiteral("/speed")));
        devices.insert(device, one);
    }

    const QMap<QString, QString> parents = canonical_sysfs_parents(order, bus_path);
    // Do not infer FireWire topology from fwX.Y names: canonical ancestry can
    // affirmatively show a flat topology. Linux may also expose no distinct
    // object corresponding to SPFireWireBus. Never invent either level: an
    // actual entry without a known parent stays a root, so the residual
    // limitation is a possibly missing Apple bus level.
    part.items = rooted_report_items(order, devices, parents);
    apply_firewire_unit_properties(part.items, word("units", "Sub-units"));
    return part;
}

// Hardware RAID: the sets the kernel's own RAID layer holds.
ReportPart hardware_raid_part(const Words& word)
{
    ReportPart part = mac_part(word("hardware_raid", "Hardware RAID"), word("hardware_raid_device", "Hardware RAID Device"), word("hardware_raid_note", "This system doesn't contain any supported hardware RAID devices. If you installed hardware RAID devices, make "
        "sure you installed them properly."));
    for (const QString& array : folder_names(QStringLiteral("/sys/block")))
    {
        // md* is Linux software RAID, not a hardware RAID controller. The
        // controller devices below are the ones this category can describe.
        if (!array.startsWith(QLatin1String("cciss")) && !array.startsWith(QLatin1String("ida"))
            && !array.startsWith(QLatin1String("rd")))
        {
            continue;
        }
        const QString base = QStringLiteral("/sys/block/") + array;
        ReportItem one;
        one.name = array;
        add_row(one.rows, word("raid_level", "RAID Level"), file_text(base + QStringLiteral("/md/level")));
        add_row(one.rows, word("status", "Status"), file_text(base + QStringLiteral("/md/array_state")));
        // SPHardwareRAIDReporter names a RAID set's total capacity
        // groupTotalCapacity = "Capacity", not the "Size" a memory module keeps.
        // groupTotalCapacityInBytes is flagged _isByteSize, so the report
        // formats it with NSLocalizedFileSizeDescription(size, 0, 0).
        const qint64 capacity_bytes = file_text(base + QStringLiteral("/size")).toLongLong() * 512;
        add_row(one.rows, word("capacity", "Capacity"), file_size_description(capacity_bytes, word));
        add_row(one.rows, word("devices", "Devices"), file_text(base + QStringLiteral("/md/raid_disks")));
        part.items.append(one);
    }
    return part;
}

// Parallel ATA: older hd* disks belong here, not in the Serial-ATA tree.
ReportPart parallel_ata_part(const Words& word)
{
    ReportPart part = mac_part(word("ata", "ATA"), word("ata_device_tree", "ATA Device Tree"), word("parallel_ata_note", "This computer doesn't contain any ATA devices. If you installed ATA devices, make sure they're connected and "
        "powered on."));
    for (const QString& device : folder_names(QStringLiteral("/sys/block")))
    {
        if (!device.startsWith(QLatin1String("hd")))
        {
            continue;
        }
        const QString base = QStringLiteral("/sys/block/") + device;
        ReportItem disk;
        const QString model = file_text(base + QStringLiteral("/device/model"));
        disk.name = model.isEmpty() ? device : model;
        add_row(disk.rows, word("medium_type", "Medium Type"), word("rotational", "Rotational"));
        add_row(disk.rows, word("capacity", "Capacity"), block_size(device));
        add_row(disk.rows, word("revision", "Revision"), file_text(base + QStringLiteral("/device/rev")));
        add_row(disk.rows, word("serial_number", "Serial Number"), said(file_text(base + QStringLiteral("/device/serial"))));
        part.items.append(disk);
    }
    return part;
}

// Parallel SCSI: likewise, the buses the kernel drives are serial ones.
ReportPart parallel_scsi_part(const Words& word)
{
    return mac_part(word("parallel_scsi", "Parallel SCSI"), word("parallel_scsi_device_tree", "Parallel SCSI Device Tree"), word("parallel_scsi_note", "This computer doesn't contain any Parallel SCSI devices. If you installed Parallel SCSI adapters, make sure "
        "they're seated properly and that any devices connected are powered on, connected properly, and correctly "
        "terminated."));
}

// SAS: the expanders and end devices the kernel knows.
ReportPart sas_part(const Words& word)
{
    ReportPart part = mac_part(word("sas", "SAS"), word("sas_device_tree", "SAS Device Tree"), word("sas_note", "This computer doesn't contain any SAS devices. If you installed SAS devices, make sure they are connected "
        "properly and powered on."));
    for (const QString& device : folder_names(QStringLiteral("/sys/class/sas_device")))
    {
        const QString base = QStringLiteral("/sys/class/sas_device/") + device;
        ReportItem one;
        one.name = device;
        add_row(one.rows, word("sas_address", "SAS Address"), file_text(base + QStringLiteral("/sas_address")));
        add_row(one.rows, word("speed", "Speed"), file_text(base + QStringLiteral("/negotiated_linkrate")));
        part.items.append(one);
    }
    return part;
}

// Serial ATA: the disks the kernel drives, under the words a Mac's own reporter
// keeps for them.
ReportPart serial_ata_part(const Words& word)
{
    ReportPart part = mac_part(word("serial_ata", "SATA/SATA Express"), word("serial_ata_device_tree", "Serial-ATA Device Tree"), word("serial_ata_note", "This computer doesn't contain any Serial ATA devices. If you installed Serial ATA devices, make sure they are "
        "connected properly and powered on."));
    for (const QString& device : folder_names(QStringLiteral("/sys/block")))
    {
        if (!is_serial_ata_disk(device))
        {
            continue;
        }
        const QString base = QStringLiteral("/sys/block/") + device;
        const QString model = file_text(base + QStringLiteral("/device/model"));
        ReportItem disk;
        disk.name = model.isEmpty() ? device : model;
        // A disk that turns says so, as a Mac's reporter says it, and one that
        // does not turns nothing.
        const QString turns = file_text(base + QStringLiteral("/queue/rotational"));
        add_row(disk.rows, word("medium_type", "Medium Type"),
            turns == QLatin1String("1") ? word("rotational", "Rotational")
                : turns == QLatin1String("0") ? word("solid_state", "Solid State")
                                              : QString());
        add_row(disk.rows, word("capacity", "Capacity"), block_size(device));
        add_row(disk.rows, word("revision", "Revision"), file_text(base + QStringLiteral("/device/rev")));
        add_row(disk.rows, word("serial_number", "Serial Number"), said(file_text(base + QStringLiteral("/device/serial"))));
        part.items.append(disk);
    }
    return part;
}

bool is_thunderbolt_domain(const QString& device)
{
    static const QRegularExpression domain_name(QStringLiteral("^domain[0-9]+$"));
    return domain_name.match(device).hasMatch();
}

// Thunderbolt: the devices on the bus, under the words of a Mac's own reporter.
ReportPart thunderbolt_part(const Words& word)
{
    ReportPart part = mac_part(word("thunderbolt", "Thunderbolt"), word("thunderbolt_device_tree", "Thunderbolt Device Tree"), word("thunderbolt_note", "No hardware was found."));
    const QString bus_path = QStringLiteral("/sys/bus/thunderbolt/devices");
    const QStringList order = folder_names(bus_path);
    QMap<QString, ReportItem> devices;
    for (const QString& device : order)
    {
        const bool domain = is_thunderbolt_domain(device);
        const QString base = bus_path + QLatin1Char('/') + device;
        ReportItem one;
        one.name = file_text(base + QStringLiteral("/device_name"));
        if (one.name.isEmpty())
        {
            // SPThunderboltBus uses the localized thunderbolt_bus string as
            // _name. The raw domain key remains only the internal identifier.
            one.name = domain ? word("thunderbolt_bus", "Thunderbolt Bus") : device;
        }
        add_row(one.rows, word("vendor_name", "Vendor Name"), file_text(base + QStringLiteral("/vendor_name")));
        add_row(one.rows, word("vendor_id", "Vendor ID"), file_text(base + QStringLiteral("/vendor")));
        add_row(one.rows, word("device_id", "Device ID"), file_text(base + QStringLiteral("/device")));
        add_row(one.rows, word("route_string", "Route String"), file_text(base + QStringLiteral("/route")));
        const QString permitted = file_text(base + QStringLiteral("/authorized"));
        add_row(one.rows, word("enabled", "Enabled"),
            permitted.isEmpty() ? QString() : permitted == QLatin1String("1") ? word("yes", "Yes") : word("no", "No"));
        devices.insert(device, one);
    }

    QMap<QString, QString> parents = canonical_sysfs_parents(order, bus_path);
    for (const QString& device : order)
    {
        if (is_thunderbolt_domain(device))
        {
            // Each domain is the root dictionary for an SPThunderboltBus.
            parents.remove(device);
        }
    }
    // Do not infer Thunderbolt topology from device names. Canonical ancestry
    // alone is used, and a device without a known ancestor remains a root.
    part.items = rooted_report_items(order, devices, parents);
    return part;
}


// Camera: video4linux devices are the Linux equivalent of the capture devices
// the Mavericks camera reporter enumerates.
ReportPart camera_part(const Words& word)
{
    ReportPart part = mac_part(word("camera", "Camera"), word("video_capture_devices", "Video Capture Devices"),
        word("camera_note", "No video capture devices were found."));
    for (const QString& device : folder_names(QStringLiteral("/sys/class/video4linux")))
    {
        const QString base = QStringLiteral("/sys/class/video4linux/") + device;
        ReportItem camera;
        camera.name = file_text(base + QStringLiteral("/name"));
        if (camera.name.isEmpty())
        {
            camera.name = device;
        }
        QString model = file_text(base + QStringLiteral("/device/model"));
        if (model.isEmpty())
        {
            model = hex_number(file_text(base + QStringLiteral("/device/idProduct")));
        }
        add_row(camera.rows, word("model_id", "Model ID"), model);
        add_row(camera.rows, word("unique_id", "Unique ID"), device);
        add_row(camera.rows, word("driver", "Driver"),
            QFileInfo(base + QStringLiteral("/device/driver")).symLinkTarget().section(QLatin1Char('/'), -1));
        part.items.append(camera);
    }
    return part;
}

// Ethernet Cards is a hardware category in Mavericks, not a second list of
// network services. List PCI network controllers and join their Linux BSD name
// when the corresponding net device is present.
ReportPart ethernet_cards_part(const Words& word)
{
    ReportPart part = mac_part(word("ethernet_cards", "Ethernet Cards"), word("name", "Name"),
        word("ethernet_cards_note", "This computer does not appear to have any PCI Ethernet cards installed."));
    part.extra_columns = {word("type", "Type"), word("bus", "Bus"), word("slot", "Slot")};
    for (const QString& address : folder_names(QStringLiteral("/sys/bus/pci/devices")))
    {
        const QString base = QStringLiteral("/sys/bus/pci/devices/") + address;
        if (!file_text(base + QStringLiteral("/class")).startsWith(QLatin1String("0x02")))
        {
            continue;
        }
        const QString maker = file_text(base + QStringLiteral("/vendor")).remove(QLatin1String("0x"));
        const QString device = file_text(base + QStringLiteral("/device")).remove(QLatin1String("0x"));
        ReportItem card;
        card.name = pci_name(maker, device);
        if (card.name.isEmpty())
        {
            card.name = address;
        }
        add_row(card.rows, word("name", "Name"), pci_name(maker, device));
        add_row(card.rows, word("type", "Type"), pci_class_name(file_text(base + QStringLiteral("/class"))));
        add_row(card.rows, word("bus", "Bus"),
            (QFileInfo(base + QStringLiteral("/max_link_width")).exists()
                || QFileInfo(base + QStringLiteral("/pcie_type")).exists()) ? QStringLiteral("PCIe") : QStringLiteral("PCI"));
        add_row(card.rows, word("slot", "Slot"), pci_slot_name(address));
        add_row(card.rows, word("vendor_id", "Vendor ID"), hex_number(maker));
        add_row(card.rows, word("device_id", "Device ID"), hex_number(device));
        add_row(card.rows, word("revision_id", "Revision ID"), hex_number(file_text(base + QStringLiteral("/revision"))));
        add_row(card.rows, word("rom_revision", "ROM Revision"), file_text(base + QStringLiteral("/rom_revision")));
        const QString canonical = QFileInfo(base).canonicalFilePath();
        for (const QString& interface : folder_names(QStringLiteral("/sys/class/net")))
        {
            if (QFileInfo(QStringLiteral("/sys/class/net/") + interface + QStringLiteral("/device")).canonicalFilePath()
                == canonical)
            {
                add_row(card.rows, word("bsd_device_name", "BSD Device Name"), interface);
                break;
            }
        }
        part.items.append(card);
    }
    return part;
}

// Printers: read CUPS' own configuration without running a privileged command.
ReportPart printers_part(const Words& word)
{
    ReportPart part = mac_part(word("printers", "Printers"), word("queue_name", "Queue Name"),
        word("printers_note", "The printers list is empty. To add printers, choose Apple menu > System Preferences…, click Printers & Scanners, and then click Add (+)."));
    part.extra_columns = {word("status", "Status"), word("shared", "Shared")};
    bool in_printer = false;
    ReportItem printer;
    QMap<QString, QString> fields;
    QString default_printer;
    const auto finish = [&]() {
        if (!in_printer)
        {
            return;
        }
        add_row(printer.rows, word("status", "Status"), fields.value(QStringLiteral("State")));
        add_row(printer.rows, word("print_server", "Print Server"), fields.value(QStringLiteral("DeviceURI")).section(QLatin1Char('/'), 2, 2));
        add_row(printer.rows, word("driver_version", "Driver Version"), fields.value(QStringLiteral("MakeModel")));
        add_row(printer.rows, word("shared", "Shared"), fields.value(QStringLiteral("Shared")));
        add_row(printer.rows, word("uri", "URI"), fields.value(QStringLiteral("DeviceURI")));
        part.items.append(printer);
        in_printer = false;
        fields.clear();
        printer = ReportItem();
    };
    for (const QString& line : file_lines(QStringLiteral("/etc/cups/printers.conf")))
    {
        const QString trimmed = line.trimmed();
        if (trimmed.startsWith(QLatin1String("<DefaultPrinter ")) || trimmed.startsWith(QLatin1String("<Printer ")))
        {
            finish();
            in_printer = true;
            const int begin = trimmed.indexOf(QLatin1Char(' ')) + 1;
            const int end = trimmed.indexOf(QLatin1Char('>'), begin);
            printer.name = trimmed.mid(begin, end - begin);
            if (trimmed.startsWith(QLatin1String("<DefaultPrinter ")))
            {
                default_printer = printer.name;
            }
            continue;
        }
        if (trimmed.startsWith(QLatin1String("</")))
        {
            finish();
            continue;
        }
        if (!in_printer)
        {
            continue;
        }
        const int at = trimmed.indexOf(QLatin1Char(' '));
        if (at > 0)
        {
            fields.insert(trimmed.left(at), trimmed.mid(at + 1).trimmed());
        }
    }
    finish();
    for (ReportItem& item : part.items)
    {
        add_row(item.rows, word("default", "Default"), item.name == default_printer ? word("yes", "Yes") : word("no", "No"));
    }
    return part;
}

// SPI: the kernel's SPI device tree, with the original reporter's empty note.
ReportPart spi_part(const Words& word)
{
    ReportPart part = mac_part(word("spi", "SPI"), word("spi_device_tree", "SPI Device Tree"),
        word("spi_note", "This computer doesn't contain any SPI devices."));
    for (const QString& device : folder_names(QStringLiteral("/sys/bus/spi/devices")))
    {
        const QString base = QStringLiteral("/sys/bus/spi/devices/") + device;
        const QMap<QString, QString> uevent = key_value_file(base + QStringLiteral("/uevent"), QLatin1Char('='));
        ReportItem item;
        item.name = uevent.value(QStringLiteral("OF_NAME"));
        if (item.name.isEmpty())
        {
            item.name = uevent.value(QStringLiteral("MODALIAS"), device);
        }
        add_row(item.rows, word("product_id", "Product ID"), uevent.value(QStringLiteral("PRODUCT")));
        add_row(item.rows, word("vendor_id", "Vendor ID"), uevent.value(QStringLiteral("VENDOR")));
        add_row(item.rows, word("manufacturer", "Manufacturer"), uevent.value(QStringLiteral("OF_COMPATIBLE")));
        add_row(item.rows, word("driver", "Driver"),
            QFileInfo(base + QStringLiteral("/driver")).symLinkTarget().section(QLatin1Char('/'), -1));
        part.items.append(item);
    }
    return part;
}

// Firewall settings that are actually exposed by the host's firewall
// configuration. No Mac-only firewall state is fabricated when none exists.
ReportPart firewall_part(const Words& word)
{
    ReportPart part = mac_part(word("firewall", "Firewall"), word("firewall_settings", "Firewall Settings"),
        word("no_information", "No information found."));
    const QMap<QString, QString> ufw = key_value_file(QStringLiteral("/etc/ufw/ufw.conf"), QLatin1Char('='));
    const QString enabled = ufw.value(QStringLiteral("ENABLED")).toLower();
    if (ufw.contains(QStringLiteral("ENABLED")))
    {
        const bool on = enabled == QLatin1String("yes") || enabled == QLatin1String("true") || enabled == QLatin1String("1");
        ReportItem settings;
        settings.name = word("firewall_settings", "Firewall Settings");
        add_row(settings.rows, word("firewall_mode", "Mode"), on ? word("enabled", "Enabled") : word("not_enabled", "Not Enabled"));
        add_row(settings.rows, word("firewall_logging", "Firewall Logging"), ufw.value(QStringLiteral("LOGLEVEL")));
        part.items.append(settings);
    }
    return part;
}

// Wi-Fi is the Mavericks name for the AirPort reporter. Keep it as one fixed
// category, rather than inventing an Ethernet category for every interface.
ReportPart wifi_part(const Words& word)
{
    ReportPart part = mac_part(word("wi_fi", "Wi-Fi"), word("wi_fi_interfaces", "Interfaces"),
        word("wi_fi_note", "No Wi-Fi information could be found for this system."));
    part.extra_columns = {word("type", "Type"), word("ipv4_addresses", "IPv4 Addresses")};
    const QMap<QString, QStringList> routers = gateway_map();
    const QStringList servers = name_servers();
    for (const QNetworkInterface& interface : QNetworkInterface::allInterfaces())
    {
        const bool wireless = interface.type() == QNetworkInterface::Wifi
            || QDir(QStringLiteral("/sys/class/net/") + interface.name() + QStringLiteral("/wireless")).exists();
        if (!wireless)
        {
            continue;
        }
        ReportItem item;
        item.name = interface.humanReadableName().isEmpty() ? interface.name() : interface.humanReadableName();
        add_row(item.rows, word("bsd_device_name", "BSD Device Name"), interface.name());
        add_row(item.rows, word("type", "Type"), word("wi_fi", "Wi-Fi"));
        add_row(item.rows, word("mac_address", "MAC Address"), interface.hardwareAddress());
        QStringList ipv4;
        QStringList ipv6;
        for (const QNetworkAddressEntry& entry : interface.addressEntries())
        {
            if (entry.ip().protocol() == QAbstractSocket::IPv4Protocol)
            {
                ipv4.append(entry.ip().toString());
            }
            else if (entry.ip().protocol() == QAbstractSocket::IPv6Protocol)
            {
                ipv6.append(entry.ip().toString());
            }
        }
        add_row(item.rows, word("ipv4_addresses", "IPv4 Addresses"), ipv4.join(QStringLiteral(", ")));
        add_row(item.rows, word("ipv6_addresses", "IPv6 Addresses"), ipv6.join(QStringLiteral(", ")));
        const bool up = interface.flags().testFlag(QNetworkInterface::IsUp);
        const bool associated = up && (!ipv4.isEmpty() || !ipv6.isEmpty());
        add_row(item.rows, word("status", "Status"),
            associated ? word("connected", "Connected")
                : up ? word("not_associated", "Not Associated") : word("off", "Off"));
        add_row(item.rows, word("router_address", "Router Address"), routers.value(interface.name()).join(QStringLiteral(", ")));
        add_row(item.rows, word("domain_name_servers", "Domain Name Servers"), servers.join(QStringLiteral(", ")));
        part.items.append(item);
    }
    return part;
}

// WWAN: cellular modems exposed by the kernel, with the original reporter's
// explanatory note when the machine has none.
ReportPart wwan_part(const Words& word)
{
    ReportPart part = mac_part(word("wwan", "WWAN"), word("wwan_devices", "WWAN Devices"),
        word("wwan_note", "No Wireless Wide Area Network could be obtained for this system. WWAN is wireless connectivity through cellular tower technology. Please connect a WWAN device and try again."));
    QStringList devices = folder_names(QStringLiteral("/sys/class/wwan"));
    for (const QString& interface : folder_names(QStringLiteral("/sys/class/net")))
    {
        if ((interface.startsWith(QLatin1String("wwan")) || interface.startsWith(QLatin1String("wwp"))
                || interface.startsWith(QLatin1String("cdc-wdm")))
            && !devices.contains(interface))
        {
            devices.append(interface);
        }
    }
    for (const QString& device : devices)
    {
        const QString base = QStringLiteral("/sys/class/wwan/") + device;
        const QString net_base = QStringLiteral("/sys/class/net/") + device;
        ReportItem item;
        item.name = file_text(base + QStringLiteral("/device/model"));
        if (item.name.isEmpty())
        {
            item.name = file_text(net_base + QStringLiteral("/device/model"));
        }
        if (item.name.isEmpty())
        {
            item.name = device;
        }
        add_row(item.rows, word("device_name", "Device Name"), device);
        add_row(item.rows, word("driver_name", "Driver Name"),
            QFileInfo(base + QStringLiteral("/device/driver")).symLinkTarget().section(QLatin1Char('/'), -1));
        add_row(item.rows, word("interface_type", "Interface Type"), file_text(base + QStringLiteral("/type")));
        add_row(item.rows, word("firmware_version", "Firmware Version"), file_text(base + QStringLiteral("/device/firmware_version")));
        part.items.append(item);
    }
    return part;
}

// Locations: the network settings this machine runs under, under the words a
// Mac's own location reporter keeps for them.
ReportPart locations_part(const Words& word)
{
    ReportPart part = mac_part(word("locations", "Locations"), word("location_name", "Location Name"),
        word("no_information", "No information found."));
    ReportItem place;
    place.name = word("automatic", "Automatic");
    add_row(place.rows, word("active_location", "Active Location"), word("yes", "Yes"));
    for (const QNetworkInterface& interface : QNetworkInterface::allInterfaces())
    {
        if (!(interface.flags() & QNetworkInterface::IsUp) || (interface.flags() & QNetworkInterface::IsLoopBack))
        {
            continue;
        }
        const QString kind = interface_kind(interface.type());
        add_row(place.rows, word("type", "Type"), kind);
        add_row(place.rows, word("bsd_device_name", "BSD Device Name"), interface.name());
        add_row(place.rows, word("hardware_mac_address", "Hardware (MAC) Address"), interface.hardwareAddress());
        QStringList addresses;
        QStringList ipv6_addresses;
        for (const QNetworkAddressEntry& entry : interface.addressEntries())
        {
            if (entry.ip().protocol() == QAbstractSocket::IPv4Protocol)
            {
                addresses.append(entry.ip().toString());
            }
            else if (entry.ip().protocol() == QAbstractSocket::IPv6Protocol)
            {
                ipv6_addresses.append(entry.ip().toString());
            }
        }
        add_row(place.rows, word("ipv4_addresses", "IPv4 Addresses"), addresses.join(QStringLiteral(", ")));
        add_row(place.rows, word("ipv6_addresses", "IPv6 Addresses"), ipv6_addresses.join(QStringLiteral(", ")));
    }
    const QStringList servers = name_servers();
    add_row(place.rows, word("domain_name_servers", "Domain Name Servers"), servers.join(QStringLiteral(", ")));
    const QStringList routers = gateways();
    add_row(place.rows, word("router_address", "Router Address"), routers.join(QStringLiteral(", ")));
    part.items.append(place);
    return part;
}

// Volumes: the network shares this machine has mounted, under a Mac's words.
ReportPart network_volumes_part(const Words& word)
{
    ReportPart part = mac_part(word("volumes", "Volumes"), word("volume_name", "Volume Name"),
        word("no_information", "No information found."));
    const QStringList network_kinds = {QStringLiteral("nfs"), QStringLiteral("nfs4"), QStringLiteral("cifs"),
        QStringLiteral("smbfs"), QStringLiteral("smb3"), QStringLiteral("sshfs"), QStringLiteral("fuse.sshfs"),
        QStringLiteral("afs"), QStringLiteral("9p")};
    for (const QString& line : file_lines(QStringLiteral("/proc/mounts")))
    {
        const QStringList fields = line.split(QLatin1Char(' '));
        if (fields.size() < 3 || !network_kinds.contains(fields.at(2)))
        {
            continue;
        }
        const QString device = mount_field(fields.at(0));
        const QString mount_point = mount_field(fields.at(1));
        ReportItem share;
        share.name = mount_point.section(QLatin1Char('/'), -1);
        if (share.name.isEmpty())
        {
            share.name = mount_point;
        }
        add_row(share.rows, word("type", "Type"), fields.at(2));
        add_row(share.rows, word("mount_point", "Mount Point"), mount_point);
        add_row(share.rows, word("mounted_from", "Mounted From"), device);
        part.items.append(share);
    }
    return part;
}

// Frameworks: the libraries this machine's programs are built against, as a
// Mac's own framework reporter lists its frameworks.
ReportPart frameworks_part(const Words& word)
{
    ReportPart part = mac_part(word("frameworks", "Frameworks"), word("framework_name", "Framework Name"),
        word("no_information", "No information found."));
    QProcess ldconfig;
    ldconfig.start(QStringLiteral("ldconfig"), {QStringLiteral("-p")});
    if (!ldconfig.waitForFinished(2000))
    {
        return part;
    }
    const QString out = QString::fromLocal8Bit(ldconfig.readAllStandardOutput());
    QMap<QString, QString> first_seen;
    for (const QString& line : out.split(QLatin1Char('\n')))
    {
        const QString trimmed = line.trimmed();
        if (!trimmed.contains(QLatin1String(" => ")))
        {
            continue;
        }
        const QString library = trimmed.section(QLatin1String(" ("), 0, 0).trimmed();
        const QString path = trimmed.section(QLatin1String(" => "), 1).section(QLatin1String(" ("), 0, 0).trimmed();
        if (library.isEmpty() || path.isEmpty() || first_seen.contains(library))
        {
            continue;
        }
        first_seen.insert(library, path);
    }
    for (auto it = first_seen.constBegin(); it != first_seen.constEnd(); ++it)
    {
        ReportItem framework;
        // The number the library carries in its name is its version, as a Mac's
        // frameworks carry one in theirs.
        framework.name = it.key().section(QLatin1String(".so"), 0, 0);
        const QString tail = it.key().section(QLatin1String(".so"), 1);
        add_row(framework.rows, word("version", "Version"),
            tail.startsWith(QLatin1Char('.')) ? tail.mid(1) : QString());
        const QString architecture = QSysInfo::currentCpuArchitecture();
        const bool arm = architecture.contains(QLatin1String("arm"), Qt::CaseInsensitive)
            || architecture.contains(QLatin1String("aarch64"), Qt::CaseInsensitive);
        add_row(framework.rows, word("kind", "Kind"),
            arm ? QStringLiteral("ARM")
                : architecture.contains(QLatin1String("x86"), Qt::CaseInsensitive) ? word("arch_x86", "Intel")
                                                                                     : architecture);
        add_row(framework.rows, word("location", "Location"), it.value());
        part.items.append(framework);
        if (part.items.size() >= 400)
        {
            break;
        }
    }
    return part;
}

// Installations: what the machine's package manager has put on it, newest first,
// under the words a Mac's own install history keeps.
ReportPart installations_part(const Words& word)
{
    ReportPart part = mac_part(word("installations", "Installations"), word("software_name", "Software Name"),
        word("no_information", "No information found."));
    QMap<QString, ReportItem> newest;
    QMap<QString, int> last_event;
    int sequence = 0;
    for (const QString& line : file_lines(QStringLiteral("/var/log/pacman.log")))
    {
        if (!line.startsWith(QLatin1Char('[')))
        {
            continue;
        }
        const QRegularExpressionMatch event =
            QRegularExpression(QStringLiteral("\\s(?:installed|upgraded)\\s+")).match(line);
        if (!event.hasMatch())
        {
            continue;
        }
        const QString when = line.section(QLatin1Char(']'), 0, 0).mid(1);
        const QString rest = line.mid(event.capturedEnd()).trimmed();
        const QString name = rest.section(QLatin1Char(' '), 0, 0);
        QString version = rest.section(QLatin1Char('('), 1).section(QLatin1Char(')'), 0, 0);
        if (version.contains(QLatin1String("->")))
        {
            version = version.section(QLatin1String("->"), 1).trimmed();
        }
        if (name.isEmpty())
        {
            continue;
        }
        ReportItem installed;
        installed.name = name;
        add_row(installed.rows, word("version", "Version"), version);
        add_row(installed.rows, word("source", "Source"), word("third_party", "3rd Party"));
        const QDateTime installed_at = QDateTime::fromString(when, Qt::ISODate);
        add_row(installed.rows, word("install_date", "Install Date"),
            installed_at.isValid() ? QLocale().toString(installed_at, QLocale::ShortFormat) : when);
        newest.insert(name, installed);
        last_event.insert(name, sequence++);
    }
    QStringList order = newest.keys();
    std::sort(order.begin(), order.end(), [&last_event](const QString& left, const QString& right) {
        return last_event.value(left) > last_event.value(right);
    });
    for (const QString& name : order)
    {
        if (part.items.size() >= 400)
        {
            break;
        }
        part.items.append(newest.value(name));
    }
    return part;
}

// Logs: the logs this machine keeps, under the words a Mac's own reporter keeps.
ReportPart logs_part(const Words& word)
{
    ReportPart part = mac_part(word("logs", "Logs"), word("name", "Name"),
        word("no_information", "No information found."));
    struct Log
    {
        const char* path;
        const char* source_key;
        const char* source;
    };
    const Log logs[] = {
        {"/var/log/pacman.log", "install_log", "Installer log"},
        {"/var/log/Xorg.0.log", "window_server_log", "Window server log"},
        {"/var/log/messages", "system_log", "System events log"},
        {"/var/log/kern.log", "kernel_log", "Kernel log"},
    };
    for (const Log& log : logs)
    {
        const QFileInfo about(QString::fromLatin1(log.path));
        if (!about.exists())
        {
            continue;
        }
        ReportItem line;
        // A Mac names each log by the file it keeps it in.
        line.name = about.fileName();
        add_row(line.rows, word("source", "Source"), word(log.source_key, log.source));
        // SPLogsReporter's byteSize property is flagged _isByteSize, so the
        // report formats it with NSLocalizedFileSizeDescription(size, 0, 0).
        add_row(line.rows, word("size", "Size"),
            file_size_description(qMax<qint64>(about.size(), 0), word));
        add_row(line.rows, word("last_modified", "Last Modified"),
            QLocale().toString(about.lastModified(), QLocale::ShortFormat));
        add_row(line.rows, word("location", "Location"), about.absolutePath());
        part.items.append(line);
    }
    return part;
}

// Fonts: list the font files actually present, without claiming metadata that
// would require parsing every font binary.
ReportPart fonts_part(const Words& word)
{
    ReportPart part = mac_part(word("fonts", "Fonts"), word("font_file", "Font File"),
        word("no_information", "No information found."));
    part.extra_columns = {word("kind", "Kind"), word("location", "Location")};
    QStringList folders = {QStringLiteral("/usr/share/fonts"), QStringLiteral("/usr/local/share/fonts"),
        QDir::homePath() + QStringLiteral("/.local/share/fonts"), QDir::homePath() + QStringLiteral("/.fonts")};
    QStringList seen;
    for (const QString& folder : folders)
    {
        QDirIterator it(folder, {QStringLiteral("*.ttf"), QStringLiteral("*.otf"), QStringLiteral("*.ttc"),
                             QStringLiteral("*.pfa"), QStringLiteral("*.pfb")},
            QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext() && part.items.size() < 1000)
        {
            const QString path = it.next();
            if (seen.contains(path))
            {
                continue;
            }
            seen.append(path);
            const QFileInfo info(path);
            ReportItem font;
            font.name = info.fileName();
            const QString suffix = info.suffix().toLower();
            add_row(font.rows, word("kind", "Kind"),
                suffix == QLatin1String("ttf") || suffix == QLatin1String("ttc") ? word("truetype", "TrueType")
                    : suffix == QLatin1String("otf") ? word("opentype", "OpenType") : word("postscript", "PostScript"));
            add_row(font.rows, word("location", "Location"), info.absolutePath());
            part.items.append(font);
        }
    }
    return part;
}

// Disabled Software: Hidden desktop entries are the desktop's equivalent of
// applications the user has disabled. Do not turn an ordinary NoDisplay entry
// into a disabled application.
ReportPart disabled_software_part(const Words& word)
{
    ReportPart part = mac_part(word("disabled_software", "Disabled Software"), word("name", "Name"),
        word("no_information", "No information found."));
    part.extra_columns = {word("version", "Version"), word("reason", "Reason")};
    QStringList seen;
    for (const QString& folder : desktop_folders())
    {
        QDirIterator it(folder, {QStringLiteral("*.desktop")}, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext())
        {
            const QString path = it.next();
            const QString id = QFileInfo(path).fileName();
            if (seen.contains(id))
            {
                continue;
            }
            seen.append(id);
            const QMap<QString, QString> entry = desktop_entry(path);
            if (entry.value(QStringLiteral("Hidden")).compare(QLatin1String("true"), Qt::CaseInsensitive) != 0)
            {
                continue;
            }
            ReportItem item;
            item.name = entry.value(QStringLiteral("Name"), id);
            add_row(item.rows, word("reason", "Reason"), word("hidden", "Hidden"));
            add_row(item.rows, word("location", "Location"), path);
            part.items.append(item);
        }
    }
    return part;
}

// Printer Software: CUPS PPDs are the printer drivers this machine actually
// has installed. Mac-only printer utility rows are left out.
ReportPart printer_software_part(const Words& word)
{
    ReportPart part = mac_part(word("printer_software", "Printer Software"), word("printer_software", "Printer Software"),
        word("no_information", "No information found."));
    part.extra_columns = {word("version", "Version"), word("path", "Path")};
    QStringList seen;
    for (const QString& folder : {QStringLiteral("/etc/cups/ppd"), QStringLiteral("/usr/share/cups/model")})
    {
        QDirIterator it(folder, {QStringLiteral("*.ppd"), QStringLiteral("*.ppd.gz")}, QDir::Files,
            QDirIterator::Subdirectories);
        while (it.hasNext())
        {
            const QString path = it.next();
            if (seen.contains(path))
            {
                continue;
            }
            seen.append(path);
            const QFileInfo info(path);
            ReportItem item;
            item.name = info.completeBaseName();
            QString version;
            if (info.suffix() != QLatin1String("gz"))
            {
                for (const QString& line : file_lines(path))
                {
                    if (line.startsWith(QLatin1String("*ModelName:")) || line.startsWith(QLatin1String("*Product:")))
                    {
                        item.name = line.section(QLatin1Char(':'), 1).trimmed().remove(QLatin1Char('"'));
                    }
                    else if (line.startsWith(QLatin1String("*PSVersion:")))
                    {
                        version = line.section(QLatin1Char(':'), 1).trimmed().remove(QLatin1Char('"'));
                    }
                }
            }
            add_row(item.rows, word("version", "Version"), version);
            add_row(item.rows, word("path", "Path"), path);
            part.items.append(item);
        }
    }
    return part;
}

Report::Report(const Session& session)
{
    // SPDocument keeps the report's own _timeStamp; displaying or printing a
    // report must not silently turn it into a new measurement.
    host_name = QSysInfo::machineHostName();
    report_timestamp = QDateTime::currentDateTime();
    const auto word = [&session](const char* key, const char* fallback) { return session.word(key, fallback); };

    // --- Hardware -----------------------------------------------------------

    ReportSection hardware;
    hardware.name = word("hardware", "Hardware");

    ReportItem overview;
    overview.name = word("hardware_overview", "Hardware Overview");
    const QString model = computer_name();
    machine_name = model.isEmpty() ? word("computer", "Computer") : model;
    add_row(overview.rows, word("model_name", "Model Name"),
        model.isEmpty() ? word("computer", "Computer") : model);
    add_row(overview.rows, word("model_identifier", "Model Identifier"), board_fact("product_version"));
    add_row(overview.rows, word("processor_name", "Processor Name"), processor_name());
    add_row(overview.rows, word("processor_speed", "Processor Speed"), speed_text(processor_gigahertz()));
    // A Mac names its socket count even when there is but one, as a MacBook
    // Air's own overview does.
    add_row(
        overview.rows, word("number_of_processors", "Number of Processors"), QString::number(processor_sockets()));
    add_row(overview.rows, word("total_cores", "Total Number of Cores"),
        QString::number(processor_cores()));
    add_cache_row(overview.rows, session, 2);
    add_cache_row(overview.rows, session, 3);
    add_row(overview.rows, word("memory", "Memory"), total_memory());
    serial_number = board_fact("product_serial");
    add_row(overview.rows, word("serial_number_system", "Serial Number (system)"), serial_number);
    add_row(overview.rows, word("hardware_uuid", "Hardware UUID"), board_fact("product_uuid"));
    add_row(overview.rows, word("boot_rom_version", "Boot ROM Version"), board_fact("bios_version"));
    if (!overview.rows.isEmpty())
    {
        hardware.overview.append(overview);
    }

    // Graphics/Displays: a card, and the displays it drives under it, as a
    // Mac sets them out (Chipset Model, Type, Bus, the lane width, the memory,
    // the numbers, then "Displays:" and each display's own name in bold).
    ReportPart graphics;
    graphics.name = word("graphics_displays", "Graphics/Displays");
    graphics.column = word("video_card", "Video Card");
    graphics.extra_columns = {word("type", "Type"), word("bus", "Bus"), word("slot", "Slot")};
    {
        // Map Qt's screen names to DRM connectors where the kernel exposes
        // that relationship. Unmapped screens use the first card as a fallback.
        QMap<QString, QString> screen_cards;
        for (const QScreen* screen : QGuiApplication::screens())
        {
            for (const QString& connector : folder_names(QStringLiteral("/sys/class/drm")))
            {
                const int dash = connector.indexOf(QLatin1Char('-'));
                if (dash <= 0 || connector.mid(dash + 1) != screen->name())
                {
                    continue;
                }
                const QString card_node = connector.left(dash);
                screen_cards.insert(screen->name(),
                    QFileInfo(QStringLiteral("/sys/class/drm/") + card_node + QStringLiteral("/device")).canonicalFilePath());
                break;
            }
        }
        bool first_card = true;
        for (const QString& address : folder_names(QStringLiteral("/sys/bus/pci/devices")))
        {
            const QString base = QStringLiteral("/sys/bus/pci/devices/") + address;
            const QString pci_class = file_text(base + QStringLiteral("/class"));
            // Class 0x03 is a display controller: 030000 VGA, 030200 3D, 038000 other.
            if (!pci_class.startsWith(QLatin1String("0x03")))
            {
                continue;
            }
            const QString maker_number = file_text(base + QStringLiteral("/vendor")).remove(QLatin1String("0x"));
            const QString device_number = file_text(base + QStringLiteral("/device")).remove(QLatin1String("0x"));
            const QString chipset = pci_name(maker_number, device_number);

            ReportItem card;
            card.name = chipset.isEmpty() ? word("graphics_card", "Graphics Card") : chipset;
            add_row(card.rows, word("chipset_model", "Chipset Model"), card.name);
            add_row(card.rows, word("type", "Type"), QStringLiteral("GPU"));
            // A card on the bus is PCIe; one the board keeps for itself is
            // built in, as a Mac calls it.
            const QString lanes = file_text(base + QStringLiteral("/max_link_width"));
            const QString current_lanes = file_text(base + QStringLiteral("/current_link_width"));
            const bool pcie = !lanes.isEmpty() || QFileInfo(base + QStringLiteral("/pcie_type")).exists();
            add_row(card.rows, word("bus", "Bus"), pcie ? QStringLiteral("PCIe") : word("built_in", "Built-In"));
            add_row(card.rows, word("pcie_lane_width", "PCIe Lane Width"),
                current_lanes.isEmpty() || current_lanes == QLatin1String("0") ? QString()
                    : lanes.isEmpty() ? QString()
                                      : QStringLiteral("x") + current_lanes);
            // What the card says it can hold, where the driver says so. Match
            // the DRM card's device symlink to this PCI address: taking the
            // first card would give every GPU the same VRAM on hybrid machines.
            const QString pci_path = QFileInfo(base).canonicalFilePath();
            for (const QString& card_node : folder_names(QStringLiteral("/sys/class/drm")))
            {
                if (!card_node.startsWith(QLatin1String("card")) || card_node.contains(QLatin1Char('-')))
                {
                    continue;
                }
                const QString drm_base = QStringLiteral("/sys/class/drm/") + card_node;
                if (QFileInfo(drm_base + QStringLiteral("/device")).canonicalFilePath() != pci_path)
                {
                    continue;
                }
                const QString memory = file_text(drm_base + QStringLiteral("/device/mem_info_vram_total"));
                if (!memory.isEmpty())
                {
                    add_row(card.rows, word("vram_total", "VRAM (Total)"), vram_text(memory.toLongLong()));
                    break;
                }
            }
            const auto maker = [&](const QString& number) {
                const QString whole = pci_name(number, QStringLiteral("0000"));
                QString name = whole;
                for (const char* tail : {" Corporation", " Inc.", " Inc", " Technologies", " Technology", " Ltd"})
                {
                    if (name.endsWith(QLatin1String(tail)))
                    {
                        name.chop(QLatin1String(tail).size());
                    }
                }
                return name.isEmpty() ? QString() : QStringLiteral("%1 (0x%2)").arg(name, number.toLower());
            };
            add_row(card.rows, word("vendor", "Vendor"), maker(maker_number));
            add_row(card.rows, word("device_id", "Device ID"), hex_number(device_number));
            add_row(card.rows, word("revision_id", "Revision ID"), hex_number(file_text(base + QStringLiteral("/revision"))));
            add_row(card.rows, word("rom_revision", "ROM Revision"), file_text(base + QStringLiteral("/rom_revision")));
            add_row(card.rows, word("driver", "Driver"),
                QFileInfo(base + QStringLiteral("/driver")).symLinkTarget().section(QLatin1Char('/'), -1));
            // The slot the board gives the card, where it names its slots.
            for (const QString& slot : folder_names(QStringLiteral("/sys/bus/pci/slots")))
            {
                if (file_text(QStringLiteral("/sys/bus/pci/slots/%1/address").arg(slot)) == address)
                {
                    add_row(card.rows, word("slot", "Slot"), slot);
                    break;
                }
            }
            add_row(card.rows, word("pci_address", "PCI Address"), address);

            // Attach each display to the card its DRM connector belongs to.
            QList<QScreen*> attached;
            for (QScreen* screen : QGuiApplication::screens())
            {
                const QString mapped_card = screen_cards.value(screen->name());
                if ((!mapped_card.isEmpty() && mapped_card != pci_path) || (mapped_card.isEmpty() && !first_card))
                {
                    continue;
                }
                attached.append(screen);
            }
            if (!attached.isEmpty())
            {
                const int displays_row = card.rows.size();
                card.rows.append({word("displays", "Displays"), QString(), true, false, 0});
                for (const QScreen* screen : attached)
                {
                    // Each display is its own SPDocument dictionary. Keeping
                    // that identity gives it an independent widest-key tab.
                    ReportItem display;
                    display.name = screen->name().isEmpty() ? word("display", "Display") : screen->name();
                    display.group_row = displays_row;
                    add_row(display.rows, word("display_type", "Display Type"),
                        screen->name().startsWith(QLatin1String("eDP"), Qt::CaseInsensitive)
                            || screen->name().startsWith(QLatin1String("LVDS"), Qt::CaseInsensitive)
                            ? word("lcd", "LCD") : word("display", "Display"));
                    add_row(display.rows, word("resolution", "Resolution"),
                        QStringLiteral("%1 x %2").arg(screen->geometry().width()).arg(screen->geometry().height()));
                    add_row(display.rows, word("pixel_depth", "Pixel Depth"),
                        screen->depth() == 32 ? word("pixel_depth_value", "32-Bit Color (ARGB8888)")
                            : screen->depth() > 0 ? QStringLiteral("%1-Bit Color").arg(screen->depth()) : QString());
                    add_row(display.rows, word("main_display", "Main Display"),
                        screen == QGuiApplication::primaryScreen() ? word("yes", "Yes") : word("no", "No"));
                    add_row(display.rows, word("refresh_rate", "Refresh Rate"),
                        screen->refreshRate() > 0.0
                            ? QStringLiteral("%1 Hz").arg(screen->refreshRate(), 0, 'f', 0) : QString());
                    if (screen->devicePixelRatio() > 1.0)
                    {
                        add_row(display.rows, word("scale", "Scale"), QString::number(screen->devicePixelRatio()));
                    }
                    card.children.append(display);
                }
            }
            first_card = false;
            graphics.items.append(card);
        }
    }
    graphics.note = word("no_information", "No information found.");
    hardware.parts.append(graphics);

    // Memory: the slots the board describes, as udev notes them.
    ReportPart memory;
    memory.name = word("memory", "Memory");
    memory.column = word("memory_slot", "Memory Slot");
    memory.extra_columns = {word("size", "Size"), word("type", "Type"), word("status", "Status")};
    {
        const QMap<QString, QString> notes = board_notes();
        QList<int> slot_numbers;
        for (auto it = notes.constBegin(); it != notes.constEnd(); ++it)
        {
            const QRegularExpressionMatch match =
                QRegularExpression(QStringLiteral("^MEMORY_DEVICE_([0-9]+)_")).match(it.key());
            if (match.hasMatch() && !slot_numbers.contains(match.captured(1).toInt()))
            {
                slot_numbers.append(match.captured(1).toInt());
            }
        }
        std::sort(slot_numbers.begin(), slot_numbers.end());
        if (!slot_numbers.isEmpty())
        {
            // Every slot the board names is an item of the part, with nothing
            // set over them: a Mac's Memory part is its slots, from the first
            // to the last.
            for (const int slot : slot_numbers)
            {
                const QString key = QStringLiteral("MEMORY_DEVICE_%1_").arg(slot);
                ReportItem module;
                const QString locator = notes.value(key + QStringLiteral("LOCATOR"));
                const QString bank = notes.value(key + QStringLiteral("BANK_LOCATOR"));
                module.name = !bank.isEmpty() && bank != QLatin1String("Not Specified")
                    ? QStringLiteral("%1/%2").arg(bank, locator)
                    : locator;
                if (module.name.isEmpty())
                {
                    module.name = QStringLiteral("DIMM %1").arg(slot);
                }
                const qint64 bytes = notes.value(key + QStringLiteral("SIZE")).toLongLong();
                add_row(module.rows, word("size", "Size"), bytes > 0 ? size_text(bytes) : word("empty", "Empty"));
                add_row(module.rows, word("type", "Type"),
                    notes.value(key + QStringLiteral("TYPE_DETAIL")) == QLatin1String("Other")
                        ? notes.value(key + QStringLiteral("TYPE"))
                        : notes.value(key + QStringLiteral("TYPE_DETAIL")));
                add_row(module.rows, word("form_factor", "Form Factor"), notes.value(key + QStringLiteral("FORM_FACTOR")));
                add_row(module.rows, word("manufacturer", "Manufacturer"),
                    said(notes.value(key + QStringLiteral("MANUFACTURER"))));
                add_row(module.rows, word("serial_number", "Serial Number"),
                    said(notes.value(key + QStringLiteral("SERIAL_NUMBER"))));
                add_row(module.rows, word("part_number", "Part Number"),
                    said(notes.value(key + QStringLiteral("PART_NUMBER"))));
                add_row(module.rows, word("status", "Status"), bytes > 0 ? word("ok", "OK") : word("empty", "Empty"));
                memory.items.append(module);
            }
        }
        // The total, at least: a board that says nothing about its slots still
        // has the memory the kernel counts.
        if (memory.items.isEmpty())
        {
            ReportItem whole;
            whole.name = word("memory", "Memory");
            add_row(whole.rows, word("memory", "Memory"), total_memory());
            memory.items.append(whole);
        }
    }
    hardware.parts.append(memory);

    // PCI: every device on the bus, as a Mac lists them.
    ReportPart pci;
    pci.name = word("pci_cards", "PCI Cards");
    pci.column = word("card", "Card");
    pci.extra_columns = {word("type", "Type"), word("bus", "Bus"), word("slot", "Slot")};
    pci.note = word("pci_note", "This computer doesn't contain any PCI cards. If you installed PCI cards, make sure they’re properly installed.");
    for (const QString& address : folder_names(QStringLiteral("/sys/bus/pci/devices")))
    {
        const QString base = QStringLiteral("/sys/bus/pci/devices/") + address;
        const QString maker_number = file_text(base + QStringLiteral("/vendor")).remove(QLatin1String("0x"));
        const QString device_number = file_text(base + QStringLiteral("/device")).remove(QLatin1String("0x"));
        ReportItem device;
        device.name = pci_name(maker_number, device_number);
        if (device.name.isEmpty())
        {
            device.name = address;
        }
        add_row(device.rows, word("name", "Name"), pci_name(maker_number, device_number));
        add_row(device.rows, word("type", "Type"), pci_class_name(file_text(base + QStringLiteral("/class"))));
        add_row(device.rows, word("bus", "Bus"),
            (QFileInfo(base + QStringLiteral("/max_link_width")).exists()
                || QFileInfo(base + QStringLiteral("/pcie_type")).exists()) ? QStringLiteral("PCIe") : QStringLiteral("PCI"));
        add_row(device.rows, word("slot", "Slot"), pci_slot_name(address));
        add_row(device.rows, word("driver", "Driver"),
            QFileInfo(base + QStringLiteral("/driver")).symLinkTarget().section(QLatin1Char('/'), -1));
        add_row(device.rows, word("vendor_id", "Vendor ID"), hex_number(maker_number));
        add_row(device.rows, word("device_id", "Device ID"), hex_number(device_number));
        add_row(device.rows, word("pci_address", "PCI Address"), address);
        pci.items.append(device);
    }
    hardware.parts.append(pci);

    // Power: what the machine runs on, and its batteries.
    ReportPart power;
    power.name = word("power", "Power");
    power.note = word("no_information", "No information found.");
    {
        ReportItem settings_item;
        settings_item.name = word("system_power_settings", "System Power Settings");
        add_row(settings_item.rows, word("sleep_modes", "Sleep Modes"), file_text(QStringLiteral("/sys/power/state")));
        add_row(settings_item.rows, word("hibernate_mode", "Hibernate Mode"), file_text(QStringLiteral("/sys/power/disk")));
        if (!settings_item.rows.isEmpty())
        {
            power.items.append(settings_item);
        }

        bool have_supply = false;
        bool have_battery = false;
        bool ac_connected = false;
        QString battery_status;
        for (const QString& supply : folder_names(QStringLiteral("/sys/class/power_supply")))
        {
            const QString base = QStringLiteral("/sys/class/power_supply/") + supply;
            const QString kind = file_text(base + QStringLiteral("/type"));
            if (kind == QLatin1String("Mains"))
            {
                have_supply = true;
                ac_connected = file_text(base + QStringLiteral("/online")) == QLatin1String("1");
                ReportItem mains;
                mains.name = file_text(base + QStringLiteral("/manufacturer"));
                if (mains.name.isEmpty())
                {
                    mains.name = word("ac_charger", "AC Charger Information");
                }
                add_row(mains.rows, word("connected", "Connected"), ac_connected ? word("yes", "Yes") : word("no", "No"));
                power.items.append(mains);
                continue;
            }
            if (kind != QLatin1String("Battery"))
            {
                continue;
            }
            have_supply = true;
            have_battery = true;
            battery_status = file_text(base + QStringLiteral("/status"));
            ReportItem battery;
            battery.name = file_text(base + QStringLiteral("/model_name"));
            if (battery.name.isEmpty())
            {
                battery.name = word("battery", "Battery Information");
            }
            const auto milli = [&](const char* key) {
                const qint64 value = file_text(base + QLatin1Char('/') + QLatin1String(key)).toLongLong();
                return value > 0 ? QString::number(value / 1000) : QString();
            };
            add_row(battery.rows, word("manufacturer", "Manufacturer"), file_text(base + QStringLiteral("/manufacturer")));
            add_row(battery.rows, word("model", "Model"), file_text(base + QStringLiteral("/model_name")));
            add_row(battery.rows, word("serial_number", "Serial Number"), file_text(base + QStringLiteral("/serial_number")));
            // technology is battery chemistry, not firmware. Only print a
            // firmware row when the driver actually exposes one.
            add_row(battery.rows, word("firmware_version", "Firmware Version"), file_text(base + QStringLiteral("/firmware_version")));
            const QString charge = milli("charge_now");
            const QString charge_full = milli("charge_full");
            const QString energy = watt_hours(file_text(base + QStringLiteral("/energy_now")));
            const QString energy_full = watt_hours(file_text(base + QStringLiteral("/energy_full")));
            if (!charge.isEmpty())
            {
                add_row(battery.rows, word("charge_remaining_mah", "Charge Remaining (mAh)"), charge);
            }
            else if (!energy.isEmpty())
            {
                add_row(battery.rows, word("charge_remaining_wh", "Charge Remaining (Wh)"), energy);
            }
            if (!charge_full.isEmpty())
            {
                add_row(battery.rows, word("full_charge_capacity_mah", "Full Charge Capacity (mAh)"), charge_full);
            }
            else if (!energy_full.isEmpty())
            {
                add_row(battery.rows, word("full_charge_capacity_wh", "Full Charge Capacity (Wh)"), energy_full);
            }
            const QString percentage = file_text(base + QStringLiteral("/capacity"));
            add_row(battery.rows, word("state_of_charge", "State of Charge (%)"),
                percentage.isEmpty() ? QString() : percentage + QLatin1Char('%'));
            add_row(battery.rows, word("charging", "Charging"),
                battery_status == QLatin1String("Charging") ? word("yes", "Yes") : word("no", "No"));
            add_row(battery.rows, word("fully_charged", "Fully Charged"),
                battery_status == QLatin1String("Full") ? word("yes", "Yes") : word("no", "No"));
            const qint64 cycles = file_text(base + QStringLiteral("/cycle_count")).toLongLong();
            if (cycles > 0)
            {
                add_row(battery.rows, word("cycle_count", "Cycle Count"), QString::number(cycles));
            }
            add_row(battery.rows, word("voltage_mv", "Voltage (mV)"), milli("voltage_now"));
            add_row(battery.rows, word("amperage", "Amperage (mA)"), milli("current_now"));
            const qint64 full_design = file_text(base + QStringLiteral("/charge_full_design")).toLongLong() > 0
                ? file_text(base + QStringLiteral("/charge_full_design")).toLongLong()
                : file_text(base + QStringLiteral("/energy_full_design")).toLongLong();
            const qint64 full_now = file_text(base + QStringLiteral("/charge_full")).toLongLong() > 0
                ? file_text(base + QStringLiteral("/charge_full")).toLongLong()
                : file_text(base + QStringLiteral("/energy_full")).toLongLong();
            if (full_design > 0 && full_now > 0)
            {
                const double health = double(full_now) / double(full_design);
                add_row(battery.rows, word("condition", "Condition"),
                    health >= 0.9 ? word("normal", "Normal")
                        : health >= 0.7 ? word("replace_soon", "Replace Soon") : word("replace_now", "Replace Now"));
            }
            power.items.append(battery);
        }
        if (have_supply && !power.items.isEmpty())
        {
            const bool on_battery = have_battery && (!ac_connected || battery_status == QLatin1String("Discharging"));
            power.items.first().rows.prepend(
                {word("current_power_source", "Current Power Source"),
                    on_battery ? word("battery_power", "Battery Power") : word("ac_power", "AC Power"), false});
        }
    }
    hardware.parts.append(power);

    // Storage: the disks, then the volumes mounted from them.
    ReportPart storage;
    storage.name = word("storage", "Storage");
    storage.column = word("volume_name", "Volume Name");
    storage.note = word("no_information", "No information found.");
    for (const QString& disk : folder_names(QStringLiteral("/sys/block")))
    {
        if (disk.startsWith(QLatin1String("loop")) || disk.startsWith(QLatin1String("zram"))
            || disk.startsWith(QLatin1String("dm-")))
        {
            continue;
        }
        const QString base = QStringLiteral("/sys/block/") + disk;
        if (!QFileInfo(base + QStringLiteral("/device")).exists() && !disk.startsWith(QLatin1String("md")))
        {
            continue;
        }
        const qint64 sectors = file_text(base + QStringLiteral("/size")).toLongLong();
        ReportItem disk_item;
        QString model = file_text(base + QStringLiteral("/device/model"));
        if (model.isEmpty())
        {
            model = file_text(base + QStringLiteral("/device/name"));
        }
        disk_item.name = model.isEmpty() ? disk : model;
        // Two disks of the same model read the same: the name each is known by
        // tells them apart, as a Mac's own list does.
        for (const ReportItem& other : storage.items)
        {
            if (other.name == disk_item.name)
            {
                disk_item.name = QStringLiteral("%1 (%2)").arg(disk_item.name, disk);
                break;
            }
        }
        add_row(disk_item.rows, word("capacity", "Capacity"), size_text(sectors * 512, true));
        add_row(disk_item.rows, word("media_name", "Media Name"), model);
        const QString turns = file_text(base + QStringLiteral("/queue/rotational"));
        add_row(disk_item.rows, word("media_type", "Media Type"),
            disk.startsWith(QLatin1String("md")) ? word("software_raid", "Software RAID")
                : turns == QLatin1String("1") ? word("rotational", "Rotational")
                    : turns == QLatin1String("0") ? word("solid_state", "Solid State") : QString());
        add_row(disk_item.rows, word("device", "Device"), QStringLiteral("/dev/") + disk);
        add_row(disk_item.rows, word("revision", "Revision"), file_text(base + QStringLiteral("/device/rev")));
        add_row(disk_item.rows, word("serial_number", "Serial Number"), file_text(base + QStringLiteral("/device/serial")));
        storage.items.append(disk_item);
    }
    // The volumes a person could open, not the filesystems the system keeps
    // to itself under /run and /var.
    const QString pseudo = QStringLiteral(
        "^(?:proc|sysfs|devtmpfs|devpts|cgroup|cgroup2|tmpfs|ramfs|overlay|squashfs|mqueue|debugfs|tracefs|securityfs|"
        "pstore|bpf|autofs|fusectl|configfs|hugetlbfs|binfmt_misc|rpc_pipefs|nsfs|efivarfs|nothing)$");
    QStringList seen_volumes;
    for (const QStorageInfo& volume : QStorageInfo::mountedVolumes())
    {
        if (!volume.isValid() || !volume.isReady() || volume.bytesTotal() <= 0)
        {
            continue;
        }
        const QString format = QString::fromUtf8(volume.fileSystemType());
        const QString where = volume.rootPath();
        if (QRegularExpression(pseudo).match(format).hasMatch()
            || where.startsWith(QLatin1String("/run/")) || where.startsWith(QLatin1String("/var/lib/"))
            || where.startsWith(QLatin1String("/sys/")) || where.startsWith(QLatin1String("/proc/")))
        {
            continue;
        }
        const QString volume_key = QString::fromUtf8(volume.device()) + QLatin1Char('|') + where;
        if (seen_volumes.contains(volume_key))
        {
            continue;
        }
        seen_volumes.append(volume_key);
        ReportItem volume_item;
        volume_item.name = volume.displayName().isEmpty() ? where : volume.displayName();
        add_row(volume_item.rows, word("capacity", "Capacity"), size_text(volume.bytesTotal(), true));
        add_row(volume_item.rows, word("available", "Available"), size_text(volume.bytesAvailable(), true));
        add_row(volume_item.rows, word("format", "Format"), format);
        add_row(volume_item.rows, word("mount_point", "Mount Point"), where);
        add_row(volume_item.rows, word("device", "Device"), QString::fromUtf8(volume.device()));
        add_row(volume_item.rows, word("writable", "Writable"),
            volume.isReadOnly() ? QStringLiteral("No") : QStringLiteral("Yes"));
        storage.items.append(volume_item);
    }
    hardware.parts.append(storage);

    // USB: the tree the kernel keeps of what is plugged in, as a Mac draws it,
    // the machine's own devices hanging under the bus they are plugged into.
    ReportPart usb;
    usb.name = word("usb", "USB");
    usb.column = word("usb_tree", "USB Device Tree");
    usb.note = word("no_information", "No information found.");
    {
        const auto bus_name = [&word](const QString& speed) {
            // Mavericks names a bus by what its controller is, which the speed
            // here stands in for: SPUSBReporter names the root hub simulations
            // "USB Bus" (OHCI/UHCI), "USB Hi-Speed Bus" (EHCI) and
            // "SuperSpeed USB Bus" (XHCI). The mapping from /sys's speed to
            // those names is the port's own inference. 10 Gb/sec and faster
            // postdate 10.9, so that name remains a port extension.
            const double megabits = speed.toDouble();
            if (megabits >= 10000.0)
            {
                return word("usb_bus_superspeed_plus", "USB SuperSpeed+ Bus");
            }
            if (megabits >= 5000.0)
            {
                return word("usb_bus_superspeed", "SuperSpeed USB Bus");
            }
            if (megabits >= 480.0)
            {
                return word("usb_bus_high", "USB Hi-Speed Bus");
            }
            return word("usb_bus", "USB Bus");
        };

        // Each device by the name /sys gives it ("usb1", "1-4", "1-4.2"); a
        // folder with a colon is one of its interfaces, not a device.
        QMap<QString, ReportItem> devices;
        QStringList order;
        for (const QString& device : folder_names(QStringLiteral("/sys/bus/usb/devices")))
        {
            if (device.contains(QLatin1Char(':')))
            {
                continue;
            }
            const QString base = QStringLiteral("/sys/bus/usb/devices/") + device;
            const QString speed = file_text(base + QStringLiteral("/speed"));
            const bool bus = device.startsWith(QLatin1String("usb"));

            ReportItem item;
            item.name = bus ? bus_name(speed) : file_text(base + QStringLiteral("/product"));
            if (item.name.isEmpty())
            {
                item.name = file_text(base + QStringLiteral("/manufacturer"));
            }
            if (item.name.isEmpty())
            {
                item.name = device;
            }
            add_row(item.rows, word("product_id", "Product ID"), hex_number(file_text(base + QStringLiteral("/idProduct"))));
            add_row(item.rows, word("vendor_id", "Vendor ID"), hex_number(file_text(base + QStringLiteral("/idVendor"))));
            add_row(item.rows, word("version", "Version"), bcd_text(file_text(base + QStringLiteral("/bcdDevice"))));
            add_row(item.rows, word("serial_number", "Serial Number"), file_text(base + QStringLiteral("/serial")));
            const double megabits = speed.toDouble();
            add_row(item.rows, word("speed", "Speed"),
                speed.isEmpty() ? QString()
                    : megabits >= 1000.0 ? QStringLiteral("Up to %1 Gb/sec").arg(megabits / 1000.0, 0, 'g', 3)
                                          : QStringLiteral("Up to %1 Mb/sec").arg(speed));
            add_row(item.rows, word("manufacturer", "Manufacturer"), file_text(base + QStringLiteral("/manufacturer")));
            add_row(item.rows, word("bus_number", "Bus Number"), file_text(base + QStringLiteral("/busnum")));
            add_row(item.rows, word("location_id", "Location ID"),
                QStringLiteral("%1 / %2").arg(device, file_text(base + QStringLiteral("/devnum"))));
            const QString required = file_text(base + QStringLiteral("/bMaxPower")).remove(QLatin1String("mA"));
            add_row(item.rows, word("current_required", "Current Required (mA)"), required == QLatin1String("0") ? QString() : required);
            // A root hub's standard budget is the only available-current
            // value Linux exposes without inventing a device-specific one.
            if (bus)
            {
                add_row(item.rows, word("current_available", "Current Available (mA)"),
                    megabits >= 5000.0 ? QStringLiteral("900") : QStringLiteral("500"));
            }
            devices.insert(device, item);
            order.append(device);
        }

        // Hanging each device under its parent: "1-4.2" sits on "1-4", which
        // sits on "usb1". A device whose bus has no folder of its own is a
        // top-level entry rather than one lost.
        const auto parent_of = [](const QString& device) {
            if (device.startsWith(QLatin1String("usb")))
            {
                return QString();
            }
            const int dot = device.lastIndexOf(QLatin1Char('.'));
            if (dot > 0)
            {
                return device.left(dot);
            }
            const int dash = device.indexOf(QLatin1Char('-'));
            return dash > 0 ? QStringLiteral("usb") + device.left(dash) : QString();
        };

        std::function<void(ReportItem&, const QString&, const QStringList&)> hang =
            [&](ReportItem& under, const QString& parent, const QStringList& trail) {
                for (const QString& device : order)
                {
                    if (parent_of(device) != parent || !devices.contains(device))
                    {
                        continue;
                    }
                    ReportItem child = devices.value(device);
                    child.trail = trail;
                    QStringList deeper = trail;
                    deeper.append(child.name);
                    hang(child, device, deeper);
                    // This nonempty collection is the device dictionary's final
                    // `_items` array, not a property such as spdisplays_ndrvs.
                    // A leaf USB dictionary's present-empty metadata is not
                    // established; do not invent it from the device count.
                    under.has_items = true;
                    under.children.append(child);
                }
            };

        for (const QString& device : order)
        {
            if (!parent_of(device).isEmpty() && devices.contains(parent_of(device)))
            {
                continue;
            }
            ReportItem top = devices.value(device);
            QStringList deeper;
            deeper.append(top.name);
            hang(top, device, deeper);
            usb.items.append(top);
        }
    }
    hardware.parts.append(usb);

    // Audio: the cards the kernel's sound layer lists.
    ReportPart audio;
    audio.name = word("audio", "Audio");
    audio.column = word("audio", "Audio");
    audio.note = word("audio_note", "No Built-in Audio.");
    {
        ReportItem card;
        for (const QString& line : file_lines(QStringLiteral("/proc/asound/cards")))
        {
            if (line.trimmed().isEmpty())
            {
                continue;
            }
            // A card is two lines: " 1 [NVidia         ]: HDA-Intel - HDA
            // NVidia", then where it sits, "HDA NVidia at 0x81000000 irq 17".
            const QRegularExpressionMatch match =
                QRegularExpression(QStringLiteral("^\\s*([0-9]+)\\s*\\[([^\\]]*)\\]\\s*:\\s*(.*)$")).match(line);
            if (match.hasMatch())
            {
                if (!card.name.isEmpty())
                {
                    audio.items.append(card);
                }
                card = ReportItem();
                const QString description = match.captured(3).trimmed();
                const QString device_name = description.section(QLatin1String(" - "), 1).trimmed();
                card.name = device_name.isEmpty() ? match.captured(2).trimmed() : device_name;
                add_row(card.rows, word("audio_device", "Audio Device"), card.name);
                add_row(card.rows, word("driver", "Driver"), description.section(QLatin1String(" - "), 0, 0).trimmed());
                add_row(card.rows, word("card_id", "Card ID"), match.captured(2).trimmed());
                add_row(card.rows, word("index", "Index"), match.captured(1));
                continue;
            }
            if (!card.name.isEmpty())
            {
                add_row(card.rows, word("location", "Location"), line.trimmed());
            }
        }
        if (!card.name.isEmpty())
        {
            audio.items.append(card);
        }
    }
    hardware.parts.append(audio);

    // The kinds of hardware a Mac keeps a category for, each of which says its
    // own line where this machine has none of it.
    hardware.parts.append(bluetooth_part(word));
    hardware.parts.append(camera_part(word));
    hardware.parts.append(card_reader_part(word));
    hardware.parts.append(diagnostics_part(word));
    hardware.parts.append(disc_burning_part(word));
    hardware.parts.append(ethernet_cards_part(word));
    hardware.parts.append(fibre_channel_part(word));
    hardware.parts.append(firewire_part(word));
    hardware.parts.append(hardware_raid_part(word));
    hardware.parts.append(parallel_ata_part(word));
    hardware.parts.append(parallel_scsi_part(word));
    hardware.parts.append(printers_part(word));
    hardware.parts.append(sas_part(word));
    hardware.parts.append(serial_ata_part(word));
    hardware.parts.append(spi_part(word));
    hardware.parts.append(thunderbolt_part(word));

    // SPDetailLevel from each original reporter bundle. Most hardware
    // reporters are -1; Power and Storage are 0, Printers is -2.
    for (ReportPart& part : hardware.parts)
    {
        if (part.name == word("power", "Power") || part.name == word("storage", "Storage"))
        {
            part.detail_level = 0;
        }
        else if (part.name == word("printers", "Printers"))
        {
            part.detail_level = -2;
        }
    }
    sort_parts(hardware);
    built.append(hardware);

    // --- Network ------------------------------------------------------------

    ReportSection network;
    network.name = word("network", "Network");
    {
        // The services in use, as a Mac's own list of them has them.
        ReportItem network_overview;
        network_overview.name = word("active_services", "Active Services");
        for (const QNetworkInterface& interface : QNetworkInterface::allInterfaces())
        {
            if (!(interface.flags() & QNetworkInterface::IsUp) || (interface.flags() & QNetworkInterface::IsLoopBack))
            {
                continue;
            }
            QStringList addresses;
            for (const QNetworkAddressEntry& entry : interface.addressEntries())
            {
                if (entry.ip().protocol() == QAbstractSocket::IPv4Protocol
                    || entry.ip().protocol() == QAbstractSocket::IPv6Protocol)
                {
                    addresses.append(entry.ip().toString());
                }
            }
            add_row(network_overview.rows, interface.humanReadableName().isEmpty() ? interface.name() : interface.humanReadableName(),
                addresses.isEmpty() ? word("active", "Active") : addresses.join(QStringLiteral(", ")));
        }
        if (!network_overview.rows.isEmpty())
        {
            network.overview.append(network_overview);
        }

        // Mavericks has fixed network reporters, not one category per Linux
        // interface type. Active Services is the section overview above;
        // Ethernet Cards belongs to Hardware.
        network.parts.append(firewall_part(word));
        network.parts.append(locations_part(word));
        network.parts.append(network_volumes_part(word));
        network.parts.append(wwan_part(word));
        network.parts.append(wifi_part(word));
    }
    for (ReportPart& part : network.parts)
    {
        if (part.name == word("firewall", "Firewall") || part.name == word("locations", "Locations")
            || part.name == word("volumes", "Volumes"))
        {
            part.detail_level = 0;
        }
    }

    sort_parts(network);
    built.append(network);

    // --- Software -----------------------------------------------------------

    ReportSection software;
    software.name = word("software", "Software");
    {
        ReportItem system;
        system.name = word("software_overview", "System Software Overview");
        add_row(system.rows, word("system_version", "System Version"), system_name());
        QString kernel = file_text(QStringLiteral("/proc/sys/kernel/ostype"));
        if (kernel.isEmpty())
        {
            kernel = QSysInfo::kernelType();
        }
        add_row(system.rows, word("kernel_version", "Kernel Version"),
            QStringLiteral("%1 %2").arg(kernel, QSysInfo::kernelVersion()));
        const QStorageInfo boot = QStorageInfo::root();
        add_row(system.rows, word("boot_volume", "Boot Volume"),
            !boot.displayName().isEmpty() ? boot.displayName()
                : !QString::fromUtf8(boot.device()).isEmpty() ? QString::fromUtf8(boot.device())
                                                              : boot.rootPath());
        add_row(system.rows, word("computer_name", "Computer Name"), QSysInfo::machineHostName());
        add_row(system.rows, word("user_name", "User Name"), qEnvironmentVariable("USER"));
        add_row(system.rows, word("time_since_boot", "Time since boot"), uptime_text());
        const QString architecture = QSysInfo::currentCpuArchitecture();
        add_row(system.rows, word("kernel_64_bit", "64-bit Kernel and Extensions"),
            architecture.contains(QLatin1String("64"), Qt::CaseInsensitive) ? word("yes", "Yes") : word("no", "No"));
        const QString cmdline = file_text(QStringLiteral("/proc/cmdline"));
        const bool safe = QRegularExpression(QStringLiteral("(?:^|\\s)(?:single|emergency|rescue)(?:\\s|=|$)")).match(cmdline).hasMatch();
        add_row(system.rows, word("boot_mode", "Boot Mode"),
            safe ? word("safe", "Safe") : word("normal", "Normal"));
        add_row(system.rows, word("secure_virtual_memory", "Secure Virtual Memory"),
            secure_virtual_memory() ? word("enabled", "Enabled") : word("not_enabled", "Not Enabled"));
        software.overview.append(system);

        // Applications: the desktop's tree of .desktop entries, as a Mac lists
        // the applications it finds.
        ReportPart applications;
        applications.name = word("applications", "Applications");
        applications.column = word("application_name", "Application Name");
        applications.extra_columns = {word("version", "Version")};
        QStringList seen;
        for (const QString& folder : desktop_folders())
        {
            QDirIterator it(folder, {QStringLiteral("*.desktop")}, QDir::Files, QDirIterator::Subdirectories);
            while (it.hasNext())
            {
                const QString path = it.next();
                // XDG desktop-file IDs, not absolute paths, determine which
                // entry wins. A Hidden entry also shadows lower-priority ones.
                const QString id = QFileInfo(path).fileName();
                if (seen.contains(id))
                {
                    continue;
                }
                seen.append(id);
                const QMap<QString, QString> entry = desktop_entry(path);
                if (entry.value(QStringLiteral("Hidden")).compare(QLatin1String("true"), Qt::CaseInsensitive) == 0
                    || entry.value(QStringLiteral("NoDisplay")).compare(QLatin1String("true"), Qt::CaseInsensitive) == 0)
                {
                    continue;
                }
                ReportItem application;
                application.name = entry.value(QStringLiteral("Name"));
                if (application.name.isEmpty())
                {
                    continue;
                }
                // The desktop-entry Version key is the specification version
                // (usually 1.0), not the application's version.
                add_row(application.rows, word("last_modified", "Last Modified"),
                    QFileInfo(path).lastModified().toString(QStringLiteral("dd/MM/yy HH:mm")));
                add_row(application.rows, word("location", "Location"), path);
                add_row(application.rows, word("kind", "Kind"), entry.value(QStringLiteral("Type")));
                applications.items.append(application);
            }
        }
        std::sort(applications.items.begin(), applications.items.end(),
            [](const ReportItem& left, const ReportItem& right) { return left.name.localeAwareCompare(right.name) < 0; });
        // A Mac shows every category it has, and says in the details pane that
        // it found nothing when it found nothing.
        applications.note = word("no_information", "No information found.");
        software.parts.append(applications);

        // Extensions: the desktop's own, as the session found them at login.
        ReportPart extensions;
        extensions.name = word("extensions", "Extensions");
        extensions.column = word("name", "Name");
        extensions.extra_columns = {word("version", "Version"), word("location", "Location")};
        const QVariantMap found = session.extensions();
        for (auto it = found.constBegin(); it != found.constEnd(); ++it)
        {
            const QVariantMap extension = it.value().toMap();
            const QVariantMap manifest = extension.value(QStringLiteral("manifest")).toMap();
            ReportItem item;
            item.name = manifest.value(QStringLiteral("title")).toString();
            if (item.name.isEmpty())
            {
                item.name = it.key();
            }
            add_row(item.rows, word("version", "Version"), manifest.value(QStringLiteral("version")).toString());
            add_row(item.rows, word("description", "Description"), manifest.value(QStringLiteral("description")).toString());
            add_row(item.rows, word("location", "Location"), extension.value(QStringLiteral("directory")).toString());
            add_row(item.rows, word("enabled", "Enabled"), word("yes", "Yes"));
            extensions.items.append(item);
        }
        extensions.note = word("no_information", "No information found.");
        software.parts.append(extensions);

        // Startup Items: what the session starts with the desktop.
        ReportPart startup;
        startup.name = word("startup_items", "Startup Items");
        startup.column = word("name", "Name");
        startup.extra_columns = {word("location", "Location")};
        QStringList seen_startup;
        for (const QString& folder : startup_folders())
        {
            const QDir directory(folder);
            for (const QString& file : directory.entryList({QStringLiteral("*.desktop")}, QDir::Files, QDir::Name))
            {
                const QMap<QString, QString> entry = desktop_entry(directory.filePath(file));
                if (entry.value(QStringLiteral("Hidden")) == QLatin1String("true"))
                {
                    continue;
                }
                ReportItem item;
                item.name = entry.value(QStringLiteral("Name"));
                if (item.name.isEmpty() || seen_startup.contains(item.name))
                {
                    continue;
                }
                seen_startup.append(item.name);
                add_row(item.rows, word("name", "Name"), item.name);
                add_row(item.rows, word("kind", "Kind"), entry.value(QStringLiteral("Type")));
                add_row(item.rows, word("command", "Command"), entry.value(QStringLiteral("Exec")));
                add_row(item.rows, word("location", "Location"), directory.filePath(file));
                add_row(item.rows, word("enabled", "Enabled"),
                    entry.value(QStringLiteral("X-GNOME-Autostart-enabled")) == QLatin1String("false")
                        ? word("no", "No") : word("yes", "Yes"));
                startup.items.append(item);
            }
        }
        startup.note = word("no_information", "No information found.");
        software.parts.append(startup);
    }
    // Frameworks, Installations and Logs: the three parts a Mac keeps below
    // its startup items.
    software.parts.append(frameworks_part(word));
    software.parts.append(installations_part(word));
    software.parts.append(logs_part(word));

    // The remaining Mavericks reporters stay visible even when this Linux
    // machine has no equivalent data. Their names and columns come from the
    // original reporter bundles; an empty pane says so instead of disappearing.
    const auto empty_software = [&word](const char* name_key, const char* name, const char* column_key, const char* column) {
        return mac_part(word(name_key, name), word(column_key, column),
            word("no_information", "No information found."));
    };
    software.parts.append(empty_software("accessibility", "Accessibility", "accessibility_information", "Accessibility Information"));
    ReportPart components = empty_software("components", "Components", "component_name", "Component Name");
    components.extra_columns = {word("type", "Type"), word("subtype", "Subtype"), word("manufacturer", "Manufacturer")};
    software.parts.append(components);
    ReportPart developer = empty_software("developer", "Developer", "version", "Version");
    developer.extra_columns = {word("location", "Location")};
    software.parts.append(developer);
    software.parts.append(disabled_software_part(word));
    software.parts.append(fonts_part(word));
    software.parts.append(empty_software("managed_client", "Managed Client", "name", "Name"));
    ReportPart preference_panes = empty_software("preference_panes", "Preference Panes", "name", "Name");
    preference_panes.extra_columns = {word("version", "Version"), word("visible", "Visible")};
    software.parts.append(preference_panes);
    software.parts.append(empty_software("profiles", "Profiles", "name", "Name"));
    software.parts.append(printer_software_part(word));
    software.parts.append(empty_software("sync_services", "Sync Services", "name", "Name"));

    // Every software reporter except Printer Software requires the full level.
    for (ReportPart& part : software.parts)
    {
        part.detail_level = part.name == word("printer_software", "Printer Software") ? -2 : 1;
    }
    sort_parts(software);
    built.append(software);
}

ReportItem reportItemAtDetail(const ReportItem& item, int detail_level)
{
    ReportItem visible = item;
    visible.rows.clear();
    visible.children.clear();
    QList<int> row_map;
    row_map.reserve(item.rows.size());
    for (const ReportRow& row : item.rows)
    {
        if (row.detail_level > detail_level)
        {
            row_map.append(-1);
            continue;
        }
        row_map.append(visible.rows.size());
        visible.rows.append(row);
    }
    for (const ReportItem& child : item.children)
    {
        ReportItem filtered = reportItemAtDetail(child, detail_level);
        if (child.group_row >= 0)
        {
            // A child dictionary belongs to its array-valued property. If that
            // property is filtered out, its children cannot remain behind or
            // silently attach to a different row after indices move.
            if (child.group_row >= row_map.size() || row_map.at(child.group_row) < 0)
            {
                continue;
            }
            filtered.group_row = row_map.at(child.group_row);
        }
        visible.children.append(filtered);
    }
    return visible;
}

QList<ReportSection> Report::sections(int detail_level) const
{
    // Full is the maximum level in these reporter bundles. Keep the usual
    // implicitly shared result cheap; only the reduced level needs copies.
    if (detail_level >= 1)
    {
        return built;
    }
    QList<ReportSection> visible;
    for (const ReportSection& section : built)
    {
        ReportSection shown;
        shown.name = section.name;
        for (const ReportItem& item : section.overview)
        {
            shown.overview.append(reportItemAtDetail(item, detail_level));
        }
        for (const ReportPart& part : section.parts)
        {
            // SPDocument::dataTypes applies the reporter bundle's
            // SPDetailLevel in exactly this comparison.
            if (part.detail_level > detail_level)
            {
                continue;
            }
            ReportPart shown_part = part;
            shown_part.items.clear();
            for (const ReportItem& item : part.items)
            {
                shown_part.items.append(reportItemAtDetail(item, detail_level));
            }
            shown.parts.append(shown_part);
        }
        visible.append(shown);
    }
    return visible;
}

QString Report::computerName() const
{
    return machine_name;
}

bool Report::isPortable() const
{
    // SMBIOS's chassis types of computers with a display of their own that
    // are carried about: portable, laptop, notebook, hand held, sub notebook,
    // tablet, convertible and detachable.
    static const QSet<int> portable = {8, 9, 10, 11, 14, 30, 31, 32};
    return portable.contains(file_text(QStringLiteral("/sys/class/dmi/id/chassis_type")).toInt());
}

QString Report::serialNumber() const
{
    return serial_number;
}

QList<ReportItem> Report::textReports(int detail_level, int section_index, int part_index) const
{
    return ReportText::textReports(sections(detail_level), section_index, part_index);
}

QString Report::as_text(int detail_level, int section_index, int part_index) const
{
    QString text = ReportText::header(host_name, report_timestamp);
    for (const ReportItem& root : textReports(detail_level, section_index, part_index))
    {
        // plainTextRepresentationForDataTypes: uses "%@%@" to append the body
        // directly to reportHeader; the header owns all of its trailing LFs.
        text += ReportText::plainItem(root, 0, false);
    }
    return text;
}

QString Report::hostName() const
{
    return host_name;
}

QDateTime Report::timestamp() const
{
    return report_timestamp;
}
