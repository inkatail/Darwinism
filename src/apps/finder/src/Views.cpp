#include "Views.h"

#include "AlbumArt.h"
#ifdef HAVE_MULTIMEDIA
#include "MediaPreview.h"
#endif
#include "FileOps.h"
#include "FileUtil.h"
#include "Glyphs.h"
#include "Models.h"
#include "Theme.h"

#include <QtMath>
#include <QApplication>
#include <QDragMoveEvent>
#include <QFileInfo>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMimeData>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QScrollBar>
#include <QTextLayout>
#include <QDateTime>
#include <QDir>
#include <QHash>
#include <QImageReader>
#include <QTimer>
#include <QUrl>
#include <QWheelEvent>
#include <cmath>

namespace ViewKit {
QString pathOf(const QModelIndex &index)
{
    return index.isValid() ? index.data(Roles::Path).toString() : QString();
}

bool isDir(const QModelIndex &index)
{
    return index.isValid() && index.data(Roles::IsDir).toBool();
}

bool viewHasFocus(const QWidget *view)
{
    if (!view || !view->window()->isActiveWindow())
        return false;
    const QWidget *f = QApplication::focusWidget();
    return f && (f == view || view->isAncestorOf(f));
}

void styleScrollBars(QAbstractScrollArea *area, const QColor &behind)
{
    QString sheet = Theme::styleSheet();
    // Clear scroll bars show the window, which may be a dark style's.
    if (behind.isValid() && Theme::transientScrollBars())
        sheet += QStringLiteral("QScrollBar:vertical,QScrollBar:horizontal{background:%1;}").arg(behind.name());
    area->verticalScrollBar()->setStyleSheet(sheet);
    area->horizontalScrollBar()->setStyleSheet(sheet);
}

void elidedName(QPainter &p, const QRect &r, const QString &text, int flags)
{
    p.drawText(r, flags, p.fontMetrics().elidedText(text, Qt::ElideMiddle, r.width()));
}
}

static QPoint eventPos(const QDropEvent *e)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    return e->position().toPoint();
#else
    return e->pos();
#endif
}

static Qt::KeyboardModifiers eventMods(const QDropEvent *e)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    return e->modifiers();
#else
    return e->keyboardModifiers();
#endif
}

static QPixmap iconPixmap(const QIcon &icon, int size, const QWidget *w)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    return icon.pixmap(QSize(size, size), w ? w->devicePixelRatioF() : qApp->devicePixelRatio());
#else
    Q_UNUSED(w);
    return icon.pixmap(QSize(size, size));
#endif
}

DropHandler::DropHandler(QAbstractItemView *view, std::function<QString()> currentDir)
    : QObject(view)
    , m_view(view)
    , m_currentDir(std::move(currentDir))
{
    view->setAcceptDrops(true);
    view->viewport()->setAcceptDrops(true);
    view->setDragEnabled(true);
    view->setDragDropMode(QAbstractItemView::DragDrop);
    view->setDropIndicatorShown(false);
    view->setDefaultDropAction(Qt::CopyAction);
    view->viewport()->installEventFilter(this);
    m_spring.setSingleShot(true);
    connect(&m_spring, &QTimer::timeout, this, [this] {
        const QString dir = m_springDir;
        m_springDir.clear();
        m_view->setProperty("finderDropTarget", QString());
        m_view->viewport()->update();
        if (!dir.isEmpty() && QFileInfo(dir).isDir())
            emit springOpen(dir);
    });
}

namespace {
class SpringKey : public QObject {
public:
    QPointer<QTimer> timer;

protected:
    bool eventFilter(QObject *, QEvent *e) override
    {
        if (e->type() != QEvent::KeyPress || !timer || !timer->isActive() ||
            static_cast<QKeyEvent *>(e)->key() != Qt::Key_Space)
            return false;
        timer->start(0);
        return true;
    }
};
}

void ViewKit::startSpring(QTimer *timer)
{
    static auto *key = new SpringKey;
    key->timer = timer;
    // Qt's own drag filter swallows key presses. The filter installed last runs
    // first, and the drag started before this folder was reached.
    qApp->removeEventFilter(key);
    qApp->installEventFilter(key);
    timer->start(FileUtil::prefs().springDelay);
}

void DropHandler::springAt(const QString &dir)
{
    if (dir == m_springDir)
        return;
    m_springDir = dir;
    if (dir.isEmpty() || !FileUtil::prefs().springLoading)
        m_spring.stop();
    else
        ViewKit::startSpring(&m_spring);
}

QString DropHandler::dropTarget(const QWidget *view)
{
    return view->property("finderDropTarget").toString();
}

bool DropHandler::eventFilter(QObject *o, QEvent *e)
{
    Q_UNUSED(o);
    const QEvent::Type t = e->type();
    if (t == QEvent::DragLeave) {
        springAt(QString());
        m_view->setProperty("finderDropTarget", QString());
        m_view->viewport()->update();
        return false;
    }
    if (t != QEvent::DragEnter && t != QEvent::DragMove && t != QEvent::Drop)
        return false;
    auto *de = static_cast<QDropEvent *>(e);
    QStringList sources;
    for (const QUrl &u : de->mimeData()->urls())
        if (u.isLocalFile())
            sources << u.toLocalFile();
    if (sources.isEmpty()) {
        e->ignore();
        return true;
    }
    const QModelIndex idx = m_view->indexAt(eventPos(de));
    const bool onFolder = ViewKit::isDir(idx) && !sources.contains(ViewKit::pathOf(idx));
    const QString target = onFolder ? ViewKit::pathOf(idx) : m_currentDir();
    springAt(t == QEvent::Drop || !onFolder ? QString() : target);
    const bool sameFolder = !sources.isEmpty() && QFileInfo(sources.first()).absolutePath() == target;
    const Qt::KeyboardModifiers mods = eventMods(de);
    bool move = FileOps::sameDevice(sources.first(), target);
    if (mods & (Qt::ControlModifier | Qt::AltModifier))
        move = false;
    else if (mods & Qt::ShiftModifier)
        move = true;

    if (target.isEmpty() || (sameFolder && move) || !QFileInfo(target).isWritable()) {
        m_view->setProperty("finderDropTarget", QString());
        m_view->viewport()->update();
        de->ignore();
        return true;
    }
    const QString shown = onFolder ? target : QString();
    if (DropHandler::dropTarget(m_view) != shown) {
        m_view->setProperty("finderDropTarget", shown);
        m_view->viewport()->update();
    }
    de->setDropAction(move ? Qt::MoveAction : Qt::CopyAction);
    de->accept();
    if (t == QEvent::Drop) {
        m_view->setProperty("finderDropTarget", QString());
        m_view->viewport()->update();
        emit dropped(sources, target, move);
    }
    return true;
}

FinderHeader::FinderHeader(QWidget *parent)
    : QHeaderView(Qt::Horizontal, parent)
{
    setSectionsMovable(true);
    setSectionsClickable(true);
    setHighlightSections(false);
    setSortIndicatorShown(true);
    setStretchLastSection(true);
    setMinimumSectionSize(48);
    setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
}

QSize FinderHeader::sizeHint() const
{
    return QSize(QHeaderView::sizeHint().width(), 25);
}

void FinderHeader::paintEvent(QPaintEvent *)
{
    QPainter p(viewport());
    const FinderColors &c = Theme::c();
    const int w = viewport()->width();
    if (c.headerBgBottom.isValid()) {
        QLinearGradient hg(0, 0, 0, 22);
        hg.setColorAt(0, c.headerBg);
        hg.setColorAt(1, c.headerBgBottom);
        p.fillRect(QRect(0, 0, w, 22), hg);
    } else {
        p.fillRect(QRect(0, 0, w, 22), c.headerBg);
    }
    p.fillRect(QRect(0, 23, w, 2), c.listBase);
    for (int v = 0; v < count(); ++v) {
        const int logical = logicalIndex(v);
        if (isSectionHidden(logical))
            continue;
        const QRect r(sectionViewportPosition(logical), 0, sectionSize(logical), 22);
        if (r.right() < 0 || r.left() > w)
            continue;
        p.save();
        paintSection(&p, r, logical);
        p.restore();
    }
    p.fillRect(QRect(0, 22, w, 1), c.headerLine);
}

void FinderHeader::paintSection(QPainter *p, const QRect &rect, int logical) const
{
    const FinderColors &c = Theme::c();
    if (visualIndex(logical) < count() - 1)
        p->fillRect(QRect(rect.right(), rect.top(), 1, 22), c.headerSep);
    const bool sorted = sortIndicatorSection() == logical;
    const QString text = model() ? model()->headerData(logical, Qt::Horizontal).toString() : QString();
    if (sorted && c.snowLeopard && !c.dark) {
        QLinearGradient sg(0, 0, 0, 22);
        sg.setColorAt(0, QColor(200, 222, 246));
        sg.setColorAt(1, QColor(142, 184, 234));
        p->fillRect(QRect(rect.left(), 0, rect.width() - 1, 22), sg);
    }
    p->setFont(Theme::font(11, !c.snowLeopard));
    p->setPen(c.headerText);
    if (logical == Col::Size) {
        const int right = rect.right() - (sorted ? 20 : 13);
        ViewKit::elidedName(*p, QRect(rect.left() + 6, rect.top(), right - rect.left() - 6, 22),
                            text, Qt::AlignRight | Qt::AlignVCenter);
    } else {
        const int left = rect.left() + (logical == Col::Name ? 6 : 11);
        ViewKit::elidedName(*p, QRect(left, rect.top(), rect.right() - left - (sorted ? 16 : 4), 22), text,
                            Qt::AlignLeft | Qt::AlignVCenter);
    }
    if (sorted) {
        const qreal x = rect.right() - 12.5;
        QPolygonF tri;
        if (sortIndicatorOrder() == Qt::DescendingOrder)
            tri << QPointF(x, 8.5) << QPointF(x + 7, 8.5) << QPointF(x + 3.5, 13.5);
        else
            tri << QPointF(x, 13.5) << QPointF(x + 7, 13.5) << QPointF(x + 3.5, 8.5);
        p->setRenderHint(QPainter::Antialiasing, true);
        p->setPen(Qt::NoPen);
        p->setBrush(c.headerText);
        p->drawPolygon(tri);
    }
}

static bool isHeading(const QModelIndex &index)
{
    return index.data(Roles::IsGroup).toBool();
}

static const int kHeadingHeight = 23; // -[TListViewController outlineView:heightOfRowByItem:]

// The name of a group of files, across the view.
static void paintHeading(QPainter *p, const QRect &r, const QString &title)
{
    const FinderColors &c = Theme::c();
    p->save();
    QLinearGradient shade(r.topLeft(), r.bottomLeft());
    shade.setColorAt(0, c.headerBg);
    shade.setColorAt(1, c.headerBgBottom.isValid() ? c.headerBgBottom : c.headerBg);
    p->fillRect(r, shade);
    p->fillRect(QRect(r.left(), r.bottom(), r.width(), 1), c.headerLine);
    p->setFont(Theme::font(12, true));
    const QRect text(r.left() + 6, r.top(), r.width() - 12, r.height() - 1);
    if (!c.dark) {
        p->setPen(Qt::white);
        p->drawText(text.translated(0, 1), Qt::AlignLeft | Qt::AlignVCenter, title);
    }
    p->setPen(c.headerText);
    p->drawText(text, Qt::AlignLeft | Qt::AlignVCenter, title);
    p->restore();
}

static void paintTags(QPainter *p, int x, int cy, const QStringList &tags, const QColor &ring)
{
    for (int i = tags.size() - 1; i >= 0; --i) {
        const QPointF centre(x + 4.5 + i * 4.0, cy + 0.5);
        p->save();
        p->setRenderHint(QPainter::Antialiasing, true);
        p->setPen(QPen(ring, 1.0));
        p->setBrush(FileUtil::tagColor(tags[i]));
        p->drawEllipse(centre, 4.5, 4.5);
        p->restore();
    }
}

void ListDelegate::paint(QPainter *p, const QStyleOptionViewItem &opt, const QModelIndex &index) const
{
    const FinderColors &c = Theme::c();
    const bool sel = opt.state & QStyle::State_Selected;
    const bool focus = ViewKit::viewHasFocus(opt.widget);
    const QColor text = sel ? (focus ? c.listSelText : c.listSelTextInactive) : c.listText;
    QRect r = opt.rect;
    if (columnMode) {
        const QString heading = index.data(Roles::Heading).toString();
        if (!heading.isEmpty()) {
            paintHeading(p, QRect(r.x(), r.y(), r.width(), kHeadingHeight), heading);
            r.setTop(r.top() + kHeadingHeight);
        }
    }
    p->save();
    p->setFont(Theme::font(Theme::listTextPx()));

    if (columnMode) {
        const int text0 = FileUtil::prefs().columnIcons ? 29 : 9;
        const QString path = ViewKit::pathOf(index);
        if (sel)
            p->fillRect(r, focus ? c.listSel : c.listSelInactive);
        else if (!path.isEmpty() && DropHandler::dropTarget(opt.widget) == path)
            p->fillRect(r, QColor(c.listSel.red(), c.listSel.green(), c.listSel.blue(), 90));
        if (index.data(Roles::Hidden).toBool())
            p->setOpacity(0.5);
        if (FileUtil::prefs().columnIcons)
            index.data(Qt::DecorationRole).value<QIcon>().paint(p, QRect(r.x() + 7, r.y() + (r.height() - 16) / 2, 16, 16));
        const bool dir = ViewKit::isDir(index);
        p->setPen(text);
        ViewKit::elidedName(*p, QRect(r.x() + text0, r.y(), r.width() - text0 - (dir ? 20 : 6), r.height()),
                            index.data().toString(), Qt::AlignLeft | Qt::AlignVCenter);
        if (dir)
            Glyph::paint(*p, Glyph::Disclosure, QRectF(r.right() - 17, r.y() + (r.height() - 16) / 2.0, 16, 16),
                         sel && focus ? c.listSelText : c.disclosure);
        p->restore();
        return;
    }

    if (index.data(Roles::Hidden).toBool())
        p->setOpacity(0.5);
    switch (index.column()) {
    case Col::Name: {
        index.data(Qt::DecorationRole).value<QIcon>().paint(p, QRect(r.x() + 6, r.y() + (r.height() - 16) / 2, 16, 16));
        if (m_editing == index)
            break;
        const QStringList tags = index.data(Roles::Tags).toStringList();
        const int tagWidth = tags.isEmpty() ? 0 : 6 + 9 + (tags.size() - 1) * 4;
        const QRect tr(r.x() + 28, r.y(), qMax(0, r.width() - 32 - tagWidth), r.height());
        const QString name = p->fontMetrics().elidedText(index.data().toString(), Qt::ElideMiddle, tr.width());
        p->setPen(text);
        p->drawText(tr, Qt::AlignLeft | Qt::AlignVCenter, name);
        if (!tags.isEmpty())
            paintTags(p, tr.x() + p->fontMetrics().horizontalAdvance(name) + 6, r.center().y() - 4, tags,
                      sel ? (focus ? c.listSel : c.listSelInactive) : c.listBase);
        break;
    }
    case Col::Date:
    case Col::Created:
    case Col::LastOpened:
    case Col::Added: {
        p->setPen(sel ? text : c.listSecondary);
        const QRect tr(r.x() + 11, r.y(), r.width() - 15, r.height());
        const QDateTime dt = index.data(Roles::Date).toDateTime();
        QString s;
        for (int style = 0; style <= 3; ++style) {
            s = FileUtil::dateString(dt, style);
            if (p->fontMetrics().horizontalAdvance(s) <= tr.width())
                break;
        }
        ViewKit::elidedName(*p, tr, s, Qt::AlignLeft | Qt::AlignVCenter);
        break;
    }
    case Col::Size:
        p->setPen(sel ? text : c.listSecondary);
        ViewKit::elidedName(*p, QRect(r.x() + 4, r.y(), r.width() - 17, r.height()), index.data().toString(),
                            Qt::AlignRight | Qt::AlignVCenter);
        break;
    default:
        p->setPen(sel ? text : c.listSecondary);
        ViewKit::elidedName(*p, QRect(r.x() + 11, r.y(), r.width() - 15, r.height()), index.data().toString(),
                            Qt::AlignLeft | Qt::AlignVCenter);
        break;
    }
    p->restore();
}

QSize ListDelegate::sizeHint(const QStyleOptionViewItem &, const QModelIndex &index) const
{
    if (!columnMode && isHeading(index))
        return QSize(0, kHeadingHeight);
    const int w = QFontMetrics(Theme::font(Theme::listTextPx())).horizontalAdvance(index.data().toString()) + 40;
    const bool headed = columnMode && !index.data(Roles::Heading).toString().isEmpty();
    return QSize(w, Theme::rowHeight() + (headed ? kHeadingHeight : 0));
}

static QLineEdit *makeEditor(QWidget *parent, Qt::Alignment align)
{
    auto *le = new QLineEdit(parent);
    le->setFont(Theme::font(Theme::listTextPx()));
    le->setAlignment(align);
    le->setAutoFillBackground(true);
    const FinderColors &c = Theme::c();
    QPalette pal = le->palette();
    pal.setColor(QPalette::Base, c.listBase);
    pal.setColor(QPalette::Text, c.listText);
    pal.setColor(QPalette::Highlight, c.textSel);
    pal.setColor(QPalette::HighlightedText, c.textSelText);
    le->setPalette(pal);
    le->setStyleSheet(
        QStringLiteral("QLineEdit{background:%1;color:%2;border:1px solid %3;padding:0px 2px;"
                       "selection-background-color:%4;selection-color:%5;}")
            .arg(c.listBase.name(), c.listText.name(), c.focusRing.name(), c.textSel.name(), c.textSelText.name()));
    return le;
}

static void selectStem(QLineEdit *le, bool dir)
{
    QTimer::singleShot(0, le, [le, dir] {
        const QString t = le->text();
        const int dot = t.lastIndexOf(QLatin1Char('.'));
        if (!dir && dot > 0)
            le->setSelection(0, dot);
        else
            le->selectAll();
    });
}

QWidget *ListDelegate::createEditor(QWidget *parent, const QStyleOptionViewItem &, const QModelIndex &index) const
{
    m_editing = index;
    if (parent)
        parent->update();
    return makeEditor(parent, Qt::AlignLeft | Qt::AlignVCenter);
}

void ListDelegate::destroyEditor(QWidget *editor, const QModelIndex &index) const
{
    if (m_editing == index)
        m_editing = QPersistentModelIndex();
    QStyledItemDelegate::destroyEditor(editor, index);
}

void ListDelegate::setEditorData(QWidget *editor, const QModelIndex &index) const
{
    auto *le = static_cast<QLineEdit *>(editor);
    le->setText(index.data(Qt::EditRole).toString());
    selectStem(le, ViewKit::isDir(index));
}

void ListDelegate::updateEditorGeometry(QWidget *editor, const QStyleOptionViewItem &opt, const QModelIndex &index) const
{
    QRect r = opt.rect;
    r.setTop(r.bottom() + 1 - Theme::rowHeight()); // under a heading, if there is one
    const int x = r.x() + (columnMode ? (FileUtil::prefs().columnIcons ? 26 : 6) : 25);
    const int want = QFontMetrics(Theme::font(Theme::listTextPx())).horizontalAdvance(index.data(Qt::EditRole).toString()) + 24;
    editor->setGeometry(x, r.y(), qBound(80, want, r.right() - x), r.height());
}

FinderListView::FinderListView(QWidget *parent)
    : QTreeView(parent)
{
    setHeader(new FinderHeader(this));
    setItemDelegate(new ListDelegate(this));
    setUniformRowHeights(true);
    setRootIsDecorated(true);
    setIndentation(20);
    setAllColumnsShowFocus(true);
    setSelectionMode(ExtendedSelection);
    setSelectionBehavior(SelectRows);
    setEditTriggers(NoEditTriggers);
    setExpandsOnDoubleClick(false);
    setFrameShape(QFrame::NoFrame);
    setVerticalScrollMode(ScrollPerPixel);
    setHorizontalScrollMode(ScrollPerPixel);
    setSortingEnabled(false);
    header()->setSectionsClickable(true);
    header()->setSortIndicatorShown(true);
    setTextElideMode(Qt::ElideMiddle);
    setAttribute(Qt::WA_MacShowFocusRect, false);
    viewport()->setAutoFillBackground(false);
    connect(header(), &QHeaderView::sortIndicatorChanged, this, &FinderListView::sortRequested);
    applyTheme();
}

void FinderListView::applyTheme()
{
    QPalette pal = palette();
    pal.setColor(QPalette::Base, Theme::c().listBase);
    pal.setColor(QPalette::Window, Theme::c().listBase);
    pal.setColor(QPalette::Text, Theme::c().listText);
    setPalette(pal);
    ViewKit::styleScrollBars(this, Theme::c().listBase);
    viewport()->update();
    header()->viewport()->update();
}

void FinderListView::applyColumnLayout()
{
    static const int order[Col::Count] = {Col::Name, Col::Date, Col::Created, Col::LastOpened, Col::Added, Col::Size, Col::Kind,
                                          Col::Version, Col::Comments, Col::Tags};
    // By Col; those after Date are ListView.nib's.
    static const int widths[Col::Count] = {306, 97, 115, 181, 115, 135, 115, 70, 75, 181};
    QHeaderView *h = header();
    if (h->count() != Col::Count)
        return;
    for (int v = 0; v < Col::Count; ++v) {
        const int cur = h->visualIndex(order[v]);
        if (cur != v)
            h->moveSection(cur, v);
    }
    for (int l = 0; l < Col::Count; ++l)
        if (l != Col::Kind || columnShown(Col::Tags) || columnShown(Col::Version) || columnShown(Col::Comments))
            h->resizeSection(l, widths[l]);
    for (int l = 1; l < Col::Count; ++l)
        h->setSectionHidden(l, !columnShown(l));
}

void FinderListView::setGrouped(bool grouped)
{
    // Headings are taller than files.
    setUniformRowHeights(!grouped);
    setRootIsDecorated(!grouped);
    m_grouped = grouped;
}

void FinderListView::paintEvent(QPaintEvent *e)
{
    {
        QPainter p(viewport());
        const FinderColors &c = Theme::c();
        // Under the last file of a grouped list, stripes start anew.
        const int below = m_grouped && model() && model()->rowCount() > 0
                              ? visualRect(model()->index(model()->rowCount() - 1, 0)).bottom() + 1 : 0;
        const int off = m_grouped ? -below : verticalOffset();
        const int first = m_grouped ? 0 : off / Theme::rowHeight();
        for (int y = first * Theme::rowHeight() - off, k = first; y < viewport()->height(); y += Theme::rowHeight(), ++k)
            p.fillRect(0, y, viewport()->width(), Theme::rowHeight(), k % 2 == 0 ? c.listAlt : c.listBase);
    }
    QTreeView::paintEvent(e);
}

void FinderListView::drawRow(QPainter *p, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    const FinderColors &c = Theme::c();
    const int y = option.rect.y();
    const int h = option.rect.height();
    if (m_grouped && isHeading(index)) {
        paintHeading(p, QRect(0, y, viewport()->width(), h), index.data().toString());
        return;
    }
    const bool sel = selectionModel() && selectionModel()->isSelected(index);
    const bool focus = ViewKit::viewHasFocus(this);
    const int k = m_grouped ? index.row() : (y + verticalOffset()) / Theme::rowHeight();
    p->fillRect(QRect(0, y, viewport()->width(), h), sel ? (focus ? c.listSel : c.listSelInactive)
                                                          : (k % 2 == 0 ? c.listAlt : c.listBase));
    const QString path = ViewKit::pathOf(index);
    if (!sel && !path.isEmpty() && DropHandler::dropTarget(this) == path)
        p->fillRect(QRect(0, y, viewport()->width(), h), QColor(c.listSel.red(), c.listSel.green(), c.listSel.blue(), 90));

    int depth = 0;
    for (QModelIndex i = index.parent(); i.isValid() && i != rootIndex(); i = i.parent())
        ++depth;
    const int indent = indentation() * (depth + (rootIsDecorated() ? 1 : 0));

    QStyleOptionViewItem opt = option;
    if (sel)
        opt.state |= QStyle::State_Selected;
    else
        opt.state &= ~QStyle::State_Selected;
    const QHeaderView *hv = header();
    for (int v = 0; v < hv->count(); ++v) {
        const int logical = hv->logicalIndex(v);
        if (hv->isSectionHidden(logical))
            continue;
        QRect cell(hv->sectionViewportPosition(logical), y, hv->sectionSize(logical), h);
        if (cell.right() < 0 || cell.left() > viewport()->width())
            continue;
        if (logical == 0) {
            drawBranches(p, QRect(cell.x(), y, indent, h), index);
            cell.setLeft(cell.left() + indent);
        }
        opt.rect = cell;
        const QModelIndex ci = index.sibling(index.row(), logical);
        itemDelegate()->paint(p, opt, ci);
    }
}

void FinderListView::drawBranches(QPainter *p, const QRect &rect, const QModelIndex &index) const
{
    if (!model() || !model()->hasChildren(index) || !ViewKit::isDir(index))
        return;
    const bool sel = selectionModel() && selectionModel()->isSelected(index);
    const QRect slot(rect.right() - indentation() + 1, rect.y(), indentation(), rect.height());
    const QColor col = sel && ViewKit::viewHasFocus(this) ? Theme::c().listSelText : Theme::c().disclosure;
    Glyph::paint(*p, isExpanded(index) ? Glyph::DisclosureOpen : Glyph::Disclosure, QRectF(slot).translated(1, 0), col);
}

void FinderListView::focusInEvent(QFocusEvent *e)
{
    QTreeView::focusInEvent(e);
    viewport()->update();
}

void FinderListView::focusOutEvent(QFocusEvent *e)
{
    QTreeView::focusOutEvent(e);
    viewport()->update();
}

static QStringList wrapLabel(const QString &text, const QFont &font, int width)
{
    QStringList lines;
    QTextLayout layout(text, font);
    QTextOption to;
    to.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    layout.setTextOption(to);
    layout.beginLayout();
    for (;;) {
        QTextLine line = layout.createLine();
        if (!line.isValid())
            break;
        line.setLineWidth(width);
        if (lines.size() == 1) {
            lines << QFontMetrics(font).elidedText(text.mid(line.textStart()), Qt::ElideMiddle, width);
            break;
        }
        lines << text.mid(line.textStart(), line.textLength()).trimmed();
    }
    layout.endLayout();
    return lines;
}

static bool wantsThumbnail(const QString &path)
{
    if (path.isEmpty() || !FileUtil::prefs().iconPreview)
        return false;
    const QFileInfo fi(path);
    if (fi.isDir())
        return false;
    const QString mime = FileUtil::mimeName(fi);
    return mime.startsWith(QLatin1String("image/")) || mime.startsWith(QLatin1String("video/")) ||
           mime == QLatin1String("application/pdf") || AlbumArt::isMusic(path);
}

static void paintThumbnail(QPainter *p, const QImage &img, const QRect &box)
{
    QSize s = img.size().scaled(box.size() - QSize(6, 6), Qt::KeepAspectRatio);
    if (img.width() < s.width() && img.height() < s.height())
        s = img.size();
    const QRect r(box.x() + (box.width() - s.width()) / 2, box.bottom() - s.height() - 2, s.width(), s.height());
    p->save();
    p->setRenderHint(QPainter::Antialiasing, true);
    p->setRenderHint(QPainter::SmoothPixmapTransform, true);
    p->fillRect(r.adjusted(-2, -1, 3, 4), QColor(0, 0, 0, 22));
    p->fillRect(r.adjusted(-3, -3, 3, 3), QColor(0, 0, 0, 40));
    p->fillRect(r.adjusted(-2, -2, 2, 2), Qt::white);
    p->drawImage(r, img);
    p->restore();
}

QSize IconDelegate::cell(int px)
{
    if (FileUtil::prefs().labelRight) {
        const int gap = 24 * FileUtil::prefs().gridSpacing / 50;
        const int line = QFontMetrics(Theme::font(Theme::listTextPx())).height();
        return QSize(px + 130 + gap, qMax(px + 12, line * (FileUtil::prefs().itemInfo ? 3 : 2) + 6) + gap / 2);
    }
    const int apart = 44 * FileUtil::prefs().gridSpacing / 50;
    const int info = FileUtil::prefs().itemInfo ? QFontMetrics(Theme::font(Theme::listTextPx())).height() : 0;
    return QSize(qMax(px + apart, 56 + apart), px + 34 + apart * 16 / 44 + info);
}

// What "Show item info" writes under a name: how many items a folder holds, or
// how large a picture is.
static QString itemInfo(const QString &path)
{
    struct Known {
        QDateTime stamp;
        QString text;
    };
    static QHash<QString, Known> known;
    const QFileInfo fi(path);
    Known &k = known[path];
    if (k.stamp.isValid() && k.stamp == fi.lastModified())
        return k.text;
    k.stamp = fi.lastModified();
    k.text.clear();
    if (fi.isDir()) {
        const int n = int(QDir(path).entryList(QDir::AllEntries | QDir::NoDotAndDotDot).size());
        k.text = n == 0 ? QApplication::translate("Finder", "No items")
                 : n == 1 ? QApplication::translate("Finder", "1 item") : QApplication::translate("Finder", "%1 items").arg(n);
    } else if (FileUtil::mimeName(fi).startsWith(QLatin1String("image/"))) {
        const QSize size = QImageReader(path).size();
        if (size.isValid())
            k.text = QStringLiteral("%1 × %2").arg(size.width()).arg(size.height());
    }
    return k.text;
}

void IconDelegate::paint(QPainter *p, const QStyleOptionViewItem &opt, const QModelIndex &index) const
{
    if (isHeading(index)) {
        paintHeading(p, opt.rect, index.data().toString());
        return;
    }
    const FinderColors &c = Theme::c();
    const bool sel = opt.state & QStyle::State_Selected;
    const bool focus = ViewKit::viewHasFocus(opt.widget);
    const QRect r = opt.rect;
    const int s = iconSize;
    const bool beside = FileUtil::prefs().labelRight;
    const QRect iconRect = beside ? QRect(r.x() + 6, r.y() + (r.height() - s) / 2, s, s)
                                  : QRect(r.x() + (r.width() - s) / 2, r.y() + 6, s, s);
    const QString path = ViewKit::pathOf(index);

    p->save();
    p->setRenderHint(QPainter::Antialiasing, true);
    const bool dropping = !path.isEmpty() && DropHandler::dropTarget(opt.widget) == path;
    if (sel || dropping) {
        p->setPen(Qt::NoPen);
        p->setBrush(dropping ? QColor(c.listSel.red(), c.listSel.green(), c.listSel.blue(), 80) : c.iconSelBg);
        p->drawRoundedRect(QRectF(iconRect.adjusted(-4, -4, 4, 4)), 5, 5);
    }
    if (index.data(Roles::Hidden).toBool())
        p->setOpacity(0.5);
    QImage thumb;
    if (s >= 32 && wantsThumbnail(path))
        thumb = Thumbnails::instance().get(path);
    if (!thumb.isNull())
        paintThumbnail(p, thumb, iconRect);
    else
        p->drawPixmap(iconRect, iconPixmap(index.data(Qt::DecorationRole).value<QIcon>(), s, opt.widget));

    if (m_editing == index) {
        p->restore();
        return;
    }

    const QFont font = Theme::font(Theme::listTextPx());
    p->setFont(font);
    const QFontMetrics fm(font);
    const int lineH = fm.height();
    const int textLeft = iconRect.right() + 13;
    const QStringList lines = wrapLabel(index.data().toString(), font, beside ? r.right() - textLeft - 8 : r.width() - 14);
    const int rows = int(lines.size()) + (FileUtil::prefs().itemInfo ? 1 : 0);
    int y = beside ? r.y() + (r.height() - rows * lineH) / 2 : iconRect.bottom() + 7;
    const QStringList tags = index.data(Roles::Tags).toStringList();
    for (int i = 0; i < lines.size(); ++i) {
        const int tw = fm.horizontalAdvance(lines[i]);
        const int extra = (i == 0 && !tags.isEmpty()) ? 6 + 9 + (tags.size() - 1) * 4 : 0;
        const QRect lr(beside ? textLeft : r.x() + (r.width() - tw - extra) / 2, y, tw, lineH);
        if (sel) {
            p->setPen(Qt::NoPen);
            p->setBrush(focus ? c.labelSel : c.labelSelInactive);
            const QRectF pill = QRectF(lr.adjusted(-6, 0, 6 + extra, 0));
            p->drawRoundedRect(pill, pill.height() / 2, pill.height() / 2);
        }
        p->setPen(sel && focus ? c.listSelText : c.listText);
        p->drawText(lr, Qt::AlignCenter, lines[i]);
        if (extra)
            paintTags(p, lr.right() + 6, lr.center().y() - 4, tags, sel ? (focus ? c.labelSel : c.labelSelInactive) : c.listBase);
        y += lineH;
    }
    if (FileUtil::prefs().itemInfo) {
        const QString info = itemInfo(path);
        p->setPen(c.listSecondary);
        if (beside)
            p->drawText(QRect(textLeft, y, r.right() - textLeft, lineH), Qt::AlignLeft | Qt::AlignVCenter, info);
        else
            p->drawText(QRect(r.x(), y, r.width(), lineH), Qt::AlignCenter, info);
    }
    p->restore();
}

QSize IconDelegate::sizeHint(const QStyleOptionViewItem &opt, const QModelIndex &index) const
{
    // As wide as the view, so that it has a line to itself.
    if (isHeading(index)) {
        const auto *view = qobject_cast<const QAbstractItemView *>(opt.widget);
        return QSize(view ? view->viewport()->width() - 1 : 200, kHeadingHeight);
    }
    return cell(iconSize);
}

QWidget *IconDelegate::createEditor(QWidget *parent, const QStyleOptionViewItem &, const QModelIndex &index) const
{
    m_editing = index;
    if (parent)
        parent->update();
    return makeEditor(parent, Qt::AlignCenter);
}

void IconDelegate::destroyEditor(QWidget *editor, const QModelIndex &index) const
{
    if (m_editing == index)
        m_editing = QPersistentModelIndex();
    QStyledItemDelegate::destroyEditor(editor, index);
}

void IconDelegate::setEditorData(QWidget *editor, const QModelIndex &index) const
{
    auto *le = static_cast<QLineEdit *>(editor);
    le->setText(index.data(Qt::EditRole).toString());
    selectStem(le, ViewKit::isDir(index));
}

void IconDelegate::updateEditorGeometry(QWidget *editor, const QStyleOptionViewItem &opt, const QModelIndex &) const
{
    const QRect r = opt.rect;
    if (FileUtil::prefs().labelRight) {
        const int x = r.x() + iconSize + 14;
        editor->setGeometry(x, r.y() + (r.height() - Theme::rowHeight() - 2) / 2, r.right() - x, Theme::rowHeight() + 2);
        return;
    }
    editor->setGeometry(r.x() + 2, r.y() + 6 + iconSize + 5, r.width() - 4, Theme::rowHeight() + 2);
}

FinderIconView::FinderIconView(QWidget *parent)
    : QListView(parent)
    , m_delegate(new IconDelegate(this))
{
    setItemDelegate(m_delegate);
    setViewMode(IconMode);
    setMovement(Static);
    setResizeMode(Adjust);
    setFlow(LeftToRight);
    setWrapping(true);
    setUniformItemSizes(true);
    setSelectionMode(ExtendedSelection);
    setEditTriggers(NoEditTriggers);
    setFrameShape(QFrame::NoFrame);
    setVerticalScrollMode(ScrollPerPixel);
    setSpacing(0);
    setWordWrap(true);
    setSelectionRectVisible(true);
    setLayoutMode(Batched);
    setBatchSize(300);
    setAttribute(Qt::WA_MacShowFocusRect, false);
    setIconPixels(64);
    connect(&Thumbnails::instance(), &Thumbnails::ready, viewport(), [this] { viewport()->update(); });
    applyTheme();
}

void FinderIconView::paintEvent(QPaintEvent *e)
{
    // Not left to the style, which may be a dark one under light windows.
    QPainter p(viewport());
    p.fillRect(e->rect(), m_background.isValid() ? m_background : Theme::c().listBase);
    if (!m_picture.isNull())
        p.drawPixmap(0, 0, m_picture);
    p.end();
    QListView::paintEvent(e);
}

void FinderIconView::setBackground(const QColor &color, const QString &picture)
{
    m_background = color;
    if (picture != m_picturePath) {
        m_picturePath = picture;
        m_picture = picture.isEmpty() ? QPixmap() : QPixmap(picture);
    }
    viewport()->update();
}

void FinderIconView::applyTheme()
{
    QPalette pal = palette();
    pal.setColor(QPalette::Base, Theme::c().listBase);
    pal.setColor(QPalette::Window, Theme::c().listBase);
    pal.setColor(QPalette::Text, Theme::c().listText);
    pal.setColor(QPalette::Highlight, Theme::c().listSel);
    setPalette(pal);
    ViewKit::styleScrollBars(this, Theme::c().listBase);
    viewport()->update();
}

void FinderIconView::setIconPixels(int px)
{
    m_delegate->iconSize = px;
    setIconSize(QSize(px, px));
    setGridSize(m_grouped ? QSize() : IconDelegate::cell(px));
    doItemsLayout();
}

void FinderIconView::setGrouped(bool grouped)
{
    if (grouped == m_grouped)
        return;
    m_grouped = grouped;
    setUniformItemSizes(!grouped);
    setIconPixels(iconPixels());
}

void FinderIconView::focusInEvent(QFocusEvent *e)
{
    QListView::focusInEvent(e);
    viewport()->update();
}

void FinderIconView::focusOutEvent(QFocusEvent *e)
{
    QListView::focusOutEvent(e);
    viewport()->update();
}

PreviewPane::PreviewPane(QWidget *parent)
    : QWidget(parent)
{
    setMinimumWidth(240);
    setMouseTracking(true);
    connect(&Thumbnails::instance(), &Thumbnails::ready, this, [this](const QString &p) {
        if (p == m_path)
            update();
    });
}

void PreviewPane::setPath(const QString &path)
{
    if (path == m_path)
        return;
    m_path = path;
#ifdef HAVE_MULTIMEDIA
    if (m_media)
        m_media->setSource(MediaPreview::isMedia(path) ? path : QString());
#endif
    update();
}

bool PreviewPane::eventFilter(QObject *o, QEvent *e)
{
    if (o == parentWidget() && e->type() == QEvent::Resize)
        resize(qMax(minimumWidth(), parentWidget()->width()), parentWidget()->height());
    return QWidget::eventFilter(o, e);
}

void PreviewPane::mousePressEvent(QMouseEvent *e)
{
#ifdef HAVE_MULTIMEDIA
    if (e->button() == Qt::LeftButton && m_box.contains(e->pos()) && MediaPreview::isMedia(m_path)) {
        if (!m_media) {
            m_media = new MediaPreview(this);
            connect(m_media, &MediaPreview::changed, this, qOverload<>(&QWidget::update));
        }
        m_media->setSource(m_path);
        m_media->toggle();
        return;
    }
#endif
    QWidget::mousePressEvent(e);
}

void PreviewPane::mouseMoveEvent(QMouseEvent *e)
{
    const bool hover = m_box.contains(e->pos());
    if (hover != m_hover) {
        m_hover = hover;
        update();
    }
    QWidget::mouseMoveEvent(e);
}

void PreviewPane::leaveEvent(QEvent *e)
{
    m_hover = false;
    update();
    QWidget::leaveEvent(e);
}

void PreviewPane::hideEvent(QHideEvent *e)
{
#ifdef HAVE_MULTIMEDIA
    if (m_media)
        m_media->stop();
#endif
    QWidget::hideEvent(e);
}

void PreviewPane::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    const FinderColors &c = Theme::c();
    p.fillRect(rect(), c.listBase);
    if (m_path.isEmpty() || !FileUtil::prefs().previewColumn)
        return;
    const QFileInfo fi(m_path);
#ifdef HAVE_MULTIMEDIA
    const bool media = MediaPreview::isMedia(m_path);
#else
    const bool media = false;
#endif
    const int s = media ? qMin(220, width() - 40) : qMin(128, width() - 40);
    const QRect box((width() - s) / 2, 24, s, s);
    m_box = media ? box : QRect();
    const QImage thumb = wantsThumbnail(m_path) ? Thumbnails::instance().get(m_path) : QImage();
#ifdef HAVE_MULTIMEDIA
    const QImage frame = m_media && m_media->source() == m_path && m_media->started() ? m_media->frame() : QImage();
#else
    const QImage frame;
#endif
    if (!frame.isNull()) {
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        const QSize fs = frame.size().scaled(box.size(), Qt::KeepAspectRatio);
        const QRect fr(box.center().x() - fs.width() / 2, box.center().y() - fs.height() / 2, fs.width(), fs.height());
        p.fillRect(fr, Qt::black);
        p.drawImage(fr, frame);
    } else if (!thumb.isNull()) {
        paintThumbnail(&p, thumb, box);
    } else {
        p.drawPixmap(box, iconPixmap(FileUtil::icon(fi), s, this));
    }
#ifdef HAVE_MULTIMEDIA
    if (media) {
        const bool playing = m_media && m_media->source() == m_path && m_media->playing();
        if (!playing || m_hover || !MediaPreview::isVideo(m_path))
            MediaControls::paintPlayButton(p, QRectF(box).center(), qMin(26.0, s / 5.0),
                                           m_media && m_media->source() == m_path ? m_media : nullptr);
    }
#endif

    int y = box.bottom() + 14;
    p.setFont(Theme::font(12, true));
    p.setPen(c.listText);
    ViewKit::elidedName(p, QRect(10, y, width() - 20, 18), FileUtil::displayName(fi), Qt::AlignCenter);
    y += 18;
    p.setFont(Theme::font(11));
    p.setPen(c.listSecondary);
    ViewKit::elidedName(p, QRect(10, y, width() - 20, 16),
                        fi.isDir() ? FileUtil::kind(fi)
                                   : FileUtil::kind(fi) + QStringLiteral(" - ") + FileUtil::sizeString(fi.size()),
                        Qt::AlignCenter);
    y += 26;
    const QList<QPair<QString, QString>> rows = {
        {QApplication::translate("Finder", "Created"), FileUtil::dateString(fi.birthTime().isValid() ? fi.birthTime() : fi.metadataChangeTime())},
        {QApplication::translate("Finder", "Modified"), FileUtil::dateString(fi.lastModified())},
        {QApplication::translate("Finder", "Last opened"), FileUtil::dateString(fi.lastRead())},
    };
    const int mid = width() / 2 - 20;
    for (const auto &row : rows) {
        p.setPen(c.listSecondary);
        p.drawText(QRect(4, y, mid - 8, 16), Qt::AlignRight | Qt::AlignVCenter, row.first);
        p.setPen(c.listText);
        ViewKit::elidedName(p, QRect(mid, y, width() - mid - 6, 16), row.second, Qt::AlignLeft | Qt::AlignVCenter);
        y += 16;
    }
}

namespace {
class ColumnList : public QListView {
public:
    using QListView::QListView;
    QSize sizeHint() const override { return QSize(230, 300); }

protected:
    void paintEvent(QPaintEvent *e) override
    {
        QPainter(viewport()).fillRect(e->rect(), Theme::c().listBase);
        QListView::paintEvent(e);
        QPainter p(viewport());
        p.fillRect(QRect(viewport()->width() - 1, 0, 1, viewport()->height()), Theme::c().columnLine);
    }
    void mousePressEvent(QMouseEvent *e) override
    {
        // A heading is not part of the file below it.
        const QModelIndex at = indexAt(e->pos());
        if (at.isValid() && e->pos().y() < visualRect(at).bottom() + 1 - Theme::rowHeight()) {
            e->accept();
            return;
        }
        QListView::mousePressEvent(e);
    }
    void focusInEvent(QFocusEvent *e) override
    {
        QListView::focusInEvent(e);
        viewport()->update();
    }
    void focusOutEvent(QFocusEvent *e) override
    {
        QListView::focusOutEvent(e);
        viewport()->update();
    }
};
}

FinderColumnView::FinderColumnView(QWidget *parent)
    : QColumnView(parent)
    , m_preview(new PreviewPane)
{
    auto *d = new ListDelegate(this);
    d->columnMode = true;
    setItemDelegate(d);
    setFrameShape(QFrame::NoFrame);
    setResizeGripsVisible(false);
    setSelectionMode(ExtendedSelection);
    setEditTriggers(NoEditTriggers);
    setAttribute(Qt::WA_MacShowFocusRect, false);
    setPreviewWidget(m_preview);
    // QColumnView only fits the preview when it is first shown.
    m_preview->parentWidget()->installEventFilter(m_preview);
    connect(this, &QColumnView::updatePreviewWidget, this,
            [this](const QModelIndex &i) { m_preview->setPath(ViewKit::pathOf(i)); });
    applyTheme();
}

void FinderColumnView::paintEvent(QPaintEvent *e)
{
    QPainter(viewport()).fillRect(e->rect(), Theme::c().listBase);
    QColumnView::paintEvent(e);
}

void FinderColumnView::applyTheme()
{
    QPalette pal = palette();
    pal.setColor(QPalette::Base, Theme::c().listBase);
    pal.setColor(QPalette::Window, Theme::c().listBase);
    pal.setColor(QPalette::Text, Theme::c().listText);
    setPalette(pal);
    ViewKit::styleScrollBars(this, Theme::c().listBase);
    for (QAbstractItemView *v : findChildren<QAbstractItemView *>())
        ViewKit::styleScrollBars(v, Theme::c().listBase);
    viewport()->update();
}

QAbstractItemView *FinderColumnView::createColumn(const QModelIndex &index)
{
    auto *view = new ColumnList(viewport());
    view->setFrameShape(QFrame::NoFrame);
    view->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    view->setMinimumWidth(100);
    view->setAttribute(Qt::WA_MacShowFocusRect, false);
    view->setUniformItemSizes(!m_grouped);
    view->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    initializeColumn(view);
    view->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    view->setRootIndex(index);
    if (model()->canFetchMore(index))
        model()->fetchMore(index);
    ViewKit::styleScrollBars(view, Theme::c().listBase);
    emit columnCreated(view);
    return view;
}

void FinderColumnView::setGrouped(bool grouped)
{
    m_grouped = grouped;
    for (QListView *v : findChildren<QListView *>()) {
        v->setUniformItemSizes(!grouped);
        v->doItemsLayout();
    }
}

QAbstractItemView *FinderColumnView::focusColumn() const
{
    const QWidget *f = QApplication::focusWidget();
    for (QAbstractItemView *v : findChildren<QAbstractItemView *>())
        if (v != m_preview->parent() && (v == f || v->isAncestorOf(f)) && v->rootIndex().isValid())
            return v;
    QAbstractItemView *best = nullptr;
    for (QAbstractItemView *v : findChildren<QAbstractItemView *>()) {
        if (!qobject_cast<QListView *>(v))
            continue;
        if (!best)
            best = v;
        if (selectionModel()) {
            for (const QModelIndex &i : selectionModel()->selectedIndexes())
                if (i.parent() == v->rootIndex())
                    best = v;
        }
    }
    return best;
}

namespace {
QPointF mousePos(const QMouseEvent *e)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    return e->position();
#else
    return e->localPos();
#endif
}

const qreal kSideAngle = 66.0;
const qreal kFirstGap = 0.80;
const qreal kSpacing = 0.22;
const qreal kSideDepth = 0.55;
const qreal kFocal = 2.4;
const qreal kReflection = 0.58;
const qreal kStiffness = 10.5;
}

CoverFlow::CoverFlow(QAbstractItemView *list, QWidget *parent)
    : QWidget(parent)
    , m_list(list)
{
    setFocusPolicy(Qt::ClickFocus);
    setMinimumHeight(150);
    setAttribute(Qt::WA_OpaquePaintEvent);
    m_tick.setInterval(16);
    m_tick.setTimerType(Qt::PreciseTimer);
    connect(&m_tick, &QTimer::timeout, this, &CoverFlow::tick);
    connect(&Thumbnails::instance(), &Thumbnails::ready, this, [this](const QString &path) {
        for (auto it = m_cards.begin(); it != m_cards.end();) {
            if (it.key().startsWith(path + QLatin1Char('@')))
                it = m_cards.erase(it);
            else
                ++it;
        }
        update();
    });
}

void CoverFlow::reset()
{
    m_cards.clear();
    m_tick.stop();
    if (m_watched != m_list->model()) {
        if (m_watched)
            disconnect(m_watched, nullptr, this, nullptr);
        m_watched = m_list->model();
        if (m_watched) {
            auto stale = [this] {
                m_filesKnown = false;
                update();
            };
            connect(m_watched, &QAbstractItemModel::rowsInserted, this, stale);
            connect(m_watched, &QAbstractItemModel::rowsRemoved, this, stale);
            connect(m_watched, &QAbstractItemModel::layoutChanged, this, stale);
            connect(m_watched, &QAbstractItemModel::modelReset, this, stale);
        }
    }
    m_filesKnown = false;
    m_pos = m_target = currentPlace();
    m_vel = 0;
    disconnect(m_currentConn);
    if (m_list->selectionModel()) {
        m_currentConn = connect(m_list->selectionModel(), &QItemSelectionModel::currentChanged, this,
                                [this](const QModelIndex &cur) {
                                    if (!cur.isValid() || cur.parent() != m_list->rootIndex())
                                        return;
                                    if (!m_dragging)
                                        glideTo(currentPlace());
                                });
    }
    update();
}

void CoverFlow::glideTo(qreal target)
{
    m_target = target;
    if (!m_tick.isActive()) {
        m_clock.restart();
        m_tick.start();
    }
}

void CoverFlow::tick()
{
    qreal dt = qMin<qreal>(m_clock.restart() / 1000.0, 0.05);
    const qreal w = kStiffness;
    while (dt > 0) {
        const qreal h = qMin<qreal>(dt, 0.004);
        const qreal accel = w * w * (m_target - m_pos) - 2 * w * m_vel;
        m_vel += accel * h;
        m_pos += m_vel * h;
        dt -= h;
    }
    if (std::abs(m_target - m_pos) < 0.0005 && std::abs(m_vel) < 0.005) {
        m_pos = m_target;
        m_vel = 0;
        m_tick.stop();
    }
    update();
}

QModelIndex CoverFlow::itemAt(int row) const
{
    return m_list->model() && row >= 0 && row < files().size() ? m_list->model()->index(files()[row], 0, m_list->rootIndex())
                                                               : QModelIndex();
}

// The model's rows that are files, not headings of groups.
const QVector<int> &CoverFlow::files() const
{
    if (!m_filesKnown) {
        m_filesKnown = true;
        m_files.clear();
        const QAbstractItemModel *model = m_list->model();
        const int n = model ? model->rowCount(m_list->rootIndex()) : 0;
        for (int r = 0; r < n; ++r)
            if (!isHeading(model->index(r, 0, m_list->rootIndex())))
                m_files << r;
    }
    return m_files;
}

int CoverFlow::currentPlace() const
{
    const auto it = std::lower_bound(files().begin(), files().end(), m_list->currentIndex().row());
    return qBound(0, int(it - files().begin()), qMax(0, int(files().size()) - 1));
}

int CoverFlow::rowCount() const
{
    return int(files().size());
}

void CoverFlow::stepTo(int row)
{
    const int n = rowCount();
    if (n == 0)
        return;
    const QModelIndex idx = itemAt(qBound(0, row, n - 1));
    m_list->selectionModel()->setCurrentIndex(idx, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    m_list->scrollTo(idx);
}

QImage CoverFlow::card(const QModelIndex &index, int size)
{
    const QString path = ViewKit::pathOf(index);
    const QString key = path + QLatin1Char('@') + QString::number(size);
    auto it = m_cards.constFind(key);
    if (it != m_cards.constEnd())
        return *it;

    const qreal dpr = qMin(devicePixelRatioF(), 1.25);
    const int reflect = int(size * kReflection);
    QImage top(QSize(size, size) * dpr, QImage::Format_ARGB32_Premultiplied);
    top.setDevicePixelRatio(dpr);
    top.fill(Qt::transparent);
    {
        QPainter tp(&top);
        tp.setRenderHint(QPainter::SmoothPixmapTransform, true);
        const QImage thumb = wantsThumbnail(path) ? Thumbnails::instance().get(path) : QImage();
        if (!thumb.isNull()) {
            QSize s = thumb.size().scaled(QSize(size, size), Qt::KeepAspectRatio);
            tp.drawImage(QRect((size - s.width()) / 2, size - s.height(), s.width(), s.height()), thumb);
        } else {
            tp.drawPixmap(QRect(0, 0, size, size), iconPixmap(index.data(Qt::DecorationRole).value<QIcon>(), size, this));
        }
    }
    // Trim transparent bottom padding so the icon and its reflection meet flush on the floor.
    int bottomPx = top.height() - 1;
    while (bottomPx > 0) {
        const QRgb *row = reinterpret_cast<const QRgb *>(top.constScanLine(bottomPx));
        bool any = false;
        for (int x = 0; x < top.width(); ++x) {
            if (qAlpha(row[x]) > 8) {
                any = true;
                break;
            }
        }
        if (any)
            break;
        --bottomPx;
    }
    const qreal padBottom = qMax(0.0, size - (bottomPx + 1) / dpr);

    QImage img(QSize(size, size + reflect) * dpr, QImage::Format_ARGB32_Premultiplied);
    img.setDevicePixelRatio(dpr);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    p.drawImage(QPointF(0, padBottom), top);
    p.save();
    p.translate(0, 2 * size - padBottom);
    p.scale(1, -1);
    p.setOpacity(0.46);
    p.drawImage(QPointF(0, 0), top);
    p.restore();
    p.setCompositionMode(QPainter::CompositionMode_DestinationIn);
    QLinearGradient fade(0, size, 0, size + reflect);
    fade.setColorAt(0, QColor(0, 0, 0, 200));
    fade.setColorAt(0.65, QColor(0, 0, 0, 48));
    fade.setColorAt(1, QColor(0, 0, 0, 0));
    p.fillRect(QRect(0, size, size, reflect), fade);
    p.end();
    if (m_cards.size() > 160)
        m_cards.clear();
    m_cards.insert(key, img);
    return img;
}

QRectF CoverFlow::trackRect() const
{
    const qreal w = qBound(120.0, width() * 0.5, 520.0);
    return QRectF((width() - w) / 2.0, height() - 22.5, w, 13);
}

QRectF CoverFlow::knobRect() const
{
    const int n = rowCount();
    const QRectF t = trackRect();
    const qreal w = qMax(36.0, t.width() * qMin(1.0, 9.0 / qMax(1, n)));
    const qreal f = n > 1 ? qBound(0.0, m_pos / (n - 1), 1.0) : 0;
    return QRectF(t.left() + (t.width() - w) * f, t.top(), w, t.height());
}

void CoverFlow::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    if (m_bgCache.size() != size()) {
        m_bgCache = QPixmap(size());
        QPainter bp(&m_bgCache);
        QLinearGradient bg(0, 0, 0, height());
        bg.setColorAt(0, QColor(18, 18, 20));
        bg.setColorAt(0.55, QColor(8, 8, 9));
        bg.setColorAt(1, QColor(2, 2, 3));
        bp.fillRect(rect(), bg);
        QRadialGradient glow(QPointF(width() / 2.0, height() * 0.56), qMax(width(), height()) * 0.45);
        glow.setColorAt(0, QColor(42, 44, 48, 110));
        glow.setColorAt(1, QColor(0, 0, 0, 0));
        bp.fillRect(rect(), glow);
        bp.fillRect(QRect(0, height() - 1, width(), 1), QColor(0, 0, 0));
    }
    p.drawPixmap(0, 0, m_bgCache);
    m_slots.clear();
    const int n = rowCount();
    if (n == 0)
        return;

    const bool scroller = n > 1;
    const qreal textRoom = 26 + (scroller ? 26 : 0);
    const int size = int(qBound(56.0, (height() - textRoom - 18.0) * 0.78, 340.0));
    const int texSize = qMin(size, 220);
    const qreal texReflect = texSize * kReflection;
    const qreal floorY = qMin(height() - textRoom - 6.0, qMax(size + 12.0, height() * 0.72));
    const qreal half = size / 2.0, reflect = size * kReflection;
    const qreal midY = floorY - half;
    const qreal cx = width() / 2.0;
    const qreal focal = kFocal * size;
    const int lo = qMax(0, int(std::floor(m_pos)) - 9);
    const int hi = qMin(n - 1, int(std::ceil(m_pos)) + 9);
    QVector<int> order;
    for (int i = lo; i <= hi; ++i)
        order << i;
    std::sort(order.begin(), order.end(),
              [this](int a, int b) { return std::abs(a - m_pos) > std::abs(b - m_pos); });

    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QPolygonF source({QPointF(0, 0), QPointF(texSize, 0), QPointF(texSize, texSize + texReflect), QPointF(0, texSize + texReflect)});
    for (int i : order) {
        const qreal d = i - m_pos;
        const qreal t = qBound(-1.0, d, 1.0);
        const qreal side = std::abs(t);
        const qreal xc = (t * kFirstGap + (std::abs(d) > 1 ? (d - t) * kSpacing : 0)) * size;
        const qreal zc = side * kSideDepth * size;
        const qreal theta = qDegreesToRadians(t * kSideAngle);
        auto project = [&](qreal lx, qreal y) {
            const qreal x = xc + lx * std::cos(theta);
            const qreal z = zc - lx * std::sin(theta);
            const qreal k = focal / (focal + z);
            return QPointF(cx + x * k, midY + y * k);
        };
        const QPolygonF quad({project(-half, -half), project(half, -half), project(half, half + reflect), project(-half, half + reflect)});
        if (quad.boundingRect().right() < -50 || quad.boundingRect().left() > width() + 50)
            continue;
        const QImage img = card(itemAt(i), texSize);
        QTransform tr;
        if (!QTransform::quadToQuad(source, quad, tr))
            continue;
        p.setTransform(tr);
        if (std::abs(d) > 1.2)
            p.setOpacity(qMax(0.45, 1.0 - (std::abs(d) - 1.2) * 0.07));
        p.drawImage(QRectF(0, 0, texSize, texSize + texReflect), img);
        p.setOpacity(1.0);
        p.resetTransform();
        m_slots.prepend({i, QPolygonF({project(-half, -half), project(half, -half), project(half, half), project(-half, half)})});
    }

    const QModelIndex cur = itemAt(qBound(0, qRound(m_pos), n - 1));
    const int ty = int(height() - textRoom + 4);
    p.setFont(Theme::font(12, true));
    p.setPen(QColor(236, 236, 236));
    ViewKit::elidedName(p, QRect(20, ty, width() - 40, 18), cur.data().toString(), Qt::AlignCenter);

    if (scroller) {
        const QRectF track = trackRect().adjusted(0.5, 0.5, -0.5, -0.5);
        QLinearGradient tg(track.topLeft(), track.bottomLeft());
        tg.setColorAt(0, QColor(8, 8, 8));
        tg.setColorAt(1, QColor(28, 28, 29));
        p.setPen(QPen(QColor(64, 64, 66), 1));
        p.setBrush(tg);
        p.drawRoundedRect(track, track.height() / 2, track.height() / 2);
        const QRectF knob = knobRect().adjusted(1.5, 1.5, -1.5, -1.5);
        QLinearGradient kg(knob.topLeft(), knob.bottomLeft());
        kg.setColorAt(0, QColor(m_dragging ? 150 : 128, m_dragging ? 150 : 128, m_dragging ? 152 : 130));
        kg.setColorAt(1, QColor(m_dragging ? 98 : 80, m_dragging ? 98 : 80, m_dragging ? 100 : 82));
        p.setPen(QPen(QColor(0, 0, 0, 200), 1));
        p.setBrush(kg);
        p.drawRoundedRect(knob, knob.height() / 2, knob.height() / 2);
    }
}

void CoverFlow::resizeEvent(QResizeEvent *e)
{
    QWidget::resizeEvent(e);
    m_bgCache = QPixmap();
    m_cards.clear();
}

void CoverFlow::dragKnob(qreal x)
{
    const int n = rowCount();
    if (n < 2)
        return;
    const QRectF t = trackRect();
    const qreal w = knobRect().width();
    const qreal f = qBound(0.0, (x - m_dragGrab - t.left()) / qMax(1.0, t.width() - w), 1.0);
    glideTo(f * (n - 1));
    const int row = qRound(f * (n - 1));
    if (row != currentPlace())
        stepTo(row);
}

void CoverFlow::mousePressEvent(QMouseEvent *e)
{
    const QPointF pos = mousePos(e);
    if (rowCount() > 1 && trackRect().adjusted(0, -4, 0, 4).contains(pos)) {
        const QRectF knob = knobRect();
        m_dragging = true;
        m_dragGrab = knob.contains(QPointF(pos.x(), knob.center().y())) ? pos.x() - knob.left() : knob.width() / 2;
        dragKnob(pos.x());
        update();
        return;
    }
    for (const Slot &s : m_slots) {
        if (s.quad.containsPoint(pos, Qt::OddEvenFill)) {
            if (s.row != currentPlace())
                stepTo(s.row);
            return;
        }
    }
}

void CoverFlow::mouseMoveEvent(QMouseEvent *e)
{
    if (m_dragging)
        dragKnob(mousePos(e).x());
}

void CoverFlow::mouseReleaseEvent(QMouseEvent *)
{
    if (!m_dragging)
        return;
    m_dragging = false;
    glideTo(currentPlace());
    update();
}

void CoverFlow::wheelEvent(QWheelEvent *e)
{
    const QPoint d = e->angleDelta();
    m_wheel += std::abs(d.x()) > std::abs(d.y()) ? -d.x() : -d.y();
    while (std::abs(m_wheel) >= 120) {
        const int step = m_wheel > 0 ? 1 : -1;
        m_wheel -= step * 120;
        stepTo(currentPlace() + step);
    }
    e->accept();
}

void CoverFlow::keyPressEvent(QKeyEvent *e)
{
    const int cur = currentPlace();
    if (e->key() == Qt::Key_Left)
        stepTo(cur - 1);
    else if (e->key() == Qt::Key_Right)
        stepTo(cur + 1);
    else
        QApplication::sendEvent(m_list, e);
}
