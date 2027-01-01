#include "OverlayScrollBar.h"

#include <QCoreApplication>
#include <QEvent>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLinearGradient>
#include <QPainter>
#include <QProxyStyle>
#include <QScrollBar>
#include <QStandardPaths>
#include <QStyleOption>
#include <QTimerEvent>

namespace {
constexpr int kTrackAtRest = 12;
constexpr int kTrackUnderPointer = 16;
constexpr int kHideDelayMs = 500;
constexpr int kHideDelayAfterDragMs = 1000;
constexpr int kFadeOutMs = 250;
constexpr int kGrowMs = 125;

// The area's own box around the bar, which lies over the contents too.
QWidget *containerOf(QScrollBar *bar)
{
    QWidget *parent = bar->parentWidget();
    return parent && parent->objectName().startsWith(QLatin1String("qt_scrollarea_")) ? parent : nullptr;
}

// The program's own style, but with the bars over the contents and no room
// between them: Qt asks both the area's style and the bar's.
class AreaStyle : public QProxyStyle {
public:
    AreaStyle() { setParent(QCoreApplication::instance()); }

    static AreaStyle *instance()
    {
        static auto *one = new AreaStyle;
        return one;
    }

    int pixelMetric(PixelMetric metric, const QStyleOption *option, const QWidget *widget) const override
    {
        if (metric == PM_ScrollView_ScrollBarOverlap)
            return OverlayScrollBar::Extent;
        return metric == PM_ScrollView_ScrollBarSpacing ? 0 : QProxyStyle::pixelMetric(metric, option, widget);
    }

    int styleHint(StyleHint hint, const QStyleOption *option, const QWidget *widget, QStyleHintReturn *result) const override
    {
        if (hint == SH_ScrollBar_Transient)
            return 1;
        // Some keep the bars beside the frame, out of the contents.
        return hint == SH_ScrollView_FrameOnlyAroundContents ? 0 : QProxyStyle::styleHint(hint, option, widget, result);
    }
};

constexpr char kAreaStyled[] = "overlayScrollBars";

class OverlayStyle : public QProxyStyle {
public:
    OverlayStyle() : QProxyStyle(QStringLiteral("Fusion")) { setParent(QCoreApplication::instance()); }

    static OverlayStyle *instance()
    {
        static auto *one = new OverlayStyle;
        return one;
    }

    int pixelMetric(PixelMetric metric, const QStyleOption *option, const QWidget *widget) const override
    {
        if (metric == PM_ScrollBarExtent || metric == PM_ScrollView_ScrollBarOverlap)
            return OverlayScrollBar::Extent;
        if (metric == PM_ScrollBarSliderMin)
            return OverlayScrollBar::ShortestKnob;
        return QProxyStyle::pixelMetric(metric, option, widget);
    }

    int styleHint(StyleHint hint, const QStyleOption *option, const QWidget *widget, QStyleHintReturn *result) const override
    {
        return hint == SH_ScrollBar_Transient ? 1 : QProxyStyle::styleHint(hint, option, widget, result);
    }

    // The knob has the whole length: there are no arrows.
    QRect subControlRect(ComplexControl control, const QStyleOptionComplex *option, SubControl part,
                         const QWidget *widget) const override
    {
        const auto *bar = control == CC_ScrollBar ? qstyleoption_cast<const QStyleOptionSlider *>(option) : nullptr;
        if (!bar)
            return QProxyStyle::subControlRect(control, option, part, widget);
        const bool vertical = bar->orientation == Qt::Vertical;
        const int along = vertical ? bar->rect.height() : bar->rect.width();
        const int range = bar->maximum - bar->minimum;
        const int length = range <= 0 ? along
            : qMin(along, qMax<int>(OverlayScrollBar::ShortestKnob, qint64(along) * bar->pageStep / (range + bar->pageStep)));
        const int start = sliderPositionFromValue(bar->minimum, bar->maximum, bar->sliderPosition, along - length, bar->upsideDown);
        auto place = [&](int from, int size) {
            return vertical ? QRect(bar->rect.x(), bar->rect.y() + from, bar->rect.width(), size)
                            : QRect(bar->rect.x() + from, bar->rect.y(), size, bar->rect.height());
        };
        switch (part) {
        case SC_ScrollBarGroove: return bar->rect;
        case SC_ScrollBarSlider: return place(start, length);
        case SC_ScrollBarSubPage: return place(0, start);
        case SC_ScrollBarAddPage: return place(start + length, along - start - length);
        default: return QRect();
        }
    }
};
}

OverlayScrollBar *OverlayScrollBar::attach(QScrollBar *bar, bool lightKnob)
{
    auto *overlay = bar->findChild<OverlayScrollBar *>(QString(), Qt::FindDirectChildrenOnly);
    if (!overlay)
        overlay = new OverlayScrollBar(bar, lightKnob);
    overlay->m_lightKnob = lightKnob;
    bar->update();
    return overlay;
}

OverlayScrollBar *OverlayScrollBar::attachWithStyle(QScrollBar *bar, bool lightKnob)
{
    bar->setStyle(OverlayStyle::instance());
    QWidget *area = containerOf(bar) ? containerOf(bar)->parentWidget() : nullptr;
    if (area && !area->testAttribute(Qt::WA_SetStyle)) {
        area->setProperty(kAreaStyled, true);
        area->setStyle(AreaStyle::instance());
    }
    return attach(bar, lightKnob);
}

void OverlayScrollBar::detach(QScrollBar *bar)
{
    auto *overlay = bar->findChild<OverlayScrollBar *>(QString(), Qt::FindDirectChildrenOnly);
    if (!overlay)
        return;
    overlay->letClicksThrough(false);
    delete overlay;
    if (bar->testAttribute(Qt::WA_SetStyle))
        bar->setStyle(nullptr);
    QWidget *area = containerOf(bar) ? containerOf(bar)->parentWidget() : nullptr;
    if (area && area->property(kAreaStyled).toBool()) {
        area->setProperty(kAreaStyled, QVariant());
        area->setStyle(nullptr);
    }
    bar->setAttribute(Qt::WA_OpaquePaintEvent, true);
    bar->update();
}

OverlayScrollBar::OverlayScrollBar(QScrollBar *bar, bool lightKnob) : QObject(bar), m_bar(bar), m_lightKnob(lightKnob)
{
    bar->setAttribute(Qt::WA_OpaquePaintEvent, false);
    bar->installEventFilter(this);
    letClicksThrough(true);

    m_opacity.setDuration(kFadeOutMs);
    m_opacity.setStartValue(1.0);
    m_opacity.setEndValue(0.0);
    m_expansion.setDuration(kGrowMs);
    m_expansion.setStartValue(0.0);
    m_expansion.setEndValue(1.0);
    connect(&m_opacity, &QVariantAnimation::valueChanged, bar, [bar] { bar->update(); });
    connect(&m_expansion, &QVariantAnimation::valueChanged, bar, [bar] { bar->update(); });
    // It stays wide until it is gone.
    connect(&m_opacity, &QVariantAnimation::finished, this, [this] { m_expansion.stop(); m_expansion.setCurrentTime(0); });
    connect(bar, &QScrollBar::valueChanged, this, [this] { show(); });
    connect(bar, &QScrollBar::sliderReleased, this, [this] { hideAfter(kHideDelayAfterDragMs); });
}

void OverlayScrollBar::show()
{
    if (!m_shown) {
        // Scrolled again while it faded.
        m_opacity.stop();
        m_shown = true;
        letClicksThrough(false);
    }
    hideAfter(kHideDelayMs);
    m_bar->update();
}

void OverlayScrollBar::hideAfter(int ms)
{
    m_hide.start(ms, this);
}

void OverlayScrollBar::letClicksThrough(bool through)
{
    m_bar->setAttribute(Qt::WA_TransparentForMouseEvents, through);
    if (QWidget *container = containerOf(m_bar))
        container->setAttribute(Qt::WA_TransparentForMouseEvents, through);
}

void OverlayScrollBar::timerEvent(QTimerEvent *event)
{
    if (event->timerId() != m_hide.timerId())
        return;
    m_hide.stop();
    // Leaving the bar or letting go of the knob starts the wait again.
    if (m_bar->isSliderDown() || m_bar->underMouse())
        return;
    m_shown = false;
    letClicksThrough(true);
    m_opacity.start();
}

bool OverlayScrollBar::eventFilter(QObject *watched, QEvent *event)
{
    if (watched != m_bar)
        return false;
    switch (event->type()) {
    case QEvent::Paint: {
        QPainter p(m_bar);
        paint(p);
        return true;
    }
    case QEvent::Enter:
        if (m_shown && expansion() < 1.0 && m_expansion.state() != QAbstractAnimation::Running)
            m_expansion.start();
        break;
    case QEvent::Leave:
        if (m_shown && !m_bar->isSliderDown())
            hideAfter(kHideDelayMs);
        break;
    case QEvent::ParentChange:
        letClicksThrough(!m_shown);
        break;
    default:
        break;
    }
    return false;
}

QRectF OverlayScrollBar::knobRect() const
{
    const bool vertical = m_bar->orientation() == Qt::Vertical;
    const qreal across = vertical ? m_bar->width() : m_bar->height();
    const qreal along = (vertical ? m_bar->height() : m_bar->width()) - 2;
    const int range = m_bar->maximum() - m_bar->minimum();
    if (range <= 0 || along <= 0)
        return QRectF();
    const qreal length = qMin(along, qMax<qreal>(ShortestKnob, along * m_bar->pageStep() / (range + m_bar->pageStep())));
    qreal part = qreal(m_bar->sliderPosition() - m_bar->minimum()) / range;
    if (m_bar->invertedAppearance() != (!vertical && m_bar->isRightToLeft()))
        part = 1 - part;
    const qreal track = kTrackAtRest + (kTrackUnderPointer - kTrackAtRest) * expansion();
    const QRectF knob(across - track + 2, 1 + part * (along - length), track - 3, length);
    return vertical ? knob : QRectF(knob.y(), knob.x(), knob.height(), knob.width());
}

void OverlayScrollBar::paint(QPainter &p) const
{
    const qreal opacity = m_shown ? 1.0 : m_opacity.state() == QAbstractAnimation::Running ? m_opacity.currentValue().toReal() : 0.0;
    const QRectF knob = knobRect();
    if (opacity <= 0 || knob.isEmpty() || !m_bar->isEnabled())
        return;
    const qreal wide = expansion();
    if (wide > 0) {
        const bool vertical = m_bar->orientation() == Qt::Vertical;
        const qreal across = vertical ? m_bar->width() : m_bar->height();
        const qreal along = vertical ? m_bar->height() : m_bar->width();
        const qreal track = kTrackAtRest + (kTrackUnderPointer - kTrackAtRest) * wide;
        const qreal edge = across - track;
        auto place = [vertical, along](qreal from, qreal size) {
            return vertical ? QRectF(from, 0, size, along) : QRectF(0, from, along, size);
        };
        // From the side of the contents to the edge of the window.
        QLinearGradient shade(vertical ? QPointF(edge, 0) : QPointF(0, edge),
                              vertical ? QPointF(across, 0) : QPointF(0, across));
        p.setOpacity(opacity * wide);
        if (m_lightKnob) {
            shade.setColorAt(0, QColor::fromRgbF(0.255, 0.255, 0.255, 0.85));
            shade.setColorAt(1, QColor::fromRgbF(0.294, 0.294, 0.294, 0.85));
        } else {
            p.fillRect(place(edge, track), QColor::fromRgbF(1, 1, 1, 0.75));
            shade.setColorAt(0, QColor::fromRgbF(0, 0, 0, 0.10));
            shade.setColorAt(0.1, QColor::fromRgbF(0, 0, 0, 0.06));
            shade.setColorAt(1, QColor::fromRgbF(1, 1, 1, 0.06));
        }
        p.fillRect(place(edge, track), shade);
        p.fillRect(place(edge, 1), QColor::fromRgbF(0.392, 0.392, 0.392, 0.25));
    }

    p.setOpacity(opacity);
    p.setRenderHint(QPainter::Antialiasing);
    const qreal shade = m_lightKnob ? 1 : 0;
    const QRectF fill = knob.adjusted(1, 1, -1, -1);
    const qreal radius = qMin(fill.width(), fill.height()) / 2;
    p.setPen(Qt::NoPen);
    p.setBrush(QColor::fromRgbF(shade, shade, shade, 0.5 + 0.05 * wide));
    p.drawRoundedRect(fill, radius, radius);
    // Keeps it visible on contents of its own color.
    p.setPen(QPen(QColor::fromRgbF(1 - shade, 1 - shade, 1 - shade, m_lightKnob ? 0.10 : 0.15), 1));
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(knob.adjusted(0.5, 0.5, -0.5, -0.5), radius + 0.5, radius + 0.5);
}

bool OverlayScrollBar::listsMouse(const QByteArray &devices)
{
    constexpr quint64 relativeMovements = 1 << 2;
    bool mouse = false;
    for (const QByteArray &line : devices.split('\n')) {
        if (line.startsWith("H:"))
            mouse = line.contains("mouse");
        else if (mouse && line.startsWith("B: EV=") && (line.mid(6).trimmed().toULongLong(nullptr, 16) & relativeMovements))
            return true;
    }
    return false;
}

bool OverlayScrollBar::wanted()
{
    QFile plain(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/darwinism/plain.json"));
    if (plain.open(QIODevice::ReadOnly)) {
        const QString mode = QJsonDocument::fromJson(plain.readAll()).object()
                                 .value(QStringLiteral("interface")).toObject()
                                 .value(QStringLiteral("scroll_bars")).toString();
        if (mode == QLatin1String("always"))
            return false;
        if (mode == QLatin1String("when_scrolling"))
            return true;
    }
    // Styles ask for every bar they draw.
    static const bool mouse = [] {
        QFile devices(QStringLiteral("/proc/bus/input/devices"));
        return devices.open(QIODevice::ReadOnly) && listsMouse(devices.readAll());
    }();
    return !mouse;
}
