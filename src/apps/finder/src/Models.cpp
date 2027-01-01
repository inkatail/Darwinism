#include "Models.h"

#include "FileOps.h"
#include "FileUtil.h"
#include "FolderReader.h"
#include "Versions.h"

#include <QApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QFileSystemModel>
#include <QMimeData>
#include <QPointer>
#include <QProcess>
#include <QSettings>
#include <QThreadPool>
#include <QStack>
#include <QStandardPaths>
#include <QUrl>
#include <QXmlStreamReader>

#include <algorithm>
#include <limits>
#include <numeric>
#include <vector>

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#include <QAbstractFileIconProvider>
using IconProviderBase = QAbstractFileIconProvider;
#else
#include <QFileIconProvider>
using IconProviderBase = QFileIconProvider;
#endif

namespace {
class NullIconProvider : public IconProviderBase {
public:
    QIcon icon(IconType) const override { return QIcon(); }
    QIcon icon(const QFileInfo &) const override { return QIcon(); }
    QString type(const QFileInfo &fi) const override { return fi.isDir() ? QStringLiteral("Folder") : QStringLiteral("File"); }
};
}

static QString headerTitle(int section)
{
    switch (section) {
    case Col::Name: return QApplication::translate("Finder", "Name");
    case Col::Size: return QApplication::translate("Finder", "Size");
    case Col::Kind: return QApplication::translate("Finder", "Kind");
    case Col::Date: return QApplication::translate("Finder", "Date Modified");
    case Col::Created: return QApplication::translate("Finder", "Date Created");
    case Col::LastOpened: return QApplication::translate("Finder", "Date Last Opened");
    case Col::Added: return QApplication::translate("Finder", "Date Added");
    case Col::Tags: return QApplication::translate("Finder", "Tags");
    case Col::Version: return QApplication::translate("Finder", "Version");
    case Col::Comments: return QApplication::translate("Finder", "Comments");
    }
    return QString();
}

QString columnTitle(int column)
{
    return headerTitle(column);
}

QString columnKey(int column, const QString &scope)
{
    static const char *const names[Col::Count] = {"Name", "Size", "Kind", "Date", "Created", "LastOpened", "Added", "Tags", "Version",
                                                    "Comments"};
    return (scope.isEmpty() ? QStringLiteral("View") : scope) + QStringLiteral("/Show%1Column").arg(QLatin1String(names[column]));
}

bool columnShown(int column, const QString &scope)
{
    // All My Files, the one place with columns of its own, starts with these.
    const bool usual = scope.isEmpty() ? column <= Col::Date : column == Col::Kind || column == Col::LastOpened;
    return column == Col::Name || QSettings().value(columnKey(column, scope), usual).toBool();
}

static QVariant initialOrder(int section)
{
    return int(sortsDescending(section) ? Qt::DescendingOrder : Qt::AscendingOrder);
}

QDateTime columnDate(const QFileInfo &file, int column)
{
    switch (column) {
    case Col::Created: return file.birthTime();
    case Col::LastOpened: return file.lastRead();
    // Linux keeps no such date: this one changes as a file is moved to a
    // folder, though also with its permissions.
    case Col::Added: return file.metadataChangeTime();
    default: return file.lastModified();
    }
}

namespace {
// The file system model with room for Finder's other columns.
class WideFileSystemModel : public QFileSystemModel {
public:
    using QFileSystemModel::QFileSystemModel;
    int columnCount(const QModelIndex &parent) const override { return parent.column() > 0 ? 0 : int(Col::Count); }
};
}

FolderSizes &FolderSizes::instance()
{
    static FolderSizes *f = new FolderSizes;
    return *f;
}

FolderSizes::FolderSizes()
    : m_pool(new QThreadPool(this))
{
    m_pool->setMaxThreadCount(2);
    m_clock.start();
}

qint64 FolderSizes::known(const QString &dir) const
{
    return m_cache.value(dir).bytes;
}

void FolderSizes::markStale()
{
    for (Entry &e : m_cache)
        e.at = -1000000;
}

void FolderSizes::clear()
{
    m_generation.fetchAndAddRelaxed(1);
    m_cache.clear();
    m_pending.clear();
}

qint64 FolderSizes::size(const QString &dir)
{
    const auto it = m_cache.constFind(dir);
    const bool have = it != m_cache.constEnd();
    if ((have && m_clock.elapsed() - it->at < 60000) || m_pending.contains(dir))
        return have ? it->bytes : -1;
    m_pending.insert(dir);
    const int generation = m_generation.loadRelaxed();
    QPointer<FolderSizes> self(this);
    m_pool->start([this, self, dir, generation] {
        static const QStringList skip = {QStringLiteral("/proc"), QStringLiteral("/sys"), QStringLiteral("/dev"),
                                         QStringLiteral("/run")};
        qint64 total = 0;
        QStack<QString> dirs;
        dirs.push(dir);
        while (!dirs.isEmpty() && self && m_generation.loadRelaxed() == generation) {
            FolderReader reader(dirs.pop(), FolderReader::WithHidden);
            while (reader.next()) {
                if (reader.isLink())
                    continue;
                if (!reader.isFolder())
                    total += reader.size();
                else if (const QString p = reader.path(); !skip.contains(p))
                    dirs.push(p);
            }
        }
        if (!self || m_generation.loadRelaxed() != generation)
            return;
        QMetaObject::invokeMethod(self, [self, dir, total, generation] {
            if (!self || self->m_generation.loadRelaxed() != generation)
                return;
            self->m_pending.remove(dir);
            Entry &e = self->m_cache[dir];
            const bool changed = e.bytes != total;
            e.bytes = total;
            e.at = self->m_clock.elapsed();
            if (changed)
                emit self->ready(dir);
        }, Qt::QueuedConnection);
    });
    return have ? it->bytes : -1;
}

static qint64 sortSize(const QFileInfo &fi)
{
    if (!fi.isDir())
        return fi.size();
    return FileUtil::prefs().calculateSizes ? FolderSizes::instance().known(fi.absoluteFilePath()) : -1;
}

QVariant fileCellData(const QFileInfo &fi, int column, int role, const QStringList &tags)
{
    if (role == Roles::IsDir)
        return fi.isDir();
    if (role == Roles::Tags)
        return tags;
    if (role == Roles::Path)
        return fi.absoluteFilePath();
    if (role == Roles::Date)
        return columnDate(fi, column);
    if (role == Roles::Hidden)
        return fi.fileName().startsWith(QLatin1Char('.')) || FileUtil::isListedHidden(fi.absoluteFilePath());
    switch (column) {
    case Col::Name:
        if (role == Qt::DisplayRole)
            return FileUtil::displayName(fi);
        if (role == Qt::EditRole)
            return !FileUtil::prefs().showExtensions && FileUtil::hidesExtension(fi) ? fi.completeBaseName() : fi.fileName();
        if (role == Qt::DecorationRole)
            return FileUtil::icon(fi);
        break;
    case Col::Size:
        if (role == Qt::DisplayRole) {
            if (!fi.isDir())
                return FileUtil::sizeString(fi.size());
            if (!FileUtil::prefs().calculateSizes || fi.isSymLink())
                return QStringLiteral("--");
            const qint64 bytes = FolderSizes::instance().size(fi.absoluteFilePath());
            return bytes < 0 ? QStringLiteral("--") : FileUtil::sizeString(bytes);
        }
        if (role == Qt::TextAlignmentRole)
            return int(Qt::AlignRight | Qt::AlignVCenter);
        break;
    case Col::Kind:
        if (role == Qt::DisplayRole)
            return FileUtil::kind(fi);
        break;
    case Col::Date:
    case Col::Created:
    case Col::LastOpened:
    case Col::Added:
        if (role == Qt::DisplayRole)
            return FileUtil::dateString(columnDate(fi, column));
        break;
    case Col::Tags:
        if (role == Qt::DisplayRole)
            return FileUtil::tags(fi.absoluteFilePath()).join(QStringLiteral(", "));
        break;
    case Col::Version:
        if (role == Qt::DisplayRole) {
            const QString version = Versions::instance().of(fi.absoluteFilePath());
            return version.isEmpty() ? QStringLiteral("--") : version;
        }
        break;
    case Col::Comments:
        if (role == Qt::DisplayRole)
            return FileUtil::comment(fi.absoluteFilePath()).simplified();
        break;
    }
    return QVariant();
}

SortKey::SortKey(const QFileInfo &file, int column)
    : folder(file.isDir())
    , name(FileUtil::displayName(file))
{
    switch (column) {
    case Col::Size:
        number = sortSize(file);
        break;
    case Col::Kind:
        text = FileUtil::kind(file);
        break;
    case Col::Date:
    case Col::Created:
    case Col::LastOpened:
    case Col::Added: {
        const QDateTime date = columnDate(file, column);
        number = date.isValid() ? date.toMSecsSinceEpoch() : std::numeric_limits<qint64>::min();
        break;
    }
    case Col::Tags:
        number = Groups::of(file, GroupBy::Tags).rank;
        break;
    case Col::Version:
        text = Versions::instance().of(file.absoluteFilePath());
        break;
    case Col::Comments:
        text = FileUtil::comment(file.absoluteFilePath());
        break;
    }
}

int SortKey::compare(const SortKey &other, const QCollator &collator) const
{
    if (number != other.number)
        return number < other.number ? -1 : 1;
    const int k = text == other.text ? 0 : collator.compare(text, other.text);
    return k != 0 ? k : collator.compare(name, other.name);
}

FinderModel::FinderModel(QObject *parent)
    : QSortFilterProxyModel(parent)
    , m_fs(new WideFileSystemModel(this))
{
    static NullIconProvider provider;
    m_fs->setIconProvider(&provider);
    m_fs->setReadOnly(false);
    m_fs->setOption(QFileSystemModel::DontUseCustomDirectoryIcons, true);
    m_fs->setResolveSymlinks(false);
    setShowHidden(false);
    m_collator.setNumericMode(true);
    m_collator.setCaseSensitivity(Qt::CaseInsensitive);
    // Before the sorting itself hears of the change.
    connect(m_fs, &QAbstractItemModel::dataChanged, this, [this](const QModelIndex &first, const QModelIndex &last) {
        for (int row = first.row(); row <= last.row() && !m_keys.empty(); ++row)
            m_keys.erase(first.sibling(row, 0).internalPointer());
    });
    connect(m_fs, &QAbstractItemModel::rowsAboutToBeRemoved, this, [this] { m_keys.clear(); });
    connect(m_fs, &QAbstractItemModel::modelReset, this, [this] { m_keys.clear(); });
    setSourceModel(m_fs);
    setDynamicSortFilter(true);
    setRecursiveFilteringEnabled(false);
    connect(m_fs, &QFileSystemModel::directoryLoaded, this, [this] {
        m_tags.clear();
        m_groups.clear();
    });
    connect(&Versions::instance(), &Versions::ready, this, [this](const QString &dir) {
        const QModelIndex at = indexForPath(dir);
        if (at.isValid() && rowCount(at) > 0)
            emit dataChanged(index(0, Col::Version, at), index(rowCount(at) - 1, Col::Version, at), {Qt::DisplayRole});
        if (sortColumn() == Col::Version && !m_resort.isActive())
            m_resort.start();
    });
    m_resort.setSingleShot(true);
    m_resort.setInterval(400);
    connect(&m_resort, &QTimer::timeout, this, &FinderModel::resort);
    connect(&FolderSizes::instance(), &FolderSizes::ready, this, [this](const QString &dir) {
        const QModelIndex i = indexForPath(dir);
        if (!i.isValid())
            return;
        const QModelIndex cell = i.sibling(i.row(), Col::Size);
        emit dataChanged(cell, cell, {Qt::DisplayRole});
        if (sortColumn() == Col::Size && !m_resort.isActive())
            m_resort.start();
    });
}

void FinderModel::setShowHidden(bool show)
{
    const bool changed = m_showHidden != show;
    m_showHidden = show;
    QDir::Filters f = QDir::AllEntries | QDir::NoDotAndDotDot | QDir::AllDirs | QDir::Hidden;
    if (show)
        f |= QDir::System;
    m_fs->setFilter(f);
    if (changed)
        invalidateFilter();
}

static bool hasHiddenPart(const QString &path)
{
    if (path.isEmpty())
        return false;
    if (path.contains(QLatin1String("/.")))
        return true;
    QString cur = QDir::cleanPath(path);
    while (cur.size() > 1) {
        if (FileUtil::isListedHidden(cur))
            return true;
        const int slash = cur.lastIndexOf(QLatin1Char('/'));
        if (slash <= 0)
            break;
        cur.truncate(slash);
    }
    return false;
}

void FinderModel::setOpenPath(const QString &path)
{
    const QString clean = QDir::cleanPath(path);
    if (clean == m_openPath)
        return;
    const bool refilter = hasHiddenPart(clean) || hasHiddenPart(m_openPath);
    m_openPath = clean;
    if (refilter && !m_showHidden)
        invalidateFilter();
}

void FinderModel::resort()
{
    m_keys.clear();
    invalidate();
}

void FinderModel::refreshTags()
{
    m_tags.clear();
    if (m_groupBy == GroupBy::Tags)
        m_groups.clear();
    if (m_groupBy == GroupBy::Tags || sortColumn() == Col::Tags)
        resort();
    emit dataChanged(index(0, 0), index(rowCount() - 1, 0), {Roles::Tags});
}

void FinderModel::setGroupBy(GroupBy by)
{
    if (by == m_groupBy)
        return;
    m_groupBy = by;
    m_groups.clear();
    resort();
}

const FileGroup &FinderModel::group(const QFileInfo &file) const
{
    const QString path = file.absoluteFilePath();
    auto it = m_groups.constFind(path);
    if (it == m_groups.constEnd())
        it = m_groups.insert(path, Groups::of(file, m_groupBy));
    return *it;
}

QModelIndex FinderModel::indexForPath(const QString &path) const
{
    return mapFromSource(m_fs->index(path));
}

QString FinderModel::path(const QModelIndex &index) const
{
    return m_fs->filePath(mapToSource(index));
}

QFileInfo FinderModel::info(const QModelIndex &index) const
{
    return m_fs->fileInfo(mapToSource(index));
}

QVariant FinderModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid())
        return QVariant();
    switch (role) {
    case Roles::Heading: {
        if (m_groupBy == GroupBy::None)
            return QString();
        const QString title = group(info(index)).title;
        return index.row() > 0 && group(info(index.sibling(index.row() - 1, 0))).title == title ? QString() : title;
    }
    case Qt::DisplayRole:
    case Qt::EditRole:
    case Qt::DecorationRole:
    case Qt::TextAlignmentRole:
    case Roles::IsDir:
    case Roles::Date:
    case Roles::Hidden:
    case Roles::Tags: {
        const QFileInfo fi = info(index);
        QStringList t;
        if (role == Roles::Tags) {
            const QString p = fi.absoluteFilePath();
            auto it = m_tags.constFind(p);
            if (it == m_tags.constEnd())
                it = m_tags.insert(p, FileUtil::tags(p));
            t = *it;
        }
        return fileCellData(fi, index.column(), role, t);
    }
    default:
        return QSortFilterProxyModel::data(index, role);
    }
}

bool FinderModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
    const QFileInfo fi = info(index);
    if (role != Qt::EditRole || !index.isValid() || value.toString().trimmed().isEmpty())
        return QSortFilterProxyModel::setData(index, value, role);
    const QString name = FileUtil::typedName(fi, value.toString());
    if (!FileOps::renameChangesExtension(fi, name))
        return QSortFilterProxyModel::setData(index, name, role);
    // The name field is still closing: ask once it is gone.
    const QPersistentModelIndex at(index);
    QTimer::singleShot(0, this, [this, at, fi, name] {
        const QString chosen = FileOps::askAboutExtension(QApplication::activeWindow(), fi, name);
        if (at.isValid() && chosen != fi.fileName())
            QSortFilterProxyModel::setData(at, chosen, Qt::EditRole);
    });
    return false;
}

QVariant FinderModel::headerData(int section, Qt::Orientation o, int role) const
{
    if (o == Qt::Horizontal && role == Qt::DisplayRole)
        return headerTitle(section);
    if (o == Qt::Horizontal && role == Qt::InitialSortOrderRole)
        return initialOrder(section);
    return QSortFilterProxyModel::headerData(section, o, role);
}

bool FinderModel::hasChildren(const QModelIndex &parent) const
{
    return m_fs->hasChildren(mapToSource(parent));
}

const FinderModel::Key &FinderModel::key(const QModelIndex &source) const
{
    if (m_keysColumn != source.column()) {
        m_keys.clear();
        m_keysColumn = source.column();
    }
    const void *item = source.internalPointer();
    const auto known = m_keys.find(item);
    if (known != m_keys.end())
        return known->second;
    const QFileInfo file = m_fs->fileInfo(source);
    return m_keys.emplace(item, Key{SortKey(file, source.column()), m_groupBy == GroupBy::None ? FileGroup() : group(file)})
        .first->second;
}

bool FinderModel::lessThan(const QModelIndex &left, const QModelIndex &right) const
{
    const Key &a = key(left), &b = key(right);
    if (m_groupBy != GroupBy::None) {
        const int k = a.group.rank != b.group.rank ? a.group.rank - b.group.rank : m_collator.compare(a.group.title, b.group.title);
        if (k != 0)
            return (sortOrder() == Qt::AscendingOrder) == (k < 0);
    }
    if (FileUtil::prefs().foldersFirst && a.file.folder != b.file.folder)
        return (sortOrder() == Qt::AscendingOrder) == a.file.folder;
    return a.file.compare(b.file, m_collator) < 0;
}

bool FinderModel::filterAcceptsRow(int row, const QModelIndex &parent) const
{
    const QModelIndex child = m_fs->index(row, 0, parent);
    const QString name = m_fs->fileName(child);
    if (name == QLatin1String(".hidden"))
        return false;
    if (!m_showHidden) {
        const bool dotted = name.startsWith(QLatin1Char('.'));
        if (dotted || FileUtil::hiddenNames(m_fs->filePath(parent)).contains(name)) {
            const QString childPath = m_fs->filePath(child);
            return !m_openPath.isEmpty() && (m_openPath == childPath || m_openPath.startsWith(childPath + QLatin1Char('/')));
        }
    }
    if (!FileUtil::isDesktopFile(name))
        return true;
    if (!m_fs->filePath(parent).endsWith(QLatin1String("/applications")))
        return true;
    if (name == QLatin1String("darwinism-macintosh-hd.desktop"))
        return m_showHidden;
    const FileUtil::DesktopEntry e = FileUtil::desktopEntry(m_fs->filePath(child));
    return m_showHidden || (e.valid && !e.noDisplay);
}

ResultsModel::ResultsModel(QObject *parent)
    : QAbstractTableModel(parent)
{
    m_collator.setNumericMode(true);
    m_collator.setCaseSensitivity(Qt::CaseInsensitive);
    connect(&FolderSizes::instance(), &FolderSizes::ready, this, [this](const QString &dir) {
        for (int r = 0; r < m_rows.size(); ++r)
            if (path(r) == dir) {
                const QModelIndex cell = index(r, Col::Size);
                emit dataChanged(cell, cell, {Qt::DisplayRole});
            }
    });
    connect(&Versions::instance(), &Versions::ready, this, [this] {
        if (!m_rows.isEmpty())
            emit dataChanged(index(0, Col::Version), index(m_rows.size() - 1, Col::Version), {Qt::DisplayRole});
    });
}

void ResultsModel::clear()
{
    beginResetModel();
    m_rows.clear();
    m_headings = 0;
    endResetModel();
}

void ResultsModel::append(const QStringList &paths)
{
    if (paths.isEmpty())
        return;
    beginInsertRows(QModelIndex(), m_rows.size(), m_rows.size() + paths.size() - 1);
    for (const QString &p : paths) {
        const QFileInfo file(p);
        m_rows.append({file, Groups::of(file, m_groupBy), QString()});
    }
    endInsertRows();
    // New files have to go under their own headings.
    if (m_groupBy != GroupBy::None)
        sort(m_sortColumn, m_order);
}

void ResultsModel::setGroupBy(GroupBy by)
{
    if (by == m_groupBy)
        return;
    m_groupBy = by;
    for (Row &row : m_rows)
        row.group = Groups::of(row.file, by);
    sort(m_sortColumn, m_order);
}

void ResultsModel::removeHeadings()
{
    for (int r = m_rows.size() - 1; r >= 0 && m_headings > 0; --r) {
        if (!isHeading(r))
            continue;
        beginRemoveRows(QModelIndex(), r, r);
        m_rows.removeAt(r);
        --m_headings;
        endRemoveRows();
    }
}

void ResultsModel::insertHeadings()
{
    QString last;
    for (int r = 0; r < m_rows.size(); ++r) {
        const QString title = m_rows[r].group.title;
        if (title == last)
            continue;
        last = title;
        beginInsertRows(QModelIndex(), r, r);
        m_rows.insert(r, {QFileInfo(), FileGroup(), title});
        ++m_headings;
        endInsertRows();
        ++r;
    }
}

void ResultsModel::sync(const QStringList &paths)
{
    const QSet<QString> want(paths.begin(), paths.end());
    QSet<QString> have;
    for (int r = m_rows.size() - 1; r >= 0; --r) {
        if (isHeading(r))
            continue;
        const QString p = path(r);
        if (want.contains(p)) {
            m_rows[r].file.refresh();
            m_rows[r].group = Groups::of(m_rows[r].file, m_groupBy);
            have.insert(p);
            continue;
        }
        beginRemoveRows(QModelIndex(), r, r);
        m_rows.removeAt(r);
        endRemoveRows();
    }
    if (!m_rows.isEmpty())
        emit dataChanged(index(0, 0), index(m_rows.size() - 1, Col::Count - 1));
    QStringList added;
    for (const QString &p : paths)
        if (!have.contains(p))
            added << p;
    append(added);
    // Also when nothing was added: a group may have lost its last file.
    if (m_groupBy != GroupBy::None ? added.isEmpty() : m_sortColumn >= 0 && !added.isEmpty())
        sort(m_sortColumn, m_order);
}

void ResultsModel::refreshTags()
{
    if (!m_rows.isEmpty())
        emit dataChanged(index(0, 0), index(m_rows.size() - 1, Col::Count - 1));
    if (m_groupBy != GroupBy::Tags)
        return;
    for (Row &row : m_rows)
        if (row.heading.isEmpty())
            row.group = Groups::of(row.file, m_groupBy);
    sort(m_sortColumn, m_order);
}

QStringList ResultsModel::paths() const
{
    QStringList out;
    for (int r = 0; r < m_rows.size(); ++r)
        if (!isHeading(r))
            out << path(r);
    return out;
}

int ResultsModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

int ResultsModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : Col::Count;
}

QVariant ResultsModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_rows.size())
        return QVariant();
    if (isHeading(index.row())) {
        if (role == Roles::IsGroup)
            return true;
        return role == Qt::DisplayRole && index.column() == Col::Name ? QVariant(m_rows[index.row()].heading) : QVariant();
    }
    const QFileInfo &fi = m_rows.at(index.row()).file;
    return fileCellData(fi, index.column(), role,
                        role == Roles::Tags ? FileUtil::tags(fi.absoluteFilePath()) : QStringList());
}

QVariant ResultsModel::headerData(int section, Qt::Orientation o, int role) const
{
    if (o == Qt::Horizontal && role == Qt::DisplayRole)
        return headerTitle(section);
    if (o == Qt::Horizontal && role == Qt::InitialSortOrderRole)
        return initialOrder(section);
    return QVariant();
}

Qt::ItemFlags ResultsModel::flags(const QModelIndex &index) const
{
    if (!index.isValid() || isHeading(index.row()))
        return Qt::NoItemFlags;
    const Qt::ItemFlags always = Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsDragEnabled | Qt::ItemNeverHasChildren;
    return rename && index.column() == Col::Name ? always | Qt::ItemIsEditable : always;
}

bool ResultsModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
    if (role != Qt::EditRole || !index.isValid() || isHeading(index.row()) || !rename)
        return false;
    const QString before = path(index.row());
    const QString name = FileUtil::typedName(m_rows[index.row()].file, value.toString());
    if (name.isEmpty() || name == m_rows[index.row()].file.fileName())
        return false;
    // The name field is still closing: ask about the extension once it is gone.
    const QPersistentModelIndex at(index);
    QTimer::singleShot(0, this, [this, at, before, name] {
        const QFileInfo file(before);
        const QString chosen = FileOps::renameChangesExtension(file, name)
                                   ? FileOps::askAboutExtension(QApplication::activeWindow(), file, name)
                                   : name;
        if (chosen == file.fileName() || !rename(before, chosen) || !at.isValid())
            return;
        m_rows[at.row()].file = QFileInfo(file.absoluteDir().filePath(chosen));
        emit dataChanged(at.sibling(at.row(), 0), at.sibling(at.row(), Col::Count - 1));
    });
    return false;
}

void ResultsModel::sort(int column, Qt::SortOrder order)
{
    m_sortColumn = column;
    m_order = order;
    removeHeadings();
    emit layoutAboutToBeChanged();
    const QModelIndexList before = persistentIndexList();
    QStringList beforePaths;
    for (const QModelIndex &i : before)
        beforePaths << path(i.row());
    const int by = column < 0 ? int(Col::Name) : column;
    std::vector<SortKey> keys;
    keys.reserve(size_t(m_rows.size()));
    for (const Row &row : std::as_const(m_rows))
        keys.emplace_back(row.file, by);
    std::vector<int> places(keys.size());
    std::iota(places.begin(), places.end(), 0);
    std::stable_sort(places.begin(), places.end(), [&](int x, int y) {
        const FileGroup &gx = m_rows.at(x).group, &gy = m_rows.at(y).group;
        if (gx.rank != gy.rank)
            return gx.rank < gy.rank;
        if (gx.title != gy.title)
            return m_collator.compare(gx.title, gy.title) < 0;
        const SortKey &a = keys[size_t(x)], &b = keys[size_t(y)];
        if (FileUtil::prefs().foldersFirst && a.folder != b.folder)
            return a.folder;
        if (column < 0)
            return false;
        const int k = a.compare(b, m_collator);
        return order == Qt::AscendingOrder ? k < 0 : k > 0;
    });
    QVector<Row> sorted;
    sorted.reserve(m_rows.size());
    for (const int place : places)
        sorted.append(m_rows.at(place));
    m_rows = sorted;
    QHash<QString, int> rowOf;
    for (int i = 0; i < m_rows.size(); ++i)
        rowOf.insert(path(i), i);
    QModelIndexList after;
    for (int i = 0; i < before.size(); ++i)
        after << index(rowOf.value(beforePaths[i], 0), before[i].column());
    changePersistentIndexList(before, after);
    emit layoutChanged();
    if (m_groupBy != GroupBy::None)
        insertHeadings();
}

QStringList ResultsModel::mimeTypes() const
{
    return {QStringLiteral("text/uri-list")};
}

QMimeData *ResultsModel::mimeData(const QModelIndexList &indexes) const
{
    QList<QUrl> urls;
    for (const QModelIndex &i : indexes)
        if (i.column() == 0)
            urls << QUrl::fromLocalFile(path(i.row()));
    auto *md = new QMimeData;
    md->setUrls(urls);
    return md;
}

SearchJob::SearchJob(const QStringList &roots, const QString &query, Kind kind, bool includeHidden, QObject *parent)
    : QThread(parent)
    , m_roots(roots)
    , m_query(query)
    , m_kind(kind)
    , m_hidden(includeHidden)
{
}

SearchJob::SearchJob(const QString &root, Match match, bool includeHidden, QObject *parent)
    : QThread(parent)
    , m_roots(root)
    , m_match(std::move(match))
    , m_kind(ByName)
    , m_hidden(includeHidden)
{
}

static const int kMostFound = 4000;

void SearchJob::run()
{
    if (!m_match && m_kind == AllMyFiles)
        return allMyFiles();
    static const QStringList skip = {QStringLiteral("/proc"), QStringLiteral("/sys"), QStringLiteral("/dev"),
                                     QStringLiteral("/run"), QStringLiteral("/snap")};
    int total = 0;
    QStringList batch;
    QSet<QString> seen;
    QElapsedTimer flush;
    flush.start();
    QStack<QString> dirs;
    for (const QString &root : std::as_const(m_roots))
        dirs.push(root);
    while (!dirs.isEmpty() && !m_cancel.loadRelaxed() && total < kMostFound) {
        FolderReader reader(dirs.pop(), m_hidden ? FolderReader::WithHidden : FolderReader::WithoutHidden);
        while (!m_cancel.loadRelaxed() && reader.next()) {
            const QString p = reader.path();
            if (reader.isFolder() && !skip.contains(p) && !m_roots.contains(p))
                dirs.push(p);
            bool match;
            if (m_match)
                match = m_match(p, QFileInfo(p));
            else if (m_kind == ByName)
                match = reader.name().contains(m_query, Qt::CaseInsensitive) ||
                        (FileUtil::isDesktopFile(p) && FileUtil::desktopEntry(p).name.contains(m_query, Qt::CaseInsensitive));
            else
                match = FileUtil::tags(p).contains(m_query, Qt::CaseInsensitive);
            if (match && (!m_filter || m_filter(p, QFileInfo(p)))) {
                batch << p;
                seen.insert(p);
                if (++total >= kMostFound) {
                    m_full.storeRelaxed(1);
                    break;
                }
            }
            if (!batch.isEmpty() && (batch.size() >= 200 || flush.elapsed() > 150)) {
                emit found(batch);
                batch.clear();
                flush.restart();
            }
        }
    }
    if (!batch.isEmpty() && !m_cancel.loadRelaxed())
        emit found(batch);
    if (!m_match && m_kind == ByName && m_query.size() > 1 && total < kMostFound)
        contents(seen, kMostFound - total);
}

// The files whose text has the words: from the desktop's index of files if it
// has one, else read there and then (darwinism-search-contents, which the
// panel's search uses too).
void SearchJob::contents(const QSet<QString> &found, int room)
{
    const QString program = QStandardPaths::findExecutable(QStringLiteral("darwinism-search-contents"));
    if (program.isEmpty() || m_cancel.loadRelaxed())
        return;
    QProcess reader;
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("DARWINISM_SEARCH_LIMIT"), QStringLiteral("500"));
    reader.setProcessEnvironment(environment);
    reader.start(program, QStringList{m_query} + m_roots, QIODevice::ReadOnly);
    if (!reader.waitForStarted())
        return;
    QStringList batch;
    while (!m_cancel.loadRelaxed() && (reader.state() != QProcess::NotRunning || reader.canReadLine())) {
        if (!reader.canReadLine()) {
            reader.waitForReadyRead(100);
            if (!batch.isEmpty()) {
                emit this->found(batch);
                batch.clear();
            }
            continue;
        }
        const QString p = QString::fromUtf8(reader.readLine()).trimmed();
        const QFileInfo fi(p);
        if (p.isEmpty() || found.contains(p) || batch.contains(p) || !fi.exists() || (!m_hidden && hasHiddenPart(p)) ||
            (m_filter && !m_filter(p, fi)))
            continue;
        batch << p;
        if (--room <= 0)
            break;
    }
    if (reader.state() != QProcess::NotRunning) {
        reader.terminate();
        reader.waitForFinished(1000);
    }
    if (!batch.isEmpty() && !m_cancel.loadRelaxed())
        emit this->found(batch);
}

void SearchJob::allMyFiles()
{
    QVector<QPair<QDateTime, QString>> files;
    for (const QString &root : std::as_const(m_roots)) {
        QStack<QString> dirs;
        dirs.push(root);
        while (!dirs.isEmpty() && !m_cancel.loadRelaxed()) {
            FolderReader reader(dirs.pop(), FolderReader::WithoutHidden);
            while (!m_cancel.loadRelaxed() && reader.next()) {
                if (reader.isLink())
                    continue;
                const QString p = reader.path();
                if (reader.isFolder())
                    dirs.push(p);
                else if (const QFileInfo fi(p); Groups::isDocument(fi))
                    files.append({fi.lastRead(), p});
            }
        }
    }
    if (m_cancel.loadRelaxed())
        return;
    std::sort(files.begin(), files.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
    QStringList paths;
    for (const auto &file : std::as_const(files)) {
        if (paths.size() >= kMostFound) {
            m_full.storeRelaxed(1);
            break;
        }
        paths << file.second;
    }
    if (!paths.isEmpty())
        emit found(paths);
}

QStringList recentFiles(int limit)
{
    QFile f(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) +
            QStringLiteral("/recently-used.xbel"));
    if (!f.open(QIODevice::ReadOnly))
        return {};
    struct Entry {
        QString path;
        QDateTime when;
    };
    QVector<Entry> entries;
    QXmlStreamReader xml(&f);
    while (!xml.atEnd()) {
        if (xml.readNext() != QXmlStreamReader::StartElement || xml.name() != QLatin1String("bookmark"))
            continue;
        const QXmlStreamAttributes a = xml.attributes();
        const QUrl url(a.value(QLatin1String("href")).toString());
        if (!url.isLocalFile())
            continue;
        const QString p = url.toLocalFile();
        if (!QFileInfo::exists(p) || QFileInfo(p).isDir())
            continue;
        QString stamp = a.value(QLatin1String("visited")).toString();
        if (stamp.isEmpty())
            stamp = a.value(QLatin1String("modified")).toString();
        entries.append({p, QDateTime::fromString(stamp, Qt::ISODate)});
    }
    std::sort(entries.begin(), entries.end(), [](const Entry &a, const Entry &b) { return a.when > b.when; });
    QStringList out;
    for (const Entry &e : entries) {
        if (!out.contains(e.path))
            out << e.path;
        if (out.size() >= limit)
            break;
    }
    return out;
}
