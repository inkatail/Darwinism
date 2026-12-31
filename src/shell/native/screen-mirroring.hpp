// Whether a screen shows another one's picture, as the compositor's
// "screen-modes" plugin tells. Asked again when a program's list of screens
// changes, as it does when mirroring begins or ends. Unplugging the screen
// that shows the copy changes nothing in that list, so whoever needs to be
// sure calls ask().
//
// Usage in QML:
//   ScreenMirroring { id: mirroring }   // mirroring.active

#pragma once

#include <QObject>

#include "compositor-socket.hpp"

class ScreenMirroring : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool active READ active NOTIFY activeChanged)

  public:
    explicit ScreenMirroring(QObject* parent = nullptr);

    bool active() const { return isActive; }
    Q_INVOKABLE void ask();

  signals:
    void activeChanged();

  private:
    CompositorSocket compositor;
    bool isActive = false;
};
