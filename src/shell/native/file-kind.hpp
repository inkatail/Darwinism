// Icon names for a file known only by its path, and the moment a folder's
// date orders sort it by.

#pragma once

#include <QObject>
#include <QVariantMap>

class FileKind : public QObject
{
    Q_OBJECT

  public:
    explicit FileKind(QObject* parent = nullptr);

    // { icon, genericIcon }, e.g. "text-plain" and "text-x-generic".
    Q_INVOKABLE QVariantMap iconsFor(const QString& path) const;
    // What the search files it under, by name alone: "documents", "folders"
    // (a path ending with "/"), "presentations", "spreadsheets", "pdf",
    // "mail", "contacts", "events", "images", "bookmarks", "music",
    // "movies", "fonts", "source" or "other".
    Q_INVOKABLE QString groupOf(const QString& path) const;
    // False for a path that does not exist.
    Q_INVOKABLE bool isFolder(const QString& path) const;
    // When the file was "added", "modified" or "created" (file-moment.hpp),
    // in milliseconds since 1970; 0 for a path that does not exist.
    Q_INVOKABLE double momentOf(const QString& path, const QString& order) const;
};
