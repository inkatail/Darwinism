#include "Servers.h"

#include "Alert.h"
#include "FilePanel.h"
#include "Sidebar.h"
#include "Theme.h"

#include <QApplication>
#include <QDir>
#include <QLabel>
#include <QListWidget>
#include <QPointer>
#include <QProcess>
#include <QSettings>
#include <QStandardPaths>
#include <QSysInfo>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>
#include <memory>

#include <unistd.h>

namespace {
QString tr(const char *text)
{
    return QApplication::translate("Finder", text);
}

QString mountsFolder()
{
    return QStringLiteral("/run/user/%1/gvfs").arg(getuid());
}

// "Select the volumes you want to mount", as after Connect to Server.
QStringList chooseVolumes(QWidget *parent, const QString &server, const QStringList &volumes)
{
    MacDialog dialog(parent);
    dialog.setWindowTitle(tr("Connect to Server"));
    dialog.setLightsEnabled(true, false, false);
    auto *column = new QVBoxLayout(dialog.body());
    column->setContentsMargins(20, 14, 20, 16);
    auto *text = new QLabel(tr("Select the volumes you want to mount on “%1”:").arg(server), dialog.body());
    text->setFont(Theme::font(13));
    text->setStyleSheet(Alerts::textStyle());
    column->addWidget(text);
    auto *list = new QListWidget(dialog.body());
    list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    list->setFont(Theme::font(13));
    list->setStyleSheet(Alerts::listStyle());
    list->addItems(volumes);
    list->setCurrentRow(0);
    column->addWidget(list);
    auto *row = new QHBoxLayout;
    auto *cancel = new AquaButton(tr("Cancel"), dialog.body());
    auto *ok = new AquaButton(tr("OK"), dialog.body());
    ok->setDefault(true);
    row->addStretch(1);
    row->addWidget(cancel);
    row->addWidget(ok);
    column->addLayout(row);
    QObject::connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
    QObject::connect(ok, &QPushButton::clicked, &dialog, &QDialog::accept);
    QObject::connect(list, &QListWidget::itemDoubleClicked, &dialog, &QDialog::accept);
    QObject::connect(list, &QListWidget::itemSelectionChanged, ok, [ok, list] { ok->setEnabled(!list->selectedItems().isEmpty()); });
    dialog.resize(420, 280);
    QStringList chosen;
    if (dialog.exec() == QDialog::Accepted)
        for (const QListWidgetItem *item : list->selectedItems())
            chosen << item->text();
    return chosen;
}

// A Windows server's address without a volume: such a mount holds only names.
bool offersVolumes(const QUrl &url)
{
    return url.scheme() == QLatin1String("smb") && (url.path().isEmpty() || url.path() == QLatin1String("/"));
}
}

namespace Servers {
void connectTo(QWidget *parent, const QString &address, std::function<void(const QString &)> done, std::function<void()> failed)
{
    if (!failed)
        failed = [] {};
    const QString gio = QStandardPaths::findExecutable(QStringLiteral("gio"));
    if (gio.isEmpty()) {
        Alerts::warning(parent, tr("Connecting to servers needs gio (the gvfs tools)."));
        failed();
        return;
    }
    const QStringList before = QDir(mountsFolder()).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    auto *process = new QProcess(parent);
    process->setProcessChannelMode(QProcess::MergedChannels);
    auto log = std::make_shared<QString>();
    auto givenUp = std::make_shared<bool>(false);
    QObject::connect(process, &QProcess::readyRead, parent, [parent, process, log, givenUp] {
        const QString chunk = QString::fromLocal8Bit(process->readAll());
        *log += chunk;
        const QString last = chunk.trimmed().section(QLatin1Char('\n'), -1);
        bool ok = false;
        QString answer;
        if (last.startsWith(QLatin1String("User")))
            answer = Alerts::getText(parent, tr("Connect to Server"), tr("Name:"), qEnvironmentVariable("USER"), &ok);
        else if (last.startsWith(QLatin1String("Domain")))
            answer = Alerts::getText(parent, tr("Connect to Server"), tr("Domain:"), QStringLiteral("WORKGROUP"), &ok);
        else if (last.startsWith(QLatin1String("Password")))
            answer = Alerts::getText(parent, tr("Connect to Server"), tr("Password:"), QString(), &ok, true);
        else
            return;
        if (!ok) {
            *givenUp = true;
            process->kill();
            return;
        }
        process->write((answer + QLatin1Char('\n')).toLocal8Bit());
    });
    QObject::connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), parent,
                     [parent, process, log, givenUp, before, address, gio, done, failed](int code, QProcess::ExitStatus) {
        process->deleteLater();
        if (*givenUp) {
            failed();
            return;
        }
        if (code != 0 && !log->contains(QLatin1String("already mounted"), Qt::CaseInsensitive)) {
            Alerts::warning(parent, tr("There was a problem connecting to the server “%1”.").arg(QUrl(address).host().isEmpty() ? address : QUrl(address).host()),
                            log->trimmed().right(400));
            failed();
            return;
        }
        const QUrl url(address);
        if (offersVolumes(url)) {
            auto *names = new QProcess(parent);
            QObject::connect(names, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), parent,
                             [parent, names, url, done, failed](int, QProcess::ExitStatus) {
                names->deleteLater();
                QStringList volumes;
                for (const QString &name : QString::fromUtf8(names->readAllStandardOutput()).split(QLatin1Char('\n')))
                    if (!name.isEmpty() && !name.endsWith(QLatin1Char('$')))
                        volumes << QUrl::fromPercentEncoding(name.toUtf8());
                if (volumes.isEmpty()) {
                    Alerts::warning(parent, tr("There are no volumes available on “%1”.").arg(url.host()));
                    failed();
                    return;
                }
                const QStringList chosen = volumes.size() == 1 ? volumes : chooseVolumes(parent, url.host(), volumes);
                if (chosen.isEmpty())
                    failed();
                for (const QString &volume : chosen) {
                    QUrl one = url;
                    one.setPath(QLatin1Char('/') + volume);
                    connectTo(parent, one.toString(QUrl::FullyEncoded), done, failed);
                }
            });
            names->start(gio, {QStringLiteral("list"), address});
            return;
        }
        QStringList recent = QSettings().value(QStringLiteral("Go/Recent Servers")).toStringList();
        recent.removeAll(address);
        recent.prepend(address);
        QSettings().setValue(QStringLiteral("Go/Recent Servers"), QStringList(recent.mid(0, 10)));
        const QFileInfoList now = QDir(mountsFolder()).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Time);
        QString mount;
        // A new one, else the one there already for this server.
        for (const QFileInfo &info : now)
            if (mount.isEmpty() && !before.contains(info.fileName()))
                mount = info.absoluteFilePath();
        const QString volume = url.path().section(QLatin1Char('/'), 1, 1);
        for (const QFileInfo &info : now)
            if (mount.isEmpty() && info.fileName().contains(url.host(), Qt::CaseInsensitive) &&
                (volume.isEmpty() || url.scheme() != QLatin1String("smb") || info.fileName().contains(volume, Qt::CaseInsensitive)))
                mount = info.absoluteFilePath();
        Sidebar::refreshAll();
        done(mount);
    });
    process->start(gio, {QStringLiteral("mount"), address});
}
}

Neighbors &Neighbors::instance()
{
    static Neighbors one;
    return one;
}

Neighbors::Neighbors()
{
    m_settles.setSingleShot(true);
    m_settles.setInterval(300);
    connect(&m_settles, &QTimer::timeout, this, &Neighbors::changed);
}

bool Neighbors::available()
{
    static const bool there = !QStandardPaths::findExecutable(QStringLiteral("avahi-browse")).isEmpty();
    return there;
}

QList<Neighbor> Neighbors::list()
{
    if (!m_looking && available()) {
        m_looking = true;
        // File sharing by SMB, AFP and SFTP, and what kind of computer it is.
        for (const char *service : {"_smb._tcp", "_afpovertcp._tcp", "_sftp-ssh._tcp", "_device-info._tcp"})
            look(QString::fromLatin1(service));
    }
    QHash<QString, QString> models;
    for (const Found &f : m_found)
        if (!f.model.isEmpty())
            models.insert(f.name, f.model);
    // One entry for each computer, by the first way in that works.
    QList<Neighbor> out;
    for (const QString &scheme : {QStringLiteral("smb"), QStringLiteral("afp"), QStringLiteral("sftp")})
        for (const Found &f : m_found) {
            if (f.scheme != scheme || f.host.section(QLatin1Char('.'), 0, 0).compare(QSysInfo::machineHostName(), Qt::CaseInsensitive) == 0 ||
                std::any_of(out.cbegin(), out.cend(), [&](const Neighbor &n) { return n.host == f.host || n.name == f.name; }))
                continue;
            QUrl url;
            url.setScheme(scheme);
            url.setHost(f.host);
            const int port = f.port.toInt();
            if (port > 0 && port != (scheme == QLatin1String("smb") ? 445 : scheme == QLatin1String("afp") ? 548 : 22))
                url.setPort(port);
            url.setPath(QStringLiteral("/"));
            out << Neighbor{f.name, url.toString(QUrl::FullyEncoded), f.host, models.value(f.name).contains(QLatin1String("Book"))};
        }
    std::sort(out.begin(), out.end(), [](const Neighbor &a, const Neighbor &b) { return a.name.localeAwareCompare(b.name) < 0; });
    return out;
}

void Neighbors::look(const QString &service)
{
    auto *process = new QProcess(this);
    connect(process, &QProcess::readyReadStandardOutput, this, [this, process, service] {
        while (process->canReadLine())
            read(service, process->readLine().trimmed());
    });
    connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this, [this, process, service] {
        process->deleteLater();
        // The service can be started later, or restarted.
        for (auto it = m_found.begin(); it != m_found.end();)
            it = it.key().startsWith(service + QLatin1Char('|')) ? m_found.erase(it) : std::next(it);
        m_settles.start();
        QTimer::singleShot(60000, this, [this, service] { look(service); });
    });
    connect(qApp, &QCoreApplication::aboutToQuit, process, &QProcess::kill);
    process->start(QStringLiteral("avahi-browse"), {QStringLiteral("--parsable"), QStringLiteral("--resolve"), QStringLiteral("--no-db-lookup"), service});
}

// "=;eth0;IPv4;Name;_smb._tcp;local;host.local;192.168.1.5;445;"model=…"",
// with "\DDD" for the bytes of a name that are not plain; "+" for one not yet
// resolved and "-" for one that is gone.
void Neighbors::read(const QString &service, const QByteArray &line)
{
    const QList<QByteArray> part = line.split(';');
    if (part.size() < 6)
        return;
    QByteArray name;
    const QByteArray &raw = part[3];
    for (int i = 0; i < raw.size(); ++i) {
        bool number = false;
        const int byte = raw[i] == '\\' ? raw.mid(i + 1, 3).toInt(&number) : 0;
        if (number) {
            name += char(byte);
            i += 3;
        } else if (raw[i] == '\\' && i + 1 < raw.size()) {
            name += raw[++i];
        } else {
            name += raw[i];
        }
    }
    // Names come from other computers: one line of plain text is all they may be.
    QString shown = QString::fromUtf8(name).simplified();
    shown.remove(QChar(0));
    if (service == QLatin1String("_sftp-ssh._tcp"))
        shown = shown.section(QStringLiteral(" ["), 0, 0);
    const QString key = service + QLatin1Char('|') + QString::fromUtf8(part[1] + ';' + part[2] + ';' + raw);
    if (part[0] == "-") {
        if (m_found.remove(key))
            m_settles.start();
        return;
    }
    if (part[0] != "=" || part.size() < 9 || shown.isEmpty())
        return;
    Found found;
    found.name = shown;
    found.host = QString::fromLatin1(part[6]);
    found.port = QString::fromLatin1(part[8]);
    if (service == QLatin1String("_device-info._tcp"))
        found.model = QString::fromUtf8(part.mid(9).join(';')).section(QStringLiteral("model="), 1).section(QLatin1Char('"'), 0, 0);
    else
        found.scheme = service.startsWith(QLatin1String("_smb")) ? QStringLiteral("smb")
                       : service.startsWith(QLatin1String("_afp")) ? QStringLiteral("afp") : QStringLiteral("sftp");
    m_found.insert(key, found);
    m_settles.start();
}
