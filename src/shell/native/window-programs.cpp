#include "window-programs.hpp"

#include <algorithm>
#include <utility>

#include <QFile>
#include <QJsonArray>
#include <QList>
#include <QRegularExpression>

namespace
{
QByteArray cgroupOf(int pid)
{
    QFile file(QStringLiteral("/proc/%1/cgroup").arg(pid));
    return file.open(QIODevice::ReadOnly) ? file.readAll().trimmed() : QByteArray();
}

// systemd's \xNN, which it writes for a dash in a name among others.
QString unescaped(const QString& text)
{
    QByteArray result;
    const QByteArray bytes = text.toUtf8();
    for (qsizetype i = 0; i < bytes.size(); i++)
    {
        bool isHex = false;
        const int code = bytes.mid(i, 2) == "\\x" ? bytes.mid(i + 2, 2).toInt(&isHex, 16) : 0;
        if (isHex)
        {
            result.append(char(code));
            i += 3;
            continue;
        }
        result.append(bytes[i]);
    }
    return QString::fromUtf8(result);
}
} // namespace

WindowPrograms::WindowPrograms(UnitReader reader) : readUnit(std::move(reader))
{
}

WindowPrograms::WindowPrograms(QObject* parent) : QObject(parent), readUnit(cgroupOf)
{
    connect(&compositor, &CompositorSocket::connected, this, [this]() {
        const QJsonObject wanted{{"events", QJsonArray{"view-mapped", "view-app-id-changed"}}};
        compositor.request("window-rules/events/watch", wanted, [](const QJsonObject&) {});
        compositor.request("window-rules/list-views", {}, [this](const QJsonObject& answer) {
            QList<QJsonObject> windows;
            for (const QJsonValue& window : answer.value("list").toArray())
            {
                windows.append(window.toObject());
            }
            // Oldest first.
            std::sort(windows.begin(), windows.end(), [](const QJsonObject& one, const QJsonObject& other) {
                return one.value("id").toInt() < other.value("id").toInt();
            });
            for (const QJsonObject& window : std::as_const(windows))
            {
                take(window);
            }
        });
    });
    connect(&compositor, &CompositorSocket::eventReceived, this,
        [this](const QJsonObject& event) { take(event.value("view").toObject()); });
    compositor.open();
}

void WindowPrograms::take(const QJsonObject& window)
{
    const QString appId = window.value("app-id").toString();
    const int pid = window.value("pid").toInt(-1);
    // The compositor says "nil" for a window without a name.
    if (window.value("role").toString() != "toplevel" || appId.isEmpty() || appId == "nil" || pid <= 1)
    {
        return;
    }
    const QByteArray unit = readUnit(pid);
    const QString id = entryIdOf(unit);
    if (id.isEmpty())
    {
        return;
    }
    if (!firstProcess.contains(unit))
    {
        firstProcess.insert(unit, pid);
    }
    if (firstProcess.value(unit) != pid || ids.value(appId).toString() == id)
    {
        return;
    }
    ids.insert(appId, id);
    emit entryIdsChanged();
}

QString WindowPrograms::entryIdOf(const QByteArray& cgroup)
{
    // The XDG names: app[-launcher]-ID@RANDOM.service, app[-launcher]-ID-RANDOM.scope.
    static const QRegularExpression names(
        QStringLiteral("/app-(?:[^/-]+-)?([^/@-]+)(?:@[^/]*\\.service|-[^/-]+\\.scope)\\s*$"));
    const QRegularExpressionMatch match = names.match(QString::fromUtf8(cgroup));
    const QString id = unescaped(match.captured(1));
    return id.startsWith(QLatin1String("darwinism-")) ? QString() : id;
}
