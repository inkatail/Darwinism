#include "CompositorPlace.h"

#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalSocket>
#include <QTimer>
#include <QWidget>
#include <QtEndian>

#include <functional>
#include <memory>

QRectF tapeFrameNextTo(const QRectF &mainFrame, const QSizeF &tapeSize)
{
    return QRectF(mainFrame.x() + mainFrame.width() + 20,
                  mainFrame.y() + mainFrame.height() - tapeSize.height(),
                  tapeSize.width(), tapeSize.height());
}

QRectF largeTypeFrameCenteredOn(const QRectF &available, const QSizeF &size)
{
    // The original centres the window on the screen's visible frame:
    // x = visX + visW/2 - textW/2 - 30 with a width of textW + 60, which
    // reduces to the plain centring below (RE_SPEC_Calculator.md, "Large Type").
    return QRectF(available.x() + (available.width() - size.width()) / 2,
                  available.y() + (available.height() - size.height()) / 2,
                  size.width(), size.height());
}

namespace {
// The same framing as the shell's CompositorSocket: a 4-byte little-endian
// length, then the JSON body.
QByteArray framedRequest(const QString &method, const QJsonObject &data)
{
    const QByteArray body = QJsonDocument(QJsonObject{{QStringLiteral("method"), method},
                                                      {QStringLiteral("data"), data}})
                                .toJson(QJsonDocument::Compact);
    QByteArray message(4, '\0');
    qToLittleEndian<quint32>(quint32(body.size()), message.data());
    return message + body;
}

QRectF rectField(const QJsonObject &object, const QString &field)
{
    const QJsonObject r = object.value(field).toObject();
    return QRectF(r.value(QStringLiteral("x")).toDouble(), r.value(QStringLiteral("y")).toDouble(),
                  r.value(QStringLiteral("width")).toDouble(), r.value(QStringLiteral("height")).toDouble());
}

// The compositor reports a window's frame in "geometry" and the frame plus its
// shadow in "bbox"; the difference is the shadow margins on each side.
struct ShadowMargins {
    qreal left = 0, top = 0, right = 0, bottom = 0;
    qreal sum() const { return left + top + right + bottom; }
};

ShadowMargins shadowMarginsOf(const QJsonObject &view)
{
    const QRectF geometry = rectField(view, QStringLiteral("geometry"));
    const QRectF bbox = rectField(view, QStringLiteral("bbox"));
    return {geometry.x() - bbox.x(), geometry.y() - bbox.y(),
            bbox.right() - geometry.right(), bbox.bottom() - geometry.bottom()};
}

// Only this process's own mapped toplevel with the given title; the placement
// must never reach another instance's windows.
QJsonObject findView(const QJsonArray &views, const QString &title, qint64 pid)
{
    for (const QJsonValue &value : views) {
        const QJsonObject view = value.toObject();
        if (view.value(QStringLiteral("pid")).toInt() == pid
            && view.value(QStringLiteral("title")).toString() == title
            && view.value(QStringLiteral("role")).toString() == QLatin1String("toplevel")
            && view.value(QStringLiteral("mapped")).toBool())
            return view;
    }
    return {};
}

using ViewMatcher = std::function<QJsonObject(const QJsonArray &, qint64)>;
using WishBuilder = std::function<QJsonObject(const QJsonArray &, const QJsonObject &, qint64)>;

// Lists the compositor's views until match() finds this process's window, then
// sends the single configure-view wish built from it and waits for the answer.
// The retries cover a window that is still mapping; giving up is silent —
// placement is a nicety and must never break the app.
void placeViaCompositor(QWidget *context, const ViewMatcher &match, const WishBuilder &buildWish)
{
    // Only Wayland ignores a client's own move(); anywhere else the caller's
    // own positioning stands, and tests offscreen must never reach a compositor.
    if (QGuiApplication::platformName() != QLatin1String("wayland"))
        return;
    const QString path = qEnvironmentVariable("WAYFIRE_SOCKET");
    if (path.isEmpty() || !context)
        return;

    auto *socket = new QLocalSocket(context);
    const qint64 pid = QCoreApplication::applicationPid();
    auto received = std::make_shared<QByteArray>();
    auto attempts = std::make_shared<int>(0);
    // 0 asks for the view list, 1 waits for the configure answer.
    auto stage = std::make_shared<int>(0);
    auto finish = [socket]() {
        socket->abort();
        socket->deleteLater();
    };

    auto ask = std::make_shared<std::function<void()>>();
    *ask = [socket, attempts, ask, finish]() {
        if (++*attempts > 10) {
            finish();
            return;
        }
        socket->write(framedRequest(QStringLiteral("window-rules/list-views"), QJsonObject()));
        socket->flush();
    };

    QObject::connect(socket, &QLocalSocket::connected, socket, [ask]() { (*ask)(); });
    QObject::connect(socket, &QLocalSocket::errorOccurred, socket, [finish]() { finish(); });
    QObject::connect(socket, &QLocalSocket::readyRead, socket,
                     [socket, received, ask, stage, finish, pid, match, buildWish]() {
                         received->append(socket->readAll());
                         while (received->size() >= 4) {
                             const quint32 length = qFromLittleEndian<quint32>(received->constData());
                             if (received->size() < 4 + int(length))
                                 break;
                             const QJsonDocument answer = QJsonDocument::fromJson(received->mid(4, length));
                             received->remove(0, 4 + int(length));

                             if (*stage == 1) {
                                 finish();
                                 return;
                             }
                             // A list answer is a bare array or an object with a "list" field.
                             const QJsonArray views = answer.isArray()
                                                          ? answer.array()
                                                          : answer.object().value(QStringLiteral("list")).toArray();
                             const QJsonObject view = match(views, pid);
                             if (view.isEmpty()) {
                                 QTimer::singleShot(100, socket, *ask);
                                 return;
                             }
                             *stage = 1;
                             socket->write(framedRequest(QStringLiteral("window-rules/configure-view"),
                                                         buildWish(views, view, pid)));
                             socket->flush();
                             return;
                         }
                     });
    socket->connectToServer(path);
}
}

void placeTapeNextToMainWindow(QWidget *tape, QWidget *mainWindow)
{
    if (!tape || !mainWindow)
        return;
    const QString tapeTitle = tape->windowTitle();
    const QString mainTitle = mainWindow->windowTitle();
    // Right after a re-map the compositor reports the tape's "geometry"
    // inflated to its bbox, so the shadow margins are read off the main
    // window, which never re-maps, and every frame is recovered from bbox.
    auto margins = std::make_shared<ShadowMargins>();
    placeViaCompositor(tape,
                       [mainTitle, tapeTitle, margins](const QJsonArray &views, qint64 pid) {
                           const QJsonObject mainView = findView(views, mainTitle, pid);
                           const QJsonObject tapeView = findView(views, tapeTitle, pid);
                           if (mainView.isEmpty() || tapeView.isEmpty())
                               return QJsonObject();
                           const ShadowMargins m = shadowMarginsOf(mainView);
                           if (m.sum() <= 0)
                               return QJsonObject(); // the main window reads unsettled too; ask again
                           *margins = m;
                           return tapeView;
                       },
                       [mainTitle, margins](const QJsonArray &views, const QJsonObject &tapeView, qint64 pid) {
                           const QRectF mainGeometry = rectField(findView(views, mainTitle, pid),
                                                                 QStringLiteral("geometry"));
                           const QRectF tapeBbox = rectField(tapeView, QStringLiteral("bbox"));
                           const QRectF tapeGeometry = rectField(tapeView, QStringLiteral("geometry"));
                           const QSizeF tapeFrame(tapeBbox.width() - margins->left - margins->right,
                                                  tapeBbox.height() - margins->top - margins->bottom);
                           const QRectF target = tapeFrameNextTo(mainGeometry, tapeFrame);
                           // Where the reported geometry sits relative to the
                           // frame: zero when settled, the margins when not.
                           const qreal offX = tapeBbox.x() + margins->left - tapeGeometry.x();
                           const qreal offY = tapeBbox.y() + margins->top - tapeGeometry.y();
                           // Keep the reported size: resizing fights the
                           // view's min/max and breaks the decoration.
                           return QJsonObject{
                               {QStringLiteral("id"), tapeView.value(QStringLiteral("id")).toInt()},
                               {QStringLiteral("geometry"),
                                QJsonObject{{QStringLiteral("x"), target.x() - offX},
                                            {QStringLiteral("y"), target.y() - offY},
                                            {QStringLiteral("width"), tapeGeometry.width()},
                                            {QStringLiteral("height"), tapeGeometry.height()}}}};
                       });
}

void placeLargeTypeCentered(QWidget *largeType, const QRectF &frame)
{
    if (!largeType)
        return;
    const QSizeF expected = largeType->size();
    placeViaCompositor(largeType,
                       [expected](const QJsonArray &views, qint64 pid) {
                           // The large-type window is frameless and carries no
                           // title of its own, so it is matched as this
                           // process's mapped transient toplevel of the expected
                           // size — never the main window or the tape.
                           for (const QJsonValue &value : views) {
                               const QJsonObject view = value.toObject();
                               if (view.value(QStringLiteral("pid")).toInt() != pid
                                   || view.value(QStringLiteral("role")).toString() != QLatin1String("toplevel")
                                   || !view.value(QStringLiteral("mapped")).toBool()
                                   || view.value(QStringLiteral("parent")).toInt() <= 0)
                                   continue;
                               const QRectF geometry = rectField(view, QStringLiteral("geometry"));
                               if (qAbs(geometry.width() - expected.width()) <= 1
                                   && qAbs(geometry.height() - expected.height()) <= 1)
                                   return view;
                           }
                           return QJsonObject();
                       },
                       [frame](const QJsonArray &, const QJsonObject &view, qint64) {
                           // The window is frameless and casts no compositor
                           // shadow (geometry == bbox), and setFixedSize pins its
                           // min/max, so the reported geometry is the true frame
                           // even right after a re-map.
                           const QRectF geometry = rectField(view, QStringLiteral("geometry"));
                           return QJsonObject{
                               {QStringLiteral("id"), view.value(QStringLiteral("id")).toInt()},
                               {QStringLiteral("geometry"),
                                QJsonObject{{QStringLiteral("x"), frame.x()},
                                            {QStringLiteral("y"), frame.y()},
                                            {QStringLiteral("width"), geometry.width()},
                                            {QStringLiteral("height"), geometry.height()}}}};
                       });
}
