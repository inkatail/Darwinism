#include "KeyButton.h"

#include "Metal.h"

#include "AquaPaint.h"
#include "AquaTheme.h"

#include <QFontDatabase>
#include <QMouseEvent>
#include <QHash>
#include <QPainter>

namespace {
// Fixed parts of the key pictures, in points.
struct Slices {
    qreal left, top, right, bottom;
};
constexpr Slices kRegularSlices = {6, 6, 6, 7};
constexpr Slices kSmallSlices = {6, 6, 6, 6};

// The height the title is centred in. A taller key has it at its lower end.
constexpr int kTitleHeight = 30;
constexpr int kFlashMilliseconds = 70;

const QColor kInk(0, 0, 0, 200);
const QColor kFaintInk(0, 0, 0, 90);

QString rootFamily()
{
    static const QString family = [] {
        const QString path = Aqua::Theme::assetPath(QStringLiteral("calculator/CalculatorKeys.ttf"));
        if (path.isEmpty())
            return QString();
        return QFontDatabase::applicationFontFamilies(QFontDatabase::addApplicationFont(path)).value(0);
    }();
    return family;
}

void drawKeyPicture(QPainter &p, const QRectF &area, const QString &state, KeyButton::Size size)
{
    const bool small = size == KeyButton::Small;
    const Slices &slices = small ? kSmallSlices : kRegularSlices;
    const QImage picture = Metal::picture((small ? QStringLiteral("key-small-") : QStringLiteral("key-")) + state,
                                          p.device()->devicePixelRatio());
    Metal::drawNinePart(p, area, picture, slices.left, slices.top, slices.right, slices.bottom);
}

// Text with the light edge below that metal controls have. Lit controls have
// white text with a dark edge above.
void drawEngraved(QPainter &p, const QPointF &baseline, const QString &text, bool on, bool faint)
{
    p.setPen(on ? QColor(0, 0, 0, 110) : QColor(255, 255, 255, faint ? 60 : 100));
    p.drawText(baseline + QPointF(0, on ? -1 : 1), text);
    p.setPen(on ? QColor(Qt::white) : faint ? kFaintInk : kInk);
    p.drawText(baseline, text);
}
}

KeyButton::KeyButton(const KeyTitle &title, int fontSize, QWidget *parent, Size size)
    : QAbstractButton(parent)
    , m_fontSize(fontSize)
    , m_size(size)
{
    setFocusPolicy(Qt::NoFocus);
    setTitle(title);
    m_flash.setSingleShot(true);
    m_flash.setInterval(kFlashMilliseconds);
    connect(&m_flash, &QTimer::timeout, this, qOverload<>(&QWidget::update));
}

void KeyButton::setTitle(const KeyTitle &title)
{
    m_title = title;
    setText(title.text + title.script);
    update();
}

void KeyButton::flash()
{
    m_flash.start();
    update();
}

void KeyButton::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const bool active = Aqua::Theme::isActive(this);
    if (Metal::available()) {
        QString state = isLit() ? QStringLiteral("pressed")
                        : !active || (!isEnabled() && m_size == Small) ? QStringLiteral("inactive")
                        : !isEnabled() ? QStringLiteral("disabled")
                                       : QStringLiteral("active");
        if (isChecked() && state != QLatin1String("disabled"))
            state += QStringLiteral("-on");
        drawKeyPicture(p, rect(), state, m_size);
    } else {
        Aqua::Paint::textured(p, QRectF(rect()).adjusted(1, 1, -1, -2), 4, isLit(), isChecked());
    }
    const QImage picture = m_picture.isEmpty() ? QImage() : Metal::picture(m_picture, devicePixelRatio());
    if (picture.isNull()) {
        drawTitle(p, active);
        return;
    }
    const QSizeF size = picture.deviceIndependentSize();
    p.drawImage(QPointF((width() - size.width()) / 2, (height() - size.height()) / 2), picture);
}

void KeyButton::drawTitle(QPainter &p, bool active) const
{
    const bool faint = !isEnabled() || !active;
    const bool on = isChecked();
    QFont font = Aqua::Theme::font(m_fontSize);
    QString text = m_title.text;
    qreal lift = 0;
    if (m_title.kind == KeyTitle::Root) {
        if (rootFamily().isEmpty()) {
            // Ordinary signs for the three glyphs of the key font.
            static const QHash<QString, QString> plain = {{QStringLiteral("\ue900"), QStringLiteral("∛")},
                                                          {QStringLiteral("\ue901"), QStringLiteral("ˣ√y")},
                                                          {QStringLiteral("\ue902"), QStringLiteral("√")}};
            text = plain.value(text, text);
        } else {
            font = QFont(rootFamily());
            font.setPixelSize(m_fontSize);
            font.setHintingPreference(QFont::PreferNoHinting);
            lift = -3;
        }
    }
    const QFont scriptFont = Aqua::Theme::font(8, true);
    const QFontMetricsF metrics(font);
    const qreal width = metrics.horizontalAdvance(text);
    const qreal total = width + (m_title.script.isEmpty() ? 0 : QFontMetricsF(scriptFont).horizontalAdvance(m_title.script));

    const QFontMetricsF line(Aqua::Theme::font(m_fontSize));
    const qreal space = qMin<qreal>(kTitleHeight, height());
    const qreal lineHeight = qRound(line.ascent()) + qRound(line.descent());
    // A lowered part needs room below, which moves the text up.
    const qreal baseline = height() - space + (space - lineHeight) / 2 + qRound(line.ascent())
                           - (m_title.kind == KeyTitle::Subscript ? 1 : 0);
    const QPointF start((this->width() - total) / 2, baseline);

    p.setFont(font);
    drawEngraved(p, start - QPointF(0, lift), text, on, faint);
    if (!m_title.script.isEmpty()) {
        p.setFont(scriptFont);
        const qreal rise = m_title.kind == KeyTitle::Superscript ? 6.5 : -3;
        drawEngraved(p, start + QPointF(width, -rise), m_title.script, on, faint);
    }
}

KeySegments::KeySegments(QWidget *parent)
    : QWidget(parent)
{
}

void KeySegments::addSegment(const QString &text, int tag, qreal width)
{
    m_segments.push_back({text, tag, width});
    update();
}

void KeySegments::selectTag(int tag)
{
    m_selected = -1;
    for (int i = 0; i < m_segments.size(); ++i)
        if (m_segments[i].tag == tag)
            m_selected = i;
    update();
}

int KeySegments::selectedTag() const
{
    return m_selected < 0 ? -1 : m_segments[m_selected].tag;
}

QRectF KeySegments::segmentRect(int index) const
{
    qreal x = 1;
    for (int i = 0; i < index; ++i)
        x += m_segments[i].width + 1;
    return QRectF(x, 0, m_segments[index].width, height());
}

int KeySegments::segmentAt(const QPointF &point) const
{
    for (int i = 0; i < m_segments.size(); ++i)
        if (segmentRect(i).contains(point))
            return i;
    return -1;
}

void KeySegments::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const bool active = Aqua::Theme::isActive(this);
    const int last = m_segments.size() - 1;
    for (int i = 0; i <= last; ++i) {
        const QRectF segment = segmentRect(i);
        const bool on = i == m_selected;
        const bool lit = i == m_pressed;
        p.save();
        // One picture spans the control, each segment shows its part.
        p.setClipRect(QRectF(QPointF(i == 0 ? 0 : segment.left(), 0),
                             QPointF(i == last ? width() : segment.right() + 1, height())));
        if (Metal::available()) {
            const QString state = lit ? QStringLiteral("pressed") : active ? QStringLiteral("active") : QStringLiteral("inactive");
            drawKeyPicture(p, rect(), on ? state + QStringLiteral("-on") : state, KeyButton::Small);
        } else {
            Aqua::Paint::textured(p, QRectF(rect()).adjusted(1, 0.5, -1, -2), 4, lit, on);
        }
        p.restore();
        if (i > 0) {
            // The line between two segments is a column of the darker picture.
            const bool besideOn = on || i - 1 == m_selected;
            const QImage picture = Metal::picture(besideOn ? QStringLiteral("key-small-separator-on")
                                                           : QStringLiteral("key-small-separator"),
                                                  p.device()->devicePixelRatio());
            if (!picture.isNull()) {
                p.save();
                p.setClipRect(QRectF(segment.left() - 1, 0, 1, height()));
                Metal::drawNinePart(p, rect(), picture, kSmallSlices.left, kSmallSlices.top, kSmallSlices.right,
                                    kSmallSlices.bottom);
                p.restore();
            }
        }
        p.setFont(Aqua::Theme::font(11));
        const QFontMetricsF metrics(p.font());
        const qreal x = segment.center().x() - metrics.horizontalAdvance(m_segments[i].text) / 2;
        const qreal lineHeight = qRound(metrics.ascent()) + qRound(metrics.descent());
        drawEngraved(p, QPointF(x, (height() - lineHeight) / 2 + qRound(metrics.ascent()) - 0.5), m_segments[i].text, on,
                     !active);
    }
}

void KeySegments::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton)
        return;
    m_tracked = m_pressed = segmentAt(event->position());
    update();
}

void KeySegments::mouseMoveEvent(QMouseEvent *event)
{
    const int pressed = segmentAt(event->position()) == m_tracked ? m_tracked : -1;
    if (pressed != m_pressed) {
        m_pressed = pressed;
        update();
    }
}

void KeySegments::mouseReleaseEvent(QMouseEvent *)
{
    const int clicked = m_pressed;
    m_tracked = m_pressed = -1;
    update();
    if (clicked < 0)
        return;
    m_selected = clicked;
    emit tagClicked(m_segments[clicked].tag);
}
