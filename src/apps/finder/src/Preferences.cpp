// Finder's Preferences as OS X 10.9.5 has them. Frames, titles and wiring are
// those of PreferencesWindow.nib; docs/re/RE_SPEC_FinderPreferences.md says what
// was read from where, and what is a guess.

#include "Alert.h"
#include "DesktopMenu.h"
#include "FilePanel.h"
#include "FileUtil.h"
#include "Glyphs.h"
#include "Panels.h"
#include "Sidebar.h"
#include "Theme.h"
#include "Views.h"

#include <QAbstractSlider>
#include <QApplication>
#include <QDir>
#include <QDrag>
#include <QFile>
#include <QHash>
#include <QLayout>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QSettings>
#include <QStandardPaths>
#include <QStyledItemDelegate>
#include <QSysInfo>
#include <QThreadPool>
#include <QTimer>

#include <QtMath>

#include <functional>

namespace {
constexpr int kPaneWidth = 355;
constexpr int kBarHeight = 56;
constexpr int kTicks = 7;
// How long each tick waits. The nib only gives the seven positions.
constexpr int kDelays[kTicks] = {150, 300, 450, 650, 900, 1200, 1500};
constexpr char kTagMime[] = "application/x-darwinism-tag";
constexpr char kFavoriteTagMime[] = "application/x-darwinism-favorite-tag";

QString tr(const char *text)
{
    return QApplication::translate("Finder", text);
}

// A picture of the theme at the density being painted; null if it has none.
QImage picture(const QString &file, qreal density)
{
    static QHash<QString, QImage> cache;
    const bool fine = density > 1.0;
    const QString key = file + (fine ? QStringLiteral("@2x") : QString());
    const auto it = cache.constFind(key);
    if (it != cache.constEnd())
        return *it;
    QImage image;
    if (fine) {
        QString twice = file;
        twice.insert(twice.lastIndexOf(QLatin1Char('.')), QStringLiteral("@2x"));
        image.load(twice);
        image.setDevicePixelRatio(2);
    }
    if (image.isNull())
        image.load(file);
    cache.insert(key, image);
    return image;
}

QImage preferencesArt(const QString &name, const QPainter &p)
{
    const QString file = Theme::assetPath(QStringLiteral("finder/preferences/%1.png").arg(name));
    return file.isEmpty() ? QImage() : picture(file, p.device()->devicePixelRatioF());
}

QImage controlArt(const QString &name, const QPainter &p)
{
    const QString dir = Theme::plain() ? QString() : Theme::themeDirectory();
    const QString file = dir + QStringLiteral("/images/controls/%1.png").arg(name);
    return dir.isEmpty() || !QFile::exists(file) ? QImage() : picture(file, p.device()->devicePixelRatioF());
}

// Stretches the middle of a picture and keeps its corners.
void drawSliced(QPainter &p, const QRect &r, const QImage &image, const QMargins &m)
{
    const qreal d = image.devicePixelRatio();
    const qreal w = image.width() / d, h = image.height() / d;
    const qreal sx[4] = {0, qreal(m.left()), w - m.right(), w}, sy[4] = {0, qreal(m.top()), h - m.bottom(), h};
    const qreal tx[4] = {qreal(r.x()), qreal(r.x() + m.left()), qreal(r.x() + r.width() - m.right()), qreal(r.x() + r.width())};
    const qreal ty[4] = {qreal(r.y()), qreal(r.y() + m.top()), qreal(r.y() + r.height() - m.bottom()), qreal(r.y() + r.height())};
    for (int j = 0; j < 3; ++j)
        for (int i = 0; i < 3; ++i) {
            const QRectF to(QPointF(tx[i], ty[j]), QPointF(tx[i + 1], ty[j + 1]));
            const QRectF from(QPointF(sx[i] * d, sy[j] * d), QPointF(sx[i + 1] * d, sy[j + 1] * d));
            if (to.width() > 0 && to.height() > 0)
                p.drawImage(to, image, from);
        }
}

QColor ink(bool enabled)
{
    const QColor c = Theme::dark() ? QColor(236, 236, 236) : QColor(0, 0, 0);
    return enabled ? c : QColor(c.red(), c.green(), c.blue(), 110);
}

enum Mark { Off, On, Mixed };

void drawCheckBox(QPainter &p, const QPoint &at, bool small, Mark mark, bool pressed, bool enabled)
{
    static const char *const marks[] = {"off", "on", "mixed"};
    const QString state = QLatin1String(marks[mark]);
    const QString suffix = !enabled ? QStringLiteral("-disabled") : pressed ? QStringLiteral("-pressed") : QString();
    QImage image;
    if (small) {
        image = preferencesArt(QStringLiteral("checkbox-small-") + state + suffix, p);
    } else {
        image = controlArt(QStringLiteral("checkbox-") + state + suffix, p);
        if (image.isNull())
            image = controlArt(QStringLiteral("checkbox-") + state, p);
    }
    const QSize size = small ? QSize(14, 16) : QSize(18, 18);
    p.save();
    if (!image.isNull()) {
        p.drawImage(QRect(at, size), image);
        p.restore();
        return;
    }
    p.setRenderHint(QPainter::Antialiasing, true);
    const QRectF box = QRectF(QPointF(at), QSizeF(size)).adjusted(1.5, 2.5, -1.5, small ? -2.5 : -1.5);
    p.setOpacity(enabled ? 1 : 0.5);
    p.setPen(QPen(QColor(120, 120, 120), 1));
    p.setBrush(pressed ? QColor(200, 200, 200) : mark == Off ? QColor(252, 252, 252) : QColor(150, 195, 240));
    p.drawRoundedRect(box, 2.5, 2.5);
    p.setPen(QPen(QColor(20, 20, 20), 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    if (mark == On)
        p.drawPolyline(QPolygonF({box.center() + QPointF(-3, 0), box.center() + QPointF(-0.5, 3), box.center() + QPointF(4, -4)}));
    else if (mark == Mixed)
        p.drawLine(box.center() + QPointF(-2.5, 0), box.center() + QPointF(2.5, 0));
    p.restore();
}

class CheckBox : public QAbstractButton {
public:
    CheckBox(const QString &text, bool small, QWidget *parent)
        : QAbstractButton(parent)
        , m_small(small)
    {
        setText(text);
        setCheckable(true);
        setFont(Theme::font(small ? 11 : 13));
        setAccessibleName(text);
    }
    void setSidebarIcon(Glyph::Id icon) { m_icon = icon; }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        drawCheckBox(p, m_small ? QPoint(2, 1) : QPoint(0, 0), m_small, isChecked() ? On : Off, isDown(), isEnabled());
        int x = 20;
        if (m_icon >= 0) {
            p.setOpacity(isEnabled() ? 1 : 0.5);
            Glyph::paintSidebar(p, Glyph::Id(m_icon), QRectF(x, 1, 16, 16), Theme::c().sidebarIcon, Theme::c().sidebarEmboss);
            p.setOpacity(1);
            x += 21;
        }
        p.setFont(font());
        p.setPen(ink(isEnabled()));
        p.drawText(QRect(x, 0, width() - x, height()), Qt::AlignLeft | Qt::AlignVCenter, text());
        if (hasFocus() && focusPolicy() == Qt::TabFocus) {
            p.setPen(QPen(Theme::c().focusRing, 2));
            p.drawRoundedRect(QRectF(1, 1, 16, 16), 4, 4);
        }
    }

private:
    bool m_small;
    int m_icon = -1;
};

class Popup : public AquaPopup {
public:
    using AquaPopup::AquaPopup;

protected:
    void paintEvent(QPaintEvent *e) override
    {
        QPainter p(this);
        const QImage image = controlArt(!isEnabled() ? QStringLiteral("popup-disabled") : isDown() ? QStringLiteral("popup-pressed")
                                                                                                  : QStringLiteral("popup"), p);
        if (image.isNull()) {
            p.end();
            AquaPopup::paintEvent(e);
            return;
        }
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        drawSliced(p, QRect(0, 1, width(), 25), image, QMargins(6, 5, 16, 7));
        const Item item = currentItem();
        int x = 12;
        if (!item.icon.isNull()) {
            item.icon.paint(&p, QRect(x - 1, 5, 16, 16));
            x += 19;
        }
        p.setFont(font());
        p.setPen(ink(isEnabled()));
        const QRect text(x, 0, width() - x - 22, 26);
        p.drawText(text, Qt::AlignLeft | Qt::AlignVCenter, p.fontMetrics().elidedText(item.text, Qt::ElideMiddle, text.width()));
    }
};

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
        QLinearGradient g(0, 0, 0, height());
        g.setColorAt(0, active ? c.toolbarTop.darker(108) : c.toolbarBottomInactive);
        g.setColorAt(1, active ? c.toolbarBottom : c.toolbarBottomInactive);
        p.fillRect(rect(), g);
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

// Tags as Mavericks' Preferences paint them: fill, inner edge, edge.
void drawTagWell(QPainter &p, const QPointF &centre, qreal radius, int colour)
{
    struct Look {
        QRgb fill, edge;
    };
    static const Look looks[] = {{0x00000000, 0xffaeaeae}, {0xfffa8a8c, 0xffd57273}, {0xfffcc551, 0xfffa9f3d}, {0xfffeed4c, 0xffe7d243},
                                 {0xffc2ec49, 0xffa9ce46}, {0xff9ad4fc, 0xff76a8ce}, {0xffe8b7fc, 0xffd580fa}, {0xffc8c8c8, 0xffa6a6a6}};
    const Look &look = looks[qBound(0, colour, 7)];
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(QPen(QColor::fromRgba(look.edge), 1));
    p.setBrush(QColor::fromRgba(look.fill));
    p.drawEllipse(centre, radius, radius);
    p.restore();
}

int colourOf(const QString &tag)
{
    for (const FileUtil::TagDef &d : FileUtil::tagDefs())
        if (d.name == tag)
            return d.colour;
    return 0;
}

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
        drawTagWell(*p, QRectF(wellRect(o.rect)).center() - QPointF(0, 0), 5.5, colourOf(tag));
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
            return self && self->rename(from, to);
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
    bool rename(const QString &from, const QString &to)
    {
        for (const FileUtil::TagDef &d : FileUtil::tagDefs())
            if (d.name != from && d.name.compare(to, Qt::CaseInsensitive) == 0) {
                Alerts::warning(this, tr("The name “%1” is already taken. Please choose a different name.").arg(to));
                return false;
            }
        FileUtil::renameTag(from, to);
        tagsChanged();
        QThreadPool::globalInstance()->start([from, to] { retag(FileUtil::filesTagged(QDir::homePath(), from), from, to); });
        return true;
    }
    static void retag(const QStringList &files, const QString &from, const QString &to)
    {
        for (const QString &file : files) {
            QStringList tags;
            for (const QString &tag : FileUtil::tags(file)) {
                const QString now = tag.compare(from, Qt::CaseInsensitive) == 0 ? to : tag;
                if (!now.isEmpty() && !tags.contains(now, Qt::CaseInsensitive))
                    tags << now;
            }
            FileUtil::setTags(file, tags);
        }
        QMetaObject::invokeMethod(qApp, [] { PrefsNotifier::instance().notify(); }, Qt::QueuedConnection);
    }
    void askToDelete(const QString &tag)
    {
        // The question says how many items have the tag, so they are found first.
        QPointer<TagTable> self(this);
        QThreadPool::globalInstance()->start([self, tag] {
            const QStringList files = FileUtil::filesTagged(QDir::homePath(), tag);
            QMetaObject::invokeMethod(qApp, [self, tag, files] {
                if (!self)
                    return;
                const QString question =
                    files.isEmpty()     ? tr("Do you want to delete tag “%1”?").arg(tag)
                    : files.size() == 1 ? tr("Do you want to delete tag “%1” and remove it from 1 item?").arg(tag)
                                        : tr("Do you want to delete tag “%1” and remove it from %2 items?").arg(tag).arg(files.size());
                if (!Alerts::confirm(self, question, tr("You can’t undo this action."), tr("Delete Tag")))
                    return;
                FileUtil::removeTag(tag);
                tagsChanged();
                QThreadPool::globalInstance()->start([files, tag] { retag(files, tag, QString()); });
            }, Qt::QueuedConnection);
        });
    }
    void setColour(const QString &tag, int colour)
    {
        QVector<FileUtil::TagDef> defs = FileUtil::tagDefs();
        for (FileUtil::TagDef &d : defs)
            if (d.name == tag) {
                d.colour = colour;
                d.color = FileUtil::tagPaletteColor(colour);
            }
        const QStringList favorites = FileUtil::favoriteTags();
        FileUtil::setTagDefs(defs);
        FileUtil::setFavoriteTags(favorites);
        tagsChanged();
    }
    void addColours(QMenu *menu, const QString &tag)
    {
        const int now = colourOf(tag);
        for (int i = 0; i <= 7; ++i) {
            QPixmap dot(QSize(16, 16) * devicePixelRatioF());
            dot.setDevicePixelRatio(devicePixelRatioF());
            dot.fill(Qt::transparent);
            QPainter p(&dot);
            drawTagWell(p, QPointF(8, 8), 5.5, i);
            p.end();
            QAction *a = menu->addAction(QIcon(dot), i == 0 ? tr("No Color") : tr(FileUtil::tagPaletteName(i).toUtf8().constData()));
            a->setCheckable(true);
            a->setChecked(i == now);
            connect(a, &QAction::triggered, this, [this, tag, i] { setColour(tag, i); });
        }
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
                addColours(&menu, tag);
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
        addColours(&menu, tag);
        QAction *chosen = menu.exec(e->globalPos());
        if (chosen == rename)
            editItem(it);
        else if (chosen == remove)
            askToDelete(tag);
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
        drawTagWell(p, QPointF(8, 8), 6.5, colourOf(tag));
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
                drawTagWell(p, centre(i), 6.5, colourOf(tags[i]));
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
        drawTagWell(p, QPointF(8, 8), 6.5, colourOf(tag));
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

// A label painted here, so that no application style sheet changes its colour.
class Text : public QWidget {
public:
    Text(const QString &text, const QFont &font, QWidget *parent)
        : QWidget(parent)
        , m_text(text)
    {
        setFont(font);
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAccessibleName(text);
    }
    void setColor(const QColor &color)
    {
        m_color = color;
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setFont(font());
        p.setPen(m_color.isValid() ? m_color : ink(isEnabled()));
        const bool wraps = height() > 20;
        // The regular size sits a point lower than Qt centres it.
        p.drawText(rect().translated(0, !wraps && height() == 17 ? 1 : 0), Qt::AlignLeft | (wraps ? int(Qt::AlignTop) | int(Qt::TextWordWrap) : int(Qt::AlignVCenter)), m_text);
    }

private:
    QString m_text;
    QColor m_color;
};

// A pane that places its controls by the nib's frames, counted from the bottom.
class Pane : public QWidget {
public:
    Pane(int height, QWidget *parent)
        : QWidget(parent)
    {
        setFixedSize(kPaneWidth, height);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        if (Theme::dark())
            return;
        // The window's own rounded bottom corners stay.
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        QPainterPath shape;
        shape.addRoundedRect(QRectF(rect()).adjusted(0, -10, 0, 0), 5, 5);
        p.fillPath(shape, QColor(0xed, 0xed, 0xed));
    }

public:
    template <typename W> static W *put(W *w, int x, int y, int width, int height)
    {
        w->setGeometry(x, w->parentWidget()->height() - y - height, width, height);
        return w;
    }
    static Text *label(QWidget *in, const QString &text, int x, int y, int w, int h, int px = 13, bool bold = false)
    {
        // NSTextField keeps two points free at each side.
        return put(new Text(text, Theme::font(px, bold), in), x + 2, y, w + (h > 20 ? -4 : 12), h);
    }
    static CheckBox *check(QWidget *in, const QString &text, const QString &key, bool byDefault, int x, int y, int w,
                           const std::function<void()> &then, bool small = false)
    {
        auto *box = new CheckBox(text, small, in);
        box->setChecked(QSettings().value(key, byDefault).toBool());
        QObject::connect(box, &QAbstractButton::toggled, box, [key, then](bool on) {
            QSettings().setValue(key, on);
            FileUtil::loadPrefs();
            if (then)
                then();
        });
        return put(box, x, y, w + 12, 18);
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
    Pane::check(pane, tr("External disks"), QStringLiteral("General/ShowExternalDisksOnDesktop"), false, 48, 289, 111, volumes);
    Pane::check(pane, tr("CDs, DVDs, and iPods"), QStringLiteral("General/ShowRemovableMediaOnDesktop"), false, 48, 269, 160, volumes);
    Pane::check(pane, tr("Connected servers"), QStringLiteral("General/ShowServersOnDesktop"), false, 48, 249, 139, volumes);

    Pane::label(pane, tr("New Finder windows show:"), 27, 209, 194, 17);
    auto *places = Pane::put(new Popup(pane), 48, 180, 259, 26);
    places->setFont(Theme::font(13));
    const QString key = QStringLiteral("General/NewWindowPath");
    auto chosen = [key] { return QSettings().value(key, QDir::homePath()).toString(); };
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
    missing(tr("AirDrop"), Glyph::SbAirDrop, 409);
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
    Pane::check(pane, tr("Show all filename extensions"), QStringLiteral("Advanced/ShowExtensions"), true, 26, 153, 205,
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

void PreferencesDialog::buildMavericks()
{
    setLightsEnabled(true, false, false);
    auto *bar = new ToolBar(body());
    bar->setGeometry(0, 0, kPaneWidth, kBarHeight);
    const QList<QWidget *> panes = {generalPane(this, body()), tagsPane(body()), sidebarPane(body()), advancedPane(body())};
    for (QWidget *pane : panes)
        pane->move(0, kBarHeight);
    bar->chosen = [this, bar, panes](int index) {
        bar->setCurrent(index);
        for (int i = 0; i < panes.size(); ++i)
            panes[i]->setVisible(i == index);
        body()->setFixedSize(kPaneWidth, kBarHeight + panes[index]->height());
        const QMargins m = layout()->contentsMargins();
        setFixedSize(body()->width() + m.left() + m.right(), body()->height() + m.top() + m.bottom());
        QSettings().setValue(QStringLiteral("Preferences/Pane"), index);
    };
    bar->chosen(qBound(0, QSettings().value(QStringLiteral("Preferences/Pane"), 0).toInt(), int(panes.size()) - 1));
}
