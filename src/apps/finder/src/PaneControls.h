#pragma once

// The small controls Finder's own windows are laid out with, by the frames of
// a nib: Preferences, View Options and Get Info.

#include "FilePanel.h"
#include "FileUtil.h"
#include "Glyphs.h"
#include "Theme.h"

#include <QAbstractButton>
#include <QDragEnterEvent>
#include <QFile>
#include <QHash>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QSettings>
#include <QSlider>
#include <QtMath>

#include <functional>

namespace PaneControls {
constexpr int kPaneWidth = 355;

// A picture of the theme at the density being painted; null if it has none.
inline QImage picture(const QString &file, qreal density)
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

inline QImage preferencesArt(const QString &name, const QPainter &p)
{
    const QString file = Theme::assetPath(QStringLiteral("finder/preferences/%1.png").arg(name));
    return file.isEmpty() ? QImage() : picture(file, p.device()->devicePixelRatioF());
}

inline QImage controlArt(const QString &name, const QPainter &p)
{
    const QString dir = Theme::plain() ? QString() : Theme::themeDirectory();
    const QString file = dir + QStringLiteral("/images/controls/%1.png").arg(name);
    return dir.isEmpty() || !QFile::exists(file) ? QImage() : picture(file, p.device()->devicePixelRatioF());
}

// Stretches the middle of a picture and keeps its corners.
inline void drawSliced(QPainter &p, const QRect &r, const QImage &image, const QMargins &m)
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

inline QColor ink(bool enabled)
{
    const QColor c = Theme::dark() ? QColor(236, 236, 236) : QColor(0, 0, 0);
    return enabled ? c : QColor(c.red(), c.green(), c.blue(), 110);
}

enum Mark { Off, On, Mixed };

inline void drawCheckBox(QPainter &p, const QPoint &at, bool small, Mark mark, bool pressed, bool enabled)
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
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        const QString state = !isEnabled() ? QStringLiteral("-disabled") : isDown() ? QStringLiteral("-pressed") : QString();
        const bool small = height() <= 22;
        const QImage rest = small ? preferencesArt(QStringLiteral("popup-small") + state, p) : QImage();
        const QImage end = small ? preferencesArt(QStringLiteral("popup-small-end") + state, p) : QImage();
        if (!rest.isNull() && !end.isNull()) {
            // The rounded left end comes from a picture of its own.
            constexpr int kEnd = 10;
            const QRect all(0, 0, width(), 22);
            p.save();
            p.setClipRect(QRect(0, 0, kEnd, height()));
            drawSliced(p, all, end, QMargins(kEnd, 5, 8, 7));
            p.setClipRect(QRect(kEnd, 0, width() - kEnd, height()));
            drawSliced(p, all, rest, QMargins(8, 5, 16, 7));
            p.restore();
        } else {
            const QImage image = controlArt(QStringLiteral("popup-button") + state, p);
            if (image.isNull()) {
                p.end();
                AquaPopup::paintEvent(e);
                return;
            }
            drawSliced(p, QRect(0, 1, width(), height() - 1), image, QMargins(8, 5, 16, 7));
        }
        const Item item = currentItem();
        int x = 12;
        if (!item.icon.isNull()) {
            item.icon.paint(&p, QRect(x - 1, (height() - 16) / 2, 16, 16));
            x += 19;
        }
        p.setFont(font());
        p.setPen(ink(isEnabled()));
        const QRect text(x, 0, width() - x - 22, height());
        p.drawText(text, Qt::AlignLeft | Qt::AlignVCenter, p.fontMetrics().elidedText(item.text, Qt::ElideMiddle, text.width()));
    }
};

// A small radio button that shows what is in force.
class Radio : public QWidget {
public:
    Radio(const QString &text, bool on, QWidget *parent)
        : QWidget(parent)
        , m_text(text)
        , m_on(on)
    {
        setAccessibleName(text);
    }
    void setOn(bool on)
    {
        m_on = on;
        update();
    }
    std::function<void()> chosen;

protected:
    void mousePressEvent(QMouseEvent *) override
    {
        if (isEnabled() && chosen)
            chosen();
    }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHints(QPainter::SmoothPixmapTransform | QPainter::Antialiasing, true);
        const QString name = m_on ? QStringLiteral("radio-small-on") : QStringLiteral("radio-small-off");
        const QImage image = preferencesArt(isEnabled() ? name : name + QStringLiteral("-disabled"), p);
        if (!image.isNull()) {
            p.drawImage(QRect(1, 2, 14, 15), image);
        } else {
            p.setPen(QColor(150, 150, 150));
            p.drawEllipse(QRectF(2.5, 3.5, 11, 11));
            if (m_on)
                p.fillRect(QRectF(6, 7, 4, 4), isEnabled() ? QColor(40, 40, 40) : QColor(120, 120, 120));
        }
        p.setFont(Theme::font(11));
        p.setPen(ink(isEnabled()));
        p.drawText(QRect(19, 0, width() - 19, height()), Qt::AlignLeft | Qt::AlignVCenter, m_text);
    }

private:
    QString m_text;
    bool m_on;
};

// The frame a colour or a picture is chosen in: by a click, or a file dropped on it.
class Well : public QWidget {
public:
    explicit Well(QWidget *parent)
        : QWidget(parent)
    {
        setAcceptDrops(true);
    }
    void show(const QColor &color, const QPixmap &picture)
    {
        m_color = color;
        m_picture = picture;
        update();
    }
    std::function<void()> clicked;
    std::function<void(const QString &path)> dropped;

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.fillRect(rect(), QColor(150, 150, 150));
        p.fillRect(rect().adjusted(1, 1, -1, -1), Qt::white);
        const QRect in = rect().adjusted(3, 3, -3, -3);
        if (m_color.isValid())
            p.fillRect(in, m_color);
        if (!m_picture.isNull()) {
            p.setRenderHint(QPainter::SmoothPixmapTransform, true);
            const QSize s = m_picture.size().scaled(in.size(), Qt::KeepAspectRatio);
            p.drawPixmap(QRect(in.center() - QPoint(s.width() / 2, s.height() / 2), s), m_picture);
        }
    }
    void mousePressEvent(QMouseEvent *) override
    {
        if (clicked)
            clicked();
    }
    void dragEnterEvent(QDragEnterEvent *e) override
    {
        if (dropped && e->mimeData()->hasUrls())
            e->acceptProposedAction();
    }
    void dropEvent(QDropEvent *e) override
    {
        const QList<QUrl> urls = e->mimeData()->urls();
        if (dropped && !urls.isEmpty() && urls.first().isLocalFile())
            dropped(urls.first().toLocalFile());
    }

private:
    QColor m_color;
    QPixmap m_picture;
};

// The small slider without ticks.
class Slider : public QSlider {
public:
    explicit Slider(QWidget *parent)
        : QSlider(Qt::Horizontal, parent)
    {
        setFocusPolicy(Qt::TabFocus);
    }

protected:
    // How far from the frame the track's ends are.
    virtual qreal end() const { return 9; }
    void setFromX(int x) { setValue(minimum() + qRound((x - end()) * (maximum() - minimum()) / (width() - 2 * end()))); }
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
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHints(QPainter::SmoothPixmapTransform | QPainter::Antialiasing, true);
        const int middle = height() / 2;
        const QImage track = controlArt(QStringLiteral("slider-track"), p);
        if (!track.isNull())
            drawSliced(p, QRect(2, middle - 2, width() - 4, 5), track, QMargins(3, 2, 3, 2));
        else
            p.fillRect(QRect(2, middle - 1, width() - 4, 3), QColor(180, 180, 180));
        const qreal x = 9 + (value() - minimum()) * (width() - 18.0) / qMax(1, maximum() - minimum());
        const QImage thumb = controlArt(isSliderDown() ? QStringLiteral("slider-thumb-pressed") : QStringLiteral("slider-thumb"), p);
        if (!thumb.isNull()) {
            const QSizeF size = QSizeF(thumb.size()) / thumb.devicePixelRatio() * 15.0 / qMax(15.0, thumb.height() / thumb.devicePixelRatio());
            p.drawImage(QRectF(QPointF(x - size.width() / 2, middle + 0.5 - size.height() / 2), size), thumb);
            return;
        }
        p.setPen(QColor(110, 110, 110));
        p.setBrush(isSliderDown() ? QColor(215, 215, 215) : QColor(250, 250, 250));
        p.drawEllipse(QPointF(x, middle + 0.5), 6, 6);
    }
};

// The small slider with ticks below it, whose thumb points at them.
class TickedSlider : public Slider {
public:
    TickedSlider(int ticks, QWidget *parent)
        : Slider(parent)
        , m_ticks(ticks)
    {
    }

protected:
    void paintEvent(QPaintEvent *e) override
    {
        QPainter p(this);
        const QString state = !isEnabled() ? QStringLiteral("-disabled") : isSliderDown() ? QStringLiteral("-pressed") : QString();
        const QImage thumb = preferencesArt(QStringLiteral("slider-small-thumb") + state, p);
        const QImage tick = preferencesArt(QStringLiteral("slider-small-tick"), p);
        if (thumb.isNull() || tick.isNull()) {
            p.end();
            Slider::paintEvent(e);
            return;
        }
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        const QImage track = preferencesArt(QStringLiteral("slider-small-track"), p);
        if (!track.isNull())
            drawSliced(p, QRect(2, 3, width() - 4, qRound(track.height() / track.devicePixelRatio())), track, QMargins(3, 0, 3, 0));
        const qreal span = width() - 2 * kEnd;
        for (int i = 0; i < m_ticks; ++i)
            p.drawImage(QPoint(qRound(kEnd + i * span / (m_ticks - 1)), 13), tick);
        const qreal at = kEnd + (value() - minimum()) * span / qMax(1, maximum() - minimum());
        const qreal wide = thumb.width() / thumb.devicePixelRatio();
        p.drawImage(QPointF(qRound(at - wide / 2 + 0.5), 1), thumb);
    }
    qreal end() const override { return kEnd; }

private:
    static constexpr qreal kEnd = 6.5;
    int m_ticks;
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
    void setText(const QString &text)
    {
        m_text = text;
        setAccessibleName(text);
        update();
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
    Pane(int height, QWidget *parent, int width = kPaneWidth)
        : QWidget(parent)
    {
        setFixedSize(width, height);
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
}
