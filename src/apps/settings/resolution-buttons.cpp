#include "resolution-buttons.hpp"

#include <QEvent>
#include <QFontMetricsF>
#include <QPainter>
#include <QTimer>

#include "choices.hpp"
#include "pane-parts.hpp"

// The group's frames, in points from its upper left corner.
static const QSize group_size(386, 129);
static const QRect box_frame(28, 7, 330, 94);
static const QRect larger_text_frame(37, 77, 75, 17);
static const QRect more_space_frame(276, 77, 73, 17);
static const QRect line_frame(112, 85, 172, 1);
static const QRect warning_frame(31, 100, 330, 17);
static const int first_button_left_px = 42;
static const int button_step_px = 63;
static const int button_top_px = 21;
static const int button_size_px = 50;
// The baseline of 11 point words in their frame, and their room at its sides.
static const int word_baseline_px = 11;
static const int word_inset_px = 2;
// How much of a picture shows if its button is disabled.
static const qreal disabled_opacity = 0.333;
// How long a size is still shown after the pointer left its button.
static const int pointer_left_ms = 330;

ResolutionButton::ResolutionButton(
    const QString& picture, const QString& selected, const QString& hover, QWidget* parent)
    : QAbstractButton(parent), picture(picture), selected(selected), hover(hover)
{
    setCheckable(true);
    setFocusPolicy(Qt::TabFocus);
    setAttribute(Qt::WA_Hover);
}

void ResolutionButton::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    const auto draw = [&](const QString& path) {
        painter.drawPixmap(rect(), settings_toolbar::picture(path, devicePixelRatioF()));
    };
    if (isEnabled())
    {
        if (isChecked())
        {
            draw(selected);
        }
        else if (underMouse() || hasFocus())
        {
            draw(hover);
        }
    }
    painter.setOpacity(isEnabled() ? 1.0 : disabled_opacity);
    draw(picture);
}

ResolutionButtons::ResolutionButtons(const Choices& choices, const QVariantMap& words, QWidget* parent)
    : QWidget(parent), directory(choices.themeDirectory())
{
    setFixedSize(group_size);
    setFont(scaled_font(font(), small_words_scale));
    larger_text = words.value(QStringLiteral("display_larger"), QStringLiteral("Larger Text")).toString();
    more_space = words.value(QStringLiteral("display_smaller"), QStringLiteral("More Space")).toString();
    warning_text = words
                       .value(QStringLiteral("display_scaled_note"),
                           QStringLiteral("Using a scaled resolution may affect performance."))
                       .toString();

    left_later = new QTimer(this);
    left_later->setSingleShot(true);
    left_later->setInterval(pointer_left_ms);
    connect(left_later, &QTimer::timeout, this, [this]() { emit pointedAt(-1); });

    const QVariantMap settings = choices.themeTable(QStringLiteral("settings"));
    const QVariantMap looks = settings.value(QStringLiteral("display")).toMap();
    box = settings_toolbar::fill_from(
        settings.value(QStringLiteral("notifications")).toMap().value(QStringLiteral("detail_box")));
    const auto path = [&](const QVariant& relative) {
        return relative.toString().isEmpty() ? QString() : directory + QLatin1Char('/') + relative.toString();
    };
    line = path(looks.value(QStringLiteral("resolution_line_right")));
    // The theme names them from the most space to the largest text.
    const QStringList pictures = looks.value(QStringLiteral("resolution_pictures")).toStringList();
    for (const QString& picture : pictures)
    {
        if (settings_toolbar::picture(path(picture), 1).isNull())
        {
            return;
        }
    }
    for (qsizetype index = 0; index < pictures.size(); index++)
    {
        auto* button = new ResolutionButton(path(pictures[pictures.size() - 1 - index]),
            path(looks.value(QStringLiteral("resolution_selected"))),
            path(looks.value(QStringLiteral("resolution_hover"))), this);
        button->setGeometry(
            first_button_left_px + int(index) * button_step_px, button_top_px, button_size_px, button_size_px);
        button->installEventFilter(this);
        connect(button, &QAbstractButton::clicked, this, [this, index]() {
            setChosen(int(index));
            emit picked(int(index));
        });
        buttons.append(button);
    }
}

void ResolutionButtons::setChosen(int index)
{
    chosen_index = index;
    for (int one = 0; one < buttons.size(); one++)
    {
        buttons[one]->setChecked(one == index);
    }
}

void ResolutionButtons::setWarning(bool shown)
{
    warning = shown;
    update();
}

bool ResolutionButtons::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::Enter)
    {
        left_later->stop();
        emit pointedAt(int(buttons.indexOf(static_cast<ResolutionButton*>(watched))));
    }
    else if (event->type() == QEvent::Leave)
    {
        left_later->start();
    }
    return QWidget::eventFilter(watched, event);
}

void ResolutionButtons::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    settings_toolbar::paint_fill(painter, box_frame, box, directory);
    if (!line.isEmpty())
    {
        painter.drawPixmap(line_frame, settings_toolbar::picture(line, devicePixelRatioF()));
    }
    const auto write = [&](const QString& text, const QRect& frame, Qt::Alignment side) {
        const qreal width = QFontMetricsF(font()).horizontalAdvance(text);
        const qreal left = side == Qt::AlignLeft ? frame.x() + word_inset_px : frame.x() + (frame.width() - width) / 2;
        painter.drawText(QPointF(left, frame.y() + word_baseline_px), text);
    };
    painter.setPen(palette().color(QPalette::Active, QPalette::WindowText));
    write(larger_text, larger_text_frame, Qt::AlignLeft);
    write(more_space, more_space_frame, Qt::AlignHCenter);
    if (warning)
    {
        painter.setPen(palette().color(QPalette::Disabled, QPalette::WindowText));
        write(warning_text, warning_frame, Qt::AlignHCenter);
    }
}
