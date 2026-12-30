#include "Sidebar.h"

#include "Alert.h"
#include "FileOps.h"
#include "FileUtil.h"
#include "OptionMenu.h"
#include "Panels.h"
#include "Dialogs.h"
#include "Glyphs.h"
#include "Servers.h"
#include "SmartFolders.h"
#include "TagActions.h"
#include "Theme.h"
#include "Views.h"
#include "Volumes.h"

#include <QApplication>
#include <QContextMenuEvent>
#include <QDir>
#include <QDrag>
#include <QDragMoveEvent>
#include <QLineEdit>
#include <QMenu>
#include <QMimeData>
#include <QPainter>
#include <QPointer>
#include <QProcess>
#include <QRegularExpression>
#include <QSettings>
#include <QScrollBar>
#include <QStandardItemModel>
#include <QStandardPaths>
#include <QStyledItemDelegate>
#include <QSysInfo>
#include <QUrl>

#include <unistd.h>

namespace {
QString key(const QModelIndex &i)
{
    const QString path = i.data(Sidebar::PathRole).toString();
    return QString::number(i.data(Sidebar::KindRole).toInt()) + QLatin1Char(':') +
           (path.isEmpty() ? i.data(Sidebar::DeviceRole).toString() : path);
}

bool usesMavericksSidebar()
{
    return !Theme::snowLeopard() && !Theme::mojave() && !Theme::mountainLion();
}

Glyph::Id volumeGlyph(const Volume &v)
{
    const bool mavericks = usesMavericksSidebar();
    if (v.phone)
        return Glyph::SbPhone;
    if ((mavericks && v.optical) || !v.image.isEmpty())
        return Glyph::SbDiskImage;
    if (v.removable || (!mavericks && v.optical))
        return Glyph::SbRemovable;
    return Glyph::SbDrive;
}

class SidebarDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    // "Hide" or "Show" at a heading's right end, while the pointer is over it
    // (NSOutlineView's NSOutlineViewShowHideButtonKey: bold 11, to the right).
    static void paintButton(QPainter *p, const QStyleOptionViewItem &opt, const QModelIndex &index)
    {
        const auto *bar = qobject_cast<const Sidebar *>(opt.widget);
        const FinderColors &c = Theme::c();
        if (!bar || c.snowLeopard || !bar->headerHovered(index))
            return;
        const bool collapsed = bar->isCollapsed(index.data(Sidebar::SectionRole).toString());
        const QString text = collapsed ? QApplication::translate("Finder", "Show") : QApplication::translate("Finder", "Hide");
        const QRect box = bar->headerButton(index);
        p->setFont(Theme::font(11, true));
        if (!c.dark) {
            p->setPen(QColor(255, 255, 255, 140));
            p->drawText(box.translated(0, 1), Qt::AlignRight | Qt::AlignVCenter, text);
        }
        p->setPen(c.sidebarHeader);
        p->drawText(box, Qt::AlignRight | Qt::AlignVCenter, text);
    }

    QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &index) const override
    {
        if (index.data(Sidebar::KindRole).toInt() == Sidebar::Header)
            return QSize(100, index.data(Sidebar::FirstRole).toBool() ? 20 : 28);
        if (usesMavericksSidebar())
            return QSize(100, Sidebar::rowHeight());
        return QSize(100, Theme::snowLeopard() && Sidebar::iconSize() <= 18 ? 20
                     : Sidebar::iconSize() + (Theme::mojave() ? 8 : 6));
    }

    void paint(QPainter *p, const QStyleOptionViewItem &opt, const QModelIndex &index) const override
    {
        const FinderColors &c = Theme::c();
        const QRect r = opt.rect;
        const int kind = index.data(Sidebar::KindRole).toInt();
        p->save();
        if (kind == Sidebar::Header) {
            p->setFont(Theme::font(11, true));
            QRect tr(9, r.bottom() - 16, r.width() - 18, 16);
            if (c.snowLeopard) {
                p->setRenderHint(QPainter::Antialiasing, true);
                p->setPen(Qt::NoPen);
                p->setBrush(c.sidebarHeader);
                const QPointF t(12.5, tr.center().y() + 1);
                const auto *bar = qobject_cast<const Sidebar *>(opt.widget);
                if (bar && bar->isCollapsed(index.data(Sidebar::SectionRole).toString()))
                    p->drawPolygon(QPolygonF({t + QPointF(-2.5, -3.5), t + QPointF(2.5, 0), t + QPointF(-2.5, 3.5)}));
                else
                    p->drawPolygon(QPolygonF({t + QPointF(-3.5, -2.5), t + QPointF(3.5, -2.5), t + QPointF(0, 2.5)}));
                tr.setLeft(20);
            }
            if (!c.dark) {
                p->setPen(QColor(255, 255, 255, 140));
                p->drawText(tr.translated(0, 1), Qt::AlignLeft | Qt::AlignVCenter, index.data().toString());
            }
            p->setPen(c.sidebarHeader);
            p->drawText(tr, Qt::AlignLeft | Qt::AlignVCenter, index.data().toString());
            paintButton(p, opt, index);
            p->restore();
            return;
        }

        const bool sel = opt.state & QStyle::State_Selected;
        const bool active = opt.widget && opt.widget->window()->isActiveWindow();
        if (sel) {
            QLinearGradient g(0, r.top() + 1, 0, r.bottom());
            g.setColorAt(0, active ? c.selTop : c.selInactiveTop);
            g.setColorAt(1, active ? c.selBottom : c.selInactiveBottom);
            p->fillRect(r, g);
            p->fillRect(QRect(r.x(), r.top(), r.width(), 1), active ? c.selLineTop : c.selInactiveLineTop);
            p->fillRect(QRect(r.x(), r.bottom(), r.width(), 1), active ? c.selLineBottom : c.selInactiveLineBottom);
            const QColor high = active ? c.selHigh : c.selInactiveHigh;
            if (high.isValid())
                p->fillRect(QRect(r.x(), r.top() + 1, r.width(), 1), high);
        } else if (opt.widget && opt.widget->property("finderDropTarget").toString() == key(index)) {
            p->setRenderHint(QPainter::Antialiasing, true);
            p->setPen(QPen(c.listSel, 2));
            p->setBrush(QColor(c.listSel.red(), c.listSel.green(), c.listSel.blue(), 40));
            p->drawRoundedRect(QRectF(r).adjusted(2, 1, -2, -1), 4, 4);
        }

        const int is = Sidebar::iconSize();
        const int gs = c.snowLeopard ? qMin(is, 16) : is;
        const QRectF glyphBox(c.snowLeopard ? 21 : 18, r.y() + (r.height() - gs) / 2.0, gs, gs);
        if (kind == Sidebar::Tag) {
            const QString tag = index.data(Sidebar::PathRole).toString();
            const QPointF centre = glyphBox.center() + QPointF(0, 0.5);
            const qreal radius = 5.5 * is / 16.0;
            if (tag == QLatin1String(Sidebar::AllTagsToken)) {
                Glyph::tagDot(*p, centre + QPointF(radius * 0.35, 0), radius, QColor(0, 0, 0, 0));
                Glyph::tagDot(*p, centre - QPointF(radius * 0.35, 0), radius, QColor(0xd6, 0xd6, 0xd6));
            } else {
                Glyph::tagDot(*p, centre, radius, FileUtil::tagColor(tag));
            }
        } else if (c.snowLeopard) {
            Sidebar::colourIcon(index).paint(p, glyphBox.toRect(), Qt::AlignCenter, QIcon::Normal);
        } else {
            const auto g = Glyph::Id(index.data(Sidebar::GlyphRole).toInt());
            if (sel)
                Glyph::paintSidebar(*p, g, glyphBox, Qt::white, QColor(0, 0, 0, 60));
            else
                Glyph::paintSidebar(*p, g, glyphBox, c.sidebarIcon, c.sidebarEmboss);
        }

        const bool eject = index.data(Sidebar::EjectRole).toBool();
        const int tx = c.snowLeopard ? 21 + gs + 5 : 18 + is + 6;
        const int ejectReserve = usesMavericksSidebar() ? 30 : 28;
        const QRect tr(tx, r.y(), r.width() - tx - (eject ? ejectReserve : 6), r.height());
        const int px = usesMavericksSidebar() ? (is <= 16 ? 11 : 13)
                     : c.snowLeopard ? (is <= 18 ? 12 : qRound(13 + (is - 18) / 3.0))
                     : qRound(is <= 16 ? 11 + (is - 16) * 0.5 : 13 + (is - 18) / 3.0);
        p->setFont(Theme::font(px, sel));
        const QString text = p->fontMetrics().elidedText(index.data().toString(), Qt::ElideMiddle, tr.width());
        if (sel) {
            p->setPen(QColor(0, 0, 0, 70));
            p->drawText(tr.translated(0, 1), Qt::AlignLeft | Qt::AlignVCenter, text);
        }
        p->setPen(sel ? c.sidebarSelText : c.sidebarText);
        p->drawText(tr, Qt::AlignLeft | Qt::AlignVCenter, text);
        if (eject) {
            const bool mavericksEject = usesMavericksSidebar();
            const qreal size = mavericksEject ? 18 : 16;
            const qreal x = mavericksEject ? r.right() - 28 : r.right() - 25;
            Glyph::paintSidebar(*p, Glyph::Eject, QRectF(x, r.y() + (r.height() - size) / 2.0, size, size),
                                sel ? Qt::white : c.sidebarIcon, c.sidebarEmboss);
        }
        p->restore();
    }
};

Glyph::Id glyphFor(const QString &path)
{
    if (path == QLatin1String(Sidebar::RecentsToken))
        return Glyph::SbRecents;
    if (path == QLatin1String(Sidebar::AirDropToken))
        return Glyph::SbAirDrop;
    if (path.endsWith(QLatin1String(".savedSearch")))
        return Glyph::SbSmartFolder;
    if (path == QDir::homePath())
        return Glyph::SbHome;
    if (path == FileUtil::applicationsPath())
        return Glyph::SbApplications;
    if (path == FileUtil::trashFilesPath())
        return Glyph::SbTrash;
    const struct {
        QStandardPaths::StandardLocation loc;
        Glyph::Id glyph;
    } map[] = {{QStandardPaths::DesktopLocation, Glyph::SbDesktop},
               {QStandardPaths::DocumentsLocation, Glyph::SbDocuments},
               {QStandardPaths::DownloadLocation, Glyph::SbDownloads},
               {QStandardPaths::MoviesLocation, Glyph::SbMovies},
               {QStandardPaths::MusicLocation, Glyph::SbMusic},
               {QStandardPaths::PicturesLocation, Glyph::SbPictures}};
    for (const auto &m : map)
        if (path == QStandardPaths::writableLocation(m.loc))
            return m.glyph;
    return Glyph::SbFolder;
}

QString gvfsDir()
{
    return QStringLiteral("/run/user/%1/gvfs").arg(getuid());
}

QStringList listServerMounts()
{
    QStringList out;
    for (const QFileInfo &fi : QDir(gvfsDir()).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString n = fi.fileName();
        if (n.startsWith(QLatin1String("mtp:")) || n.startsWith(QLatin1String("gphoto2:")) || n.startsWith(QLatin1String("afc:")))
            continue;
        out << fi.absoluteFilePath();
    }
    return out;
}

QString nameOfServer(const QString &mount)
{
    const QString n = QFileInfo(mount).fileName();
    QString server, share;
    for (const QString &part : n.section(QLatin1Char(':'), 1).split(QLatin1Char(','))) {
        if (part.startsWith(QLatin1String("server=")) || part.startsWith(QLatin1String("host=")))
            server = part.section(QLatin1Char('='), 1);
        else if (part.startsWith(QLatin1String("share=")))
            share = part.section(QLatin1Char('='), 1);
    }
    if (server.isEmpty())
        return n;
    return share.isEmpty() ? server : QApplication::translate("Finder", "%1 on %2").arg(share, server);
}
}

static QList<Sidebar *> &instances()
{
    static QList<Sidebar *> list;
    return list;
}

int Sidebar::iconSize()
{
    if (!usesMavericksSidebar())
        return qBound(12, QSettings().value(QStringLiteral("Sidebar/IconSize"), 18).toInt(), 32);
    return Theme::sidebarIconSize();
}

int Sidebar::rowHeight()
{
    // NSTableView _updateForSizeModeChange, styles 1/2/3
    // (docs/re/RE_SPEC_FinderSidebar.md).
    switch (iconSize()) {
    case 16:
        return 20;
    case 32:
        return 34;
    default:
        return 24;
    }
}

void Sidebar::refreshAll()
{
    for (Sidebar *s : instances())
        s->rebuild();
}

Sidebar::Sidebar(QWidget *parent)
    : QListView(parent)
    , m_model(new QStandardItemModel(this))
{
    instances() << this;
    connect(this, &QObject::destroyed, [this] { instances().removeAll(this); });
    setModel(m_model);
    setItemDelegate(new SidebarDelegate(this));
    setFrameShape(QFrame::NoFrame);
    setFocusPolicy(Qt::NoFocus);
    setSelectionMode(SingleSelection);
    setEditTriggers(NoEditTriggers);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollMode(ScrollPerPixel);
    auto *sbTimer = new QTimer(this);
    sbTimer->setSingleShot(true);
    sbTimer->setInterval(900);
    connect(sbTimer, &QTimer::timeout, this, [this] {
        setProperty("_overlay_scrolling", false);
        viewport()->update();
    });
    connect(verticalScrollBar(), &QScrollBar::valueChanged, this, [this, sbTimer] {
        setProperty("_overlay_scrolling", true);
        viewport()->update();
        sbTimer->start();
    });
    setUniformItemSizes(false);
    setAcceptDrops(true);
    viewport()->setAcceptDrops(true);
    setDropIndicatorShown(false);
    setDragDropMode(DropOnly);
    viewport()->setAutoFillBackground(false);
    setMinimumWidth(120);
    rebuild();

    connect(&Volumes::instance(), &Volumes::changed, this, &Sidebar::rebuild);
    m_devicePoll.setInterval(3000);
    connect(&m_devicePoll, &QTimer::timeout, this, &Sidebar::rebuildDevices);
    connect(&Neighbors::instance(), &Neighbors::changed, this, &Sidebar::rebuild);
    m_devicePoll.start();
    m_spring.setSingleShot(true);
    connect(&m_spring, &QTimer::timeout, this, [this] {
        const QModelIndex i = m_springIndex;
        m_springIndex = QModelIndex();
        if (!i.isValid())
            return;
        selectionModel()->select(i, QItemSelectionModel::ClearAndSelect);
        m_selectedKey = key(i);
        activate(i);
        window()->raise();
        window()->activateWindow();
    });
    applyTheme();
}

void Sidebar::springAt(const QModelIndex &index)
{
    const int k = index.data(KindRole).toInt();
    const QString path = index.data(PathRole).toString();
    const bool springs = index.isValid() && (k == Place || k == Device) && !path.isEmpty() &&
                         !isToken(path) && FileUtil::prefs().springLoading;
    if (springs && QPersistentModelIndex(index) == m_springIndex)
        return;
    m_springIndex = springs ? QPersistentModelIndex(index) : QPersistentModelIndex();
    if (springs)
        ViewKit::startSpring(&m_spring);
    else
        m_spring.stop();
}

void Sidebar::applyTheme()
{
    ViewKit::styleScrollBars(this);
    const bool overlay = Theme::styleSheet().contains(QStringLiteral("background:transparent;"));
    setVerticalScrollBarPolicy(overlay ? Qt::ScrollBarAlwaysOff : Qt::ScrollBarAsNeeded);
    const bool mavericks = usesMavericksSidebar();
    if (m_builtDesign != Theme::design() || m_builtMavericksSidebar != mavericks) {
        rebuild();
    } else if (mavericks && m_builtIconSize != iconSize()) {
        m_builtIconSize = iconSize();
        doItemsLayout();
    }
    viewport()->update();
}

static QStringList usualFavorites()
{
    QStringList def = {QString::fromLatin1(Sidebar::RecentsToken)};
#ifdef HAVE_AIRDROP
    if (Theme::mavericks())
        def << QString::fromLatin1(Sidebar::AirDropToken);
#endif
    auto add = [&](const QString &p) {
        if (!p.isEmpty() && QFileInfo(p).isDir() && !def.contains(p))
            def << p;
    };
    add(FileUtil::applicationsPath());
    add(QStandardPaths::writableLocation(QStandardPaths::DesktopLocation));
    add(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation));
    add(QStandardPaths::writableLocation(QStandardPaths::DownloadLocation));
    add(QStandardPaths::writableLocation(QStandardPaths::MoviesLocation));
    add(QStandardPaths::writableLocation(QStandardPaths::MusicLocation));
    add(QStandardPaths::writableLocation(QStandardPaths::PicturesLocation));
    add(QDir::homePath());
    return def;
}

QStringList Sidebar::serverMounts()
{
    return listServerMounts();
}

QString Sidebar::serverName(const QString &mount)
{
    return nameOfServer(mount);
}

void Sidebar::setFavorite(const QString &path, bool shown)
{
    QStringList f = favorites();
    f.removeAll(path);
    if (shown) {
        // Back where it belongs in the usual order, before the first later item.
        const QStringList usual = usualFavorites();
        int at = f.size();
        for (int i = usual.indexOf(path) + 1; i > 0 && i < usual.size() && at == f.size(); ++i)
            if (f.contains(usual[i]))
                at = f.indexOf(usual[i]);
        f.insert(at, path);
    }
    QSettings().setValue(QStringLiteral("Sidebar/Favorites"), f);
    refreshAll();
}

QStringList Sidebar::favorites()
{
    return QSettings().value(QStringLiteral("Sidebar/Favorites"), usualFavorites()).toStringList();
}

void Sidebar::saveFavorites(const QStringList &f)
{
    QSettings().setValue(QStringLiteral("Sidebar/Favorites"), f);
    rebuild();
}

void Sidebar::addFavorite(const QString &path)
{
    QStringList f = favorites();
    if (!f.contains(path)) {
        f << path;
        saveFavorites(f);
    }
}

void Sidebar::removeFavorite(const QString &path)
{
    QStringList f = favorites();
    if (f.removeAll(path))
        saveFavorites(f);
}

QRect Sidebar::headerButton(const QModelIndex &index) const
{
    const QRect row = visualRect(index);
    return QRect(row.right() - 59, row.bottom() - 16, 50, 16);
}

// Each window's sidebar shows and hides the same sections, also next time.
void Sidebar::toggleSection(const QString &section)
{
    QStringList collapsed = m_collapsed;
    if (!collapsed.removeOne(section))
        collapsed << section;
    QSettings().setValue(QStringLiteral("Sidebar/Collapsed"), collapsed);
    for (Sidebar *s : instances())
        s->applyCollapsed();
}

void Sidebar::applyCollapsed()
{
    m_collapsed = QSettings().value(QStringLiteral("Sidebar/Collapsed")).toStringList();
    bool hidden = false;
    for (int r = 0; r < m_model->rowCount(); ++r) {
        const QModelIndex i = m_model->index(r, 0);
        const bool heading = i.data(KindRole).toInt() == Header;
        if (heading)
            hidden = m_collapsed.contains(i.data(SectionRole).toString());
        setRowHidden(r, hidden && !heading);
    }
    viewport()->update();
}

bool Sidebar::viewportEvent(QEvent *e)
{
    if (e->type() == QEvent::MouseMove || e->type() == QEvent::Leave) {
        const QModelIndex over = e->type() == QEvent::Leave ? QModelIndex() : indexAt(static_cast<QMouseEvent *>(e)->pos());
        const QPersistentModelIndex now(over.data(KindRole).toInt() == Header ? over : QModelIndex());
        if (now != m_hoveredHeader) {
            m_hoveredHeader = now;
            viewport()->update();
        }
    }
    return QListView::viewportEvent(e);
}

QStandardItem *Sidebar::header(const QString &section, const QString &title, bool first)
{
    auto *it = new QStandardItem(Theme::mojave() ? title : title.toUpper());
    it->setData(section, SectionRole);
    it->setData(Header, KindRole);
    it->setData(first, FirstRole);
    it->setFlags(Qt::ItemIsEnabled);
    return it;
}

QIcon Sidebar::colourIcon(const QModelIndex &index)
{
    const QString path = index.data(PathRole).toString();
    const auto g = Glyph::Id(index.data(GlyphRole).toInt());
    switch (g) {
    case Glyph::SbDrive:
        return FileUtil::themeIcon(QStringLiteral("drive-harddisk"), QStringLiteral("drive-harddisk"));
    case Glyph::SbRemovable:
        return FileUtil::themeIcon(QStringLiteral("drive-removable-media"), QStringLiteral("drive-harddisk"));
    case Glyph::SbDiskImage:
        return FileUtil::themeIcon(QStringLiteral("media-optical"), QStringLiteral("drive-harddisk"));
    case Glyph::SbPhone:
        return FileUtil::themeIcon(QStringLiteral("phone"), QStringLiteral("drive-removable-media"));
    case Glyph::SbNetwork:
        return FileUtil::themeIcon(QStringLiteral("network-server"), QStringLiteral("network-workgroup"));
    default:
        break;
    }
    if (SmartQuery::isSmartFolder(path))
        return FileUtil::themeIcon(QStringLiteral("folder-saved-search"), QStringLiteral("system-search"));
    if (path == QDir::homePath())
        return FileUtil::themeIcon(QStringLiteral("user-home"), QStringLiteral("folder"));
    return FileUtil::icon(QFileInfo(path));
}

static QStringList snowLeopardSearches()
{
    const QString dir = SmartQuery::folder() + QStringLiteral("/.Search For");
    QDir().mkpath(dir);
    struct S { const char *name; const char *kind; int days; };
    static const S searches[] = {{QT_TRANSLATE_NOOP("Finder", "Today"), "", 1},
                                 {QT_TRANSLATE_NOOP("Finder", "Yesterday"), "", 2},
                                 {QT_TRANSLATE_NOOP("Finder", "Past Week"), "", 7},
                                 {QT_TRANSLATE_NOOP("Finder", "All Images"), "image", 0},
                                 {QT_TRANSLATE_NOOP("Finder", "All Movies"), "movie", 0},
                                 {QT_TRANSLATE_NOOP("Finder", "All Documents"), "document", 0}};
    QStringList out;
    for (const S &x : searches) {
        const QString path = dir + QLatin1Char('/') + QLatin1String(x.name) + QStringLiteral(".savedSearch");
        if (!QFileInfo::exists(path)) {
            SmartQuery q;
            q.name = QApplication::translate("Finder", x.name);
            q.kind = QLatin1String(x.kind);
            q.modifiedDays = x.days;
            q.save(path);
        }
        out << path;
    }
    return out;
}

void Sidebar::setAirDropShown(bool on)
{
    m_airDropShown = on;
    rebuild();
}

void Sidebar::rebuildSnowLeopard()
{
    QSettings s;
    const bool showRoot = s.value(QStringLiteral("Sidebar/ShowRootDisk"), true).toBool();
    const bool showExternal = s.value(QStringLiteral("Sidebar/ShowExternal"), true).toBool();
    const bool showServers = s.value(QStringLiteral("Sidebar/ShowServers"), true).toBool();
    m_deviceSignature.clear();
    auto place = [this](const QString &path, Kind kind, Glyph::Id glyph, const QString &name) {
        auto *it = new QStandardItem(name);
        it->setData(kind, KindRole);
        it->setData(path, PathRole);
        it->setData(int(glyph), GlyphRole);
        it->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsDropEnabled);
        m_model->appendRow(it);
        return it;
    };

    const QList<Volume> volumes = showExternal ? Volumes::instance().list() : QList<Volume>();
    if (showRoot || !volumes.isEmpty())
        m_model->appendRow(header(QStringLiteral("Devices"), tr("Devices"), true));
    if (showRoot)
        place(QStringLiteral("/"), Device, Glyph::SbDrive, FileUtil::rootDiskName());
    for (const Volume &v : volumes) {
        QStandardItem *it = place(v.mountPoint, Device, volumeGlyph(v), v.name);
        it->setData(v.device, DeviceRole);
        it->setData(!v.mountPoint.isEmpty() || v.removable || v.optical, EjectRole);
    }

    const QStringList servers = showServers ? serverMounts() : QStringList();
    if (!servers.isEmpty())
        m_model->appendRow(header(QStringLiteral("Shared"), tr("Shared"), false));
    for (const QString &mount : servers) {
        place(mount, Device, Glyph::SbNetwork, serverName(mount))->setData(true, EjectRole);
        m_deviceSignature << mount;
    }

    m_model->appendRow(header(QStringLiteral("Places"), tr("Places"), m_model->rowCount() == 0));
    for (const QString &p : favorites()) {
        if (isToken(p))
            continue;
        const bool smart = SmartQuery::isSmartFolder(p);
        if (!smart && !QFileInfo(p).isDir())
            continue;
        QString name = smart ? SmartQuery::load(p).name : FileUtil::displayName(QFileInfo(p));
        if (p == FileUtil::applicationsPath())
            name = tr("Applications");
        place(p, Place, glyphFor(p), name);
    }

    m_model->appendRow(header(QStringLiteral("Search For"), tr("Search For"), false));
    for (const QString &p : snowLeopardSearches())
        place(p, Place, glyphFor(p), SmartQuery::load(p).name);
}

void Sidebar::rebuild()
{
    m_model->clear();
    m_builtDesign = Theme::design();
    m_builtMavericksSidebar = usesMavericksSidebar();
    m_builtIconSize = iconSize();
    if (Theme::snowLeopard()) {
        rebuildSnowLeopard();
        applyCollapsed();
        restoreSelection();
        return;
    }
    m_model->appendRow(header(QStringLiteral("Favorites"), tr("Favorites"), true));
    for (const QString &p : favorites()) {
        const bool recents = p == QLatin1String(RecentsToken);
        const bool smart = SmartQuery::isSmartFolder(p);
        const bool airDrop = p == QLatin1String(AirDropToken);
#ifdef HAVE_AIRDROP
        if (airDrop && !m_airDropShown)
            continue;
#else
        if (airDrop)
            continue;
#endif
        if (!recents && !airDrop && !smart && !QFileInfo(p).isDir())
            continue;
        QString name = recents ? (Theme::mojave() ? tr("Recents") : tr("All My Files")) : smart ? SmartQuery::load(p).name : FileUtil::displayName(QFileInfo(p));
        if (p == FileUtil::applicationsPath())
            name = tr("Applications");
        if (airDrop)
            name = tr("AirDrop");
        auto *it = new QStandardItem(name);
        it->setData(Place, KindRole);
        it->setData(p, PathRole);
        it->setData(int(glyphFor(p)), GlyphRole);
        it->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsDropEnabled);
        m_model->appendRow(it);
    }

    QSettings s;
    const bool showRoot = s.value(QStringLiteral("Sidebar/ShowRootDisk"), true).toBool();
    const bool showExternal = s.value(QStringLiteral("Sidebar/ShowExternal"), true).toBool();
    const bool showServers = s.value(QStringLiteral("Sidebar/ShowServers"), true).toBool();
    m_deviceSignature.clear();
    // Mavericks' Preferences tell internal disks, external disks and discs or
    // devices apart; other looks have one switch for all but the startup disk.
    const bool mavericks = Theme::mavericks() && !Theme::plain();
    const bool showComputer = mavericks && s.value(QStringLiteral("Sidebar/ShowComputer"), false).toBool();
    const bool showMedia = s.value(QStringLiteral("Sidebar/ShowRemovableMedia"), showExternal).toBool();
    QList<Volume> volumes;
    if (mavericks || showExternal)
        volumes = Volumes::instance().list();
    if (mavericks)
        for (int i = volumes.size() - 1; i >= 0; --i)
            if (!(volumes[i].isRemovableMedia() ? showMedia : volumes[i].isExternalDisk() ? showExternal : showRoot))
                volumes.removeAt(i);
    if (showComputer || showRoot || !volumes.isEmpty())
        m_model->appendRow(header(QStringLiteral("Devices"), tr("Devices"), false));
    if (showComputer) {
        auto *computer = new QStandardItem(QSysInfo::machineHostName());
        computer->setData(Device, KindRole);
        computer->setData(QString::fromLatin1(ComputerToken), PathRole);
        computer->setData(int(Glyph::SbComputer), GlyphRole);
        computer->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        m_model->appendRow(computer);
    }
    if (showRoot) {
        auto *root = new QStandardItem(FileUtil::rootDiskName());
        root->setData(Device, KindRole);
        root->setData(QStringLiteral("/"), PathRole);
        root->setData(int(Glyph::SbDrive), GlyphRole);
        root->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsDropEnabled);
        m_model->appendRow(root);
    }
    for (const Volume &v : volumes) {
        auto *it = new QStandardItem(v.name);
        it->setData(Device, KindRole);
        it->setData(v.mountPoint, PathRole);
        it->setData(v.device, DeviceRole);
        it->setData(int(volumeGlyph(v)), GlyphRole);
        if (!v.image.isEmpty())
            it->setToolTip(v.image);
        it->setData(!v.mountPoint.isEmpty() || v.removable || v.optical, EjectRole);
        it->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsDropEnabled);
        m_model->appendRow(it);
    }

    const QStringList servers = showServers ? serverMounts() : QStringList();
    QList<Neighbor> neighbors;
    if (mavericks && s.value(QStringLiteral("Sidebar/ShowBonjour"), true).toBool())
        neighbors = Neighbors::instance().list();
    if (!servers.isEmpty() || !neighbors.isEmpty())
        m_model->appendRow(header(QStringLiteral("Shared"), tr("Shared"), false));
    for (const Neighbor &n : neighbors) {
        auto *it = new QStandardItem(n.name);
        it->setData(Computer, KindRole);
        it->setData(n.address, PathRole);
        it->setData(int(n.portable ? Glyph::SbLaptop : n.address.startsWith(QLatin1String("afp:")) ? Glyph::SbComputer : Glyph::SbPc), GlyphRole);
        it->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        m_model->appendRow(it);
    }
    for (const QString &mount : servers) {
        auto *it = new QStandardItem(serverName(mount));
        it->setData(Device, KindRole);
        it->setData(mount, PathRole);
        it->setData(int(Glyph::SbNetwork), GlyphRole);
        it->setData(true, EjectRole);
        it->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsDropEnabled);
        m_model->appendRow(it);
        m_deviceSignature << mount;
    }

    QVector<FileUtil::TagDef> tags;
    bool more = false;
    if (mavericks) {
        for (const FileUtil::TagDef &t : FileUtil::tagDefs())
            if (FileUtil::tagInSidebar(t.name) != FileUtil::TagInSidebar::Hidden)
                tags << t;
        more = !tags.isEmpty() && tags.size() < FileUtil::tagDefs().size() && !m_allTags;
        if (!tags.isEmpty() && m_allTags)
            tags = FileUtil::tagDefs();
    } else if (!Theme::mountainLion() && s.value(QStringLiteral("Sidebar/ShowTags"), true).toBool()) {
        tags = FileUtil::tagDefs();
    }
    if (!tags.isEmpty())
        m_model->appendRow(header(QStringLiteral("Tags"), tr("Tags"), false));
    for (const FileUtil::TagDef &t : tags) {
        auto *it = new QStandardItem(QApplication::translate("Finder", t.name.toUtf8().constData()));
        it->setData(Tag, KindRole);
        it->setData(t.name, PathRole);
        it->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        m_model->appendRow(it);
    }
    if (more) {
        auto *all = new QStandardItem(tr("All Tags…"));
        all->setData(Tag, KindRole);
        all->setData(QString::fromLatin1(AllTagsToken), PathRole);
        all->setFlags(Qt::ItemIsEnabled);
        m_model->appendRow(all);
    }

    applyCollapsed();
    restoreSelection();
}

void Sidebar::restoreSelection()
{
    if (!m_selectedKey.isEmpty()) {
        for (int r = 0; r < m_model->rowCount(); ++r) {
            const QModelIndex i = m_model->index(r, 0);
            if (key(i) == m_selectedKey) {
                selectionModel()->select(i, QItemSelectionModel::ClearAndSelect);
                break;
            }
        }
    }
}

void Sidebar::rebuildDevices()
{
    QStringList sig;
    if (QSettings().value(QStringLiteral("Sidebar/ShowServers"), true).toBool())
        sig << serverMounts();
    if (sig != m_deviceSignature)
        rebuild();
}

void Sidebar::selectPath(const QString &path)
{
    selectionModel()->clearSelection();
    m_selectedKey.clear();
    if (path.isEmpty()) // a disk that is not mounted has no path either
        return;
    for (int r = 0; r < m_model->rowCount(); ++r) {
        const QModelIndex i = m_model->index(r, 0);
        const int k = i.data(KindRole).toInt();
        if ((k == Place || k == Device) && i.data(PathRole).toString() == path) {
            selectionModel()->select(i, QItemSelectionModel::ClearAndSelect);
            m_selectedKey = key(i);
            return;
        }
    }
}

void Sidebar::selectTag(const QString &tag)
{
    selectionModel()->clearSelection();
    m_selectedKey.clear();
    for (int r = 0; r < m_model->rowCount(); ++r) {
        const QModelIndex i = m_model->index(r, 0);
        if (i.data(KindRole).toInt() == Tag && i.data(PathRole).toString() == tag) {
            selectionModel()->select(i, QItemSelectionModel::ClearAndSelect);
            m_selectedKey = key(i);
        }
    }
}

void Sidebar::paintEvent(QPaintEvent *e)
{
    {
        QPainter p(viewport());
        const FinderColors &c = Theme::c();
        if (c.mojave && Theme::isActive(this) && window()->testAttribute(Qt::WA_TranslucentBackground)) {
            p.setCompositionMode(QPainter::CompositionMode_Source);
            p.fillRect(viewport()->rect(), c.dark ? QColor(38, 38, 40, 185) : QColor(236, 236, 236, 185));
            p.setCompositionMode(QPainter::CompositionMode_SourceOver);
        } else {
            QLinearGradient g(0, 0, 0, viewport()->height());
            g.setColorAt(0, c.sidebarTop);
            g.setColorAt(1, c.sidebarBottom);
            p.fillRect(viewport()->rect(), g);
        }
    }
    QListView::paintEvent(e);
    if (verticalScrollBarPolicy() == Qt::ScrollBarAlwaysOff && verticalScrollBar()->maximum() > 0) {
        const bool hoverNearEdge = underMouse() &&
                                   viewport()->mapFromGlobal(QCursor::pos()).x() >= viewport()->width() - 16;
        if (property("_overlay_scrolling").toBool() || hoverNearEdge) {
            QScrollBar *sb = verticalScrollBar();
            const qreal range = sb->maximum() + sb->pageStep();
            const qreal h = qMax<qreal>(28.0, viewport()->height() * (sb->pageStep() / qMax<qreal>(1.0, range)));
            const qreal maxY = qMax<qreal>(0.0, viewport()->height() - h - 4.0);
            const qreal y = 2.0 + maxY * (sb->value() / qMax<qreal>(1.0, sb->maximum()));
            QPainter p(viewport());
            p.setRenderHint(QPainter::Antialiasing, true);
            p.setPen(Qt::NoPen);
            p.setBrush(Theme::c().dark ? QColor(255, 255, 255, 115) : QColor(0, 0, 0, 100));
            p.drawRoundedRect(QRectF(viewport()->width() - 7.0, y, 4.5, h), 2.25, 2.25);
        }
    }
    if (m_dropLine >= 0) {
        QPainter p(viewport());
        p.setRenderHint(QPainter::Antialiasing, true);
        const QColor blue = Theme::c().listSel;
        p.setPen(QPen(blue, 2));
        p.drawLine(QPointF(14, m_dropLine), QPointF(viewport()->width() - 6, m_dropLine));
        p.setBrush(Theme::c().sidebarTop);
        p.drawEllipse(QPointF(10, m_dropLine), 3.5, 3.5);
    }
}

void Sidebar::changeEvent(QEvent *e)
{
    QListView::changeEvent(e);
    if (e->type() == QEvent::ActivationChange)
        viewport()->update();
}

QRect Sidebar::ejectRect(const QRect &row) const
{
    if (usesMavericksSidebar())
        return QRect(row.right() - 28, row.y(), 21, row.height());
    return QRect(row.right() - 27, row.y(), 22, row.height());
}

void Sidebar::eject(const QModelIndex &index)
{
    const QString device = index.data(DeviceRole).toString();
    if (!device.isEmpty()) {
        Volumes::instance().eject(device, window());
        return;
    }
    QProcess::startDetached(QStringLiteral("gio"), {QStringLiteral("mount"), QStringLiteral("-u"), index.data(PathRole).toString()});
    QTimer::singleShot(1500, this, &Sidebar::rebuildDevices);
}

void Sidebar::withFolder(const QModelIndex &index, std::function<void(const QString &)> then)
{
    const QString path = index.data(PathRole).toString();
    const QString device = index.data(DeviceRole).toString();
    if (path == QLatin1String(ComputerToken)) {
        then(QStringLiteral("/"));
        return;
    }
    if (!path.isEmpty() || device.isEmpty()) {
        then(path);
        return;
    }
    setCursor(Qt::BusyCursor);
    QPointer<Sidebar> self(this);
    Volumes::instance().mount(device, window(), [self, then](const QString &where) {
        if (!self)
            return;
        self->unsetCursor();
        if (!where.isEmpty())
            then(where);
    });
}

void Sidebar::activate(const QModelIndex &index)
{
    const int k = index.data(KindRole).toInt();
    const QString path = index.data(PathRole).toString();
    if (k == Tag && path == QLatin1String(AllTagsToken)) {
        m_allTags = true;
        QTimer::singleShot(0, this, &Sidebar::rebuild);
    } else if (k == Tag)
        emit tagActivated(path);
    else if (k == Place)
        emit placeActivated(path);
    else if (k == Device)
        withFolder(index, [this](const QString &where) { emit placeActivated(where); });
    else if (k == Computer && !m_connecting.isValid()) {
        m_connecting = index;
        setCursor(Qt::BusyCursor);
        QPointer<Sidebar> self(this);
        const auto over = [self] {
            if (self) {
                self->m_connecting = QPersistentModelIndex();
                self->unsetCursor();
            }
        };
        Servers::connectTo(window(), path, [self, over](const QString &mount) {
            over();
            if (self && !mount.isEmpty())
                emit self->placeActivated(mount);
        }, over);
    }
}

// A name typed over a row: a tag's, everywhere, or a folder's own.
void Sidebar::startRename(const QModelIndex &index)
{
    const bool tag = index.data(KindRole).toInt() == Tag;
    const QString old = index.data(PathRole).toString();
    auto *field = new QLineEdit(viewport());
    field->setFont(Theme::font(usesMavericksSidebar() && iconSize() <= 16 ? 11 : 13));
    field->setStyleSheet(Alerts::fieldStyle());
    field->setText(tag ? old : QFileInfo(old).fileName());
    const QRect row = visualRect(index);
    const int left = 18 + iconSize() + 2;
    field->setGeometry(left, row.y() + (row.height() - 20) / 2, row.width() - left - 6, 20);
    field->selectAll();
    field->show();
    field->setFocus();
    auto finish = [this, field, tag, old](bool keep) {
        if (field->property("over").toBool())
            return;
        field->setProperty("over", true);
        QString name = field->text().trimmed();
        field->deleteLater();
        if (tag)
            name.remove(QLatin1Char(','));
        if (!keep || name.isEmpty() || name == (tag ? old : QFileInfo(old).fileName()))
            return;
        // Once the field is gone: this may put up an alert.
        QTimer::singleShot(0, this, [this, tag, old, name] {
            if (tag) {
                if (TagActions::rename(this, old, name) && m_selectedKey == QString::number(Tag) + QLatin1Char(':') + old)
                    emit tagActivated(name);
                return;
            }
            const QString to = QFileInfo(old).absoluteDir().filePath(name);
            if (name.contains(QLatin1Char('/')) || QFileInfo::exists(to) || !QFile::rename(old, to)) {
                Alerts::warning(this, tr("The name “%1” can’t be used.").arg(name),
                                QFileInfo::exists(to) ? tr("The name “%1” is already taken. Please choose a different name.").arg(name) : QString());
                return;
            }
            FileOps::recordModelRename(old, to);
            QStringList f = favorites();
            f.replaceInStrings(QRegularExpression(QLatin1Char('^') + QRegularExpression::escape(old) + QLatin1Char('$')), to);
            QSettings().setValue(QStringLiteral("Sidebar/Favorites"), f);
            refreshAll();
        });
    };
    connect(field, &QLineEdit::editingFinished, this, [finish] { finish(true); });
    auto *escape = new QAction(field);
    escape->setShortcut(Qt::Key_Escape);
    escape->setShortcutContext(Qt::WidgetShortcut);
    field->addAction(escape);
    connect(escape, &QAction::triggered, this, [finish] { finish(false); });
}

static const char kFavoriteMime[] = "application/x-darwinism-favorite";

bool Sidebar::favoriteGap(const QPoint &pos, bool betweenOnly, QString *before, int *lineY) const
{
    QRect last;
    for (int r = 0; r < m_model->rowCount(); ++r) {
        const QModelIndex i = m_model->index(r, 0);
        if (i.data(KindRole).toInt() != Place)
            continue;
        const QRect rect = visualRect(i);
        if (betweenOnly && pos.y() > rect.top() + 5 && pos.y() < rect.bottom() - 5 && rect.contains(pos))
            return false;
        if (pos.y() < rect.center().y()) {
            *before = i.data(PathRole).toString();
            *lineY = rect.top();
            return true;
        }
        last = rect;
    }
    if (last.isNull() || pos.y() > last.bottom() + 12)
        return false;
    before->clear();
    *lineY = last.bottom() + 1;
    return true;
}

void Sidebar::placeFavorite(const QString &path, const QString &before)
{
    QStringList f = favorites();
    f.removeAll(path);
    int at = before.isEmpty() ? f.size() : f.indexOf(before);
    if (at < 0)
        at = f.size();
    f.insert(at, path);
    saveFavorites(f);
}

void Sidebar::mouseMoveEvent(QMouseEvent *e)
{
    if (!(e->buttons() & Qt::LeftButton) || !m_pressed.isValid() || m_pressed.data(KindRole).toInt() != Place ||
        (e->pos() - m_pressPos).manhattanLength() < QApplication::startDragDistance())
        return;
    const QString path = m_pressed.data(PathRole).toString();
    const QRect row = visualRect(m_pressed);
    auto *md = new QMimeData;
    md->setData(QString::fromLatin1(kFavoriteMime), path.toUtf8());
    auto *drag = new QDrag(this);
    drag->setMimeData(md);
    drag->setPixmap(viewport()->grab(row));
    drag->setHotSpot(m_pressPos - row.topLeft());
    m_pressed = QModelIndex();
    m_selectedKey = m_keyBeforePress;
    selectionModel()->clearSelection();
    for (int r = 0; r < m_model->rowCount(); ++r)
        if (key(m_model->index(r, 0)) == m_selectedKey)
            selectionModel()->select(m_model->index(r, 0), QItemSelectionModel::ClearAndSelect);
    drag->exec(Qt::MoveAction);
}

void Sidebar::mousePressEvent(QMouseEvent *e)
{
    const QModelIndex i = indexAt(e->pos());
    m_pressed = i;
    m_pressPos = e->pos();
    m_keyBeforePress = m_selectedKey;
    if (i.isValid() && i.data(EjectRole).toBool() && ejectRect(visualRect(i)).contains(e->pos())) {
        eject(i);
        m_pressed = QModelIndex();
        return;
    }
    if (i.data(KindRole).toInt() == Header) {
        if (e->button() == Qt::LeftButton && (Theme::snowLeopard() || headerButton(i).contains(e->pos())))
            toggleSection(i.data(SectionRole).toString());
        m_pressed = QModelIndex();
        return;
    }
    if (!i.isValid())
        return;
    if (e->button() == Qt::LeftButton) {
        selectionModel()->select(i, QItemSelectionModel::ClearAndSelect);
        m_selectedKey = key(i);
    }
}

void Sidebar::mouseReleaseEvent(QMouseEvent *e)
{
    const QModelIndex i = indexAt(e->pos());
    if (e->button() == Qt::LeftButton && i.isValid() && i == m_pressed)
        activate(i);
    else if (e->button() == Qt::MiddleButton && i.isValid() && i == m_pressed && i.data(KindRole).toInt() != Tag && i.data(KindRole).toInt() != Computer &&
             !isToken(i.data(PathRole).toString()))
        withFolder(i, [this](const QString &where) { emit openInNewTab(where); });
    m_pressed = QModelIndex();
}

void Sidebar::contextMenuEvent(QContextMenuEvent *e)
{
    const QModelIndex i = indexAt(e->pos());
    if (!i.isValid())
        return;
    const int k = i.data(KindRole).toInt();
    const QString path = i.data(PathRole).toString();
    QMenu menu(this);
    if (k == Place || k == Device) {
        const QPersistentModelIndex pi(i);
        if (k == Device && path.isEmpty() && !i.data(DeviceRole).toString().isEmpty())
            menu.addAction(tr("Mount “%1”").arg(i.data().toString()), this, [this, pi] {
                withFolder(pi, [](const QString &) {});
            });
        if (!isToken(path) && Theme::mavericks()) {
            const bool tabs = QSettings().value(QStringLiteral("General/OpenInTabs"), true).toBool();
            auto inTab = [this, pi] { withFolder(pi, [this](const QString &where) { emit openInNewTab(where); }); };
            auto inWindow = [this, pi] { withFolder(pi, [this](const QString &where) { emit openInNewWindow(where); }); };
            QAction *first = tabs ? menu.addAction(tr("Open in New Tab"), this, inTab)
                                  : menu.addAction(tr("Open in New Window"), this, inWindow);
            auto *other = new QAction(tabs ? tr("Open in New Window") : tr("Open in New Tab"), &menu);
            if (tabs)
                connect(other, &QAction::triggered, this, inWindow);
            else
                connect(other, &QAction::triggered, this, inTab);
            OptionMenu::setAlternate(first, other);
            if (k == Place)
                menu.addAction(tr("Show in Enclosing Folder"), this, [this, path] { emit showEnclosing(path); });
            menu.addSeparator();
            if (i.data(EjectRole).toBool())
                menu.addAction(tr("Eject “%1”").arg(i.data().toString()), this, [this, pi] { eject(pi); });
            if (!path.isEmpty())
                menu.addAction(tr("Get Info"), this, [this, path] { (new InfoDialog(path, window()))->show(); });
            menu.addSeparator();
            const QFileInfo info(path);
            if (k == Place && !SmartQuery::isSmartFolder(path) && glyphFor(path) == Glyph::SbFolder && QFileInfo(info.absolutePath()).isWritable())
                menu.addAction(tr("Rename “%1”").arg(i.data().toString()), this, [this, pi] {
                    if (pi.isValid())
                        startRename(pi);
                });
        } else if (!isToken(path))
            menu.addAction(tr("Open in New Tab"), this, [this, pi] {
                withFolder(pi, [this](const QString &where) { emit openInNewTab(where); });
            });
        if (k == Place && SmartQuery::isSmartFolder(path))
            menu.addAction(tr("Edit Smart Folder…"), this, [this, path] {
                auto *dlg = new SmartFolderDialog(SmartQuery::load(path), QString(), window());
                dlg->setWindowTitle(tr("Edit Smart Folder"));
                dlg->setFile(path);
                connect(dlg, &SmartFolderDialog::saved, this, [path](const QString &, bool) { Sidebar::refreshAll(); });
                dlg->show();
            });
        if (k == Place)
            menu.addAction(tr("Remove from Sidebar"), this, [this, path] { removeFavorite(path); });
        if (Theme::mavericks() && !isToken(path) && !path.isEmpty() && k == Place)
            menu.addAction(tr("Add to Dock"), this, [this, path] { emit addedToDock({path}); });
        if (i.data(EjectRole).toBool() && !Theme::mavericks())
            menu.addAction(tr("Eject “%1”").arg(i.data().toString()), this, [this, pi] { eject(pi); });
    }
    if (k == Computer) {
        const QPersistentModelIndex pi(i);
        menu.addAction(tr("Open"), this, [this, pi] {
            if (pi.isValid())
                activate(pi);
        });
    }
    if (k == Tag && path != QLatin1String(AllTagsToken) && Theme::mavericks()) {
        // TContextMenu's sidebar entries for a tag, then its colours.
        const QPersistentModelIndex pi(i);
        const QString shown = i.data().toString();
        const QString token = QLatin1String(TagToken) + path;
        const bool tabs = QSettings().value(QStringLiteral("General/OpenInTabs"), true).toBool();
        auto inTab = [this, token] { emit openInNewTab(token); };
        auto inWindow = [this, token] { emit openInNewWindow(token); };
        QAction *first = tabs ? menu.addAction(tr("Open in New Tab"), this, inTab) : menu.addAction(tr("Open in New Window"), this, inWindow);
        auto *other = new QAction(tabs ? tr("Open in New Window") : tr("Open in New Tab"), &menu);
        if (tabs)
            connect(other, &QAction::triggered, this, inWindow);
        else
            connect(other, &QAction::triggered, this, inTab);
        OptionMenu::setAlternate(first, other);
        menu.addSeparator();
        menu.addAction(tr("Rename “%1”").arg(shown), this, [this, pi] {
            if (pi.isValid())
                startRename(pi);
        });
        menu.addAction(tr("Remove from Sidebar"), this, [path] {
            FileUtil::setTagInSidebar(path, FileUtil::TagInSidebar::Hidden);
            refreshAll();
            PrefsNotifier::instance().notify();
        });
        menu.addAction(tr("Delete Tag “%1”…").arg(shown), this, [this, path] { TagActions::askToDelete(this, path); });
        menu.addSeparator();
        TagActions::addColours(&menu, path);
    }
    OptionMenu::follow(&menu);
    if (!menu.isEmpty())
        menu.exec(e->globalPos());
}

static QStringList localPaths(const QMimeData *md)
{
    QStringList out;
    for (const QUrl &u : md->urls())
        if (u.isLocalFile())
            out << u.toLocalFile();
    return out;
}

void Sidebar::dragEnterEvent(QDragEnterEvent *e)
{
    if (e->mimeData()->hasFormat(QString::fromLatin1(kFavoriteMime))) {
        e->acceptProposedAction();
        return;
    }
    if (localPaths(e->mimeData()).isEmpty())
        return e->ignore();
    e->acceptProposedAction();
}

void Sidebar::dragMoveEvent(QDragMoveEvent *e)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    const QPoint pos = e->position().toPoint();
#else
    const QPoint pos = e->pos();
#endif
    auto showLine = [this](int y) {
        if (y != m_dropLine) {
            m_dropLine = y;
            viewport()->update();
        }
    };
    if (e->mimeData()->hasFormat(QString::fromLatin1(kFavoriteMime))) {
        int y;
        if (favoriteGap(pos, false, &m_dropBefore, &y)) {
            showLine(y);
            e->setDropAction(Qt::MoveAction);
            e->accept();
        } else {
            showLine(-1);
            e->ignore();
        }
        return;
    }
    const QStringList dragged = localPaths(e->mimeData());
    int y;
    if (!dragged.isEmpty() && QFileInfo(dragged.first()).isDir() && favoriteGap(pos, true, &m_dropBefore, &y)) {
        springAt(QModelIndex());
        setProperty("finderDropTarget", QString());
        showLine(y);
        e->setDropAction(Qt::LinkAction);
        e->accept();
        return;
    }
    showLine(-1);
    const QModelIndex i = indexAt(pos);
    springAt(i);
    const int k = i.data(KindRole).toInt();
    const QString path = i.data(PathRole).toString();
    QString target;
    if (i.isValid() && (k == Place || k == Device) && !isToken(path) && QFileInfo(path).isDir() &&
        QFileInfo(path).isWritable())
        target = key(i);
    const bool onTag = k == Tag && path != QLatin1String(AllTagsToken) && !dragged.isEmpty();
    if (onTag)
        target = key(i);
    if (property("finderDropTarget").toString() != target) {
        setProperty("finderDropTarget", target);
        viewport()->update();
    }
    const bool folders = !localPaths(e->mimeData()).isEmpty() && QFileInfo(localPaths(e->mimeData()).first()).isDir();
    if (onTag) {
        e->setDropAction(Qt::LinkAction);
        e->accept();
    } else if (!target.isEmpty()) {
        e->setDropAction(FileOps::sameDevice(localPaths(e->mimeData()).first(), path) ? Qt::MoveAction : Qt::CopyAction);
        e->accept();
    } else if (folders && (!i.isValid() || k == Header || k == Place)) {
        e->setDropAction(Qt::LinkAction);
        e->accept();
    } else {
        e->ignore();
    }
}

void Sidebar::dragLeaveEvent(QDragLeaveEvent *)
{
    springAt(QModelIndex());
    m_dropLine = -1;
    setProperty("finderDropTarget", QString());
    viewport()->update();
}

void Sidebar::dropEvent(QDropEvent *e)
{
    springAt(QModelIndex());
    const QString target = property("finderDropTarget").toString();
    const bool gap = m_dropLine >= 0;
    m_dropLine = -1;
    setProperty("finderDropTarget", QString());
    viewport()->update();
    if (e->mimeData()->hasFormat(QString::fromLatin1(kFavoriteMime))) {
        if (gap)
            placeFavorite(QString::fromUtf8(e->mimeData()->data(QString::fromLatin1(kFavoriteMime))), m_dropBefore);
        e->setDropAction(Qt::MoveAction);
        e->accept();
        return;
    }
    const QStringList paths = localPaths(e->mimeData());
    if (gap) {
        QString before = m_dropBefore;
        for (int n = paths.size() - 1; n >= 0; --n)
            if (QFileInfo(paths[n]).isDir()) {
                placeFavorite(paths[n], before);
                before = paths[n];
            }
        e->setDropAction(Qt::LinkAction);
        e->accept();
        return;
    }
    if (paths.isEmpty())
        return;
    if (!target.isEmpty()) {
        const QString dir = target.mid(target.indexOf(QLatin1Char(':')) + 1);
        if (target.section(QLatin1Char(':'), 0, 0).toInt() == Tag) {
            e->setDropAction(Qt::LinkAction);
            e->accept();
            emit tagDropped(paths, dir);
            return;
        }
        const bool move = FileOps::sameDevice(paths.first(), dir);
        e->setDropAction(move ? Qt::MoveAction : Qt::CopyAction);
        e->accept();
        emit dropped(paths, dir, move);
        return;
    }
    for (const QString &p : paths)
        if (QFileInfo(p).isDir())
            addFavorite(p);
    e->setDropAction(Qt::LinkAction);
    e->accept();
}
