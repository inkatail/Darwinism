// The desktop entries windows were started from, for programs whose windows
// go by a name that no entry has. The session starts each program as a unit
// of systemd's that is named after its entry
// (src/session/bin/darwinism-start-program), as other desktops do; the
// window's process tells the unit.
//
// Usage in QML:
//   WindowPrograms.entryIds["Free Download Manager"]   // "freedownloadmanager"

#pragma once

#include <functional>

#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QVariantMap>

#include "compositor-socket.hpp"

class WindowPrograms : public QObject
{
    Q_OBJECT
    // App ID -> desktop entry ID.
    Q_PROPERTY(QVariantMap entryIds READ entryIds NOTIFY entryIdsChanged)

  public:
    // What /proc/PID/cgroup holds.
    using UnitReader = std::function<QByteArray(int pid)>;

    explicit WindowPrograms(QObject* parent = nullptr);
    // Reads the units with `reader` and does not ask the compositor.
    explicit WindowPrograms(UnitReader reader);

    QVariantMap entryIds() const { return ids; }

    // Learns from one window, as the compositor describes it.
    void take(const QJsonObject& window);

    // The entry a unit is named after; empty for the session's own programs,
    // which start others inside their units.
    static QString entryIdOf(const QByteArray& cgroup);

  signals:
    void entryIdsChanged();

  private:
    CompositorSocket compositor;
    UnitReader readUnit;
    QVariantMap ids;
    // The process whose window was the first of its unit. Windows of other
    // processes there are of programs it started, a game or a shell's.
    QHash<QByteArray, int> firstProcess;
};
