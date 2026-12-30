// Reads and watches recently used local documents from recently-used.xbel
// for the Apple menu's Recent Items submenu.

#pragma once

#include <QFileSystemWatcher>
#include <QObject>
#include <QVariantList>

class RecentItems : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList documents READ documents NOTIFY documentsChanged)

  public:
    explicit RecentItems(QObject* parent = nullptr);

    QVariantList documents() const;
    Q_INVOKABLE void clearDocuments();
    // The newest documents one program has used, by any of the names it may be
    // listed under (its name, desktop entry ID or command), newest first.
    Q_INVOKABLE QVariantList documentsOf(const QStringList& programs) const;

  signals:
    void documentsChanged();

  private:
    void watchTargets();
    void reload();

    QString xbelPath;
    // Everything listed, newest first, with the programs of each.
    struct Used
    {
        QVariantMap document;
        QStringList programs;
    };
    QList<Used> used;
    QVariantList recentDocs;
    QFileSystemWatcher watcher;
};
