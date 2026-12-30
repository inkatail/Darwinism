#include "LargeType.h"

#include "AquaTheme.h"
#include "CompositorPlace.h"

#include <QEvent>
#include <QGraphicsDropShadowEffect>
#include <QLabel>
#include <QPainter>
#include <QScreen>

#include <cmath>

namespace {
constexpr qreal kSampleSize = 72;
constexpr qreal kMaximumSize = 200;
constexpr int kScreenMargin = 160;
constexpr int kTextInset = 30;
}

LargeType::LargeType(QWidget *parent)
    : QWidget(parent, Qt::Dialog | Qt::FramelessWindowHint)
    , m_label(new QLabel(this))
{
    setAttribute(Qt::WA_TranslucentBackground);
    m_label->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_label->setTextFormat(Qt::PlainText);
    QPalette palette = m_label->palette();
    palette.setColor(QPalette::WindowText, Qt::white);
    m_label->setPalette(palette);
    auto *shadow = new QGraphicsDropShadowEffect(m_label);
    shadow->setOffset(5.25, 4.9);
    shadow->setBlurRadius(6.875);
    shadow->setColor(QColor::fromRgbF(0, 0, 0, 0.68f));
    m_label->setGraphicsEffect(shadow);
}

qreal LargeType::fontSizeFor(qreal textWidth, qreal screenWidth)
{
    return textWidth <= 0 ? kMaximumSize : qMin(kMaximumSize, (screenWidth - kScreenMargin) * kSampleSize / textWidth);
}

void LargeType::showText(const QString &text)
{
    const QRect available = (parentWidget() ? parentWidget()->screen() : screen())->availableGeometry();
    const qreal sample = QFontMetricsF(Aqua::Theme::font(kSampleSize, true)).horizontalAdvance(text);
    const QFont font = Aqua::Theme::font(fontSizeFor(sample, available.width()), true);
    const QFontMetricsF metrics(font);
    const QSize size(int(std::ceil(metrics.horizontalAdvance(text))) + 2 * kTextInset, int(std::ceil(metrics.height())));
    m_label->setFont(font);
    m_label->setText(text);
    m_label->setGeometry(kTextInset, 0, size.width() - kTextInset, size.height());
    setFixedSize(size);
    // The original centres the window on the screen's visible frame; Wayland
    // ignores move(), so the compositor puts it there through its IPC.
    const QRectF frame = largeTypeFrameCenteredOn(QRectF(available), QSizeF(size));
    move(frame.topLeft().toPoint());
    show();
    raise();
    activateWindow();
    placeLargeTypeCentered(this, frame);
}

void LargeType::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor::fromRgbF(0, 0, 0, 0.64f));
    p.drawRoundedRect(rect(), 20, 20);
}

void LargeType::keyPressEvent(QKeyEvent *)
{
    hide();
}

void LargeType::mousePressEvent(QMouseEvent *)
{
    hide();
}

void LargeType::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::ActivationChange && isVisible() && !isActiveWindow())
        hide();
    QWidget::changeEvent(event);
}
