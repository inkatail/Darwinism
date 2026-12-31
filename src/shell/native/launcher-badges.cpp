#include "launcher-badges.hpp"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusReply>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

namespace
{
const QString UNITY_IFACE = QStringLiteral("com.canonical.Unity.LauncherEntry");
QString kept_path()
{
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    return folder.isEmpty() ? QString() : folder + QStringLiteral("/darwinism-badges.json");
}

// Bus names count from one again on another bus, so what is kept names its bus.
QString bus_id()
{
    const QDBusMessage question = QDBusMessage::createMethodCall(QStringLiteral("org.freedesktop.DBus"),
        QStringLiteral("/org/freedesktop/DBus"), QStringLiteral("org.freedesktop.DBus"), QStringLiteral("GetId"));
    const QDBusReply<QString> answer = QDBusConnection::sessionBus().call(question, QDBus::Block, 1000);
    return answer.isValid() ? answer.value() : QString();
}
} // namespace

LauncherBadges::LauncherBadges(QObject* parent) : QObject(parent)
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    bus.connect(QString(), QString(), UNITY_IFACE, QStringLiteral("Update"), this,
                SLOT(onUpdate(QDBusMessage)));
    bus.connect(QStringLiteral("org.freedesktop.DBus"), QStringLiteral("/org/freedesktop/DBus"),
                QStringLiteral("org.freedesktop.DBus"), QStringLiteral("NameOwnerChanged"), this,
                SLOT(onNameOwnerChanged(QString, QString, QString)));
    // After that, so that nobody leaves unnoticed.
    busId = bus_id();
    takeUp();
}

void LauncherBadges::takeUp()
{
    QFile file(kept_path());
    if (file.fileName().isEmpty() || !file.open(QIODevice::ReadOnly))
    {
        return;
    }
    const QJsonObject kept = QJsonDocument::fromJson(file.readAll()).object();
    if (busId.isEmpty() || kept.value(QStringLiteral("bus")).toString() != busId)
    {
        return;
    }
    const QStringList present = QDBusConnection::sessionBus().interface()->registeredServiceNames();
    const QJsonObject held = kept.value(QStringLiteral("entries")).toObject();
    for (auto one = held.begin(); one != held.end(); ++one)
    {
        const QJsonObject sent = one.value().toObject();
        Entry entry;
        entry.sender = sent.value(QStringLiteral("sender")).toString();
        if (!present.contains(entry.sender))
        {
            continue;
        }
        entry.count = sent.value(QStringLiteral("count")).toInteger();
        entry.visible = sent.value(QStringLiteral("visible")).toBool();
        entry.counts = sent.value(QStringLiteral("counts")).toBool();
        entry.menuPath = sent.value(QStringLiteral("menu")).toString();
        entries.insert(one.key(), entry);
        senderKeys[entry.sender].insert(one.key());
    }
}

void LauncherBadges::keep() const
{
    QJsonObject held;
    for (auto one = entries.begin(); one != entries.end(); ++one)
    {
        held.insert(one.key(), QJsonObject{{QStringLiteral("count"), one->count},
                                   {QStringLiteral("visible"), one->visible}, {QStringLiteral("counts"), one->counts},
                                   {QStringLiteral("menu"), one->menuPath}, {QStringLiteral("sender"), one->sender}});
    }
    QSaveFile file(kept_path());
    if (!file.fileName().isEmpty() && file.open(QIODevice::WriteOnly))
    {
        file.write(QJsonDocument(QJsonObject{{QStringLiteral("bus"), busId}, {QStringLiteral("entries"), held}}).toJson());
        file.commit();
    }
}

void LauncherBadges::noteChange()
{
    keep();
    currentRevision++;
    emit changed();
}

QString LauncherBadges::normalizeKey(const QString& raw)
{
    QString key = raw.trimmed().toLower();
    if (key.startsWith(QLatin1String("application://")))
    {
        key = key.mid(14);
    }
    if (key.endsWith(QLatin1String(".desktop")))
    {
        key.chop(8);
    }
    return key;
}

int LauncherBadges::countFor(const QString& entryId, const QString& appId) const
{
    const QString k1 = normalizeKey(entryId);
    if (!k1.isEmpty() && entries.value(k1).counts)
    {
        const Entry& e = entries[k1];
        return (e.visible && e.count > 0) ? int(qMin<qint64>(e.count, 9999)) : 0;
    }
    const QString k2 = normalizeKey(appId);
    if (!k2.isEmpty() && entries.value(k2).counts)
    {
        const Entry& e = entries[k2];
        return (e.visible && e.count > 0) ? int(qMin<qint64>(e.count, 9999)) : 0;
    }
    return -1;
}

QVariantMap LauncherBadges::menuFor(const QString& entryId, const QString& appId) const
{
    for (const QString& key : {normalizeKey(entryId), normalizeKey(appId)})
    {
        const Entry entry = entries.value(key);
        if (!entry.menuPath.isEmpty())
        {
            return {{QStringLiteral("service"), entry.sender}, {QStringLiteral("path"), entry.menuPath}};
        }
    }
    return {};
}

void LauncherBadges::onUpdate(const QDBusMessage& message)
{
    const QList<QVariant> args = message.arguments();
    if (args.size() < 2)
    {
        return;
    }
    const QString key = normalizeKey(args.at(0).toString());
    if (key.isEmpty())
    {
        return;
    }

    QVariantMap props;
    const QVariant& second = args.at(1);
    if (second.canConvert<QVariantMap>())
    {
        props = second.toMap();
    }
    else if (second.canConvert<QDBusArgument>())
    {
        second.value<QDBusArgument>() >> props;
    }

    Entry entry = entries.value(key);
    entry.sender = message.service();
    if (props.contains(QStringLiteral("quicklist")))
    {
        // A string or an object path.
        const QVariant path = props.value(QStringLiteral("quicklist"));
        entry.menuPath = path.canConvert<QDBusObjectPath>() ? path.value<QDBusObjectPath>().path() : path.toString();
    }
    if (props.contains(QStringLiteral("count")))
    {
        entry.counts = true;
        entry.count = props.value(QStringLiteral("count")).toLongLong();
    }
    if (props.contains(QStringLiteral("count-visible")))
    {
        entry.counts = true;
        entry.visible = props.value(QStringLiteral("count-visible")).toBool();
    }
    entries.insert(key, entry);
    if (!entry.sender.isEmpty())
    {
        senderKeys[entry.sender].insert(key);
    }

    noteChange();
}

void LauncherBadges::onNameOwnerChanged(const QString& name, const QString& oldOwner, const QString& newOwner)
{
    Q_UNUSED(oldOwner)
    if (!newOwner.isEmpty() || !senderKeys.contains(name))
    {
        return;
    }
    const QSet<QString> keys = senderKeys.take(name);
    for (const QString& key : keys)
    {
        if (entries.value(key).sender == name)
        {
            entries.remove(key);
        }
    }
    noteChange();
}
