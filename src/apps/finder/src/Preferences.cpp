// Finder's Preferences as OS X 10.9.5 has them. Frames, titles and wiring are
// those of PreferencesWindow.nib; docs/re/RE_SPEC_FinderPreferences.md says what
// was read from where, and what is a guess.

#include "Alert.h"
#include "DesktopMenu.h"
#include "FilePanel.h"
#include "FileUtil.h"
#include "Glyphs.h"
#include "Models.h"
#include "PaneControls.h"
#include "Panels.h"
#include "Servers.h"
#include "Sidebar.h"
#include "TagActions.h"
#include "Theme.h"
#include "Views.h"
#include "WindowOrigin.h"

#include <QColorDialog>
#include <QDragEnterEvent>
#include <QImageReader>
#include <QAbstractSlider>
#include <QApplication>
#include <QDir>
#include <QDrag>
#include <QFile>
#include <QHash>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QProcess>
#include <QSettings>
#include <QSlider>
#include <QVariantAnimation>
#include <QStandardPaths>
#include <QStyledItemDelegate>
#include <QSysInfo>
#include <QThreadPool>
#include <QTimer>

#include <QtMath>

#include <functional>
#include <memory>

#include <cmath>

using namespace PaneControls;

namespace {
constexpr int kBarHeight = 56;
constexpr int kTicks = 7;
// How long each tick waits: a sixth of a second more than the one before.
constexpr int kDelays[kTicks] = {167, 334, 501, 668, 835, 1002, 1169};
constexpr char kTagMime[] = "application/x-darwinism-tag";
constexpr char kFavoriteTagMime[] = "application/x-darwinism-favorite-tag";

QString tr(const char *text)
{
    return QApplication::translate("Finder", text);
}

// The slider with ticks below it, which only stops on them.
class TickSlider : public QAbstractSlider {
public:
    explicit TickSlider(QWidget *parent)
        : QAbstractSlider(parent)
    {
        setRange(0, kTicks - 1);
        setPageStep(1);
        setOrientation(Qt::Horizontal);
        setFocusPolicy(Qt::TabFocus);
        setAccessibleName(tr("Delay:"));
    }

protected:
    qreal tickX(int i) const { return 10.5 + i * (width() - 21.0) / (kTicks - 1); }
    void setFromX(int x)
    {
        setValue(qBound(0, qRound((x - 10.5) * (kTicks - 1) / (width() - 21.0)), kTicks - 1));
    }
    void mousePressEvent(QMouseEvent *e) override
    {
        if (e->button() != Qt::LeftButton)
            return;
        setSliderDown(true);
        setFromX(e->pos().x());
        update();
    }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (isSliderDown())
            setFromX(e->pos().x());
    }
    void mouseReleaseEvent(QMouseEvent *) override
    {
        setSliderDown(false);
        update();
    }
    void sliderChange(SliderChange change) override
    {
        QAbstractSlider::sliderChange(change);
        update();
    }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        p.setOpacity(isEnabled() ? 1 : 0.5);
        const QRect track(3, 8, width() - 6, 5);
        const QImage trackArt = controlArt(QStringLiteral("slider-track"), p);
        if (!trackArt.isNull()) {
            drawSliced(p, track, trackArt, QMargins(3, 2, 3, 2));
        } else {
            p.setPen(QColor(140, 140, 140));
            p.setBrush(QColor(200, 200, 200));
            p.drawRoundedRect(QRectF(track).adjusted(0.5, 0.5, -0.5, -0.5), 2, 2);
        }
        const QImage tick = preferencesArt(QStringLiteral("slider-tick"), p);
        for (int i = 0; i < kTicks; ++i) {
            const QRect at(int(tickX(i)), 21, 1, 4);
            if (tick.isNull())
                p.fillRect(at, QColor(113, 113, 113, 166));
            else
                p.drawImage(at, tick);
        }
        p.setOpacity(1);
        const QString state = !isEnabled() ? QStringLiteral("-disabled") : isSliderDown() ? QStringLiteral("-pressed") : QString();
        const QRect thumb(int(tickX(value())) - 9, 1, 19, 22);
        const QImage art = preferencesArt(QStringLiteral("slider-thumb") + state, p);
        if (!art.isNull()) {
            p.drawImage(thumb, art);
            return;
        }
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setPen(QColor(110, 110, 110));
        p.setBrush(isSliderDown() ? QColor(215, 215, 215) : QColor(250, 250, 250));
        const qreal cx = thumb.center().x() + 0.5;
        p.drawPolygon(QPolygonF({QPointF(cx - 6, 3), QPointF(cx + 6, 3), QPointF(cx + 6, 13), QPointF(cx, 20), QPointF(cx - 6, 13)}));
    }
};

// The window's toolbar: four pictures with labels, one of them chosen.
class ToolBar : public QWidget {
public:
    struct Item {
        QString text, art;
        int x = 0, width = 0;
    };
    std::function<void(int)> chosen;

    explicit ToolBar(QWidget *parent)
        : QWidget(parent)
    {
        const QFontMetricsF fm(Theme::font(11));
        int x = 4;
        for (const char *const *name : {kGeneral, kTags, kSidebar, kAdvanced}) {
            Item item{tr(name[0]), QString::fromLatin1(name[1])};
            item.x = x;
            item.width = qMax(32, qCeil(fm.horizontalAdvance(item.text))) + 10;
            x += item.width;
            m_items.append(item);
        }
    }
    int current() const { return m_current; }
    void setCurrent(int index)
    {
        m_current = index;
        update();
    }

protected:
    static constexpr const char *kGeneral[2] = {"General", "general"};
    static constexpr const char *kTags[2] = {"Tags", "tags"};
    static constexpr const char *kSidebar[2] = {"Sidebar", "sidebar"};
    static constexpr const char *kAdvanced[2] = {"Advanced", "advanced"};

    int hit(const QPoint &pos) const
    {
        for (int i = 0; i < m_items.size(); ++i)
            if (rect().contains(pos) && pos.x() >= m_items[i].x && pos.x() < m_items[i].x + m_items[i].width)
                return i;
        return -1;
    }
    void mousePressEvent(QMouseEvent *e) override
    {
        m_pressed = e->button() == Qt::LeftButton ? hit(e->pos()) : -1;
        if (m_pressed < 0)
            e->ignore(); // The rest of the bar moves the window.
        update();
    }
    void mouseReleaseEvent(QMouseEvent *e) override
    {
        const int pressed = m_pressed;
        m_pressed = -1;
        update();
        if (pressed >= 0 && hit(e->pos()) == pressed)
            chosen(pressed);
    }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        const FinderColors &c = Theme::c();
        const bool active = window()->isActiveWindow();
        // It runs on from the 22 rows of the title bar.
        p.fillRect(rect(), Glyph::barShading(-22, height() + 22, active));
        p.fillRect(QRect(0, height() - 1, width(), 1), c.toolbarLine);
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        for (int i = 0; i < m_items.size(); ++i) {
            const Item &item = m_items[i];
            if (i == m_current)
                paintChosen(p, QRect(item.x, 0, item.width, height() - 1), active ? 1.0 : 0.5);
            paintIcon(p, item, QRect(item.x + (item.width - 31) / 2, 6, 32, 32), i == m_pressed);
            p.setFont(Theme::font(11));
            if (!c.dark) {
                p.setPen(QColor(255, 255, 255, 110));
                p.drawText(QRect(item.x - 10, 39, item.width + 20, 14), Qt::AlignHCenter | Qt::AlignVCenter, item.text);
            }
            p.setPen(c.dark ? QColor(225, 225, 225) : active ? QColor(32, 32, 32) : QColor(120, 120, 120));
            p.drawText(QRect(item.x - 10, 38, item.width + 20, 14), Qt::AlignHCenter | Qt::AlignVCenter, item.text);
        }
    }

private:
    static void paintChosen(QPainter &p, const QRect &r, qreal strength)
    {
        // Nothing at the top and bottom, darkest in the middle, with dark sides.
        auto shade = [&](const QRect &part, qreal most) {
            QLinearGradient g(0, r.top(), 0, r.bottom());
            g.setColorAt(0, QColor(0, 0, 0, 0));
            g.setColorAt(0.5, QColor(0, 0, 0, qRound(255 * most * strength)));
            g.setColorAt(1, QColor(0, 0, 0, 0));
            p.fillRect(part, g);
        };
        shade(QRect(r.left(), r.top(), 1, r.height()), 0.46);
        shade(QRect(r.right(), r.top(), 1, r.height()), 0.46);
        shade(QRect(r.left() + 1, r.top(), 1, r.height()), 0.25);
        shade(QRect(r.right() - 1, r.top(), 1, r.height()), 0.25);
        shade(r.adjusted(2, 0, -2, 0), 0.16);
    }
    static void paintIcon(QPainter &p, const Item &item, const QRect &r, bool pressed)
    {
        QImage image = preferencesArt(item.art, p);
        if (image.isNull()) {
            p.save();
            p.setRenderHint(QPainter::Antialiasing, true);
            p.setPen(QPen(QColor(110, 110, 110), 1));
            p.setBrush(pressed ? QColor(190, 190, 190) : QColor(235, 235, 235));
            p.drawRoundedRect(QRectF(r).adjusted(3.5, 3.5, -3.5, -3.5), 4, 4);
            p.restore();
            return;
        }
        if (pressed) {
            QImage dark = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
            QPainter q(&dark);
            q.setCompositionMode(QPainter::CompositionMode_SourceAtop);
            q.fillRect(QRect(QPoint(0, 0), dark.size()), QColor(0, 0, 0, 110));
            q.end();
            image = dark;
        }
        p.drawImage(r, image);
    }
    QVector<Item> m_items;
    int m_current = 0, m_pressed = -1;
};

void tagsChanged()
{
    Sidebar::refreshAll();
    PrefsNotifier::instance().notify();
}

class TagDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    std::function<bool(const QString &, const QString &)> rename;

    static QRect checkRect(const QRect &row) { return QRect(row.right() - 26, row.y() + 2, 14, 16); }
    static QRect wellRect(const QRect &row) { return QRect(row.x() + 9, row.y() + 4, 12, 12); }

    QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const override { return QSize(100, 20); }
    void paint(QPainter *p, const QStyleOptionViewItem &o, const QModelIndex &index) const override
    {
        const QString tag = index.data(Qt::UserRole).toString();
        const bool selected = o.state & QStyle::State_Selected;
        const bool active = o.widget && o.widget->hasFocus() && o.widget->window()->isActiveWindow();
        p->save();
        if (selected)
            p->fillRect(o.rect, active ? Theme::c().listSel : Theme::c().listSelInactive);
        TagActions::drawWell(*p, QRectF(wellRect(o.rect)).center() - QPointF(0, 0), 5.5, TagActions::colourOf(tag));
        p->setFont(Theme::font(13));
        p->setPen(selected && active ? QColor(Qt::white) : ink(true));
        const QRect text = o.rect.adjusted(28, 0, -34, 0);
        p->drawText(text, Qt::AlignLeft | Qt::AlignVCenter, p->fontMetrics().elidedText(tr(tag.toUtf8().constData()), Qt::ElideRight, text.width()));
        const FileUtil::TagInSidebar state = FileUtil::tagInSidebar(tag);
        drawCheckBox(*p, checkRect(o.rect).topLeft(), true,
                     state == FileUtil::TagInSidebar::Shown ? On : state == FileUtil::TagInSidebar::Recent ? Mixed : Off, false, true);
        p->restore();
    }
    QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &, const QModelIndex &) const override
    {
        auto *edit = new QLineEdit(parent);
        edit->setFont(Theme::font(13));
        edit->setStyleSheet(Alerts::fieldStyle());
        return edit;
    }
    void updateEditorGeometry(QWidget *editor, const QStyleOptionViewItem &o, const QModelIndex &) const override
    {
        editor->setGeometry(o.rect.adjusted(24, 0, -34, 0));
    }
    void setEditorData(QWidget *editor, const QModelIndex &index) const override
    {
        static_cast<QLineEdit *>(editor)->setText(index.data(Qt::UserRole).toString());
        static_cast<QLineEdit *>(editor)->selectAll();
    }
    void setModelData(QWidget *editor, QAbstractItemModel *, const QModelIndex &index) const override
    {
        QString name = static_cast<QLineEdit *>(editor)->text().trimmed();
        name.remove(QLatin1Char(','));
        const QString old = index.data(Qt::UserRole).toString();
        if (!name.isEmpty() && name != old && rename)
            // Once the field is gone: this may put up an alert.
            QTimer::singleShot(0, qApp, [rename = rename, old, name] { rename(old, name); });
    }
};

class FavoriteTags;

class TagTable : public QListWidget {
public:
    explicit TagTable(QWidget *parent)
        : QListWidget(parent)
        , m_delegate(new TagDelegate(this))
    {
        setFrameShape(QFrame::NoFrame);
        setItemDelegate(m_delegate);
        setUniformItemSizes(true);
        setEditTriggers(QAbstractItemView::EditKeyPressed);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        setDragEnabled(true);
        setAcceptDrops(true);
        setAutoFillBackground(false);
        viewport()->setAutoFillBackground(false);
        QPalette clear = palette();
        clear.setColor(QPalette::Base, Qt::transparent);
        setPalette(clear);
        ViewKit::styleScrollBars(this);
        m_delegate->rename = [self = QPointer<TagTable>(this)](const QString &from, const QString &to) {
            return self && TagActions::rename(self, from, to);
        };
        connect(&PrefsNotifier::instance(), &PrefsNotifier::changed, this, [this] { reload(); });
        reload();
    }

protected:
    void reload()
    {
        const QString current = currentItem() ? currentItem()->data(Qt::UserRole).toString() : QString();
        QStringList names, shown;
        for (const FileUtil::TagDef &d : FileUtil::tagDefs())
            names << d.name;
        for (int i = 0; i < count(); ++i)
            shown << item(i)->data(Qt::UserRole).toString();
        if (names != shown) {
            clear();
            for (const QString &name : names) {
                auto *it = new QListWidgetItem(this);
                it->setData(Qt::UserRole, name);
                it->setData(Qt::AccessibleTextRole, name);
                it->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsEditable | Qt::ItemIsDragEnabled);
                if (name == current)
                    setCurrentItem(it);
            }
        }
        viewport()->update();
    }
    void mousePressEvent(QMouseEvent *e) override
    {
        QListWidgetItem *it = itemAt(e->pos());
        m_toggled = false;
        if (it && e->button() == Qt::LeftButton) {
            const QRect row = visualItemRect(it);
            const QString tag = it->data(Qt::UserRole).toString();
            if (TagDelegate::checkRect(row).adjusted(-3, -3, 3, 3).contains(e->pos())) {
                m_toggled = true;
                FileUtil::setTagInSidebar(tag, FileUtil::tagInSidebar(tag) == FileUtil::TagInSidebar::Shown
                                                   ? FileUtil::TagInSidebar::Hidden
                                                   : FileUtil::TagInSidebar::Shown);
                viewport()->update();
                Sidebar::refreshAll();
                return;
            }
            if (TagDelegate::wellRect(row).adjusted(-3, -3, 3, 3).contains(e->pos())) {
                m_toggled = true;
                setCurrentItem(it);
                QMenu menu(this);
                TagActions::addColours(&menu, tag);
                menu.exec(viewport()->mapToGlobal(QPoint(row.x() + 4, row.bottom())));
                return;
            }
        }
        QListWidget::mousePressEvent(e);
    }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (!m_toggled)
            QListWidget::mouseMoveEvent(e);
    }
    void mouseReleaseEvent(QMouseEvent *e) override
    {
        if (!m_toggled)
            QListWidget::mouseReleaseEvent(e);
    }
    void mouseDoubleClickEvent(QMouseEvent *e) override
    {
        QListWidgetItem *it = itemAt(e->pos());
        if (it && !TagDelegate::checkRect(visualItemRect(it)).adjusted(-3, -3, 3, 3).contains(e->pos()))
            editItem(it);
        else
            mousePressEvent(e);
    }
    void contextMenuEvent(QContextMenuEvent *e) override
    {
        QListWidgetItem *it = itemAt(e->pos());
        if (!it)
            return;
        setCurrentItem(it);
        const QString tag = it->data(Qt::UserRole).toString();
        const QString shown = tr(tag.toUtf8().constData());
        QMenu menu(this);
        QAction *rename = menu.addAction(tr("Rename “%1”").arg(shown));
        QAction *remove = menu.addAction(tr("Delete Tag “%1”…").arg(shown));
        menu.addSeparator();
        TagActions::addColours(&menu, tag);
        QAction *chosen = menu.exec(e->globalPos());
        if (chosen == rename)
            editItem(it);
        else if (chosen == remove)
            TagActions::askToDelete(this, tag);
    }
    void startDrag(Qt::DropActions) override
    {
        if (!currentItem())
            return;
        const QString tag = currentItem()->data(Qt::UserRole).toString();
        auto *data = new QMimeData;
        data->setData(QLatin1String(kTagMime), tag.toUtf8());
        QPixmap dot(QSize(16, 16) * devicePixelRatioF());
        dot.setDevicePixelRatio(devicePixelRatioF());
        dot.fill(Qt::transparent);
        QPainter p(&dot);
        TagActions::drawWell(p, QPointF(8, 8), 6.5, TagActions::colourOf(tag));
        p.end();
        auto *drag = new QDrag(this);
        drag->setMimeData(data);
        drag->setPixmap(dot);
        drag->setHotSpot(QPoint(8, 8));
        drag->exec(Qt::CopyAction);
    }
    int gapAt(int y) const
    {
        for (int i = 0; i < count(); ++i)
            if (y < visualItemRect(item(i)).center().y())
                return i;
        return count();
    }
    void dragEnterEvent(QDragEnterEvent *e) override { dragMoveEvent(e); }
    void dragMoveEvent(QDragMoveEvent *e) override
    {
        m_gap = e->mimeData()->hasFormat(QLatin1String(kTagMime)) ? gapAt(e->position().toPoint().y()) : -1;
        m_gap >= 0 ? e->acceptProposedAction() : e->ignore();
        viewport()->update();
    }
    void dragLeaveEvent(QDragLeaveEvent *) override
    {
        m_gap = -1;
        viewport()->update();
    }
    void dropEvent(QDropEvent *e) override
    {
        const QString tag = QString::fromUtf8(e->mimeData()->data(QLatin1String(kTagMime)));
        const int gap = m_gap;
        m_gap = -1;
        viewport()->update();
        const QStringList favorites = FileUtil::favoriteTags();
        QVector<FileUtil::TagDef> defs = FileUtil::tagDefs();
        for (int i = 0; i < defs.size() && gap >= 0; ++i)
            if (defs[i].name == tag) {
                e->acceptProposedAction();
                defs.move(i, qBound(0, gap > i ? gap - 1 : gap, int(defs.size()) - 1));
                FileUtil::setTagDefs(defs);
                FileUtil::setFavoriteTags(favorites);
                QTimer::singleShot(0, qApp, &tagsChanged);
                return;
            }
        e->ignore();
    }
    void paintEvent(QPaintEvent *e) override
    {
        {
            QPainter p(viewport());
            const int first = -verticalOffset() / 20 * 20 - verticalOffset() % 20;
            const bool dark = Theme::dark();
            for (int y = first, row = 0; y < viewport()->height(); y += 20, ++row)
                p.fillRect(QRect(0, y, viewport()->width(), 20), row % 2 ? (dark ? QColor(48, 48, 50) : QColor(0xf3, 0xf6, 0xfa))
                                                                         : (dark ? QColor(40, 40, 42) : QColor(Qt::white)));
        }
        QListWidget::paintEvent(e);
        if (m_gap >= 0) {
            QPainter p(viewport());
            const int y = m_gap < count() ? visualItemRect(item(m_gap)).top() : count() ? visualItemRect(item(count() - 1)).bottom() + 1 : 0;
            p.fillRect(QRect(0, qMax(0, y - 1), viewport()->width(), 2), Theme::c().focusRing);
        }
    }

private:
    TagDelegate *m_delegate;
    int m_gap = -1;
    bool m_toggled = false;
};

// The box of up to seven tags that Finder's menus offer.
class FavoriteTags : public QWidget {
public:
    explicit FavoriteTags(QWidget *parent)
        : QWidget(parent)
    {
        setAcceptDrops(true);
        setAccessibleName(tr("Favorite Tags"));
        connect(&PrefsNotifier::instance(), &PrefsNotifier::changed, this, [this] { update(); });
    }
    // Room for the shadow around the nib's frame.
    static constexpr int kRoom = 8;

protected:
    QRectF box() const { return QRectF(rect()).adjusted(kRoom, kRoom, -kRoom, -kRoom); }
    QPointF centre(int i) const { return box().topLeft() + QPointF(33 + i * 31, 36); }
    int hit(const QPoint &pos) const
    {
        const int n = FileUtil::favoriteTags().size();
        for (int i = 0; i < n; ++i)
            if ((centre(i) - QPointF(pos)).manhattanLength() < 13)
                return i;
        return -1;
    }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        const bool dark = Theme::dark();
        const QRectF r = box();
        // Two points lower than the box, and gone five points away.
        for (int i = 5; i >= 1; --i) {
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0, 0, 0, i == 5 ? 1 : 5));
            p.drawRoundedRect(r.adjusted(-i, -i + 2, i, i + 2), 5 + i, 5 + i);
        }
        p.setPen(QPen(dark ? QColor(30, 30, 30) : QColor(0x99, 0x99, 0x99), 1));
        p.setBrush(m_over ? (dark ? QColor(78, 78, 82) : QColor(0xe4, 0xec, 0xf6)) : dark ? QColor(66, 66, 68) : QColor(0xf2, 0xf2, 0xf2));
        p.drawRoundedRect(r.adjusted(0.5, 0.5, -0.5, -0.5), 4.5, 4.5);
        p.setPen(QColor(0x99, 0x99, 0x99));
        p.setFont(Theme::font(13));
        p.drawText(QRectF(r.x() + 22, r.y() + 7, 202, 17), Qt::AlignLeft | Qt::AlignVCenter, tr("Tags…"));
        p.setFont(Theme::font(11));
        p.drawText(QRectF(r.x(), r.bottom() - 24, r.width() + 2, 17), Qt::AlignCenter, tr("Favorite Tags"));
        const QStringList tags = FileUtil::favoriteTags();
        for (int i = 0; i < tags.size(); ++i)
            if (i != m_dragged)
                TagActions::drawWell(p, centre(i), 6.5, TagActions::colourOf(tags[i]));
    }
    bool event(QEvent *e) override
    {
        if (e->type() == QEvent::ToolTip) {
            const int i = hit(static_cast<QHelpEvent *>(e)->pos());
            setToolTip(i < 0 ? QString() : tr(FileUtil::favoriteTags().value(i).toUtf8().constData()));
        }
        return QWidget::event(e);
    }
    void mousePressEvent(QMouseEvent *e) override
    {
        m_press = e->pos();
        m_armed = e->button() == Qt::LeftButton ? hit(e->pos()) : -1;
    }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (m_armed < 0 || (e->pos() - m_press).manhattanLength() < QApplication::startDragDistance())
            return;
        const QString tag = FileUtil::favoriteTags().value(m_armed);
        auto *data = new QMimeData;
        data->setData(QLatin1String(kFavoriteTagMime), tag.toUtf8());
        QPixmap dot(QSize(16, 16) * devicePixelRatioF());
        dot.setDevicePixelRatio(devicePixelRatioF());
        dot.fill(Qt::transparent);
        QPainter p(&dot);
        TagActions::drawWell(p, QPointF(8, 8), 6.5, TagActions::colourOf(tag));
        p.end();
        m_dragged = m_armed;
        m_armed = -1;
        m_landed = false;
        update();
        auto *drag = new QDrag(this);
        drag->setMimeData(data);
        drag->setPixmap(dot);
        drag->setHotSpot(QPoint(8, 8));
        bool cancelled = false;
        // Escape also ends a drag without a drop; that must not remove the tag.
        class Watch : public QObject {
        public:
            bool *cancelled;
            bool eventFilter(QObject *, QEvent *e) override
            {
                if (e->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(e)->key() == Qt::Key_Escape)
                    *cancelled = true;
                return false;
            }
        } watch;
        watch.cancelled = &cancelled;
        QTimer::singleShot(0, &watch, [&watch] { qApp->installEventFilter(&watch); });
        drag->exec(Qt::MoveAction);
        qApp->removeEventFilter(&watch);
        m_dragged = -1;
        if (!m_landed && !cancelled) {
            QStringList tags = FileUtil::favoriteTags();
            tags.removeAll(tag);
            FileUtil::setFavoriteTags(tags);
        }
        update();
    }
    void dragEnterEvent(QDragEnterEvent *e) override
    {
        if (e->mimeData()->hasFormat(QLatin1String(kTagMime)) || e->mimeData()->hasFormat(QLatin1String(kFavoriteTagMime))) {
            e->acceptProposedAction();
            m_over = true;
            update();
        }
    }
    void dragLeaveEvent(QDragLeaveEvent *) override
    {
        m_over = false;
        update();
    }
    void dropEvent(QDropEvent *e) override
    {
        m_over = false;
        m_landed = true;
        const bool own = e->mimeData()->hasFormat(QLatin1String(kFavoriteTagMime));
        const QString tag = QString::fromUtf8(e->mimeData()->data(QLatin1String(own ? kFavoriteTagMime : kTagMime)));
        QStringList tags = FileUtil::favoriteTags();
        const int at = qBound(0, qRound((e->position().x() - centre(0).x()) / 31), 6);
        if (own || !tags.contains(tag)) {
            tags.removeAll(tag);
            // A full box gives up the tag that is dropped on.
            if (tags.size() >= 7)
                tags[at] = tag;
            else
                tags.insert(qMin(at, int(tags.size())), tag);
            FileUtil::setFavoriteTags(tags);
        }
        e->acceptProposedAction();
        update();
    }

private:
    QPoint m_press;
    int m_armed = -1, m_dragged = -1;
    bool m_over = false, m_landed = false;
};

class SidebarBox : public QWidget {
public:
    using QWidget::QWidget;

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setPen(QPen(Theme::dark() ? QColor(30, 30, 30) : QColor(0xbe, 0xbe, 0xbe), 1));
        p.setBrush(Theme::dark() ? QColor(60, 60, 62) : QColor(0xf2, 0xf2, 0xf2));
        p.drawRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5));
    }
};

class TableFrame : public QWidget {
public:
    using QWidget::QWidget;

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.fillRect(rect(), Theme::dark() ? QColor(30, 30, 30) : QColor(0xbe, 0xbe, 0xbe));
        p.fillRect(QRect(0, 0, width(), 1), Theme::dark() ? QColor(20, 20, 20) : QColor(0x8e, 0x8e, 0x8e));
    }
};

void showPlaces(Popup *popup, const QString &custom)
{
    auto standard = [](QStandardPaths::StandardLocation l) { return QStandardPaths::writableLocation(l); };
    auto folder = [](const QString &path) { return FileUtil::icon(QFileInfo(path)); };
    const QString home = QDir::homePath(), desktop = standard(QStandardPaths::DesktopLocation),
                  documents = standard(QStandardPaths::DocumentsLocation);
    AquaPopup::Item line;
    line.separator = true;
    QVector<AquaPopup::Item> items = {
        {FileUtil::themeIcon(QStringLiteral("drive-harddisk")), FileUtil::rootDiskName(), QStringLiteral("/")},
        line,
        {FileUtil::themeIcon(QStringLiteral("computer")), QSysInfo::machineHostName(), QString::fromLatin1(Sidebar::ComputerToken)},
        line,
        {folder(home), FileUtil::displayName(QFileInfo(home)), home},
        {folder(desktop), tr("Desktop"), desktop},
        {folder(documents), tr("Documents"), documents},
        line,
        {FileUtil::themeIcon(QStringLiteral("document-open-recent"), QStringLiteral("folder")), tr("All My Files"),
         QString::fromLatin1(Sidebar::RecentsToken)},
        line,
    };
    auto find = [&items](const QString &path) {
        for (int i = 0; i < items.size(); ++i)
            if (!items[i].separator && items[i].data.toString() == path)
                return i;
        return -1;
    };
    int current = find(custom);
    if (current < 0) {
        items.append({folder(custom), FileUtil::displayName(QFileInfo(custom)), custom});
        current = items.size() - 1;
    }
    items.append({QIcon(), tr("Other…"), QString()});
    popup->setItems(items, current);
}

QWidget *generalPane(PreferencesDialog *window, QWidget *parent)
{
    auto *pane = new Pane(370, parent);
    Pane::label(pane, tr("Show these items on the desktop:"), 27, 333, 219, 17);
    const std::function<void()> volumes = [] { DesktopMenu::syncVolumeIcons(); };
    Pane::check(pane, tr("Hard disks"), QStringLiteral("General/ShowHardDisksOnDesktop"), true, 48, 309, 90, [] {
        QSettings().setValue(QStringLiteral("General/HardDiskIconPlaced"), false);
        DesktopMenu::syncHardDiskIcon();
        DesktopMenu::syncVolumeIcons();
    });
    Pane::check(pane, tr("External disks"), QStringLiteral("General/ShowExternalDisksOnDesktop"), true, 48, 289, 111, volumes);
    Pane::check(pane, tr("CDs, DVDs, and iPods"), QStringLiteral("General/ShowRemovableMediaOnDesktop"), true, 48, 269, 160, volumes);
    Pane::check(pane, tr("Connected servers"), QStringLiteral("General/ShowServersOnDesktop"), false, 48, 249, 139, volumes);

    Pane::label(pane, tr("New Finder windows show:"), 27, 209, 194, 17);
    auto *places = Pane::put(new Popup(pane), 48, 180, 259, 26);
    places->setFont(Theme::font(13));
    const QString key = QStringLiteral("General/NewWindowPath");
    auto chosen = [key] { return QSettings().value(key, FileUtil::defaultNewWindowPath()).toString(); };
    showPlaces(places, chosen());
    QObject::connect(places, &AquaPopup::activated, places, [window, places, key, chosen](int) {
        QString path = places->currentData().toString();
        if (path.isEmpty())
            path = FilePanel::getExistingDirectory(window, tr("New Finder windows show"), QDir::homePath());
        if (!path.isEmpty())
            QSettings().setValue(key, path);
        showPlaces(places, chosen());
    });

    Pane::check(pane, tr("Open folders in tabs instead of new windows"), QStringLiteral("General/OpenInTabs"), true, 28, 146, 304, {});

    // The three words are where a capture has them, up to six points off the nib.
    auto *delay = Pane::put(new TickSlider(pane), 93, 71, 213, 26);
    QList<QWidget *> springs = {delay, Pane::label(pane, tr("Delay:"), 47, 83, 43, 17),
                                Pane::label(pane, tr("Short"), 86, 57, 33, 14, 11),
                                Pane::label(pane, tr("Medium"), 176, 57, 47, 14, 11),
                                Pane::label(pane, tr("Long"), 281, 57, 31, 14, 11),
                                Pane::label(pane, tr("Press the space bar to open immediately."), 47, 35, 228, 14, 11)};
    auto enable = [springs] {
        for (QWidget *w : springs)
            w->setEnabled(FileUtil::prefs().springLoading);
    };
    Pane::check(pane, tr("Spring-loaded folders and windows"), QStringLiteral("General/SpringLoading"), true, 28, 102, 247, enable);
    enable();
    int nearest = 0;
    for (int i = 1; i < kTicks; ++i)
        if (qAbs(kDelays[i] - FileUtil::prefs().springDelay) < qAbs(kDelays[nearest] - FileUtil::prefs().springDelay))
            nearest = i;
    delay->setValue(nearest);
    QObject::connect(delay, &QAbstractSlider::valueChanged, delay, [](int tick) {
        QSettings().setValue(QStringLiteral("General/SpringDelay"), kDelays[tick]);
        FileUtil::loadPrefs();
    });
    return pane;
}

QWidget *tagsPane(QWidget *parent)
{
    auto *pane = new Pane(443, parent);
    Pane::label(pane, tr("Show these tags in the sidebar:"), 26, 406, 303, 17);
    auto *frame = Pane::put(new TableFrame(pane), 20, 132, 315, 272);
    auto *table = new TagTable(frame);
    table->setGeometry(1, 1, 313, 270);
    Pane::label(pane, tr("Drag your favorite tags to the area below to make them available for quick use in Finder menus."), 25, 95, 303, 28, 11);
    constexpr int room = FavoriteTags::kRoom;
    Pane::put(new FavoriteTags(pane), 55 - room, 18 - room, 250 + 2 * room, 71 + 2 * room);
    return pane;
}

QWidget *sidebarPane(QWidget *parent)
{
    auto *pane = new Pane(528, parent);
    Pane::label(pane, tr("Show these items in the sidebar:"), 25, 491, 210, 17);
    auto *box = Pane::put(new SidebarBox(pane), 20, 20, 315, 469);
    auto heading = [box](const QString &text, int y) {
        Pane::label(box, text.toUpper(), 17, y, 281, 14, 11, true)->setColor(Theme::c().sidebarHeader);
    };
    auto place = [box](const QString &text, Glyph::Id icon, const QString &path, int y) {
        auto *check = Pane::put(new CheckBox(text, true, box), 16, y, 281, 18);
        check->setSidebarIcon(icon);
        check->setChecked(Sidebar::favorites().contains(path));
        QObject::connect(check, &QAbstractButton::toggled, check, [path](bool on) { Sidebar::setFavorite(path, on); });
    };
    auto setting = [box](const QString &text, Glyph::Id icon, const char *key, bool byDefault, int y) {
        Pane::check(box, text, QStringLiteral("Sidebar/") + QLatin1String(key), byDefault, 16, y, 269, [] { Sidebar::refreshAll(); }, true)
            ->setSidebarIcon(icon);
    };
    // Mavericks lists these, but nothing on this system provides them.
    auto missing = [box](const QString &text, Glyph::Id icon, int y) {
        auto *check = Pane::put(new CheckBox(text, true, box), 16, y, 281, 18);
        check->setSidebarIcon(icon);
        check->setEnabled(false);
        check->setToolTip(tr("%1 isn’t available on this computer.").arg(text));
    };
    auto standard = [](QStandardPaths::StandardLocation l) { return QStandardPaths::writableLocation(l); };

    heading(tr("Favorites"), 449);
    place(tr("All My Files"), Glyph::SbRecents, QString::fromLatin1(Sidebar::RecentsToken), 429);
#ifdef HAVE_AIRDROP
    place(tr("AirDrop"), Glyph::SbAirDrop, QString::fromLatin1(Sidebar::AirDropToken), 409);
#else
    missing(tr("AirDrop"), Glyph::SbAirDrop, 409);
#endif
    place(tr("Applications"), Glyph::SbApplications, FileUtil::applicationsPath(), 389);
    place(tr("Desktop"), Glyph::SbDesktop, standard(QStandardPaths::DesktopLocation), 369);
    place(tr("Documents"), Glyph::SbDocuments, standard(QStandardPaths::DocumentsLocation), 349);
    place(tr("Downloads"), Glyph::SbDownloads, standard(QStandardPaths::DownloadLocation), 329);
    place(tr("Movies"), Glyph::SbMovies, standard(QStandardPaths::MoviesLocation), 309);
    place(tr("Music"), Glyph::SbMusic, standard(QStandardPaths::MusicLocation), 289);
    place(tr("Pictures"), Glyph::SbPictures, standard(QStandardPaths::PicturesLocation), 269);
    place(FileUtil::displayName(QFileInfo(QDir::homePath())), Glyph::SbHome, QDir::homePath(), 249);

    heading(tr("Shared"), 222);
    missing(tr("Back to My Mac"), Glyph::SbNetwork, 202);
    setting(tr("Connected servers"), Glyph::SbNetwork, "ShowServers", true, 182);
    if (Neighbors::available())
        setting(tr("Bonjour computers"), Glyph::SbNetwork, "ShowBonjour", true, 162);
    else
        missing(tr("Bonjour computers"), Glyph::SbNetwork, 162);

    heading(tr("Devices"), 135);
    setting(QSysInfo::machineHostName(), Glyph::SbComputer, "ShowComputer", false, 115);
    setting(tr("Hard disks"), Glyph::SbDrive, "ShowRootDisk", true, 95);
    const bool external = QSettings().value(QStringLiteral("Sidebar/ShowExternal"), true).toBool();
    // Until it is chosen itself, the last one follows "External disks".
    if (!QSettings().contains(QStringLiteral("Sidebar/ShowRemovableMedia")))
        QSettings().setValue(QStringLiteral("Sidebar/ShowRemovableMedia"), external);
    setting(tr("External disks"), Glyph::SbRemovable, "ShowExternal", true, 75);
    setting(tr("CDs, DVDs, and iPods"), Glyph::SbDiskImage, "ShowRemovableMedia", external, 55);

    heading(tr("Tags"), 28);
    Pane::check(box, tr("Recent Tags"), QStringLiteral("Sidebar/ShowTags"), true, 16, 8, 269, &tagsChanged, true);
    return pane;
}

QWidget *advancedPane(QWidget *parent)
{
    auto *pane = new Pane(189, parent);
    Pane::check(pane, tr("Show all filename extensions"), QStringLiteral("Advanced/ShowExtensions"), false, 26, 153, 205,
                [] { PrefsNotifier::instance().notify(); });
    Pane::check(pane, tr("Show warning before changing an extension"), QStringLiteral("Advanced/WarnExtensionChange"), true, 26, 129, 302, {});
    Pane::check(pane, tr("Show warning before emptying the Trash"), QStringLiteral("Advanced/WarnEmptyTrash"), true, 26, 105, 282, {});
    Pane::check(pane, tr("Empty Trash securely"), QStringLiteral("Advanced/EmptyTrashSecurely"), false, 26, 81, 157, {})
        ->setToolTip(tr("Files are overwritten once before they are deleted. Flash storage, Btrfs and snapshots may keep older copies."));
    Pane::label(pane, tr("When performing a search:"), 25, 48, 175, 17);
    auto *scope = Pane::put(new Popup(pane), 45, 16, 272, 26);
    scope->setFont(Theme::font(13));
    scope->setItems({{QIcon(), tr("Search This Mac"), 0},
                     {QIcon(), tr("Search the Current Folder"), 1},
                     {QIcon(), tr("Use the Previous Search Scope"), 2}},
                    FileUtil::searchScopePreference());
    QObject::connect(scope, &AquaPopup::activated, scope, [](int i) { QSettings().setValue(QStringLiteral("Advanced/SearchScope"), i); });
    return pane;
}
}

// How long AppKit takes to change a window's size by `change`
// (docs/re/APPKIT_FACTS.md, "Animation of windows").
static int windowResizeMs(int change)
{
    return qMin(350, qRound(181.0 * std::log(change / 100.0 + 1.0) / 750.0 * 1000.0));
}

void PreferencesDialog::buildMavericks()
{
    setLightsEnabled(true, false, false);
    // While the window is still higher than its contents they stay at the top.
    layout()->setAlignment(body(), Qt::AlignTop);
    auto *bar = new ToolBar(body());
    bar->setGeometry(0, 0, kPaneWidth, kBarHeight);
    const QList<QWidget *> panes = {generalPane(this, body()), tagsPane(body()), sidebarPane(body()), advancedPane(body())};
    for (QWidget *pane : panes)
        pane->move(0, kBarHeight);
    const auto setHeight = [this](int height) {
        body()->setFixedSize(kPaneWidth, height);
        const QMargins m = layout()->contentsMargins();
        setFixedSize(body()->width() + m.left() + m.right(), body()->height() + m.top() + m.bottom());
    };
    auto *resizing = new QVariantAnimation(this);
    resizing->setEasingCurve(QEasingCurve::InOutSine); // sin²(t π / 2)
    connect(resizing, &QVariantAnimation::valueChanged, this, [setHeight](const QVariant &v) { setHeight(v.toInt()); });
    connect(resizing, &QVariantAnimation::finished, this, [bar, panes] { panes[bar->current()]->show(); });
    bar->chosen = [this, bar, panes, setHeight, resizing](int index) {
        if (isVisible() && index == bar->current())
            return;
        bar->setCurrent(index);
        resizing->stop();
        for (QWidget *pane : panes)
            pane->hide();
        // The window takes the new pane's size empty, as in the original.
        const int height = kBarHeight + panes[index]->height();
        const int change = qAbs(height - body()->height());
        if (isVisible() && change > 0) {
            resizing->setDuration(windowResizeMs(change));
            resizing->setStartValue(body()->height());
            resizing->setEndValue(height);
            resizing->start();
        } else {
            setHeight(height);
            panes[index]->show();
        }
        QSettings().setValue(QStringLiteral("Preferences/Pane"), index);
    };
    bar->chosen(qBound(0, QSettings().value(QStringLiteral("Preferences/Pane"), 0).toInt(), int(panes.size()) - 1));
}

// What stands at the ends of the two sliders of the icon view's page: a small
// and a large program, a narrow and a wide grid.
static void putSliderPictures(QWidget *pane, int up)
{
    class Picture : public QWidget {
    public:
        Picture(const QString &art, QWidget *parent)
            : QWidget(parent)
            , m_art(art)
        {
        }

    protected:
        void paintEvent(QPaintEvent *) override
        {
            QPainter p(this);
            p.setRenderHint(QPainter::SmoothPixmapTransform, true);
            if (m_art.isEmpty())
                FileUtil::themeIcon(QStringLiteral("applications-other")).paint(&p, rect());
            else if (const QImage art = preferencesArt(m_art, p); !art.isNull())
                p.drawImage(rect(), art);
        }

    private:
        QString m_art;
    };
    Pane::put(new Picture(QString(), pane), 12, 345 + up, 20, 20);
    Pane::put(new Picture(QString(), pane), 170, 343 + up, 26, 26);
    Pane::put(new Picture(QStringLiteral("grid-small"), pane), 16, 302 + up, 16, 16);
    Pane::put(new Picture(QStringLiteral("grid-large"), pane), 170, 299 + up, 25, 25);
}

// ViewOptionsWindow.nib: every frame below is that window's, counted from the
// bottom of its 201 by 543 points.

void ViewOptions::buildMavericks(Mode mode, int sortColumn, int iconSize, const QString &modeKey, GroupBy groupBy,
                                 const QString &columnScope)
{
    constexpr int kWidth = 201, kTab = 46;
    // The second box at the top is only there for some folders, and the column
    // view's page is mostly empty: the window is that much shorter.
    const int below = mode == Columns ? 268 : 0;
    const int height = 525 - below;
    setUtility();
    auto *pane = new Pane(height, body(), kWidth);
    pane->move(0, 0);
    body()->setFixedSize(kWidth, height);
    const QMargins m = layout()->contentsMargins();
    setFixedSize(kWidth + m.left() + m.right(), height + m.top() + m.bottom());

    auto line = [pane, below](int x, int y, int w) {
        auto *l = Pane::put(new QWidget(pane), x, y - below + 2, w, 1);
        QPalette grey;
        grey.setColor(QPalette::Window, QColor(0, 0, 0, 77));
        l->setPalette(grey);
        l->setAutoFillBackground(true);
    };
    auto text = [pane, below](const QString &what, int x, int y, int w) {
        return Pane::label(pane, what, x, y - below, w, 14, 11);
    };
    const std::function<void()> tell = [] { PrefsNotifier::instance().notify(); };
    auto box = [pane, below, tell](const QString &what, const QString &key, bool on, int x, int y) {
        return Pane::check(pane, what, key, on, x, y - below, 170, tell, true);
    };
    auto choice = [pane](const QString &what, bool on, int x, int y) { return Pane::put(new Radio(what, on, pane), x, y, 72, 18); };
    auto popup = [pane, below](int x, int y, int w, const QVector<AquaPopup::Item> &items, int current) {
        auto *made = Pane::put(new Popup(pane), x, y - below, w, 22);
        made->setFont(Theme::font(11));
        made->setItems(items, qMax(0, current));
        return made;
    };

    const QString always[] = {tr("Always open in icon view"), tr("Always open in list view"), tr("Always open in column view"),
                              tr("Always open in Cover Flow")};
    auto *keep = Pane::put(new CheckBox(always[mode], true, pane), 16, 502 - below, 180, 18);
    keep->setChecked(QSettings().contains(modeKey));
    connect(keep, &QAbstractButton::toggled, this, [modeKey, mode](bool on) {
        if (on)
            QSettings().setValue(modeKey, int(mode));
        else
            QSettings().remove(modeKey);
    });
    line(0, 494, kWidth);

    AquaPopup::Item gap;
    gap.separator = true;
    const QVector<QPair<GroupBy, int>> kinds = {
        {GroupBy::Name, Col::Name}, {GroupBy::Kind, Col::Kind}, {GroupBy::Application, -1}, {GroupBy::LastOpened, Col::LastOpened},
        {GroupBy::Added, Col::Added}, {GroupBy::Modified, Col::Date}, {GroupBy::Created, Col::Created}, {GroupBy::Size, Col::Size},
        {GroupBy::Tags, Col::Tags}};
    QVector<AquaPopup::Item> groups, columns;
    int group = 0, column = 0;
    for (const auto &one : kinds) {
        const QString title = one.second < 0 ? tr("Application") : columnTitle(one.second);
        if (one.first == groupBy)
            group = groups.size();
        groups.append({QIcon(), title, int(one.first)});
        if (one.second < 0)
            continue;
        if (one.second == sortColumn)
            column = columns.size();
        columns.append({QIcon(), title, one.second});
    }
    groups.append(gap);
    if (groupBy == GroupBy::None)
        group = groups.size();
    groups.append({QIcon(), tr("None"), int(GroupBy::None)});
    text(tr("Arrange By:"), 17, 472, 66);
    auto *arrange = popup(85, 467, 99, groups, group);
    connect(arrange, &AquaPopup::activated, this, [this, arrange] { emit groupChanged(GroupBy(arrange->currentData().toInt())); });
    text(tr("Sort By:"), 17, 448, 57);
    auto *sort = popup(85, 443, 99, columns, column);
    connect(sort, &AquaPopup::activated, this, [this, sort] {
        const int by = sort->currentData().toInt();
        emit sortChanged(by, sortsDescending(by) ? Qt::DescendingOrder : Qt::AscendingOrder);
    });
    line(0, 435, kWidth);

    auto textSize = [&](int labelX, int labelY, int x, int y) {
        QVector<AquaPopup::Item> sizes;
        for (int px = 10; px <= 16; ++px)
            sizes.append({QIcon(), QString::number(px), px});
        text(tr("Text size:"), labelX, labelY + kTab, 57);
        auto *size = popup(x, y + kTab, 70, sizes, Theme::listTextPx() - 10);
        connect(size, &AquaPopup::activated, size, [size, tell] {
            Theme::setListTextPx(size->currentData().toInt());
            tell();
        });
    };
    const QString preview = QStringLiteral("View/IconPreview");
    if (mode == Icons) {
        text(tr("Icon size:"), 18, 365 + kTab, 55);
        auto pixels = [](int px) { return tr("%1 × %1").arg(px); };
        auto *shown = text(pixels(iconSize), 75, 365 + kTab, 93);
        putSliderPictures(pane, kTab);
        auto *size = Pane::put(new TickedSlider(9, pane), 38, 343 + kTab, 128, 17);
        size->setRange(16, 128);
        size->setValue(iconSize);
        connect(size, &QSlider::valueChanged, this, [this, shown, pixels](int px) {
            shown->setText(pixels(px));
            emit iconSizeChanged(px);
        });
        text(tr("Grid spacing:"), 18, 322 + kTab, 75);
        auto *grid = Pane::put(new TickedSlider(8, pane), 38, 300 + kTab, 128, 17);
        grid->setRange(1, 100);
        grid->setValue(FileUtil::prefs().gridSpacing);
        connect(grid, &QSlider::valueChanged, this, [tell](int share) {
            QSettings().setValue(QStringLiteral("View/GridSpacing"), share);
            FileUtil::loadPrefs();
            tell();
        });
        line(14, 289 + kTab, 176);
        textSize(18, 266, 77, 261);
        text(tr("Label position:"), 18, 244 + kTab, 83);
        const bool beside = FileUtil::prefs().labelRight;
        Radio *bottom = choice(tr("Bottom"), !beside, 22, 223 + kTab), *right = choice(tr("Right"), beside, 97, 223 + kTab);
        auto place = [bottom, right, tell](bool on) {
            bottom->setOn(!on);
            right->setOn(on);
            QSettings().setValue(QStringLiteral("View/LabelRight"), on);
            FileUtil::loadPrefs();
            tell();
        };
        bottom->chosen = [place] { place(false); };
        right->chosen = [place] { place(true); };
        line(14, 213 + kTab, 176);
        box(tr("Show item info"), QStringLiteral("View/ItemInfo"), false, 19, 191 + kTab);
        box(tr("Show icon preview"), preview, true, 19, 174 + kTab);
        line(14, 147 + kTab, 176);
        text(tr("Background:"), 18, 129 + kTab, 83);
        // Each folder has its own, so it is kept next to the folder's view mode.
        const QString key = modeKey.left(modeKey.lastIndexOf(QLatin1Char('/')) + 1);
        Radio *kinds[] = {choice(tr("White"), false, 22, 108 + kTab), choice(tr("Color"), false, 22, 90 + kTab),
                          choice(tr("Picture"), false, 22, 72 + kTab)};
        auto *color = Pane::put(new Well(pane), 121, 86 + kTab, 36, 36);
        auto *picture = Pane::put(new Well(pane), 115, 86 + kTab, 48, 48);
        auto *hint = Pane::label(pane, tr("Drag image here"), 100, 75 + kTab, 80, 11, 9);
        auto show = [this, key, kinds, color, picture, hint] {
            const QSettings s;
            const int kind = qBound(0, s.value(key + QStringLiteral("Background"), 0).toInt(), 2);
            for (int i = 0; i < 3; ++i)
                kinds[i]->setOn(i == kind);
            color->setVisible(kind == 1);
            picture->setVisible(kind == 2);
            hint->setVisible(kind == 2);
            color->show(QColor(s.value(key + QStringLiteral("BackgroundColor"), QStringLiteral("#ffffff")).toString()), QPixmap());
            picture->show(QColor(), QPixmap(s.value(key + QStringLiteral("BackgroundPicture")).toString()));
            emit backgroundChanged();
        };
        for (int i = 0; i < 3; ++i)
            kinds[i]->chosen = [key, i, show] {
                QSettings().setValue(key + QStringLiteral("Background"), i);
                show();
            };
        color->clicked = [this, key, show] {
            const QString at = key + QStringLiteral("BackgroundColor");
            const QColor picked = QColorDialog::getColor(QColor(QSettings().value(at, QStringLiteral("#ffffff")).toString()), this);
            if (picked.isValid())
                QSettings().setValue(at, picked.name());
            show();
        };
        picture->dropped = [key, show](const QString &path) {
            if (!QImageReader(path).canRead())
                return;
            QSettings().setValue(key + QStringLiteral("BackgroundPicture"), path);
            show();
        };
        picture->clicked = [this, picture] {
            const QString path = FilePanel::getOpenFileName(this, tr("Choose a Picture"), QStandardPaths::writableLocation(QStandardPaths::PicturesLocation));
            if (!path.isEmpty())
                picture->dropped(path);
        };
        show();
    } else if (mode == Columns) {
        textSize(19, 363, 78, 358);
        box(tr("Show icons"), QStringLiteral("View/ColumnIcons"), true, 19, 332 + kTab);
        box(tr("Show icon preview"), preview, true, 19, 315 + kTab);
        box(tr("Show preview column"), QStringLiteral("View/PreviewColumn"), true, 19, 298 + kTab);
    } else {
        textSize(19, 297, 78, 292);
        text(tr("Show Columns:"), 19, 268 + kTab, 87);
        const QPair<int, int> places[] = {{Col::Date, 245}, {Col::Created, 227}, {Col::LastOpened, 209}, {Col::Added, 191},
                                          {Col::Size, 173}, {Col::Kind, 155}, {Col::Version, 137},
                                          {Col::Comments, 119}, {Col::Tags, 101}};
        for (const auto &one : places)
            box(columnTitle(one.first), columnKey(one.first, columnScope), columnShown(one.first, columnScope), 19, one.second + kTab);
        line(20, 92 + kTab, 161);
        box(tr("Use relative dates"), QStringLiteral("View/RelativeDates"), true, 19, 67 + kTab);
        box(tr("Calculate all sizes"), QStringLiteral("View/CalculateSizes"), false, 19, 50 + kTab);
        box(tr("Show icon preview"), preview, true, 19, 33 + kTab);
        line(20, 5 + kTab, 161);
    }
    auto *defaults = Pane::put(new AquaButton(tr("Use as Defaults"), pane), 31, 14, 139, 24);
    defaults->setFont(Theme::font(11));
    connect(defaults, &QPushButton::clicked, this, [this] { emit useAsDefaultsRequested(); });
}

// The same page for the desktop: at the top of the window, without what only
// folders have, and with an order of its own. The desktop is the shell's, so
// the values are kept in its [desktop_files].
DesktopViewOptions::DesktopViewOptions()
    : MacDialog(nullptr)
{
    constexpr int kWidth = 201, kHeight = 543, kTab = 152;
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowModality(Qt::NonModal);
    setWindowTitle(QFileInfo(QStandardPaths::writableLocation(QStandardPaths::DesktopLocation)).fileName());
    setUtility();
    auto *pane = new Pane(kHeight, body(), kWidth);
    pane->move(0, 0);
    body()->setFixedSize(kWidth, kHeight);
    const QMargins m = layout()->contentsMargins();
    setFixedSize(kWidth + m.left() + m.right(), kHeight + m.top() + m.bottom());

    auto value = [](const char *key, const QVariant &otherwise) {
        const QVariant held = FileUtil::userChoice(QStringLiteral("desktop_files"), QString::fromLatin1(key));
        return held.isValid() ? held : otherwise;
    };
    auto keep = [](const char *key, const QVariant &to) {
        FileUtil::setUserChoice(QStringLiteral("desktop_files"), QString::fromLatin1(key), to);
    };
    // A slider moves in many small steps, and each one kept is a file written.
    auto keepSoon = [this, keep](const char *key) {
        auto *wait = new QTimer(this);
        wait->setSingleShot(true);
        wait->setInterval(40);
        auto next = std::make_shared<QVariant>();
        connect(wait, &QTimer::timeout, this, [keep, key, next] { keep(key, *next); });
        connect(this, &QObject::destroyed, [keep, key, next, pending = QPointer<QTimer>(wait)] {
            if (pending && pending->isActive())
                keep(key, *next);
        });
        return [wait, next](const QVariant &to) {
            *next = to;
            if (!wait->isActive())
                wait->start();
        };
    };
    auto text = [pane](const QString &what, int x, int y, int w) { return Pane::label(pane, what, x, y + kTab, w, 14, 11); };
    auto line = [pane](int y) {
        auto *l = Pane::put(new QWidget(pane), 14, y + kTab + 2, 176, 1);
        QPalette grey;
        grey.setColor(QPalette::Window, QColor(0, 0, 0, 77));
        l->setPalette(grey);
        l->setAutoFillBackground(true);
    };

    auto pixels = [](int px) { return tr("%1 × %1").arg(px); };
    putSliderPictures(pane, kTab);
    text(tr("Icon size:"), 18, 365, 55);
    const int iconSize = value("icon_size", 64).toInt();
    auto *shown = text(pixels(iconSize), 75, 365, 93);
    auto *size = Pane::put(new TickedSlider(9, pane), 38, 343 + kTab, 128, 17);
    size->setRange(16, 128);
    size->setValue(iconSize);
    connect(size, &QSlider::valueChanged, this, [shown, pixels, soon = keepSoon("icon_size")](int px) {
        shown->setText(pixels(px));
        soon(px);
    });
    text(tr("Grid spacing:"), 18, 322, 75);
    auto *grid = Pane::put(new TickedSlider(8, pane), 38, 300 + kTab, 128, 17);
    grid->setRange(1, 100);
    grid->setValue(value("grid_spacing", 54).toInt());
    connect(grid, &QSlider::valueChanged, this, keepSoon("grid_spacing"));
    line(289);

    text(tr("Text size:"), 18, 266, 57);
    QVector<AquaPopup::Item> sizes;
    for (int px = 10; px <= 16; ++px)
        sizes.append({QIcon(), QString::number(px), px});
    auto popup = [pane](int x, int y, int w, const QVector<AquaPopup::Item> &items, int current) {
        auto *made = Pane::put(new Popup(pane), x, y + kTab, w, 22);
        made->setFont(Theme::font(11));
        made->setItems(items, qMax(0, current));
        return made;
    };
    auto *letters = popup(77, 261, 70, sizes, value("text_size", 12).toInt() - 10);
    connect(letters, &AquaPopup::activated, this, [letters, keep] { keep("text_size", letters->currentData()); });
    text(tr("Label position:"), 18, 244, 83);
    const bool beside = value("names_beside", false).toBool();
    auto *bottom = Pane::put(new Radio(tr("Bottom"), !beside, pane), 22, 223 + kTab, 66, 18);
    auto *right = Pane::put(new Radio(tr("Right"), beside, pane), 90, 223 + kTab, 72, 18);
    auto place = [bottom, right, keep](bool on) {
        bottom->setOn(!on);
        right->setOn(on);
        keep("names_beside", on);
    };
    bottom->chosen = [place] { place(false); };
    right->chosen = [place] { place(true); };
    line(213);

    auto box = [this, pane, value, keep](const QString &what, const char *key, bool otherwise, int y) {
        auto *made = Pane::put(new CheckBox(what, true, pane), 19, y + kTab, 170, 18);
        made->setChecked(value(key, otherwise).toBool());
        connect(made, &QAbstractButton::toggled, this, [keep, key](bool on) { keep(key, on); });
    };
    box(tr("Show item info"), "item_info", false, 191);
    box(tr("Show icon preview"), "icon_preview", true, 174);
    text(tr("Sort by:"), 18, 158, 60);
    AquaPopup::Item gap;
    gap.separator = true;
    const QVector<AquaPopup::Item> orders = {
        {QIcon(), tr("None"), QStringLiteral("none")}, {QIcon(), tr("Snap to Grid"), QStringLiteral("grid")}, gap,
        {QIcon(), tr("Name"), QStringLiteral("name")}, {QIcon(), tr("Kind"), QStringLiteral("kind")},
        {QIcon(), tr("Date Last Opened"), QStringLiteral("opened")}, {QIcon(), tr("Date Added"), QStringLiteral("added")},
        {QIcon(), tr("Date Modified"), QStringLiteral("modified")}, {QIcon(), tr("Date Created"), QStringLiteral("created")},
        {QIcon(), tr("Size"), QStringLiteral("size")}, {QIcon(), tr("Tags"), QStringLiteral("tags")}};
    auto orderNow = [orders, value] {
        const QString order = value("order", QStringLiteral("none")).toString();
        for (int i = 0; i < orders.size(); ++i)
            if (!orders[i].separator && orders[i].data.toString() == order)
                return i;
        return 0;
    };
    auto *order = popup(88, 154, 105, orders, orderNow());
    connect(order, &AquaPopup::activated, this, [order, keep] { keep("order", order->currentData()); });
    line(144);
    // The desktop's own menu changes the order too.
    connect(&Theme::instance(), &Theme::choicesChanged, this, [order, orderNow] { order->setCurrent(orderNow()); });
}

static QPointer<QAction> s_desktopOptionsItem;

void DesktopViewOptions::setMenuItem(QAction *item)
{
    s_desktopOptionsItem = item;
}

void DesktopViewOptions::tell(bool open)
{
    if (s_desktopOptionsItem)
        s_desktopOptionsItem->setText(open ? tr("Hide View Options") : tr("Show View Options"));
    // The desktop's own menu is the shell's.
    QProcess::startDetached(QStringLiteral("darwinism-desktop-options-shown"), {open ? QStringLiteral("true") : QStringLiteral("false")});
}

void DesktopViewOptions::toggle(const QString &wanted)
{
    static QPointer<DesktopViewOptions> open;
    if (open) {
        if (wanted != QLatin1String("show"))
            open->close();
        return;
    }
    if (wanted == QLatin1String("hide"))
        return;
    open = new DesktopViewOptions;
    opensAt(ViewOptionsCorner, open->shadow());
    connect(open, &QObject::destroyed, qApp, [] { tell(false); });
    open->show();
    open->raise();
    open->activateWindow();
    tell(true);
}
