#include "RecentDocuments.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QLockFile>
#include <QMimeDatabase>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>

namespace RecentDocuments {
namespace {

// The text is changed in place, so whatever other programs keep in the list stays.

const QRegularExpression &bookmarks()
{
    static const QRegularExpression e(QStringLiteral("[ \\t]*<bookmark\\s[^>]*>.*?</bookmark>[ \\t]*\\n?"),
                                      QRegularExpression::DotMatchesEverythingOption);
    return e;
}

QRegularExpression applicationOf(const QString &program)
{
    return QRegularExpression(
        QStringLiteral("[ \\t]*<bookmark:application\\s[^>]*\\bname=\"%1\"[^>]*/>[ \\t]*\\n?")
            .arg(QRegularExpression::escape(program.toHtmlEscaped())));
}

QString emptyList()
{
    return QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                          "<xbel version=\"1.0\"\n"
                          "      xmlns:bookmark=\"http://www.freedesktop.org/standards/desktop-bookmarks\"\n"
                          "      xmlns:mime=\"http://www.freedesktop.org/standards/shared-mime-info\"\n>\n"
                          "</xbel>\n");
}

QString programName()
{
    const QString name = QGuiApplication::desktopFileName();
    return name.isEmpty() ? QCoreApplication::applicationName() : name;
}

template<typename Change>
void rewrite(Change change)
{
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    if (folder.isEmpty() || !QDir().mkpath(folder))
        return;
    const QString path = folder + QStringLiteral("/recently-used.xbel");
    QLockFile lock(path + QStringLiteral(".lock"));
    if (!lock.tryLock(500))
        return;
    QByteArray list;
    if (QFile f(path); f.open(QIODevice::ReadOnly))
        list = f.readAll();
    else if (f.exists())
        return;
    const QByteArray now = change(list);
    if (now == list)
        return;
    QSaveFile out(path);
    if (out.open(QIODevice::WriteOnly) && out.write(now) == now.size())
        out.commit();
}
}

QByteArray added(const QByteArray &list, const QString &path, const QString &program, const QString &now)
{
    QString text = QString::fromUtf8(list);
    // None yet, or the short form of an empty one. Anything else that does not
    // end as a list does is not ours to replace.
    static const QRegularExpression empty(QStringLiteral("^(\\s*<\\?xml[^>]*>)?\\s*(<xbel[^>]*/>)?\\s*$"));
    if (empty.match(text).hasMatch())
        text = emptyList();
    else if (!text.contains(QLatin1String("</xbel>")))
        return list;
    const QString href = QString::fromLatin1(QUrl::fromLocalFile(path).toEncoded()).toHtmlEscaped();
    const QString application =
        QStringLiteral("          <bookmark:application name=\"%1\" exec=\"%1 %u\" modified=\"%2\" count=\"1\"/>\n")
            .arg(program.toHtmlEscaped(), now);

    auto each = bookmarks().globalMatch(text);
    while (each.hasNext()) {
        const auto match = each.next();
        QString mark = match.captured();
        if (!mark.contains(QStringLiteral("href=\"%1\"").arg(href)))
            continue;
        mark.remove(applicationOf(program));
        const int at = mark.indexOf(QLatin1String("</bookmark:applications>"));
        if (at < 0)
            break; // Written some other way: replaced as a whole below.
        const int line = mark.lastIndexOf(QLatin1Char('\n'), at) + 1;
        mark.insert(mark.mid(line, at - line).trimmed().isEmpty() ? line : at, application);
        const int head = mark.indexOf(QLatin1Char('>'));
        QString opening = mark.left(head);
        static const QRegularExpression stamps(QStringLiteral("\\s(modified|visited)=\"[^\"]*\""));
        opening.remove(stamps);
        mark = opening + QStringLiteral(" modified=\"%1\" visited=\"%1\"").arg(now) + mark.mid(head);
        // The newest is last, as other programs keep it.
        text.remove(match.capturedStart(), match.capturedLength());
        text.insert(text.lastIndexOf(QLatin1String("</xbel>")), mark.endsWith(QLatin1Char('\n')) ? mark : mark + QLatin1Char('\n'));
        return text.toUtf8();
    }

    const QString kind = QMimeDatabase().mimeTypeForFile(path).name();
    text.insert(text.lastIndexOf(QLatin1String("</xbel>")),
                QStringLiteral("  <bookmark href=\"%1\" added=\"%2\" modified=\"%2\" visited=\"%2\">\n"
                               "    <info>\n"
                               "      <metadata owner=\"http://freedesktop.org\">\n"
                               "        <mime:mime-type type=\"%3\"/>\n"
                               "        <bookmark:applications>\n").arg(href, now, kind)
                    + application
                    + QStringLiteral("        </bookmark:applications>\n"
                                     "      </metadata>\n"
                                     "    </info>\n"
                                     "  </bookmark>\n"));
    return text.toUtf8();
}

QByteArray cleared(const QByteArray &list, const QString &program)
{
    const QString text = QString::fromUtf8(list);
    const QRegularExpression ours = applicationOf(program);
    QString result;
    int from = 0;
    auto each = bookmarks().globalMatch(text);
    while (each.hasNext()) {
        const auto match = each.next();
        result += text.mid(from, match.capturedStart() - from);
        from = match.capturedEnd();
        QString mark = match.captured();
        const bool wasOurs = mark.contains(ours);
        mark.remove(ours);
        if (!wasOurs || mark.contains(QLatin1String("<bookmark:application ")))
            result += mark;
    }
    result += text.mid(from);
    return result.toUtf8();
}

void add(const QString &path)
{
    if (path.isEmpty() || !QFileInfo::exists(path))
        return;
    const QString now = QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyy-MM-ddTHH:mm:ss.zzz000Z"));
    rewrite([&](const QByteArray &list) { return added(list, QFileInfo(path).absoluteFilePath(), programName(), now); });
}

void clear()
{
    rewrite([](const QByteArray &list) { return cleared(list, programName()); });
}
}
