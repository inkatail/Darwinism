#include "folder-contents.hpp"

#include "file-moment.hpp"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QImageReader>
#include <QMimeDatabase>
#include <QMimeType>

#include <algorithm>
#include <optional>
#include <sys/xattr.h>

FolderContents::FolderContents(QObject* parent) : QObject(parent)
{
    connect(&watcher, &QFileSystemWatcher::directoryChanged, this, &FolderContents::look);
}

QString FolderContents::path() const
{
    return folderPath;
}

void FolderContents::setPath(const QString& path)
{
    if (path == folderPath)
    {
        return;
    }

    folderPath = path;
    emit pathChanged();
    look();
}

QString FolderContents::order() const
{
    return wantedOrder;
}

void FolderContents::setOrder(const QString& order)
{
    if (order == wantedOrder)
    {
        return;
    }

    wantedOrder = order;
    emit orderChanged();
    look();
}

bool FolderContents::details() const
{
    return wantsDetails;
}

void FolderContents::setDetails(bool wanted)
{
    if (wanted == wantsDetails)
    {
        return;
    }

    wantsDetails = wanted;
    emit detailsChanged();
    look();
}

QVariantList FolderContents::entries() const
{
    return found;
}

// By name alone: quick, and enough for an icon.
static QMimeType kind_of(const QFileInfo& file)
{
    static const QMimeDatabase kinds;
    return kinds.mimeTypeForFile(file.fileName(), QMimeDatabase::MatchExtension);
}

// A launcher's name and icon from its [Desktop Entry] group. Only executable
// files count, so a downloaded launcher does nothing until the user allows it.
struct launcher_t
{
    QString name;
    QString icon;
};

static std::optional<launcher_t> launcher_in(const QFileInfo& file)
{
    if (file.suffix() != QLatin1String("desktop") || !file.isFile() || !file.isExecutable())
    {
        return std::nullopt;
    }
    QFile entry(file.absoluteFilePath());
    if (!entry.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        return std::nullopt;
    }

    launcher_t launcher;
    bool in_entry_group = false;
    bool is_application = false;
    while (!entry.atEnd())
    {
        const QString line = QString::fromUtf8(entry.readLine()).trimmed();
        if (line.startsWith(QLatin1Char('[')))
        {
            in_entry_group = line == QLatin1String("[Desktop Entry]");
            continue;
        }
        if (!in_entry_group)
        {
            continue;
        }
        if (line.startsWith(QLatin1String("Name=")))
        {
            launcher.name = line.mid(5);
        }
        else if (line.startsWith(QLatin1String("Icon=")))
        {
            launcher.icon = line.mid(5);
        }
        else if (line == QLatin1String("Type=Application"))
        {
            is_application = true;
        }
    }
    if (!is_application || launcher.name.isEmpty())
    {
        return std::nullopt;
    }
    return launcher;
}

// The tags programs give a file, as freedesktop.org has them: an attribute
// with the names between commas.
static QString tags_of(const QFileInfo& file)
{
    char held[1024];
    const QByteArray path = QFile::encodeName(file.absoluteFilePath());
    const ssize_t size = getxattr(path.constData(), "user.xdg.tags", held, sizeof held);
    return size > 0 ? QString::fromUtf8(held, size) : QString();
}

static void sort_files(QFileInfoList& files, const QString& order)
{
    const auto by_name = [](const QFileInfo& first, const QFileInfo& second) {
        return first.fileName().localeAwareCompare(second.fileName()) < 0;
    };
    std::sort(files.begin(), files.end(), by_name);

    if (order == QLatin1String("added") || order == QLatin1String("modified") || order == QLatin1String("created") ||
        order == QLatin1String("opened"))
    {
        std::stable_sort(files.begin(), files.end(), [&](const QFileInfo& first, const QFileInfo& second) {
            return moment_for(first, order) > moment_for(second, order);
        });
    }
    else if (order == QLatin1String("kind"))
    {
        std::stable_sort(files.begin(), files.end(), [](const QFileInfo& first, const QFileInfo& second) {
            return first.suffix().localeAwareCompare(second.suffix()) < 0;
        });
    }
    else if (order == QLatin1String("size"))
    {
        // A folder's own size says nothing about what is in it.
        const auto size = [](const QFileInfo& file) { return file.isDir() ? 0 : file.size(); };
        std::stable_sort(files.begin(), files.end(),
            [&](const QFileInfo& first, const QFileInfo& second) { return size(first) > size(second); });
    }
    else if (order == QLatin1String("tags"))
    {
        QHash<QString, QString> tags;
        for (const QFileInfo& file : files)
        {
            tags.insert(file.fileName(), tags_of(file));
        }
        std::stable_sort(files.begin(), files.end(), [&](const QFileInfo& first, const QFileInfo& second) {
            const QString one = tags.value(first.fileName());
            const QString other = tags.value(second.fileName());
            // What has no tag comes last.
            return one.isEmpty() || other.isEmpty() ? !one.isEmpty() && other.isEmpty()
                                                    : one.localeAwareCompare(other) < 0;
        });
    }
}

// What a launcher is called, else the file's name.
static QString shown_name(const QFileInfo& file)
{
    const auto launcher = launcher_in(file);
    return launcher ? launcher->name : file.fileName();
}

QStringList FolderContents::namesBy(const QString& order) const
{
    QFileInfoList files = QDir(folderPath).entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot);
    sort_files(files, order);
    QStringList names;
    for (const QFileInfo& file : files)
    {
        names.append(shown_name(file));
    }
    return names;
}

void FolderContents::look()
{
    if (!watcher.directories().isEmpty())
    {
        watcher.removePaths(watcher.directories());
    }

    QFileInfoList files;
    const QDir folder(folderPath);
    if (!folderPath.isEmpty() && folder.exists())
    {
        watcher.addPath(folderPath);
        files = folder.entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot);
    }
    else if (!folderPath.isEmpty())
    {
        // It may still be made: the folder it would be in says so.
        const QString parent = QFileInfo(folderPath).absolutePath();
        if (QFileInfo(parent).isDir())
        {
            watcher.addPath(parent);
        }
    }

    sort_files(files, wantedOrder);

    QVariantList entries;
    for (const QFileInfo& file : files)
    {
        const bool is_folder = file.isDir();
        if (const auto launcher = launcher_in(file))
        {
            entries.append(QVariantMap{
                {QStringLiteral("name"), launcher->name},
                {QStringLiteral("path"), file.absoluteFilePath()},
                {QStringLiteral("icon"), launcher->icon},
                {QStringLiteral("genericIcon"), QStringLiteral("application-x-executable")},
                {QStringLiteral("isFolder"), false},
                {QStringLiteral("isLauncher"), true},
            });
            continue;
        }
        const QMimeType kind = kind_of(file);
        QVariantMap entry{
            {QStringLiteral("name"), file.fileName()},
            {QStringLiteral("path"), file.absoluteFilePath()},
            {QStringLiteral("icon"), is_folder ? QStringLiteral("folder") : kind.iconName()},
            {QStringLiteral("genericIcon"), is_folder ? QStringLiteral("folder") : kind.genericIconName()},
            {QStringLiteral("isFolder"), is_folder},
            {QStringLiteral("isLauncher"), false},
        };
        if (wantsDetails && is_folder)
        {
            entry.insert(QStringLiteral("items"),
                int(QDir(file.absoluteFilePath()).entryList(QDir::AllEntries | QDir::NoDotAndDotDot).size()));
        }
        else if (wantsDetails)
        {
            entry.insert(QStringLiteral("bytes"), file.size());
            if (kind.name().startsWith(QLatin1String("image/")))
            {
                const QSize picture = QImageReader(file.absoluteFilePath()).size();
                if (picture.isValid())
                {
                    entry.insert(QStringLiteral("pictureWidth"), picture.width());
                    entry.insert(QStringLiteral("pictureHeight"), picture.height());
                }
            }
        }
        entries.append(entry);
    }

    found = entries;
    emit entriesChanged();
}
