#include "desktop-aside.hpp"

#include <QDebug>
#include <QJsonArray>

DesktopAside::DesktopAside(QObject* parent) : QObject(parent)
{
    connect(&compositor, &CompositorSocket::eventReceived, this, [this](const QJsonObject& event) {
        if (event.value("event").toString() == "desktop-aside-pressed")
        {
            emit pressed(event.value("output").toString());
        }
    });
    connect(&compositor, &CompositorSocket::connected, this, [this] {
        if (!underQuestion.isEmpty())
        {
            sendUnder();
        }
        if (!waitingMove.isEmpty())
        {
            send(waitingMove);
            waitingMove = {};
        }
    });
}

void DesktopAside::move(const QString& screenName, int by, int durationMs, const QString& curve)
{
    const QJsonObject question{
        {"output", screenName},
        {"by", by},
        {"duration_ms", durationMs},
        {"curve", curve},
    };
    if (compositor.isConnected())
    {
        send(question);
        return;
    }

    // Connected on the first move, and again if the connection was lost.
    waitingMove = question;
    if (!compositor.isConnecting())
    {
        compositor.open();
    }
}

void DesktopAside::keepUnder(const QStringList& still, const QStringList& moving)
{
    underQuestion = {
        {"still", QJsonArray::fromStringList(still)},
        {"moving", QJsonArray::fromStringList(moving)},
    };
    if (compositor.isConnected())
    {
        sendUnder();
    }
    else if (!compositor.isConnecting())
    {
        compositor.open();
    }
}

void DesktopAside::sendUnder()
{
    const bool any = !underQuestion.value("still").toArray().isEmpty();
    if (!any)
    {
        // Before they are back in front of the desktop.
        setUnderDesktop(false);
    }
    compositor.request("desktop-aside/keep-under", underQuestion, [this, any](const QJsonObject& answer) {
        setUnderDesktop(any && !answer.contains("error"));
    });
}

void DesktopAside::setUnderDesktop(bool under)
{
    if (under_desktop != under)
    {
        under_desktop = under;
        emit underDesktopChanged();
    }
}

void DesktopAside::send(const QJsonObject& question)
{
    compositor.request("desktop-aside/move", question, [](const QJsonObject& answer) {
        if (answer.contains("error"))
        {
            qWarning().noquote() << "Shell.Native: the desktop cannot move aside:" << answer.value("error").toString()
                                 << "(is the compositor's \"desktop-aside\" plugin loaded?)";
        }
    });
}
