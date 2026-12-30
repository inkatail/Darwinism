// Slides a screen's desktop (its picture, icons and windows) sideways, and
// back, through the compositor's "desktop-aside" plugin; the menu bar, the
// dock and whatever is uncovered stay put. The plugin brings the desktop
// home by itself if the shell goes away. A press on the desktop while it is
// aside reaches no window; `pressed` tells of it instead. The connection to
// the compositor is opened by the first call, so a shell that never moves
// the desktop has none.
//
// keepUnder() has the compositor keep surfaces (by their layer-shell
// namespace) under the desktop: the desktop's own slide then uncovers them,
// in one and the same frame. `underDesktop` says whether they are there.
//
// Usage in QML:
//   DesktopAside { id: aside; onPressed: screenName => ... }
//   aside.move(screen.name, -300, 265, "ease-in-out")   (aside, to the left)
//   aside.move(screen.name, 0, 265, "ease-in-out")      (home)

#pragma once

#include <QObject>

#include "compositor-socket.hpp"

class DesktopAside : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool underDesktop READ isUnderDesktop NOTIFY underDesktopChanged)

  public:
    explicit DesktopAside(QObject* parent = nullptr);

    // `still` surfaces stay where they are, `moving` ones go along with the
    // desktop. Two empty lists put them all back.
    Q_INVOKABLE void keepUnder(const QStringList& still, const QStringList& moving);
    bool isUnderDesktop() const { return under_desktop; }

    // `by` in points, negative to the left; `curve` is one of the theme's
    // curve names.
    Q_INVOKABLE void move(const QString& screenName, int by, int durationMs, const QString& curve);

  signals:
    void pressed(const QString& screenName);
    void underDesktopChanged();

  private:
    void send(const QJsonObject& question);
    void sendUnder();
    void setUnderDesktop(bool under);

    CompositorSocket compositor;
    // The latest move asked for while the connection was being made.
    QJsonObject waitingMove;
    // What keepUnder() asked for last; sent again on a new connection.
    QJsonObject underQuestion;
    bool under_desktop = false;
};
