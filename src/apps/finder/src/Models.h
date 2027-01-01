#pragma once

#include "Groups.h"

#include <QAbstractTableModel>
#include <QAtomicInt>
#include <QCollator>
#include <QElapsedTimer>
#include <QHash>
#include <QSet>
#include <QTimer>
#include <QFileInfo>
#include <QSortFilterProxyModel>
#include <QThread>

#include <functional>
#include <unordered_map>

class QFileSystemModel;

namespace Roles {
constexpr int Path = Qt::UserRole + 1;
constexpr int IsDir = Qt::UserRole + 50;
constexpr int Tags = Qt::UserRole + 51;
constexpr int Date = Qt::UserRole + 52;
constexpr int Hidden = Qt::UserRole + 53;
// The heading above a file that is the first of its group (FinderModel).
constexpr int Heading = Qt::UserRole + 55;
// The heading of a group rather than a file (ResultsModel).
constexpr int IsGroup = Qt::UserRole + 54;
}

namespace Col {
enum { Name = 0, Size = 1, Kind = 2, Date = 3, Created = 4, LastOpened = 5, Added = 6, Tags = 7, Version = 8, Comments = 9, Count = 10 };
}

inline bool isDateColumn(int column)
{
    return column >= Col::Date && column <= Col::Added;
}
// Dates and sizes are sorted from the latest and the largest.
inline bool sortsDescending(int column)
{
    return column == Col::Size || isDateColumn(column);
}
QDateTime columnDate(const QFileInfo &file, int column);
// The setting that shows a column in list view, and whether it does.
// Some places have columns of their own: `scope` is their settings' key.
QString columnKey(int column, const QString &scope = QString());
bool columnShown(int column, const QString &scope = QString());
// What Finder's menus and View Options offer, in their order.
QString columnTitle(int column);

class FolderSizes : public QObject {
    Q_OBJECT
public:
    static FolderSizes &instance();
    qint64 size(const QString &dir);
    qint64 known(const QString &dir) const;
    void clear();
    void markStale();

signals:
    void ready(const QString &dir);

private:
    FolderSizes();
    struct Entry {
        qint64 bytes = -1;
        qint64 at = 0;
    };
    QHash<QString, Entry> m_cache;
    QSet<QString> m_pending;
    QAtomicInt m_generation{0};
    class QThreadPool *m_pool;
    QElapsedTimer m_clock;
};

QVariant fileCellData(const QFileInfo &fi, int column, int role, const QStringList &tags);

// What a file is sorted by, found out once rather than at every comparison.
struct SortKey {
    SortKey(const QFileInfo &file, int column);
    bool folder;
    qint64 number = 0; // size or date, or the place of its tag
    QString text;      // kind, version or comment
    QString name;
    // Less than 0, 0 or more than 0, as a sort says it.
    int compare(const SortKey &other, const QCollator &collator) const;
};

class FinderModel : public QSortFilterProxyModel {
    Q_OBJECT
public:
    explicit FinderModel(QObject *parent = nullptr);

    QFileSystemModel *fs() const { return m_fs; }
    QModelIndex indexForPath(const QString &path) const;
    QString path(const QModelIndex &index) const;
    QFileInfo info(const QModelIndex &index) const;

    void setShowHidden(bool show);
    void setOpenPath(const QString &path);
    void refilter() { invalidateFilter(); }
    // Sorts again, by what the files are now.
    void resort();
    bool showHidden() const { return m_showHidden; }
    void refreshTags();
    // Column view's groups: files are in their order, and the first of each
    // has its heading as Roles::Heading.
    void setGroupBy(GroupBy by);

    QVariant data(const QModelIndex &index, int role) const override;
    QVariant headerData(int section, Qt::Orientation o, int role) const override;
    bool hasChildren(const QModelIndex &parent = QModelIndex()) const override;
    bool setData(const QModelIndex &index, const QVariant &value, int role = Qt::EditRole) override;

protected:
    bool lessThan(const QModelIndex &left, const QModelIndex &right) const override;
    bool filterAcceptsRow(int row, const QModelIndex &parent) const override;

private:
    QFileSystemModel *m_fs;
    QCollator m_collator;
    bool m_showHidden = false;
    QString m_openPath;
    const FileGroup &group(const QFileInfo &file) const;
    mutable QHash<QString, QStringList> m_tags;
    mutable QHash<QString, FileGroup> m_groups;
    // By the item of the file system's model, which keeps its place in memory.
    struct Key {
        SortKey file;
        FileGroup group;
    };
    const Key &key(const QModelIndex &source) const;
    mutable std::unordered_map<const void *, Key> m_keys;
    mutable int m_keysColumn = -1;
    GroupBy m_groupBy = GroupBy::None;
    QTimer m_resort;
};

class ResultsModel : public QAbstractTableModel {
    Q_OBJECT
public:
    explicit ResultsModel(QObject *parent = nullptr);

    void clear();
    void append(const QStringList &paths);
    void sync(const QStringList &paths);
    QStringList paths() const;
    QString path(int row) const { return isHeading(row) ? QString() : m_rows.value(row).file.absoluteFilePath(); }
    // Files only; rowCount() counts the headings of groups too.
    int fileCount() const { return m_rows.size() - m_headings; }
    bool isHeading(int row) const { return row >= 0 && row < m_rows.size() && !m_rows[row].heading.isEmpty(); }
    void setGroupBy(GroupBy by);
    GroupBy groupBy() const { return m_groupBy; }
    // Gives the file a new name; false leaves the old one shown.
    std::function<bool(const QString &path, const QString &name)> rename;
    void refreshTags();

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QVariant headerData(int section, Qt::Orientation o, int role) const override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;
    bool setData(const QModelIndex &index, const QVariant &value, int role = Qt::EditRole) override;
    void sort(int column, Qt::SortOrder order) override;
    QStringList mimeTypes() const override;
    QMimeData *mimeData(const QModelIndexList &indexes) const override;
    Qt::DropActions supportedDragActions() const override { return Qt::CopyAction | Qt::MoveAction | Qt::LinkAction; }

private:
    struct Row {
        QFileInfo file;
        FileGroup group;
        QString heading;
    };
    void removeHeadings();
    void insertHeadings();

    QVector<Row> m_rows;
    int m_headings = 0;
    GroupBy m_groupBy = GroupBy::None;
    QCollator m_collator;
    int m_sortColumn = -1;
    Qt::SortOrder m_order = Qt::AscendingOrder;
};

class SearchJob : public QThread {
    Q_OBJECT
public:
    // AllMyFiles: the documents opened last. ByName looks into files too.
    enum Kind { ByName, ByTag, AllMyFiles };
    SearchJob(const QStringList &roots, const QString &query, Kind kind, bool includeHidden, QObject *parent = nullptr);
    using Match = std::function<bool(const QString &path, const QFileInfo &fi)>;
    SearchJob(const QString &root, Match match, bool includeHidden, QObject *parent = nullptr);
    void cancel() { m_cancel.storeRelaxed(1); }
    // Only files that fit this too.
    void setFilter(Match filter) { m_filter = std::move(filter); }
    // Stopped with more to find.
    bool reachedLimit() const { return m_full.loadRelaxed() != 0; }

signals:
    void found(const QStringList &paths);

protected:
    void run() override;

private:
    void allMyFiles();
    void contents(const QSet<QString> &found, int room);

    QStringList m_roots;
    QString m_query;
    Match m_match, m_filter;
    QAtomicInt m_full{0};
    Kind m_kind;
    bool m_hidden;
    QAtomicInt m_cancel{0};
};

QStringList recentFiles(int limit = 400);
