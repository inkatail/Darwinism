#include "menu-keys.hpp"

#include <QDebug>
#include <QJsonArray>

MenuKeys::MenuKeys(QObject* parent) : QObject(parent)
{
    tellSoon.setSingleShot(true);
    tellSoon.setInterval(0);
    connect(&tellSoon, &QTimer::timeout, this, &MenuKeys::tell);
    connect(&compositor, &CompositorSocket::connected, this, &MenuKeys::tell);
    connect(&compositor, &CompositorSocket::eventReceived, this, [this](const QJsonObject& event) {
        // With a new list on its way, the index is one of the old.
        if (event.value("event").toString() == "menu-key" && !tellSoon.isActive())
        {
            emit pressed(event.value("index").toInt());
        }
    });
    compositor.open();
}

QVariantList MenuKeys::combinations() const
{
    return wantedCombinations;
}

void MenuKeys::setCombinations(const QVariantList& wanted)
{
    if (wanted == wantedCombinations)
    {
        return;
    }
    wantedCombinations = wanted;
    tellSoon.start();
    emit combinationsChanged();
}

void MenuKeys::tell()
{
    if (!compositor.isConnected())
    {
        return;
    }
    compositor.request("menu-keys/watch", {{"keys", QJsonArray::fromVariantList(wantedCombinations)}},
        [this](const QJsonObject& answer) {
            if (answer.contains("error") && !warned)
            {
                warned = true;
                qWarning().noquote() << "Shell.Native: menu titles do not light up for shortcuts:"
                                     << answer.value("error").toString()
                                     << "(is the compositor's \"menu-keys\" plugin loaded?)";
            }
        });
}
