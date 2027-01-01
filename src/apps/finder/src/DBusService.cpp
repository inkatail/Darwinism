#include "DBusService.h"

#include "FileUtil.h"

#include "Dialogs.h"
#include "Panels.h"
#include "Sidebar.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusReply>
#include <QFileInfo>
#include <QUrl>

static const char kService[] = "org.freedesktop.FileManager1";
static const char kOwnService[] = "org.darwinism.Finder";
static const char kPath[] = "/org/freedesktop/FileManager1";

static QStringList localPaths(const QStringList &uris)
{
    QStringList out;
    for (const QString &u : uris) {
        const QString p = FileUtil::pathForLocation(u);
        if (!p.isEmpty() && QFileInfo::exists(p))
            out << QFileInfo(p).absoluteFilePath();
    }
    return out;
}

FileManagerService::FileManagerService(Opener open, QObject *parent)
    : QObject(parent)
    , m_open(std::move(open))
{
}

bool FileManagerService::registerOnBus()
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected())
        return true;
    QDBusConnectionInterface *iface = bus.interface();
    const QDBusReply<QDBusConnectionInterface::RegisterServiceReply> own = iface->registerService(
        QString::fromLatin1(kOwnService), QDBusConnectionInterface::DontQueueService,
        QDBusConnectionInterface::DontAllowReplacement);
    if (!own.isValid() || own.value() != QDBusConnectionInterface::ServiceRegistered)
        return false;
    bus.registerObject(QString::fromLatin1(kPath), this, QDBusConnection::ExportAllSlots);
    const QDBusReply<QDBusConnectionInterface::RegisterServiceReply> fm = iface->registerService(
        QString::fromLatin1(kService), QDBusConnectionInterface::ReplaceExistingService,
        QDBusConnectionInterface::DontAllowReplacement);
    if (!fm.isValid() || fm.value() != QDBusConnectionInterface::ServiceRegistered)
        iface->registerService(QString::fromLatin1(kService), QDBusConnectionInterface::QueueService,
                               QDBusConnectionInterface::DontAllowReplacement);
    return true;
}

bool FileManagerService::forwardToRunning(const QStringList &paths)
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected() || !bus.interface()->isServiceRegistered(QString::fromLatin1(kOwnService)))
        return false;
    QStringList folders, items;
    for (const QString &p : paths)
        if (Sidebar::isToken(p) || FileUtil::isSearchLocation(p))
            folders << p;
        else
            (QFileInfo(p).isDir() ? folders : items) << QUrl::fromLocalFile(p).toString();
    QDBusInterface fm(QString::fromLatin1(kOwnService), QString::fromLatin1(kPath), QString::fromLatin1(kService), bus);
    if (!fm.isValid())
        return false;
    if (!folders.isEmpty())
        fm.call(QStringLiteral("ShowFolders"), folders, QString());
    if (!items.isEmpty())
        fm.call(QStringLiteral("ShowItems"), items, QString());
    return true;
}

bool FileManagerService::askRunning(const QString &method, const QString &argument)
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected() || !bus.interface()->isServiceRegistered(QString::fromLatin1(kOwnService)))
        return false;
    QDBusInterface fm(QString::fromLatin1(kOwnService), QString::fromLatin1(kPath), QString::fromLatin1(kService), bus);
    return fm.call(method, argument).type() != QDBusMessage::ErrorMessage;
}

void FileManagerService::ShowDesktopViewOptions(const QString &wanted)
{
    // Not within the call: who asked does not wait for the window.
    QMetaObject::invokeMethod(this, [wanted] { DesktopViewOptions::toggle(wanted); }, Qt::QueuedConnection);
}

void FileManagerService::QuickLookOnDesktop(const QString &path)
{
    QMetaObject::invokeMethod(this, [path] { QuickLook::showForDesktop(path); }, Qt::QueuedConnection);
}

void FileManagerService::ShowFolders(const QStringList &uris, const QString &)
{
    if (uris.contains(QLatin1String(Sidebar::AirDropToken)))
        m_open({QString::fromLatin1(Sidebar::AirDropToken)}, false);
    if (uris.contains(QLatin1String(Sidebar::RecentsToken)))
        m_open({QString::fromLatin1(Sidebar::RecentsToken)}, false);
    for (const QString &uri : uris)
        if (FileUtil::isSearchLocation(uri))
            m_open({uri}, false);
    for (const QString &p : localPaths(uris))
        m_open({p}, !QFileInfo(p).isDir());
}

void FileManagerService::ShowItems(const QStringList &uris, const QString &)
{
    QMap<QString, QStringList> byFolder;
    for (const QString &p : localPaths(uris))
        byFolder[QFileInfo(p).absolutePath()] << p;
    for (const QStringList &group : byFolder)
        m_open(group, true);
}

void FileManagerService::ShowItemProperties(const QStringList &uris, const QString &)
{
    for (const QString &p : localPaths(uris)) {
        auto *info = new InfoDialog(p, nullptr);
        info->show();
        info->raise();
        info->activateWindow();
    }
}
