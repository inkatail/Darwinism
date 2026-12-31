#include "nib-controls.hpp"

#include <QPainter>

#include "settings-toolbar.hpp"

Words::Words(const QString& text, int baseline, int line_height, QWidget* parent)
    : QLabel(text, parent), baseline(baseline), line_height(line_height)
{}

void Words::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setPen(palette().color(foregroundRole()));
    qreal line_top = baseline;
    for (const QString& line : text().split(QLatin1Char('\n')))
    {
        const qreal left = alignment() & Qt::AlignRight ? width() - QFontMetricsF(font()).horizontalAdvance(line) : 0;
        painter.drawText(QPointF(left, line_top), line);
        line_top += line_height;
    }
}

HelpButton::HelpButton(const QString& directory, const QVariantMap& looks, QWidget* parent)
    : Marked<QAbstractButton>(parent)
{
    const auto path = [&](const char* key) {
        const QString named = looks.value(QLatin1String(key)).toString();
        return named.isEmpty() ? QString() : directory + QLatin1Char('/') + named;
    };
    normal = path("help_button");
    pressed = path("help_button_pressed");
    inactive = path("help_button_inactive");
    setFocusPolicy(Qt::TabFocus);
}

void HelpButton::paintEvent(QPaintEvent*)
{
    const QString& wanted = isDown() ? pressed : (isActiveWindow() ? normal : inactive);
    QPixmap drawn = settings_toolbar::picture(wanted, devicePixelRatioF());
    if (drawn.isNull())
    {
        drawn = settings_toolbar::picture(normal, devicePixelRatioF());
    }
    QPainter painter(this);
    const QRectF circle(2.5, 2.5, 20, 20);
    if (!drawn.isNull())
    {
        painter.drawPixmap(QPointF(2, 1.5), drawn);
        paintMark(painter, circle, 10);
        return;
    }
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(palette().color(QPalette::Mid));
    painter.setBrush(palette().color(isDown() ? QPalette::Midlight : QPalette::Button));
    painter.drawEllipse(circle);
    QFont bold = font();
    bold.setBold(true);
    painter.setFont(bold);
    painter.setPen(palette().color(QPalette::ButtonText));
    painter.drawText(circle, Qt::AlignCenter, QStringLiteral("?"));
    paintMark(painter, circle, 10);
}
