#include "LcdWidget.h"

#include "Metal.h"

#include "AquaTheme.h"

#include <QContextMenuEvent>
#include <QPainter>
#include <QPixmap>
#include <QWheelEvent>

namespace {
constexpr int kBlinkMilliseconds = 70;
constexpr int kStackFadeMilliseconds = 250;
constexpr int kVisibleRows = 4;
constexpr int kRowHeight = 20;
// The stack ends this far above the lower edge, and has a frame of one point.
constexpr int kStackBottom = 33;

const QColor kPaper(241, 250, 202);

void drawBackground(QPainter &p, const QRectF &r)
{
    static const char *const names[3][3] = {{"topleft", "topmid", "topright"},
                                            {"leftmid", "mid", "rightmid"},
                                            {"bottomleft", "bottommid", "bottomright"}};
    QImage pieces[3][3];
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 3; ++column) {
            pieces[row][column] = Metal::picture(QStringLiteral("lcd-") + QLatin1String(names[row][column]),
                                                 p.device()->devicePixelRatio());
            if (pieces[row][column].isNull()) {
                p.save();
                p.setRenderHint(QPainter::Antialiasing);
                p.setPen(QColor(151, 163, 116));
                p.setBrush(kPaper);
                p.drawRoundedRect(r.adjusted(0.5, 0.5, -0.5, -0.5), 6, 6);
                p.restore();
                return;
            }
        }
    }
    const QSizeF first = pieces[0][0].deviceIndependentSize();
    const QSizeF last = pieces[2][2].deviceIndependentSize();
    const qreal x[] = {r.left(), r.left() + first.width(), r.right() - last.width(), r.right()};
    const qreal y[] = {r.top(), r.top() + first.height(), r.bottom() - last.height(), r.bottom()};
    for (int row = 0; row < 3; ++row)
        for (int column = 0; column < 3; ++column)
            p.drawTiledPixmap(QRectF(QPointF(x[column], y[row]), QPointF(x[column + 1], y[row + 1])),
                              QPixmap::fromImage(pieces[row][column]));
}

// Text of a label: two points from the left or one from the right side, on the
// first line of its frame.
void drawLabel(QPainter &p, const QRectF &frame, int fontSize, Qt::Alignment alignment, const QString &text)
{
    if (text.isEmpty())
        return;
    p.setFont(Aqua::Theme::font(fontSize));
    const QFontMetricsF metrics(p.font());
    const qreal width = metrics.horizontalAdvance(text);
    const qreal x = alignment == Qt::AlignRight     ? frame.right() - 1 - width
                    : alignment == Qt::AlignHCenter ? frame.center().x() - width / 2
                                                    : frame.left() + 2;
    p.drawText(QPointF(x, frame.top() + qRound(metrics.ascent())), text);
}
}

LcdWidget::LcdWidget(const CalcDisplay &display, QWidget *parent)
    : QWidget(parent)
    , m_display(display)
{
    m_blink.setSingleShot(true);
    m_blink.setInterval(kBlinkMilliseconds);
    connect(&m_blink, &QTimer::timeout, this, qOverload<>(&QWidget::update));
    m_stackOpacity.setDuration(kStackFadeMilliseconds);
    m_stackOpacity.setStartValue(0.0);
    m_stackOpacity.setEndValue(1.0);
    connect(&m_stackOpacity, &QVariantAnimation::valueChanged, this, qOverload<>(&QWidget::update));
}

void LcdWidget::setAngleText(const QString &text)
{
    m_angle = text;
    update();
}

void LcdWidget::setBaseVisible(bool on)
{
    m_base = on;
    update();
}

void LcdWidget::setRpn(bool on)
{
    if (on && !m_rpn && isVisible())
        m_stackOpacity.start();
    m_rpn = on;
    update();
}

void LcdWidget::setStack(const QStringList &values)
{
    if (m_stack != values) {
        m_stack = values;
        m_scrolled = 0;
    }
    update();
}

QStringList LcdWidget::rows() const
{
    QStringList rows;
    for (const QString &value : m_stack)
        rows.prepend(m_display.stackText(value));
    while (rows.size() < kVisibleRows - 1)
        rows.prepend(QString());
    rows.append(m_display.text());
    return rows;
}

void LcdWidget::blink()
{
    m_blink.start();
    repaint();
}

void LcdWidget::contextMenuEvent(QContextMenuEvent *event)
{
    emit contextMenuRequested(event->globalPos());
}

void LcdWidget::wheelEvent(QWheelEvent *event)
{
    const int hidden = (rows().size() - kVisibleRows) * kRowHeight;
    if (!m_rpn || hidden <= 0) {
        event->ignore();
        return;
    }
    const qreal by = event->pixelDelta().isNull() ? event->angleDelta().y() / 120.0 * kRowHeight : event->pixelDelta().y();
    m_scrolled = qBound<qreal>(0, m_scrolled + by, hidden);
    update();
}

void LcdWidget::drawStack(QPainter &p) const
{
    const int tableHeight = kVisibleRows * kRowHeight;
    const QRectF frame(10, height() - kStackBottom - tableHeight - 2, width() - 20, tableHeight + 2);
    const QRectF table = frame.adjusted(1, 1, -1, -1);
    p.fillRect(frame, QColor(190, 190, 190));
    p.fillRect(QRectF(frame.left(), frame.top(), frame.width(), 1), QColor(142, 142, 142));
    p.fillRect(table, kPaper);

    p.save();
    p.setClipRect(table);
    const QStringList texts = rows();
    qreal y = table.bottom() - texts.size() * kRowHeight + m_scrolled;
    for (int i = 0; i < texts.size(); ++i, y += kRowHeight) {
        p.fillRect(QRectF(table.left(), y + kRowHeight - 1, table.width(), 1), QColor(0, 0, 0, 50));
        p.setPen(Qt::black);
        drawLabel(p, QRectF(table.left() + 1.5, y + 1, table.width() - 3, kRowHeight - 2), 14, Qt::AlignRight, texts[i]);
    }
    p.restore();
}

void LcdWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    drawBackground(p, QRectF(rect()).adjusted(3, 3, -3, -3));

    // The labels were laid out in a box of this width. They keep their
    // distance to the left or to the right edge.
    const qreal wider = width() - 205;
    const auto frame = [this](qreal x, qreal bottom, qreal w, qreal h) {
        return QRectF(x, height() - bottom - h, w, h);
    };
    p.setPen(Qt::black);
    if (!m_rpn && !m_blink.isActive())
        drawLabel(p, frame(10, 32, 165 + wider, 18), 14, Qt::AlignRight, m_display.text());
    drawLabel(p, frame(10, 9, 35 + wider, 18), 14, Qt::AlignLeft, m_display.leftText());
    drawLabel(p, frame(9, 8, 37, 15), 11, Qt::AlignLeft, m_angle);
    if (m_display.memoryVisible())
        drawLabel(p, frame(33, 8, 30, 15), 11, Qt::AlignHCenter, QStringLiteral("M"));
    if (m_rpn)
        drawLabel(p, frame(62, 8, 28, 15), 11, Qt::AlignLeft, QStringLiteral("RPN"));
    if (m_display.parenthesisVisible())
        drawLabel(p, frame(82, 8, 28 + wider, 15), 11, Qt::AlignRight, QStringLiteral("( )"));
    drawLabel(p, frame(109 + wider, 8, 30, 15), 11, Qt::AlignLeft, m_display.operandText());
    if (m_base) {
        const QString base = m_display.mode() == CalcDisplay::Mode::Hex   ? tr("Hex")
                             : m_display.mode() == CalcDisplay::Mode::Oct ? tr("Oct")
                                                                          : tr("Dec");
        drawLabel(p, frame(144 + wider, 8, 43, 15), 11, Qt::AlignRight, base);
    }
    if (m_rpn) {
        if (m_stackOpacity.state() == QAbstractAnimation::Running)
            p.setOpacity(m_stackOpacity.currentValue().toReal());
        drawStack(p);
    }
}
