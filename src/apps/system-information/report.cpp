#include "report.hpp"

#include "session.hpp"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QMap>
#include <QNetworkAddressEntry>
#include <QNetworkInterface>
#include <QRegularExpression>
#include <QScreen>
#include <QProcess>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QSysInfo>
#include <QTextStream>
#include <QThread>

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

// A size in bytes as OS X writes one: 8 GB, 512.11 GB, 1.02 TB.
QString size_text(qint64 bytes)
{
    if (bytes <= 0)
    {
        return QString();
    }
    const double gigabytes = double(bytes) / (1024.0 * 1024.0 * 1024.0);
    if (gigabytes >= 1000.0)
    {
        const double terabytes = gigabytes / 1024.0;
        QString text = QString::number(terabytes, 'f', terabytes < 10.0 ? 2 : 1);
        text.remove(QRegularExpression(QStringLiteral("\\.?0+$")));
        return text + QLatin1String(" TB");
    }
    QString text = QString::number(gigabytes, 'f', gigabytes < 10.0 ? (gigabytes < 1.0 ? 0 : 2) : 1);
    if (!text.contains(QLatin1Char('.')))
    {
        return text + QLatin1String(" GB");
    }
    text.remove(QRegularExpression(QStringLiteral("\\.?0+$")));
    return text + QLatin1String(" GB");
}

// The energy a battery holds, in watt hours, from the microwatt hours the
// kernel reports.
QString watt_hours(const QString& micro_watt_hours)
{
    const qint64 value = micro_watt_hours.toLongLong();
    return value > 0 ? QString::number(value / 1000000) + QLatin1String(" Wh") : QString();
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
                maker = bracket.hasMatch() ? bracket.captured(1).trimmed() : whole.section(QLatin1Char(' '), 0, 0);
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

QString cache_of_level(const QString& level)
{
    qint64 biggest = 0;
    for (const QString& index : folder_names(QStringLiteral("/sys/devices/system/cpu/cpu0/cache")))
    {
        const QString base = QStringLiteral("/sys/devices/system/cpu/cpu0/cache/") + index;
        if (file_text(base + QStringLiteral("/level")) != level)
        {
            continue;
        }
        const qint64 bytes = file_text(base + QStringLiteral("/size")).remove(QLatin1Char('K')).toLongLong() * 1024;
        biggest = qMax(biggest, bytes);
    }
    return cache_text(biggest);
}

// The memory the system can use: the kernel keeps a little of what is plugged
// in for itself, so its figure is always somewhat short of the modules' size.
QString total_memory()
{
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

// The gateways of the machine's routes, from the kernel's own table.
QStringList gateways()
{
    QStringList found;
    bool header = true;
    for (const QString& line : file_lines(QStringLiteral("/proc/net/route")))
    {
        if (header)
        {
            header = false;
            continue;
        }
        const QStringList fields = line.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
        if (fields.size() < 3)
        {
            continue;
        }
        if (fields.size() < 8)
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
        // A route to everywhere with no mask is the one the machine sends its
        // traffic through, and the third field is the gateway it sends it to.
        if (fields[1].toUInt(nullptr, 16) == 0 && fields[7].toUInt(nullptr, 16) == 0)
        {
            const QString gateway = dotted(fields[2].toUInt(nullptr, 16));
            if (!found.contains(gateway))
            {
                found.append(gateway);
            }
        }
    }
    return found;
}

QStringList name_servers()
{
    QStringList servers;
    for (const QString& line : file_lines(QStringLiteral("/etc/resolv.conf")))
    {
        if (line.startsWith(QLatin1String("nameserver")))
        {
            const QString server = line.section(QRegularExpression(QStringLiteral("\\s+")), 1, 1).trimmed();
            if (!server.isEmpty() && !servers.contains(server))
            {
                servers.append(server);
            }
        }
    }
    return servers;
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
    for (const QString& data_dir : QString::fromLocal8Bit(qgetenv("XDG_DATA_DIRS")).split(QLatin1Char(':'), Qt::SkipEmptyParts))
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
            return QStringLiteral("AirPort");
        case QNetworkInterface::Loopback:
            return QStringLiteral("Loopback");
        case QNetworkInterface::Virtual:
            return QStringLiteral("Virtual");
        case QNetworkInterface::CanBus:
            return QStringLiteral("CAN Bus");
        default:
            return QString();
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

// A Mac lists a section's parts by their names, so a part added later still
// stands where its name belongs.
void sort_parts(ReportSection& section)
{
    std::sort(section.parts.begin(), section.parts.end(),
        [](const ReportPart& left, const ReportPart& right) { return left.name.localeAwareCompare(right.name) < 0; });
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

// Whether a name is one of the disks the kernel drives, rather than a loop or a
// ram disk.
bool is_disk(const QString& name)
{
    return name.startsWith(QLatin1String("sd")) || name.startsWith(QLatin1String("hd")) ||
           name.startsWith(QLatin1String("vd")) || name.startsWith(QLatin1String("nvme")) ||
           name.startsWith(QLatin1String("mmcblk"));
}

QString block_size(const QString& name)
{
    return size_text(file_text(QStringLiteral("/sys/block/") + name + QStringLiteral("/size")).toLongLong() * 512);
}

// Bluetooth: the controller the kernel holds, under the words a Mac's own
// Bluetooth reporter keeps for it.
ReportPart bluetooth_part(const Words& word)
{
    ReportPart part = mac_part(word("bluetooth", "Bluetooth"), word("bluetooth_device_tree", "Bluetooth Device Tree"), word("no_information", "No information is available about this machine here."));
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
        add_row(radio.rows, word("type", "Type"), file_text(base + QStringLiteral("/type")));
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
    return mac_part(word("diagnostics", "Diagnostics"), word("diagnostic_name", "Diagnostic Name"), word("no_information", "No information is available about this machine here."));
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

// FireWire: the devices on the bus, under the words of a Mac's own reporter.
ReportPart firewire_part(const Words& word)
{
    ReportPart part = mac_part(word("firewire", "FireWire"), word("firewire_device_tree", "FireWire Device Tree"), word("firewire_note", "No FireWire ports were found."));
    for (const QString& device : folder_names(QStringLiteral("/sys/bus/firewire/devices")))
    {
        const QString base = QStringLiteral("/sys/bus/firewire/devices/") + device;
        ReportItem one;
        one.name = device;
        add_row(one.rows, word("guid", "GUID"), file_text(base + QStringLiteral("/guid")));
        add_row(one.rows, word("vendor_id", "Vendor ID"), file_text(base + QStringLiteral("/vendor")));
        add_row(one.rows, word("product_id", "Product ID"), file_text(base + QStringLiteral("/product")));
        add_row(one.rows, word("connection_speed", "Connection Speed"), file_text(base + QStringLiteral("/speed")));
        part.items.append(one);
    }
    return part;
}

// Hardware RAID: the sets the kernel's own RAID layer holds.
ReportPart hardware_raid_part(const Words& word)
{
    ReportPart part = mac_part(word("hardware_raid", "Hardware RAID"), word("hardware_raid_device", "Hardware RAID Device"), word("hardware_raid_note", "This system doesn't contain any supported hardware RAID devices. If you installed hardware RAID devices, make "
        "sure you installed them properly."));
    for (const QString& array : folder_names(QStringLiteral("/sys/block")))
    {
        if (!array.startsWith(QLatin1String("md")))
        {
            continue;
        }
        const QString base = QStringLiteral("/sys/block/") + array;
        ReportItem one;
        one.name = array;
        add_row(one.rows, word("raid_level", "RAID Level"), file_text(base + QStringLiteral("/md/level")));
        add_row(one.rows, word("status", "Status"), file_text(base + QStringLiteral("/md/array_state")));
        add_row(one.rows, word("size", "Size"), block_size(array));
        add_row(one.rows, word("devices", "Devices"), file_text(base + QStringLiteral("/md/raid_disks")));
        part.items.append(one);
    }
    return part;
}

// Parallel ATA: a machine of this age drives its disks over Serial ATA, so the
// part stands with the line a Mac gives a machine with no ATA devices.
ReportPart parallel_ata_part(const Words& word)
{
    return mac_part(word("ata", "ATA"), word("ata_device_tree", "ATA Device Tree"), word("parallel_ata_note", "This computer doesn't contain any ATA devices. If you installed ATA devices, make sure they're connected and "
        "powered on."));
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
        if (!is_disk(device))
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

// Thunderbolt: the devices on the bus, under the words of a Mac's own reporter.
ReportPart thunderbolt_part(const Words& word)
{
    ReportPart part = mac_part(word("thunderbolt", "Thunderbolt"), word("thunderbolt_device_tree", "Thunderbolt Device Tree"), word("thunderbolt_note", "No hardware was found."));
    for (const QString& device : folder_names(QStringLiteral("/sys/bus/thunderbolt/devices")))
    {
        if (device.startsWith(QLatin1String("domain")))
        {
            continue;
        }
        const QString base = QStringLiteral("/sys/bus/thunderbolt/devices/") + device;
        ReportItem one;
        one.name = file_text(base + QStringLiteral("/device_name"));
        if (one.name.isEmpty())
        {
            one.name = device;
        }
        add_row(one.rows, word("vendor_name", "Vendor Name"), file_text(base + QStringLiteral("/vendor_name")));
        add_row(one.rows, word("vendor_id", "Vendor ID"), file_text(base + QStringLiteral("/vendor")));
        add_row(one.rows, word("device_id", "Device ID"), file_text(base + QStringLiteral("/device")));
        add_row(one.rows, word("route_string", "Route String"), file_text(base + QStringLiteral("/route")));
        const QString permitted = file_text(base + QStringLiteral("/authorized"));
        add_row(one.rows, word("enabled", "Enabled"),
            permitted.isEmpty() ? QString() : permitted == QLatin1String("1") ? word("yes", "Yes") : word("no", "No"));
        part.items.append(one);
    }
    return part;
}


// Locations: the network settings this machine runs under, under the words a
// Mac's own location reporter keeps for them.
ReportPart locations_part(const Words& word)
{
    ReportPart part = mac_part(word("locations", "Locations"), word("location_name", "Location Name"),
        word("no_information", "No information is available about this machine here."));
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
        for (const QNetworkAddressEntry& entry : interface.addressEntries())
        {
            if (entry.ip().protocol() == QAbstractSocket::IPv4Protocol)
            {
                addresses.append(entry.ip().toString());
            }
        }
        add_row(place.rows, word("ipv4_addresses", "IPv4 Addresses"), addresses.join(QStringLiteral(", ")));
        break;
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
        word("no_information", "No information is available about this machine here."));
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
        ReportItem share;
        share.name = fields.at(1).section(QLatin1Char('/'), -1);
        if (share.name.isEmpty())
        {
            share.name = fields.at(1);
        }
        add_row(share.rows, word("type", "Type"), fields.at(2));
        add_row(share.rows, word("mount_point", "Mount Point"), fields.at(1));
        add_row(share.rows, word("mounted_from", "Mounted From"), fields.at(0));
        part.items.append(share);
    }
    return part;
}

// Frameworks: the libraries this machine's programs are built against, as a
// Mac's own framework reporter lists its frameworks.
ReportPart frameworks_part(const Words& word)
{
    ReportPart part = mac_part(word("frameworks", "Frameworks"), word("framework_name", "Framework Name"),
        word("no_information", "No information is available about this machine here."));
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
        add_row(framework.rows, word("kind", "Kind"), word("arch_x86", "Intel"));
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
        word("no_information", "No information is available about this machine here."));
    QMap<QString, ReportItem> newest;
    QStringList order;
    for (const QString& line : file_lines(QStringLiteral("/var/log/pacman.log")))
    {
        if (!line.startsWith(QLatin1Char('[')) || !line.contains(QLatin1String(" installed ")))
        {
            continue;
        }
        const QString when = line.section(QLatin1Char(']'), 0, 0).mid(1);
        const QString rest = line.section(QLatin1String(" installed "), 1).trimmed();
        const QString name = rest.section(QLatin1Char(' '), 0, 0);
        const QString version = rest.section(QLatin1Char('('), 1).section(QLatin1Char(')'), 0, 0);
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
        if (!newest.contains(name))
        {
            order.append(name);
        }
        newest.insert(name, installed);
    }
    // Newest first: the log runs oldest to newest, and a Mac lists the last
    // thing installed at the top.
    for (int index = order.size() - 1; index >= 0 && part.items.size() < 400; --index)
    {
        part.items.append(newest.value(order.at(index)));
    }
    return part;
}

// Logs: the logs this machine keeps, under the words a Mac's own reporter keeps.
ReportPart logs_part(const Words& word)
{
    ReportPart part = mac_part(word("logs", "Logs"), word("name", "Name"),
        word("no_information", "No information is available about this machine here."));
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
        add_row(line.rows, word("size", "Size"),
            QLocale().toString(qMax<qint64>(about.size(), 0) / 1024) + QLatin1String(" KB"));
        add_row(line.rows, word("last_modified", "Last Modified"),
            QLocale().toString(about.lastModified(), QLocale::ShortFormat));
        add_row(line.rows, word("location", "Location"), about.absolutePath());
        part.items.append(line);
    }
    return part;
}

Report::Report(const Session& session)
{
    const auto word = [&session](const char* key, const char* fallback) { return session.word(key, fallback); };

    // --- Hardware -----------------------------------------------------------

    ReportSection hardware;
    hardware.name = word("hardware", "Hardware");

    ReportItem overview;
    overview.name = word("hardware_overview", "Hardware Overview");
    const QString model = computer_name();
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
        QString::number(QThread::idealThreadCount()));
    add_row(overview.rows, word("l2_cache", "L2 Cache (per Core)"), cache_of_level(QStringLiteral("2")));
    add_row(overview.rows, word("l3_cache", "L3 Cache"), cache_of_level(QStringLiteral("3")));
    add_row(overview.rows, word("memory", "Memory"), total_memory());
    add_row(overview.rows, word("serial_number_system", "Serial Number (system)"), board_fact("product_serial"));
    add_row(overview.rows, word("hardware_uuid", "Hardware UUID"), board_fact("product_uuid"));
    add_row(overview.rows, word("boot_rom_version", "Boot ROM Version"), board_fact("bios_version"));
    add_row(overview.rows, word("boot_rom_vendor", "Boot ROM Vendor"), board_fact("bios_vendor"));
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
        // The screens, read once, for the card that drives them.
        QStringList screens;
        for (const QScreen* screen : QGuiApplication::screens())
        {
            screens.append(screen->name());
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
            add_row(card.rows, word("bus", "Bus"),
                lanes.isEmpty() ? word("built_in", "Built-In") : QStringLiteral("PCIe"));
            add_row(card.rows, word("pcie_lane_width", "PCIe Lane Width"),
                current_lanes.isEmpty() || current_lanes == QLatin1String("0") ? QString()
                    : lanes.isEmpty() ? QString()
                                      : QStringLiteral("x") + current_lanes);
            // What the card says it can hold, where the driver says so.
            for (const QString& card_node : folder_names(QStringLiteral("/sys/class/drm")))
            {
                const QString memory =
                    file_text(QStringLiteral("/sys/class/drm/%1/device/mem_info_vram_total").arg(card_node));
                if (!memory.isEmpty() && card_node.startsWith(QLatin1String("card")))
                {
                    add_row(card.rows, word("vram_total", "VRAM (Total)"), size_text(memory.toLongLong()));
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
                if (file_text(QStringLiteral("/sys/bus/pci/slots/%1/address").arg(slot)).remove(QLatin1String("0x"))
                    == address.section(QLatin1Char(':'), 1).remove(QLatin1Char('.')))
                {
                    add_row(card.rows, word("slot", "Slot"), file_text(QStringLiteral("/sys/bus/pci/slots/%1").arg(slot)));
                    break;
                }
            }
            add_row(card.rows, word("pci_address", "PCI Address"), address);

            // The displays, under the card that drives them: a Mac hangs them
            // all off the card it lists first.
            if (first_card && !screens.isEmpty())
            {
                card.rows.append({word("displays", "Displays"), QString(), true, false, 0});
                for (const QScreen* screen : QGuiApplication::screens())
                {
                    card.rows.append({screen->name().isEmpty() ? word("display", "Display") : screen->name(),
                        QString(), true, true, 1});
                    const auto add_deeper = [&card](const QString& label, const QString& value) {
                        if (!value.isEmpty())
                        {
                            card.rows.append({label, value, false, false, 1});
                        }
                    };
                    add_deeper(word("display_type", "Display Type"),
                        screen->name().startsWith(QLatin1String("eDP"), Qt::CaseInsensitive)
                            || screen->name().startsWith(QLatin1String("LVDS"), Qt::CaseInsensitive)
                            ? word("lcd", "LCD") : word("display", "Display"));
                    add_deeper(word("resolution", "Resolution"),
                        QStringLiteral("%1 x %2").arg(screen->geometry().width()).arg(screen->geometry().height()));
                    add_deeper(word("pixel_depth", "Pixel Depth"),
                        word("pixel_depth_value", "32-Bit Color (ARGB8888)"));
                    add_deeper(word("main_display", "Main Display"),
                        screen == QGuiApplication::primaryScreen() ? word("yes", "Yes") : word("no", "No"));
                    add_deeper(word("mirror", "Mirror"), word("off", "Off"));
                    add_deeper(word("online", "Online"), word("yes", "Yes"));
                    add_deeper(word("refresh_rate", "Refresh Rate"),
                        screen->refreshRate() > 0.0
                            ? QStringLiteral("%1 Hz").arg(screen->refreshRate(), 0, 'f', 0) : QString());
                    if (screen->devicePixelRatio() > 1.0)
                    {
                        add_deeper(word("scale", "Scale"), QString::number(screen->devicePixelRatio()));
                    }
                }
            }
            first_card = false;
            graphics.items.append(card);
        }
    }
    if (!graphics.items.isEmpty())
    {
        hardware.parts.append(graphics);
    }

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
                QRegularExpression(QStringLiteral("^MEMORY_DEVICE_([0-9]+)_SIZE$")).match(it.key());
            if (match.hasMatch())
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
        add_row(device.rows, word("type", "Type"), file_text(base + QStringLiteral("/class")).startsWith(QLatin1String("0x03"))
                ? QStringLiteral("Display Controller") : QStringLiteral("PCI Device"));
        add_row(device.rows, word("driver", "Driver"),
            QFileInfo(base + QStringLiteral("/driver")).symLinkTarget().section(QLatin1Char('/'), -1));
        add_row(device.rows, word("vendor_id", "Vendor ID"), hex_number(maker_number));
        add_row(device.rows, word("device_id", "Device ID"), hex_number(device_number));
        add_row(device.rows, word("pci_address", "PCI Address"), address);
        pci.items.append(device);
    }
    if (!pci.items.isEmpty())
    {
        hardware.parts.append(pci);
    }

    // Power: what the machine runs on, and its batteries.
    ReportPart power;
    power.name = word("power", "Power");
    {
        ReportItem settings_item;
        settings_item.name = word("system_power_settings", "System Power Settings");
        const QString state = file_text(QStringLiteral("/sys/power/state"));
        add_row(settings_item.rows, word("sleep_modes", "Sleep Modes"), state);
        add_row(settings_item.rows, word("hibernate_mode", "Hibernate Mode"),
            file_text(QStringLiteral("/sys/power/disk")));
        power.items.append(settings_item);

        bool on_battery = false;
        for (const QString& supply : folder_names(QStringLiteral("/sys/class/power_supply")))
        {
            const QString base = QStringLiteral("/sys/class/power_supply/") + supply;
            const QString kind = file_text(base + QStringLiteral("/type"));
            if (kind == QLatin1String("Mains"))
            {
                ReportItem mains;
                mains.name = file_text(base + QStringLiteral("/manufacturer"));
                if (mains.name.isEmpty())
                {
                    mains.name = word("ac_charger", "AC Charger Information");
                }
                add_row(mains.rows, word("connected", "Connected"),
                    file_text(base + QStringLiteral("/online")) == QLatin1String("1") ? QStringLiteral("Yes")
                                                                                      : QStringLiteral("No"));
                add_row(mains.rows, word("charging", "Charging"),
                    file_text(base + QStringLiteral("/online")) == QLatin1String("1") ? QStringLiteral("Yes")
                                                                                      : QStringLiteral("No"));
                power.items.append(mains);
                continue;
            }
            if (kind != QLatin1String("Battery"))
            {
                continue;
            }
            on_battery = file_text(base + QStringLiteral("/status")) == QLatin1String("Discharging");
            ReportItem battery;
            battery.name = file_text(base + QStringLiteral("/model_name"));
            if (battery.name.isEmpty())
            {
                battery.name = word("battery", "Battery Information");
            }
            // A Mac sets a battery's charge and voltage in the units its own
            // reporter uses: milliampere hours and millivolts.
            const auto milli = [&](const char* key) {
                const qint64 value = file_text(base + QLatin1Char('/') + QLatin1String(key)).toLongLong();
                return value > 0 ? QString::number(value / 1000) : QString();
            };
            add_row(battery.rows, word("manufacturer", "Manufacturer"), file_text(base + QStringLiteral("/manufacturer")));
            add_row(battery.rows, word("model", "Model"), file_text(base + QStringLiteral("/model_name")));
            add_row(battery.rows, word("serial_number", "Serial Number"), file_text(base + QStringLiteral("/serial_number")));
            add_row(battery.rows, word("firmware_version", "Firmware Version"), file_text(base + QStringLiteral("/technology")));
            // A battery that counts its charge in ampere hours, as a Mac's do,
            // says so in mAh; one that counts it in watt hours says that in Wh,
            // and the percentage stands in where a machine says neither.
            const QString charge = milli("charge_now");
            const QString charge_full = milli("charge_full");
            add_row(battery.rows,
                charge.isEmpty() ? word("charge_remaining", "Charge Remaining")
                                 : word("charge_remaining_mah", "Charge Remaining (mAh)"),
                !charge.isEmpty() ? charge
                    : file_text(base + QStringLiteral("/capacity")).isEmpty()
                    ? QString()
                    : file_text(base + QStringLiteral("/capacity")) + QStringLiteral("%"));
            add_row(battery.rows,
                charge_full.isEmpty() ? word("full_charge_capacity", "Full Charge Capacity")
                                      : word("full_charge_capacity_mah", "Full Charge Capacity (mAh)"),
                !charge_full.isEmpty() ? charge_full : watt_hours(base + QStringLiteral("/energy_full")));
            const qint64 cycles = file_text(base + QStringLiteral("/cycle_count")).toLongLong();
            if (cycles > 0)
            {
                add_row(battery.rows, word("cycle_count", "Cycle Count"), QString::number(cycles));
            }
            add_row(battery.rows, word("voltage_mv", "Voltage (mV)"), milli("voltage_now"));
            add_row(battery.rows, word("condition", "Condition"),
                file_text(base + QStringLiteral("/status")) == QLatin1String("Full") ? word("normal", "Normal")
                                                                                     : file_text(base + QStringLiteral("/status")));
            power.items.append(battery);
        }
        if (!power.items.isEmpty())
        {
            // The source the machine runs on, as the first row of the part's
            // first item, as a Mac words it.
            power.items.first().rows.prepend(
                {word("current_power_source", "Current Power Source"),
                    on_battery ? word("battery_power", "Battery Power") : word("ac_power", "AC Power"), false});
            hardware.parts.append(power);
        }
    }

    // Storage: the disks, then the volumes mounted from them.
    ReportPart storage;
    storage.name = word("storage", "Storage");
    for (const QString& disk : folder_names(QStringLiteral("/sys/block")))
    {
        if (disk.startsWith(QLatin1String("loop")) || disk.startsWith(QLatin1String("zram"))
            || disk.startsWith(QLatin1String("dm-")) || disk.startsWith(QLatin1String("md")))
        {
            continue;
        }
        const QString base = QStringLiteral("/sys/block/") + disk;
        if (file_text(base + QStringLiteral("/removable")) == QLatin1String("1")
            || !QFileInfo(base + QStringLiteral("/device")).exists())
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
        add_row(disk_item.rows, word("capacity", "Capacity"), size_text(sectors * 512));
        add_row(disk_item.rows, word("media_name", "Media Name"), model);
        add_row(disk_item.rows, word("media_type", "Media Type"),
            file_text(base + QStringLiteral("/queue/rotational")) == QLatin1String("1")
                ? word("rotational", "Rotational") : word("solid_state", "Solid State"));
        add_row(disk_item.rows, word("device", "Device"), QStringLiteral("/dev/") + disk);
        add_row(disk_item.rows, word("revision", "Revision"), file_text(base + QStringLiteral("/device/rev")));
        add_row(disk_item.rows, word("serial_number", "Serial Number"), file_text(base + QStringLiteral("/device/serial")));
        storage.items.append(disk_item);
    }
    // The volumes a person could open, not the filesystems the system keeps
    // to itself under /run and /var.
    const QString pseudo = QStringLiteral(
        "proc|sysfs|devtmpfs|devpts|cgroup|cgroup2|tmpfs|ramfs|overlay|squashfs|mqueue|debugfs|tracefs|securityfs|"
        "pstore|bpf|autofs|fusectl|configfs|hugetlbfs|binfmt_misc|rpc_pipefs|nsfs|efivarfs|nothing");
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
        ReportItem volume_item;
        volume_item.name = volume.displayName().isEmpty() ? where : volume.displayName();
        add_row(volume_item.rows, word("capacity", "Capacity"), size_text(volume.bytesTotal()));
        add_row(volume_item.rows, word("available", "Available"), size_text(volume.bytesAvailable()));
        add_row(volume_item.rows, word("format", "Format"), format);
        add_row(volume_item.rows, word("mount_point", "Mount Point"), where);
        add_row(volume_item.rows, word("device", "Device"), QString::fromUtf8(volume.device()));
        add_row(volume_item.rows, word("writable", "Writable"),
            volume.isReadOnly() ? QStringLiteral("No") : QStringLiteral("Yes"));
        storage.items.append(volume_item);
    }
    if (!storage.items.isEmpty())
    {
        hardware.parts.append(storage);
    }

    // USB: the tree the kernel keeps of what is plugged in, as a Mac draws it,
    // the machine's own devices hanging under the bus they are plugged into.
    ReportPart usb;
    usb.name = word("usb", "USB");
    usb.column = word("usb_tree", "USB Device Tree");
    {
        const auto bus_name = [&word](const QString& speed) {
            // Mavericks names a bus by what it can carry.
            const double megabits = speed.toDouble();
            if (megabits >= 10000.0)
            {
                return word("usb_bus_superspeed_plus", "USB SuperSpeed+ Bus");
            }
            if (megabits >= 5000.0)
            {
                return word("usb_bus_superspeed", "USB SuperSpeed Bus");
            }
            if (megabits >= 480.0)
            {
                return word("usb_bus_high", "USB Hi-Speed Bus");
            }
            if (megabits >= 12.0)
            {
                return word("usb_bus_full", "USB Full-Speed Bus");
            }
            return word("usb_bus_low", "USB Low-Speed Bus");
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
            add_row(item.rows, word("version", "Version"), file_text(base + QStringLiteral("/version")));
            add_row(item.rows, word("serial_number", "Serial Number"), file_text(base + QStringLiteral("/serial")));
            add_row(item.rows, word("speed", "Speed"),
                speed.isEmpty() ? QString() : QStringLiteral("Up to %1 Mb/sec").arg(speed));
            add_row(item.rows, word("manufacturer", "Manufacturer"), file_text(base + QStringLiteral("/manufacturer")));
            add_row(item.rows, word("bus_number", "Bus Number"), file_text(base + QStringLiteral("/busnum")));
            add_row(item.rows, word("location_id", "Location ID"), device);
            add_row(item.rows, word("current_available", "Current Available (mA)"),
                file_text(base + QStringLiteral("/bMaxPower")).remove(QLatin1String("mA")));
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
    if (!usb.items.isEmpty())
    {
        hardware.parts.append(usb);
    }

    // Audio: the cards the kernel's sound layer lists.
    ReportPart audio;
    audio.name = word("audio", "Audio");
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
                card.name = match.captured(2).trimmed();
                add_row(card.rows, word("audio_device", "Audio Device"), match.captured(2).trimmed());
                add_row(card.rows, word("driver", "Driver"), match.captured(3).trimmed());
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
    if (!audio.items.isEmpty())
    {
        hardware.parts.append(audio);
    }

    // The kinds of hardware a Mac keeps a category for, each of which says its
    // own line where this machine has none of it.
    hardware.parts.append(bluetooth_part(word));
    hardware.parts.append(card_reader_part(word));
    hardware.parts.append(diagnostics_part(word));
    hardware.parts.append(disc_burning_part(word));
    hardware.parts.append(fibre_channel_part(word));
    hardware.parts.append(firewire_part(word));
    hardware.parts.append(hardware_raid_part(word));
    hardware.parts.append(parallel_ata_part(word));
    hardware.parts.append(parallel_scsi_part(word));
    hardware.parts.append(sas_part(word));
    hardware.parts.append(serial_ata_part(word));
    hardware.parts.append(thunderbolt_part(word));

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
                if (entry.ip().protocol() == QAbstractSocket::IPv4Protocol)
                {
                    addresses.append(entry.ip().toString());
                }
            }
            add_row(network_overview.rows, interface.humanReadableName(),
                addresses.isEmpty() ? word("inactive", "Inactive") : addresses.join(QStringLiteral(", ")));
        }
        if (!network_overview.rows.isEmpty())
        {
            network.overview.append(network_overview);
        }

        // A part for each kind of interface the machine has, as a Mac lists
        // Wi-Fi, FireWire and the rest apart; the loopback is the system's own
        // and a Mac shows it nowhere.
        const QStringList routers = gateways();
        const QStringList servers = name_servers();
        QMap<QString, ReportPart> kinds;
        for (const QNetworkInterface& interface : QNetworkInterface::allInterfaces())
        {
            if (interface.flags().testFlag(QNetworkInterface::IsLoopBack))
            {
                continue;
            }
            const QString kind = interface_kind(interface.type());
            const QString part_name = kind.isEmpty() ? word("ethernet", "Ethernet") : kind;
            ReportItem item;
            item.name = interface.humanReadableName();
            if (item.name.isEmpty())
            {
                continue;
            }
            // A Mac names the interface by the name the kernel gives it, under
            // the word its own network reporter keeps for it.
            add_row(item.rows, word("bsd_device_name", "BSD Device Name"), interface.name());
            add_row(item.rows, word("type", "Type"), kind);
            add_row(item.rows, interface.type() == QNetworkInterface::Wifi ? word("mac_address", "MAC Address")
                                                                 : word("ethernet_address", "Ethernet Address"),
                interface.hardwareAddress() == QLatin1String("00:00:00:00:00:00") ? QString()
                                                                                 : interface.hardwareAddress());
            for (const QNetworkAddressEntry& entry : interface.addressEntries())
            {
                if (entry.ip().protocol() == QAbstractSocket::IPv4Protocol)
                {
                    add_row(item.rows, word("ipv4_addresses", "IPv4 Addresses"), entry.ip().toString());
                    add_row(item.rows, word("subnet_mask", "Subnet Mask"), entry.netmask().toString());
                    add_row(item.rows, word("broadcast_address", "Broadcast Address"), entry.broadcast().toString());
                }
                if (entry.ip().protocol() == QAbstractSocket::IPv6Protocol)
                {
                    add_row(item.rows, word("ipv6_address", "IPv6 Address"), entry.ip().toString());
                }
            }
            const bool up = interface.flags() & QNetworkInterface::IsUp;
            add_row(item.rows, word("status", "Status"),
                up ? word("active", "Active") : word("inactive", "Inactive"));
            if (!routers.isEmpty())
            {
                add_row(item.rows, word("router_address", "Router Address"), routers.join(QStringLiteral(", ")));
            }
            if (!servers.isEmpty())
            {
                add_row(item.rows, word("domain_name_servers", "Domain Name Servers"),
                    servers.join(QStringLiteral(", ")));
            }
            add_row(item.rows, word("interface_name", "Interface Name"), interface.name());

            ReportPart& part = kinds[part_name];
            part.name = part_name;
            part.column = word("interface", "Interface");
            part.extra_columns = {word("ipv4_addresses", "IPv4 Addresses")};
            part.items.append(item);
        }
        for (const QString& kind : kinds.keys())
        {
            network.parts.append(kinds.value(kind));
        }
    }
    // Locations and Volumes: the two parts a Mac keeps below its services.
    network.parts.append(locations_part(word));
    network.parts.append(network_volumes_part(word));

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
        add_row(system.rows, word("kernel_64_bit", "64-bit Kernel and Extensions"),
            QSysInfo::buildAbi().startsWith(QLatin1String("x86_64")) ||
                    QSysInfo::buildAbi().startsWith(QLatin1String("aarch64"))
                ? word("yes", "Yes")
                : word("no", "No"));
        const QString cmdline = file_text(QStringLiteral("/proc/cmdline"));
        const bool safe = cmdline.contains(QLatin1String(" single")) || cmdline.contains(QLatin1String(" emergency"));
        add_row(system.rows, word("boot_mode", "Boot Mode"),
            safe ? word("safe", "Safe") : word("normal", "Normal"));
        bool swollen = false;
        for (const QString& line : file_lines(QStringLiteral("/proc/swaps")))
        {
            if (line.contains(QLatin1String("crypt")) || line.contains(QLatin1String("zram")))
            {
                swollen = true;
            }
        }
        add_row(system.rows, word("secure_virtual_memory", "Secure Virtual Memory"),
            swollen ? word("enabled", "Enabled") : word("not_enabled", "Not Enabled"));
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
            const QDir directory(folder);
            for (const QString& file : directory.entryList({QStringLiteral("*.desktop")}, QDir::Files, QDir::Name))
            {
                const QString path = directory.filePath(file);
                if (seen.contains(path))
                {
                    continue;
                }
                seen.append(path);
                const QMap<QString, QString> entry = desktop_entry(path);
                if (entry.value(QStringLiteral("Hidden")) == QLatin1String("true")
                    || entry.value(QStringLiteral("NoDisplay")) == QLatin1String("true"))
                {
                    continue;
                }
                ReportItem application;
                application.name = entry.value(QStringLiteral("Name"));
                if (application.name.isEmpty())
                {
                    continue;
                }
                add_row(application.rows, word("version", "Version"), entry.value(QStringLiteral("Version")));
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
        applications.note = word("no_information", "No information is available about this machine here.");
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
        extensions.note = word("no_information", "No information is available about this machine here.");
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
        startup.note = word("no_information", "No information is available about this machine here.");
        software.parts.append(startup);
    }
    // Frameworks, Installations and Logs: the three parts a Mac keeps below
    // its startup items.
    software.parts.append(frameworks_part(word));
    software.parts.append(installations_part(word));
    software.parts.append(logs_part(word));

    sort_parts(software);
    built.append(software);
}

QList<ReportSection> Report::sections() const
{
    return built;
}

QString Report::as_text() const
{
    QString text;
    QTextStream out(&text);
    for (const ReportSection& section : built)
    {
        out << section.name << ":\n\n";
        // The item, then whatever hangs under it, deeper, as a Mac's own
        // report sets a tree of buses out.
        std::function<void(const ReportItem&, int)> write_item = [&out, &write_item](const ReportItem& item, int depth) {
            const QString indent(depth * 2, QLatin1Char(' '));
            out << indent << item.name << ":\n\n";
            for (const ReportRow& row : item.rows)
            {
                    out << indent << "  " << row.label << ": " << row.value << "\n";
            }
            out << "\n";
            for (const ReportItem& child : item.children)
            {
                write_item(child, depth + 1);
            }
        };
        for (const ReportItem& item : section.overview)
        {
            write_item(item, 1);
        }
        for (const ReportPart& part : section.parts)
        {
            out << "  " << part.name << ":\n\n";
            for (const ReportItem& item : part.items)
            {
                write_item(item, 2);
            }
            // A part with nothing to list says what the window says about it.
            if (part.items.isEmpty() && !part.note.isEmpty())
            {
                out << "    " << part.note << "\n\n";
            }
        }
    }
    return text;
}
