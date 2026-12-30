#include "file-kind.hpp"

#include "file-moment.hpp"

#include <QFileInfo>
#include <QMimeDatabase>
#include <QMimeType>

#include <algorithm>
#include <initializer_list>

namespace
{
// The first kind a type is, or inherits from, decides; so the narrow ones
// (a script is also plain text) come before the wide ones.
struct Group
{
    const char* name;
    // Whole type names, or beginnings ending with "/" or "-".
    std::initializer_list<const char*> types;
};
const Group groups[] = {
    {"pdf", {"application/pdf"}},
    {"presentations",
        {"application/vnd.ms-powerpoint", "application/vnd.openxmlformats-officedocument.presentationml.",
            "application/vnd.oasis.opendocument.presentation", "application/vnd.apple.keynote"}},
    {"spreadsheets",
        {"application/vnd.ms-excel", "application/vnd.openxmlformats-officedocument.spreadsheetml.",
            "application/vnd.oasis.opendocument.spreadsheet", "application/vnd.apple.numbers", "text/csv"}},
    {"mail", {"message/rfc822", "application/mbox"}},
    {"contacts", {"text/vcard"}},
    {"events", {"text/calendar"}},
    {"bookmarks", {"application/x-mswinurl", "application/x-webloc"}},
    {"fonts", {"font/", "application/x-font-"}},
    {"images", {"image/"}},
    {"music", {"audio/"}},
    {"movies", {"video/"}},
    {"source",
        {"text/html", "application/xhtml+xml", "application/x-shellscript", "application/javascript",
            "text/javascript", "application/xml", "text/x-", "application/x-executable", "application/x-sharedlib",
            "application/x-object", "application/x-java", "application/java-archive",
            "application/vnd.microsoft.portable-executable"}},
    {"other", {"application/json", "text/x-log"}},
    {"documents",
        {"text/", "application/rtf", "application/msword", "application/vnd.ms-word",
            "application/vnd.openxmlformats-officedocument.wordprocessingml.",
            "application/vnd.oasis.opendocument.text", "application/vnd.apple.pages", "application/epub+zip",
            "application/postscript"}},
};

bool is_of(const QString& type, const Group& group)
{
    return std::any_of(group.types.begin(), group.types.end(), [&type](const char* wanted) {
        const QLatin1StringView name(wanted);
        const bool beginning = name.endsWith(QLatin1Char('/')) || name.endsWith(QLatin1Char('-')) ||
                               name.endsWith(QLatin1Char('.'));
        return beginning ? type.startsWith(name) : type == name;
    });
}

const QMimeDatabase& kinds()
{
    static const QMimeDatabase database;
    return database;
}

QMimeType kind_of(const QString& path)
{
    // By name alone: quick, and enough for an icon or a heading.
    return kinds().mimeTypeForFile(QFileInfo(path).fileName(), QMimeDatabase::MatchExtension);
}
} // namespace

FileKind::FileKind(QObject* parent) : QObject(parent) {}

QString FileKind::groupOf(const QString& path) const
{
    if (path.endsWith(QLatin1Char('/')))
    {
        return QStringLiteral("folders");
    }
    const QMimeType kind = kind_of(path);
    // A log is plain text whose own type says better what it is.
    if (kind.name() == QLatin1String("text/x-log"))
    {
        return QStringLiteral("other");
    }
    for (const QString& type : QStringList(kind.name()) + kind.allAncestors())
    {
        for (const Group& group : groups)
        {
            if (is_of(type, group))
            {
                return QString::fromLatin1(group.name);
            }
        }
    }
    return QStringLiteral("other");
}

QVariantMap FileKind::iconsFor(const QString& path) const
{
    const QMimeType kind = kind_of(path);

    return QVariantMap{
        {QStringLiteral("icon"), kind.iconName()},
        {QStringLiteral("genericIcon"), kind.genericIconName()},
    };
}

bool FileKind::isFolder(const QString& path) const
{
    return QFileInfo(path).isDir();
}

double FileKind::momentOf(const QString& path, const QString& order) const
{
    const QFileInfo file(path);
    if (!file.exists())
    {
        return 0;
    }
    return static_cast<double>(moment_for(file, order).toMSecsSinceEpoch());
}
