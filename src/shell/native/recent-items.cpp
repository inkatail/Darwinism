#include "recent-items.hpp"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMimeDatabase>
#include <QMimeType>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
#include <QUrl>
#include <QXmlStreamReader>

#include <algorithm>

namespace
{
// As many as the original lists.
constexpr int LONGEST_LIST = 10;

/** What a program may be known by: the name it gave, and its command's. */
QStringList programNames(const QXmlStreamAttributes& application)
{
    QString command = application.value(QLatin1String("exec")).toString().trimmed();
    command.remove(QLatin1Char('\''));
    command = command.section(QLatin1Char(' '), 0, 0).section(QLatin1Char('/'), -1);
    return {application.value(QLatin1String("name")).toString().toLower(), command.toLower()};
}
}

RecentItems::RecentItems(QObject* parent) : QObject(parent)
{
    const QString dataHome = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    if (!dataHome.isEmpty())
    {
        xbelPath = dataHome + QStringLiteral("/recently-used.xbel");
    }

    connect(&watcher, &QFileSystemWatcher::fileChanged, this, [this]() {
        watchTargets();
        reload();
    });
    connect(&watcher, &QFileSystemWatcher::directoryChanged, this, [this]() {
        watchTargets();
        reload();
    });

    watchTargets();
    reload();
}

QVariantList RecentItems::documents() const
{
    return recentDocs;
}

QVariantList RecentItems::documentsOf(const QStringList& programs) const
{
    QVariantList result;
    for (const Used& one : used)
    {
        const bool theirs = std::any_of(programs.cbegin(), programs.cend(), [&one](const QString& program) {
            return !program.isEmpty() && one.programs.contains(program.toLower());
        });
        if (theirs && !one.document.value(QStringLiteral("isFolder")).toBool())
        {
            result.append(one.document);
            if (result.size() >= LONGEST_LIST)
            {
                break;
            }
        }
    }
    return result;
}

void RecentItems::watchTargets()
{
    if (xbelPath.isEmpty())
    {
        return;
    }
    const QString dirPath = QFileInfo(xbelPath).absolutePath();
    if (QFileInfo::exists(dirPath) && !watcher.directories().contains(dirPath))
    {
        watcher.addPath(dirPath);
    }
    if (QFileInfo::exists(xbelPath) && !watcher.files().contains(xbelPath))
    {
        watcher.addPath(xbelPath);
    }
}

void RecentItems::reload()
{
    struct Bookmark
    {
        QString path;
        QString name;
        QDateTime when;
        QStringList programs;
    };

    QFile file(xbelPath);
    QList<Bookmark> items;
    if (!xbelPath.isEmpty() && file.open(QIODevice::ReadOnly))
    {
        QXmlStreamReader xml(&file);
        bool inBookmark = false;
        while (!xml.atEnd())
        {
            const bool starts = xml.readNext() == QXmlStreamReader::StartElement;
            if (starts && xml.name() == QLatin1String("application") && inBookmark)
            {
                items.last().programs += programNames(xml.attributes());
            }
            if (starts && xml.name() == QLatin1String("bookmark"))
            {
                inBookmark = false;
                const QXmlStreamAttributes attrs = xml.attributes();
                const QUrl url(attrs.value(QLatin1String("href")).toString());
                if (!url.isLocalFile())
                {
                    continue;
                }
                const QString local = url.toLocalFile();
                if (local.contains(QLatin1String("/Trash/")) || !QFileInfo::exists(local))
                {
                    continue;
                }
                QString stamp = attrs.value(QLatin1String("modified")).toString();
                if (stamp.isEmpty())
                {
                    stamp = attrs.value(QLatin1String("visited")).toString();
                }
                if (stamp.isEmpty())
                {
                    stamp = attrs.value(QLatin1String("added")).toString();
                }
                const QDateTime parsed = QDateTime::fromString(stamp, Qt::ISODateWithMs);
                items.append({local, QFileInfo(local).fileName(), parsed.isValid() ? parsed : QDateTime::fromMSecsSinceEpoch(0), {}});
                inBookmark = true;
            }
        }
    }

    std::sort(items.begin(), items.end(), [](const Bookmark& a, const Bookmark& b) { return a.when > b.when; });

    static const QMimeDatabase mimeDb;
    QVariantList result;
    QList<Used> nowUsed;
    QSet<QString> seen;
    for (const Bookmark& item : items)
    {
        if (seen.contains(item.path))
        {
            continue;
        }
        seen.insert(item.path);
        const QFileInfo info(item.path);
        const bool isFolder = info.isDir();
        const QMimeType kind = mimeDb.mimeTypeForFile(info.fileName(), QMimeDatabase::MatchExtension);
        const QVariantMap document{
            {QStringLiteral("name"), item.name.isEmpty() ? item.path : item.name},
            {QStringLiteral("path"), item.path},
            {QStringLiteral("icon"), isFolder ? QStringLiteral("folder") : kind.iconName()},
            {QStringLiteral("genericIcon"), isFolder ? QStringLiteral("folder") : kind.genericIconName()},
            {QStringLiteral("isFolder"), isFolder},
        };
        nowUsed.append({document, item.programs});
        if (result.size() < LONGEST_LIST)
        {
            result.append(document);
        }
    }

    const bool sameUse = std::equal(nowUsed.cbegin(), nowUsed.cend(), used.cbegin(), used.cend(),
        [](const Used& one, const Used& other) {
        return one.document == other.document && one.programs == other.programs;
    });
    used = nowUsed;
    if (result != recentDocs || !sameUse)
    {
        recentDocs = result;
        emit documentsChanged();
    }
}

void RecentItems::clearDocuments()
{
    if (xbelPath.isEmpty())
    {
        return;
    }
    const QString dirPath = QFileInfo(xbelPath).absolutePath();
    QDir().mkpath(dirPath);

    QSaveFile out(xbelPath);
    if (out.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        out.write("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                  "<xbel version=\"1.0\"\n"
                  "      xmlns:bookmark=\"http://www.freedesktop.org/standards/desktop-bookmarks\"\n"
                  "      xmlns:mime=\"http://www.freedesktop.org/standards/shared-mime-info\"/>\n");
        out.commit();
    }
    used.clear();
    recentDocs.clear();
    emit documentsChanged();
}
