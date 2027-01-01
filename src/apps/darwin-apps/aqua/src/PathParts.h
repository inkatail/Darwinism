#pragma once
// What the menu of a window's title lists: a file, the folders it is in, its
// disk and the computer.

#include <QList>
#include <QString>
#include <QStringList>

struct PathPart {
    enum Kind { Item, Disk, Computer };
    Kind kind;
    QString path;
};

// The disk other than the system's that `path` is on: the longest of `mounts`
// it is in, where disks are mounted for the user. Empty on the system's disk.
QString mountedDiskOf(const QString &path, const QStringList &mounts);

// From the file itself up to the computer. A mounted disk stands right below
// the computer, without the folders it is mounted in.
QList<PathPart> pathParts(const QString &path, const QStringList &mounts);
QList<PathPart> pathParts(const QString &path);
