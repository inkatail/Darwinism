#pragma once

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>

class QTextDocument;

namespace Formats {
enum class Kind { Unknown, Plain, Rtf, Rtfd, Html, WebArchive, Odt, Docx, WordXml, Doc, Markdown, Pdf };

struct Info {
    Kind kind;
    QString name;
    QString extension;
    bool canWrite;
};

QList<Info> writable(bool richText);
QString openFilter();
Kind kindForPath(const QString &path);
bool isRich(Kind k);
QString name(Kind k);
QString extension(Kind k);

struct LoadResult {
    bool ok = false;
    bool rich = true;
    QString error;
    QString encoding;
};

LoadResult load(const QString &path, QTextDocument *doc, const QString &plainFamily, qreal plainSize,
                const QString &encoding = QString());
bool save(const QTextDocument *doc, const QString &path, Kind kind, QString *error,
          const QString &encoding = QString());

QByteArray toRtf(const QTextDocument *doc, const QString &attachmentDir = QString());
bool fromRtf(const QByteArray &rtf, QTextDocument *doc, const QString &attachmentDir = QString());

// The plain text encodings offered in Preferences: the name shown and the codec.
struct Encoding {
    QString name;
    QByteArray codec;
};
QList<Encoding> encodings();
// `encoding` is a codec; empty finds out which one the file has.
QString decode(const QByteArray &data, const QString &encoding, QString *found);

int convert(const QString &in, const QString &out);
}
