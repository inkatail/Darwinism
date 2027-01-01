#include "PathParts.h"

#include <QDir>
#include <QFileInfo>
#include <QStorageInfo>

QString mountedDiskOf(const QString &path, const QStringList &mounts)
{
    const QString clean = QDir::cleanPath(path);
    QString disk;
    for (const QString &mount : mounts) {
        const bool forTheUser = mount.startsWith(QLatin1String("/run/media/")) || mount.startsWith(QLatin1String("/media/"))
            || mount.startsWith(QLatin1String("/mnt/")) || mount == QLatin1String("/mnt");
        if (forTheUser && (clean == mount || clean.startsWith(mount + QLatin1Char('/'))) && mount.size() > disk.size())
            disk = mount;
    }
    return disk;
}

QList<PathPart> pathParts(const QString &path, const QStringList &mounts)
{
    QList<PathPart> parts;
    if (!QDir::isAbsolutePath(path))
        return parts;
    const QString mounted = mountedDiskOf(path, mounts);
    const QString top = mounted.isEmpty() ? QStringLiteral("/") : mounted;
    for (QString part = QDir::cleanPath(path);; part = QFileInfo(part).path()) {
        const bool disk = part == top;
        parts << PathPart{disk ? PathPart::Disk : PathPart::Item, part};
        if (disk)
            break;
    }
    parts << PathPart{PathPart::Computer, QStringLiteral("/")};
    return parts;
}

QList<PathPart> pathParts(const QString &path)
{
    QStringList mounts;
    for (const QStorageInfo &volume : QStorageInfo::mountedVolumes())
        mounts << volume.rootPath();
    return pathParts(path, mounts);
}
