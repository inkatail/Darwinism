#include "running-apps.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QSet>

#include <csignal>
#include <sys/stat.h>
#include <unistd.h>

RunningApps::RunningApps(QObject* parent) : QObject(parent)
{
    connect(&compositor, &CompositorSocket::connected, this, &RunningApps::refresh);
    compositor.open();
}

QVariantList RunningApps::apps() const
{
    return appList;
}

void RunningApps::refresh()
{
    if (!compositor.isConnected())
    {
        compositor.open();
        return;
    }

    compositor.request(QStringLiteral("window-rules/list-views"), {}, [this](const QJsonObject& answer) {
        struct Entry
        {
            QString appId;
            QString title;
            QList<int> pids;
        };

        const qint64 selfPid = QCoreApplication::applicationPid();
        QList<QString> order;
        QMap<QString, Entry> grouped;

        const QJsonArray views = answer.value(QStringLiteral("list")).toArray();
        for (const QJsonValue& value : views)
        {
            const QJsonObject view = value.toObject();
            if (view.value(QStringLiteral("role")).toString() != QLatin1String("toplevel") ||
                !view.value(QStringLiteral("mapped")).toBool(true))
            {
                continue;
            }
            const int pid = view.value(QStringLiteral("pid")).toInt(-1);
            if (pid <= 1 || pid == selfPid)
            {
                continue;
            }
            const QString appId = view.value(QStringLiteral("app-id")).toString();
            const QString title = view.value(QStringLiteral("title")).toString();
            const QString key = !appId.isEmpty() ? appId : QStringLiteral("pid:%1").arg(pid);
            if (!grouped.contains(key))
            {
                order.append(key);
                grouped.insert(key, {appId, title, {}});
            }
            if (!grouped[key].pids.contains(pid))
            {
                grouped[key].pids.append(pid);
            }
        }

        QVariantList next;
        for (const QString& key : order)
        {
            const Entry& e = grouped[key];
            QVariantList pidList;
            for (int p : e.pids)
            {
                pidList.append(p);
            }
            next.append(QVariantMap{
                {QStringLiteral("appId"), e.appId},
                {QStringLiteral("title"), e.title},
                {QStringLiteral("pids"), pidList},
            });
        }

        if (next != appList)
        {
            appList = next;
            emit appsChanged();
        }
    });
}

QVariantList RunningApps::processes(const QString& program) const
{
    QVariantList pids;
    if (program.isEmpty())
    {
        return pids;
    }
    const QString name = QFileInfo(program).fileName();
    const QFileInfoList folders = QDir(QStringLiteral("/proc")).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QFileInfo& folder : folders)
    {
        bool isProcess = false;
        const int pid = folder.fileName().toInt(&isProcess);
        // Another user's `exe` link cannot be read, and gives no name.
        if (isProcess && QFileInfo(QFileInfo(folder.filePath() + QStringLiteral("/exe")).symLinkTarget()).fileName() == name)
        {
            pids.append(pid);
        }
    }
    return pids;
}

bool RunningApps::forceQuit(const QVariantList& pids)
{
    const uid_t myUid = ::getuid();
    const qint64 selfPid = QCoreApplication::applicationPid();
    bool sent = false;

    for (const QVariant& item : pids)
    {
        const int pid = item.toInt();
        if (pid <= 1 || pid == selfPid)
        {
            continue;
        }
        const QByteArray procPath = QByteArrayLiteral("/proc/") + QByteArray::number(pid);
        struct stat st{};
        if (::stat(procPath.constData(), &st) != 0 || st.st_uid != myUid)
        {
            continue;
        }
        if (::kill(pid_t(pid), SIGKILL) == 0)
        {
            sent = true;
        }
    }

    if (sent)
    {
        refresh();
    }
    return sent;
}
