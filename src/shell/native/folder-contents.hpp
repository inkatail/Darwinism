// A folder's contents, kept current. Each entry is { name, path, icon,
// genericIcon, isFolder, isLauncher }; an executable .desktop file shows its
// program's name and icon. With `details` also { bytes } of a file, { items }
// in a folder and { pictureWidth, pictureHeight }. Hidden files are left out.

#pragma once

#include <QFileSystemWatcher>
#include <QObject>
#include <QVariantList>

class FolderContents : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString path READ path WRITE setPath NOTIFY pathChanged)
    // "name", "kind", "tags" (A to Z), "added", "modified", "created", "opened"
    // (newest first) or "size" (largest first); anything else counts as "name".
    Q_PROPERTY(QString order READ order WRITE setOrder NOTIFY orderChanged)
    Q_PROPERTY(bool details READ details WRITE setDetails NOTIFY detailsChanged)
    Q_PROPERTY(QVariantList entries READ entries NOTIFY entriesChanged)

  public:
    explicit FolderContents(QObject* parent = nullptr);

    QString path() const;
    void setPath(const QString& path);
    QString order() const;
    void setOrder(const QString& order);
    bool details() const;
    void setDetails(bool wanted);
    QVariantList entries() const;

    // The entries' names in another order, without changing the listing's own.
    Q_INVOKABLE QStringList namesBy(const QString& order) const;

  signals:
    void pathChanged();
    void orderChanged();
    void detailsChanged();
    void entriesChanged();

  private:
    void look();

    QString folderPath;
    QString wantedOrder = QStringLiteral("name");
    bool wantsDetails = false;
    QVariantList found;
    QFileSystemWatcher watcher;
};
