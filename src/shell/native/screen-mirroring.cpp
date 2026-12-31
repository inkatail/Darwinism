#include "screen-mirroring.hpp"

#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonObject>
#include <QTimer>

ScreenMirroring::ScreenMirroring(QObject* parent) : QObject(parent)
{
    connect(&compositor, &CompositorSocket::connected, this, &ScreenMirroring::ask);
    connect(qGuiApp, &QGuiApplication::screenAdded, this, &ScreenMirroring::ask);
    connect(qGuiApp, &QGuiApplication::screenRemoved, this, &ScreenMirroring::ask);
    QTimer::singleShot(0, &compositor, &CompositorSocket::open);
}

void ScreenMirroring::ask()
{
    // `connected` asks once the connection is back.
    if (!compositor.isConnected())
    {
        if (!compositor.isConnecting())
        {
            compositor.open();
        }
        return;
    }
    compositor.request("screen-modes/list", {}, [this](const QJsonObject& answer) {
        const bool now = !answer.value("mirrored").toArray().isEmpty();
        if (now != isActive)
        {
            isActive = now;
            emit activeChanged();
        }
    });
}
