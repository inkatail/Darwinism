#include "Groups.h"

#include "FileUtil.h"
#include "Models.h"

#include <QApplication>
#include <QDate>
#include <QHash>
#include <QMimeDatabase>
#include <QMutex>

static QString words(const char *text)
{
    return QApplication::translate("Finder", text);
}

namespace {
// In the order the groups are shown.
enum KindGroup {
    Folders, Applications, Images, Pdf, Music, Movies, Presentations, Spreadsheets, Contacts, Mail, Fonts, Webpages, Source,
    Documents, OtherDocuments, Other
};

const char *const kKindNames[] = {
    QT_TRANSLATE_NOOP("Finder", "Folders"),         QT_TRANSLATE_NOOP("Finder", "Applications"),
    QT_TRANSLATE_NOOP("Finder", "Images"),          QT_TRANSLATE_NOOP("Finder", "PDF Documents"),
    QT_TRANSLATE_NOOP("Finder", "Music"),           QT_TRANSLATE_NOOP("Finder", "Movies"),
    QT_TRANSLATE_NOOP("Finder", "Presentations"),   QT_TRANSLATE_NOOP("Finder", "Spreadsheets"),
    QT_TRANSLATE_NOOP("Finder", "Contacts"),        QT_TRANSLATE_NOOP("Finder", "Mail Messages"),
    QT_TRANSLATE_NOOP("Finder", "Fonts"),           QT_TRANSLATE_NOOP("Finder", "Webpages"),
    QT_TRANSLATE_NOOP("Finder", "Source code"),     QT_TRANSLATE_NOOP("Finder", "Documents"),
    QT_TRANSLATE_NOOP("Finder", "Other Documents"), QT_TRANSLATE_NOOP("Finder", "Other"),
};

KindGroup kindOfType(const QString &name)
{
    static QHash<QString, KindGroup> known;
    static QMutex lock; // All My Files asks from its own thread
    QMutexLocker locker(&lock);
    const auto it = known.constFind(name);
    if (it != known.constEnd())
        return *it;
    const QMimeType type = QMimeDatabase().mimeTypeForName(name);
    auto starts = [&](const char *with) { return name.startsWith(QLatin1String(with)); };
    auto has = [&](const char *part) { return name.contains(QLatin1String(part)); };
    KindGroup g = Other;
    if (name == QLatin1String("application/pdf"))
        g = Pdf;
    else if (starts("image/"))
        g = Images;
    else if (starts("audio/"))
        g = Music;
    else if (starts("video/"))
        g = Movies;
    else if (starts("font/") || has("x-font"))
        g = Fonts;
    else if (has("presentation") || has("powerpoint"))
        g = Presentations;
    else if (has("spreadsheet") || has("ms-excel") || name == QLatin1String("text/csv"))
        g = Spreadsheets;
    else if (name == QLatin1String("text/vcard") || name == QLatin1String("text/x-vcard"))
        g = Contacts;
    else if (starts("message/"))
        g = Mail;
    else if (name == QLatin1String("text/html") || name == QLatin1String("application/xhtml+xml"))
        g = Source; // GroupByKind.plist: public.html
    else if (has("msword") || has("wordprocessing") || has("opendocument.text") || name == QLatin1String("application/rtf") ||
             name == QLatin1String("text/plain") || name == QLatin1String("text/rtf") || name == QLatin1String("text/markdown"))
        g = Documents;
    else if (starts("text/") || type.inherits(QStringLiteral("text/plain")))
        g = Source;
    else if (starts("application/epub") || has("document") || name == QLatin1String("application/postscript"))
        g = OtherDocuments;
    known.insert(name, g);
    return g;
}

FileGroup byDate(const QDateTime &when)
{
    if (!when.isValid())
        return {5, words("No Date")};
    const qint64 days = when.date().daysTo(QDate::currentDate());
    if (days <= 0)
        return {0, words("Today")};
    if (days == 1)
        return {1, words("Yesterday")};
    if (days <= 7)
        return {2, words("Previous 7 Days")};
    if (days <= 30)
        return {3, words("Previous 30 Days")};
    return {4, words("Earlier")};
}

FileGroup bySize(const QFileInfo &file)
{
    if (file.isDir())
        return {100, QStringLiteral("---")};
    // TSizeGroupManager: each group ends at a hundred times where it begins.
    const qint64 size = file.size();
    if (size < 100)
        return {50, words("Under %1").arg(FileUtil::sizeString(100))};
    qint64 from = 100;
    int rank = 49;
    for (; size / 100 >= from; --rank)
        from *= 100;
    return {rank, words("From %1 to %2").arg(FileUtil::sizeString(from), FileUtil::sizeString(from * 100))};
}

FileGroup byApplication(const QFileInfo &file)
{
    if (file.isDir())
        return {0, words("Folders")};
    static QHash<QString, QString> names;
    const QString type = FileUtil::mimeName(file);
    auto it = names.constFind(type);
    if (it == names.constEnd()) {
        const auto apps = FileUtil::appsFor(file.absoluteFilePath());
        it = names.insert(type, apps.isEmpty() ? QString() : apps.first().name);
    }
    return it->isEmpty() ? FileGroup{2, words("Other")} : FileGroup{1, *it};
}

FileGroup byTag(const QFileInfo &file)
{
    const QStringList tags = FileUtil::tags(file.absoluteFilePath());
    const auto &known = FileUtil::tagDefs();
    if (tags.isEmpty())
        return {int(known.size()) + 1, words("No Tags")};
    for (int i = 0; i < known.size(); ++i)
        if (tags.first().compare(known[i].name, Qt::CaseInsensitive) == 0)
            return {i, words(known[i].name.toUtf8().constData())};
    return {int(known.size()), tags.first()};
}

const QPair<GroupBy, const char *> kIds[] = {
    {GroupBy::None, "none"},         {GroupBy::Name, "name"},         {GroupBy::Kind, "kind"},
    {GroupBy::Application, "app"},   {GroupBy::LastOpened, "opened"}, {GroupBy::Added, "added"},
    {GroupBy::Modified, "modified"}, {GroupBy::Created, "created"},   {GroupBy::Size, "size"},
    {GroupBy::Tags, "tags"},
};
}

namespace Groups {
FileGroup of(const QFileInfo &file, GroupBy by)
{
    switch (by) {
    case GroupBy::None: return {};
    case GroupBy::Name: return {0, words("Name")};
    case GroupBy::Kind: {
        const KindGroup g = FileUtil::isDesktopFile(file.fileName()) ? Applications
                            : file.isDir()                           ? Folders
                                                                     : kindOfType(FileUtil::mimeName(file));
        return {int(g), words(kKindNames[g])};
    }
    case GroupBy::Application: return byApplication(file);
    case GroupBy::LastOpened: return byDate(columnDate(file, Col::LastOpened));
    case GroupBy::Added: return byDate(columnDate(file, Col::Added));
    case GroupBy::Modified: return byDate(columnDate(file, Col::Date));
    case GroupBy::Created: return byDate(columnDate(file, Col::Created));
    case GroupBy::Size: return bySize(file);
    case GroupBy::Tags: return byTag(file);
    }
    return {};
}

bool isDocument(const QFileInfo &file)
{
    return file.isFile() && !FileUtil::isDesktopFile(file.fileName()) && kindOfType(FileUtil::mimeName(file)) != Other;
}

QString id(GroupBy by)
{
    for (const auto &one : kIds)
        if (one.first == by)
            return QString::fromLatin1(one.second);
    return QStringLiteral("none");
}

GroupBy fromId(const QString &id, GroupBy fallback)
{
    for (const auto &one : kIds)
        if (id == QLatin1String(one.second))
            return one.first;
    return fallback;
}
}
