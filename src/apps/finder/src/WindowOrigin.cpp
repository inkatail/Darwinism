#include "WindowOrigin.h"

#include <QFile>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtEndian>

#include <cstring>

#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

namespace {
// By plain sockets: Finder is also built without Qt's network module.
void tellCompositor(const QString &method, const QJsonObject &data)
{
    const QByteArray path = QFile::encodeName(qEnvironmentVariable("WAYFIRE_SOCKET"));
    sockaddr_un address{};
    if (path.isEmpty() || path.size() >= int(sizeof(address.sun_path)) ||
        QGuiApplication::platformName() != QLatin1String("wayland"))
        return;
    const QByteArray body = QJsonDocument(QJsonObject{{QStringLiteral("method"), method}, {QStringLiteral("data"), data}})
                                .toJson(QJsonDocument::Compact);
    QByteArray message(4, '\0');
    qToLittleEndian<quint32>(quint32(body.size()), message.data());
    message += body;

    const int link = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (link < 0)
        return;
    address.sun_family = AF_UNIX;
    std::memcpy(address.sun_path, path.constData(), size_t(path.size()));
    // The answer says that it knows, so the window can't come first.
    const timeval patience{0, 200000};
    setsockopt(link, SOL_SOCKET, SO_RCVTIMEO, &patience, sizeof(patience));
    char answer[256];
    if (connect(link, reinterpret_cast<sockaddr *>(&address), sizeof(address)) == 0 &&
        send(link, message.constData(), size_t(message.size()), MSG_NOSIGNAL) == message.size())
        [[maybe_unused]] const auto got = recv(link, answer, sizeof(answer), 0);
    close(link);
}
} // namespace

void opensFromIcon(const QRect &icon)
{
    if (!icon.isEmpty())
        tellCompositor(QStringLiteral("themed-open-close/open-from"),
                       {{QStringLiteral("x"), icon.x()},
                        {QStringLiteral("y"), icon.y()},
                        {QStringLiteral("width"), icon.width()},
                        {QStringLiteral("height"), icon.height()},
                        {QStringLiteral("in-window"), true}});
}

void opensAt(const QPoint &corner, const QMargins &shadow)
{
    tellCompositor(QStringLiteral("program-rules/open-at"),
                   {{QStringLiteral("pid"), qint64(getpid())},
                    {QStringLiteral("left"), corner.x()},
                    {QStringLiteral("bottom"), corner.y()},
                    {QStringLiteral("shadow"), QJsonArray{shadow.left(), shadow.top(), shadow.right(), shadow.bottom()}}});
}
