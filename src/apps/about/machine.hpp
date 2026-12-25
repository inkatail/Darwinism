// What this machine is made of, as short lines a person can read: its
// processor, memory, graphics, model, the disk it started from, and the
// system that runs on it.
//
// Hardware and system facts are read from files any user may read (/proc,
// /sys, udev's notes, /etc/os-release); nothing needs root or starts a program.
// The copyright year alone comes from the current date.
// A fact that cannot be found out is an empty text, and the window then
// leaves its row out.

#pragma once

#include <QObject>
#include <QString>
#include <QVariantMap>

class Machine : public QObject
{
    Q_OBJECT

  public:
    // One fact by its name: "processor", "memory", "graphics", "computer",
    // "startup_disk", "serial_number", "software", "os_name", "os_version",
    // "kernel", "host_name", "copyright_year". Empty for an unknown name or a fact
    // that was not found.
    Q_INVOKABLE QString fact(const QString& name) const;
    Q_INVOKABLE QVariantMap storageStats() const;
    Q_INVOKABLE QVariantMap memoryStats() const;

    QString processor() const;
    QString memory() const;
    QString graphics() const;
    QString computer() const;
    QString startupDisk() const;
    QString serialNumber() const;
    QString software() const;
    QString osName() const;
    QString osVersion() const;
    QString kernel() const;
    QString hostName() const;
};
