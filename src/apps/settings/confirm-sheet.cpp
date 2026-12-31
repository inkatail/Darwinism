#include "confirm-sheet.hpp"

#include <QCoreApplication>
#include <QEventLoop>
#include <QFontMetricsF>
#include <QIcon>
#include <QKeyEvent>
#include <QLabel>
#include <QMainWindow>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QTextLayout>
#include <QTimer>
#include <QToolBar>
#include <QVariantAnimation>
#include <QtMath>

#include <cmath>
#include <vector>

#include "choices.hpp"
#include "compositor-call.hpp"
#include "pane-parts.hpp"

// How long a new mode is shown before it is undone, unless kept. OS X counts
// the same 15 seconds (Display.monitorPanel's _confirmationSecs).
static const int keep_seconds = 15;
// From one picture of a pulsing button to the next.
static const int pulse_step_ms = 33;

int confirmSheetSlideMs(int height)
{
    return qMin(350, qRound(181.0 * std::log(height / 100.0 + 1.0) / 750.0 * 1000.0));
}

int alertButtonWidth(int title_width)
{
    // sizeToFit's room around a title; AppKit then adds 9 and rounds up to 6.
    const int fitted = title_width + 30;
    const int visible = (fitted + 9 + 5) / 6 * 6;
    return visible >= 79 ? visible + 12 : 91;
}

static QList<QColor> colorsFrom(const QVariant& value)
{
    QList<QColor> colors;
    if (value.typeId() == QMetaType::QVariantList)
    {
        for (const QVariant& one : value.toList())
        {
            colors.append(settings_toolbar::read_color(one));
        }
    }
    else if (value.isValid())
    {
        colors.append(settings_toolbar::read_color(value));
    }
    return colors;
}

ConfirmSheetLooks confirmSheetLooks(const Choices& choices)
{
    ConfirmSheetLooks looks;
    const QVariantMap frame = choices.themeTable(QStringLiteral("window")).value(QStringLiteral("frame")).toMap();
    const QVariantMap dialog = choices.themeTable(QStringLiteral("dialog"));
    const QVariantMap sheet = dialog.value(QStringLiteral("sheet")).toMap();
    const bool described = !sheet.isEmpty();

    looks.background = settings_toolbar::read_color(sheet.value(QStringLiteral("background"),
        choices.themeTable(QStringLiteral("controls")).value(QStringLiteral("window_color"))));
    looks.background_blur = sheet.value(QStringLiteral("background_blur")).toInt();
    looks.top_shadow = colorsFrom(sheet.value(QStringLiteral("top_shadow")));
    if (described)
    {
        looks.bottom_radius = sheet.value(QStringLiteral("corner_radius")).toInt();
        looks.rim = colorsFrom(sheet.value(QStringLiteral("rim")));
    }
    else
    {
        looks.bottom_radius =
            frame.value(QStringLiteral("bottom_corner_radius"), frame.value(QStringLiteral("corner_radius"))).toInt();
        looks.rim = colorsFrom(frame.value(QStringLiteral("rim")));
    }

    const QVariantMap shadow =
        (described ? sheet : choices.themeTable(QStringLiteral("menu"))).value(QStringLiteral("shadow")).toMap();
    looks.shadow_color = settings_toolbar::read_color(shadow.value(QStringLiteral("color")));
    looks.shadow_blur = shadow.value(QStringLiteral("blur")).toInt();
    const QVariantList offset = shadow.value(QStringLiteral("offset")).toList();
    if (offset.size() == 2)
    {
        looks.shadow_offset = QPoint(offset[0].toInt(), offset[1].toInt());
    }

    looks.pictures = choices.themeDirectory();
    looks.button = settings_toolbar::fill_from(dialog.value(QStringLiteral("button")));
    looks.button_pressed = settings_toolbar::fill_from(dialog.value(QStringLiteral("button_pressed")));
    looks.button_default = settings_toolbar::fill_from(dialog.value(QStringLiteral("button_default")));
    looks.button_default_pressed = settings_toolbar::fill_from(dialog.value(QStringLiteral("button_default_pressed")));
    looks.button_default_pulse = settings_toolbar::fill_from(dialog.value(QStringLiteral("button_default_pulse")));
    looks.pulse_ms = qMax(1, dialog.value(QStringLiteral("button_pulse_ms"), looks.pulse_ms).toInt());
    looks.buttons_described = dialog.contains(QStringLiteral("button"));
    looks.button_height = dialog.value(QStringLiteral("button_height")).toInt();
    looks.button_baseline_row = dialog.value(QStringLiteral("button_text_baseline_row")).toInt();
    return looks;
}

// The panel's outline at `outside` points beyond its edge: square at the top,
// where the sheet hangs from the bar, and round at the bottom if the theme
// says so. The top edge is not pushed out.
static QPainterPath sheetPath(const QRectF& box, qreal radius, qreal outside = 0)
{
    const QRectF b = box.adjusted(-outside, 0, outside, outside);
    QPainterPath path;
    if (radius <= 0)
    {
        path.addRect(b);
        return path;
    }
    const qreal r = radius + outside;
    path.moveTo(b.topLeft());
    path.lineTo(b.topRight());
    path.lineTo(b.right(), b.bottom() - r);
    path.quadTo(b.right(), b.bottom(), b.right() - r, b.bottom());
    path.lineTo(b.left() + r, b.bottom());
    path.quadTo(b.left(), b.bottom(), b.left(), b.bottom() - r);
    path.closeSubpath();
    return path;
}

// One pass of a Gaussian blur over every row of `from`, written as columns,
// so that two passes blur both ways.
static QImage blurredAcross(const QImage& from, const std::vector<float>& weights)
{
    const int reach = int(weights.size()) - 1;
    QImage to(from.height(), from.width(), QImage::Format_Alpha8);
    for (int y = 0; y < from.height(); ++y)
    {
        const uchar* line = from.constScanLine(y);
        for (int x = 0; x < from.width(); ++x)
        {
            float sum = weights[0] * line[x];
            for (int i = 1; i <= reach; ++i)
            {
                sum += weights[i] * ((x >= i ? line[x - i] : 0) + (x + i < from.width() ? line[x + i] : 0));
            }
            to.scanLine(x)[y] = uchar(qBound(0, qRound(sum), 255));
        }
    }
    return to;
}

// The shadow of a panel of `size`, with `margin` points around it.
static QImage shadowImage(const QSize& size, int margin, const ConfirmSheetLooks& looks, qreal ratio)
{
    QImage shape((QSizeF(size + QSize(2 * margin, 2 * margin)) * ratio).toSize(), QImage::Format_Alpha8);
    shape.fill(0);
    QPainter shaper(&shape);
    shaper.scale(ratio, ratio);
    shaper.setRenderHint(QPainter::Antialiasing);
    shaper.fillPath(sheetPath(QRectF(QPointF(margin, margin), size), looks.bottom_radius), Qt::black);
    shaper.end();

    const double deviation = looks.shadow_blur / 2.0 * ratio;
    std::vector<float> weights(size_t(std::ceil(deviation * 3)) + 1);
    float total = 0;
    for (size_t i = 0; i < weights.size(); ++i)
    {
        weights[i] = float(std::exp(-double(i * i) / (2 * deviation * deviation)));
        total += (i == 0 ? 1 : 2) * weights[i];
    }
    for (float& weight : weights)
    {
        weight /= total;
    }
    shape = blurredAcross(blurredAcross(shape, weights), weights);

    QImage shadow(shape.size(), QImage::Format_ARGB32_Premultiplied);
    shadow.fill(looks.shadow_color);
    QPainter painter(&shadow);
    painter.setCompositionMode(QPainter::CompositionMode_DestinationIn);
    painter.drawImage(0, 0, shape);
    painter.end();
    shadow.setDevicePixelRatio(ratio);
    return shadow;
}

SheetButton::SheetButton(const QString& text, bool defaultButton, const ConfirmSheetLooks& looks, QWidget* parent)
    : QAbstractButton(parent), looks(looks), default_button(defaultButton)
{
    setText(text);
    setFocusPolicy(Qt::NoFocus);
    const settings_toolbar::Fill& pulse = looks.button_default_pulse;
    if (default_button && (!pulse.image.isEmpty() || !pulse.gradient.isEmpty() || pulse.color.isValid()))
    {
        beat = new QTimer(this);
        beat->setInterval(pulse_step_ms);
        beat->setTimerType(Qt::PreciseTimer);
        connect(beat, &QTimer::timeout, this, [this]() {
            if (pulses())
            {
                update();
            }
        });
        // A pressed button stops, and starts over when it is let go.
        connect(this, &QAbstractButton::released, this, [this]() { beating.start(); });
    }
}

qreal SheetButton::pulseAt(int ms, int period_ms)
{
    return (1 - std::cos(2 * M_PI * (ms % period_ms) / period_ms)) / 2;
}

bool SheetButton::pulses() const
{
    return beat != nullptr && isEnabled() && !isDown() && isActiveWindow();
}

void SheetButton::showEvent(QShowEvent* event)
{
    if (beat != nullptr)
    {
        beating.start();
        beat->start();
    }
    QAbstractButton::showEvent(event);
}

void SheetButton::hideEvent(QHideEvent* event)
{
    if (beat != nullptr)
    {
        beat->stop();
    }
    QAbstractButton::hideEvent(event);
}

void SheetButton::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    const settings_toolbar::Fill& fill = isDown()
                                             ? (default_button ? looks.button_default_pressed : looks.button_pressed)
                                             : (default_button ? looks.button_default : looks.button);
    // A picture lower than the frame stands in its middle, at its own height.
    const int box_height = looks.button_height > 0 ? qMin(looks.button_height, height()) : height();
    const QRect box(0, (height() - box_height) / 2, width(), box_height);
    settings_toolbar::paint_fill(painter, QRectF(box), fill, looks.pictures);
    if (pulses())
    {
        painter.setOpacity(pulseAt(int(beating.elapsed()), looks.pulse_ms));
        settings_toolbar::paint_fill(painter, QRectF(box), looks.button_default_pulse, looks.pictures);
        painter.setOpacity(1);
    }

    painter.setPen(palette().color(QPalette::ButtonText));
    const QFontMetricsF metrics(font());
    const qreal x = (width() - metrics.horizontalAdvance(text())) / 2.0;
    // The theme names the row of the button's box the label stands on,
    // counting from 1, so the baseline is that row's lower edge; without it the label is centered in the box.
    const qreal baseline = looks.button_baseline_row > 0 ? box.top() + looks.button_baseline_row
                                                         : (height() + metrics.ascent() - metrics.descent()) / 2.0;
    painter.drawText(QPointF(x, baseline), text());
}

static const int text_inset = 2;

SheetText::SheetText(const QString& text, const QFont& font, int line_height, QWidget* parent)
    : QWidget(parent), shown(text), line_height(line_height)
{
    setFont(font);
    setAttribute(Qt::WA_TransparentForMouseEvents);
}

void SheetText::setText(const QString& text)
{
    shown = text;
    update();
}

int SheetText::heightForWidth(int width) const
{
    return layOut(width, nullptr) * line_height;
}

int SheetText::layOut(int width, QPainter* painter) const
{
    // What a line has to spare is above its letters.
    const int baseline = line_height - qCeil(QFontMetricsF(font()).descent());
    int lines = 0;
    for (const QString& paragraph : shown.split(QLatin1Char('\n')))
    {
        QTextLayout layout(paragraph, font());
        layout.beginLayout();
        for (QTextLine line = layout.createLine(); line.isValid(); line = layout.createLine())
        {
            line.setLineWidth(width - 2 * text_inset);
            line.setPosition(QPointF(text_inset, lines * line_height + baseline - line.ascent()));
            ++lines;
        }
        layout.endLayout();
        if (painter != nullptr)
        {
            layout.draw(painter, QPointF());
        }
    }
    return lines;
}

void SheetText::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setPen(palette().color(QPalette::WindowText));
    layOut(width(), &painter);
}

SheetOverlay::SheetOverlay(QWidget* host, const ConfirmSheetLooks& looks) : QWidget(host), looks(looks)
{
    setFocusPolicy(Qt::StrongFocus);
    host->installEventFilter(this);
    stage = new QWidget(this);
    panel = new QWidget(stage);
    place();
}

int SheetOverlay::attachedTop() const
{
    const auto* window = qobject_cast<QMainWindow*>(parentWidget());
    const auto* bar = window != nullptr ? window->findChild<QToolBar*>() : nullptr;
    return bar != nullptr && !bar->isHidden() ? bar->mapTo(window, QPoint(0, bar->height())).y() : 0;
}

void SheetOverlay::place()
{
    setGeometry(parentWidget()->rect());
    const int top = attachedTop();
    stage->setGeometry(0, top, width(), height() - top);
    panel->move((width() - panel->width()) / 2, panel->y());
}

QAbstractButton* SheetOverlay::addButton(const QString& text, bool is_default)
{
    if (looks.buttons_described)
    {
        return new SheetButton(text, is_default, looks, panel);
    }
    auto* stock = new QPushButton(text, panel);
    stock->setFocusPolicy(Qt::NoFocus);
    return stock;
}

void SheetOverlay::takeBackdrop()
{
    // Only a translucent body shows any of it. The page is drawn into a
    // picture, since a widget cannot blur what is under it.
    const auto* window = qobject_cast<QMainWindow*>(parentWidget());
    QWidget* page = window != nullptr ? window->centralWidget() : nullptr;
    if (page == nullptr || looks.background_blur <= 0 || looks.background.alpha() == 255)
    {
        backdrop = QImage();
        return;
    }
    const QPoint corner = page->mapTo(window, QPoint()) - QPoint(0, stage->y());
    QImage content(stage->size(), QImage::Format_RGB32);
    content.fill(palette().color(QPalette::Window));
    QPainter painter(&content);
    page->render(&painter, corner);
    painter.end();
    const QSize coarse = content.size() / looks.background_blur;
    backdrop = coarse.isEmpty() ? QImage()
                                : content.scaled(coarse, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                                      .scaled(content.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
}

void SheetOverlay::slide(int from, int to)
{
    // AppKit's curve is sin²(t π / 2), which is InOutSine.
    QVariantAnimation motion;
    motion.setDuration(confirmSheetSlideMs(panel->height()));
    motion.setEasingCurve(QEasingCurve::InOutSine);
    motion.setStartValue(from);
    motion.setEndValue(to);
    connect(&motion, &QVariantAnimation::valueChanged, this, [this](const QVariant& top) {
        panel->move(panel->x(), top.toInt());
        // The shadow lies outside the panel, so the panel's own move would
        // not repaint it.
        update();
    });
    QEventLoop moving;
    connect(&motion, &QVariantAnimation::finished, &moving, &QEventLoop::quit);
    motion.start();
    moving.exec();
}

void SheetOverlay::setCloseEnabled(bool enabled)
{
    // Without the compositor's answer the button only keeps its colour: the
    // sheet turns the window's closing down itself.
    ask_compositor(QStringLiteral("themed-decoration/set-close-enabled"), qApp, [](const QJsonObject&, const QString&) {
    }, QJsonObject{{QStringLiteral("pid"), QCoreApplication::applicationPid()}, {QStringLiteral("enabled"), enabled}});
}

int SheetOverlay::run()
{
    setCloseEnabled(false);
    place();
    takeBackdrop();
    panel->move(panel->x(), -panel->height());
    show();
    raise();
    setFocus();
    slide(-panel->height(), 0);
    // An answer may have come while it slid down.
    if (!answered)
    {
        QEventLoop loop;
        loop_ = &loop;
        loop.exec();
        loop_ = nullptr;
    }
    slide(0, -panel->height());
    hide();
    setCloseEnabled(true);
    return result_;
}

void SheetOverlay::finish(int result)
{
    if (answered)
    {
        return;
    }
    answered = true;
    result_ = result;
    if (loop_ != nullptr)
    {
        loop_->quit();
    }
}

bool SheetOverlay::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == parentWidget() && isVisible())
    {
        if (event->type() == QEvent::Close)
        {
            // A window with a sheet cannot be closed; its question, and a
            // display mode on trial, would be left behind.
            event->ignore();
            return true;
        }
        if (event->type() == QEvent::Resize)
        {
            place();
            takeBackdrop();
            raise();
        }
    }
    return QWidget::eventFilter(watched, event);
}

void SheetOverlay::keyPressEvent(QKeyEvent* event)
{
    int result = -1;
    if (answerFor(event->key() == Qt::Key_Enter ? int(Qt::Key_Return) : event->key(), result))
    {
        finish(result);
        return;
    }
    QWidget::keyPressEvent(event);
}

void SheetOverlay::paintEvent(QPaintEvent*)
{
    const QRect box = panel->geometry();
    if (box.bottom() < 0)
    {
        return;
    }
    QPainter painter(this);
    painter.setClipRect(stage->geometry());
    painter.translate(stage->pos());
    painter.setRenderHint(QPainter::Antialiasing);
    const QPainterPath body = sheetPath(box, looks.bottom_radius);

    if (looks.shadow_blur > 0 && looks.shadow_color.isValid())
    {
        const int margin = 2 * looks.shadow_blur;
        if (shadow.isNull() || shadow.devicePixelRatio() != devicePixelRatioF())
        {
            shadow = shadowImage(panel->size(), margin, looks, devicePixelRatioF());
        }
        // Only around the sheet: under it, a translucent body would show it.
        QPainterPath around;
        around.addRect(QRectF(stage->rect()));
        painter.save();
        painter.setClipPath(around.subtracted(body), Qt::IntersectClip);
        painter.drawImage(box.topLeft() - QPoint(margin, margin) + looks.shadow_offset, shadow);
        painter.restore();
    }

    if (!looks.rim.isEmpty())
    {
        const qreal r = looks.bottom_radius;
        QPen pen(looks.rim[looks.rim.size() >= 3 ? 1 : 0], 1.0, Qt::SolidLine, Qt::FlatCap);
        painter.setPen(pen);
        const QRectF b(box);
        painter.drawLine(QPointF(b.left() - 0.5, b.top()), QPointF(b.left() - 0.5, b.bottom() - r));
        painter.drawLine(QPointF(b.right() + 0.5, b.top()), QPointF(b.right() + 0.5, b.bottom() - r));
        pen.setColor(looks.rim.back());
        QPainterPath below;
        below.moveTo(b.left() - 0.5, b.bottom() - r);
        below.quadTo(b.left() - 0.5, b.bottom() + 0.5, b.left() + r, b.bottom() + 0.5);
        below.lineTo(b.right() - r, b.bottom() + 0.5);
        below.quadTo(b.right() + 0.5, b.bottom() + 0.5, b.right() + 0.5, b.bottom() - r);
        painter.strokePath(below, pen);
    }

    QColor background = looks.background.isValid() ? looks.background : palette().color(QPalette::Window);
    if (!backdrop.isNull())
    {
        painter.save();
        painter.setClipPath(body, Qt::IntersectClip);
        painter.drawImage(0, 0, backdrop);
        painter.restore();
    }
    else
    {
        // Sharp text behind the sheet's own would only disturb.
        background.setAlpha(255);
    }
    painter.fillPath(body, background);

    for (int row = 0; row < looks.top_shadow.size(); ++row)
    {
        // It belongs to the bar, so it stays while the sheet slides under it.
        painter.fillRect(QRect(box.left(), row, box.width(), 1).intersected(box), looks.top_shadow[row]);
    }
}

// ConfirmationPanel.nib: 390x158, its fields at the nib's places.
ConfirmSheet::ConfirmSheet(QWidget* host, const QVariantMap& words, const ConfirmSheetLooks& looks)
    : SheetOverlay(host, looks), words(words), seconds_left(keep_seconds)
{
    panel->resize(390, 158);

    QFont bold = font();
    bold.setBold(true);
    const QFont small = scaled_font(font(), 10.0 / 13.0);
    auto* title = new SheetText(word("display_confirm_title", "Confirm new display setting"), bold, 17, panel);
    // As wide as the panel lets it be: the nib's 195 are for the English words.
    title->setGeometry(18, 20, 354, 17);
    auto* body = new SheetText(
        word("display_confirm_body", "Click Confirm to use the new display setting.  Click Revert to revert to "
                                     "the previous display setting."),
        small, 13, panel);
    body->setGeometry(18, 45, 354, 26);
    countdown = new SheetText(QString(), small, 13, panel);
    countdown->setGeometry(18, 78, 354, 17);

    // Revert has the Return key in the nib, so it is the default button.
    QAbstractButton* revert = addButton(word("display_revert_button", "Revert"), true);
    QAbstractButton* confirm = addButton(word("display_confirm_button", "Confirm"), false);
    revert->setGeometry(192, 113, 92, 32);
    confirm->setGeometry(284, 113, 92, 32);
    connect(revert, &QAbstractButton::clicked, this, [this]() { finish(0); });
    connect(confirm, &QAbstractButton::clicked, this, [this]() { finish(1); });

    showCountdown();
    tick = new QTimer(this);
    tick->setInterval(1000);
    connect(tick, &QTimer::timeout, this, [this]() {
        if (--seconds_left < 1)
        {
            tick->stop();
            finish(0);
            return;
        }
        showCountdown();
    });
}

bool ConfirmSheet::exec()
{
    tick->start();
    const bool kept = run() == 1;
    tick->stop();
    return kept;
}

bool ConfirmSheet::answerFor(int key, int& result) const
{
    // Both revert: a screen that shows nothing leaves no choice but undoing it.
    result = 0;
    return key == Qt::Key_Return || key == Qt::Key_Escape;
}

QString ConfirmSheet::word(const char* key, const char* fallback) const
{
    return words.value(QLatin1String(key), QString::fromUtf8(fallback)).toString();
}

void ConfirmSheet::showCountdown()
{
    const char* key = seconds_left < 2 ? "display_countdown_one" : "display_countdown";
    const QString format = word(
        key, seconds_left < 2 ? "Will automatically revert in %1 second." : "Will automatically revert in %1 seconds.");
    countdown->setText(format.arg(seconds_left));
}

// NSAlertPanel.nib's distances, which NSAlert turns into its layout's rules
// (buildAlertStyle:title:formattedMsg:first:second:third:oldStyle:).
static const int alert_width = 420;  // at least; longer texts wrap and make it higher
static const int alert_height = 131; // at least
static const int alert_icon_left = 24;
static const int alert_top = 16; // of the icon and of the question
static const int alert_icon_size = 64;
static const int alert_text_left = 104;
static const int alert_text_right = 26;
static const int alert_text_gap = 8;
static const int alert_above_buttons = 6; // at least, from the texts and from the icon
static const int alert_button_right = 14;
static const int alert_button_below = 11;
static const int alert_button_gap = 2;
static const int alert_button_room = 34; // the height of a button's frame
static const int alert_button_height = 32;

AlertSheet::AlertSheet(QWidget* host, const ConfirmSheetLooks& looks, const QString& title, const QString& message,
    const QList<QPair<QString, bool>>& buttons, const QPixmap& icon)
    : SheetOverlay(host, looks), button_count(int(buttons.size()))
{
    QFont bold = font();
    bold.setBold(true);
    auto* question = new SheetText(title, bold, 17, panel);
    auto* note = new SheetText(message, scaled_font(font(), 11.0 / 13.0), 14, panel);

    QList<QAbstractButton*> made;
    int buttons_width = 0;
    const QFontMetrics metrics(font());
    for (int i = 0; i < buttons.size(); ++i)
    {
        QAbstractButton* button = addButton(buttons[i].first, buttons[i].second);
        button->setFixedSize(alertButtonWidth(metrics.horizontalAdvance(buttons[i].first)), alert_button_height);
        connect(button, &QAbstractButton::clicked, this, [this, i]() { finish(i); });
        buttons_width += button->width() + (i > 0 ? alert_button_gap : 0);
        if (buttons[i].second)
        {
            default_index = i;
        }
        made.append(button);
    }

    const int width = qMax(alert_width, buttons_width + 2 * alert_button_right);
    const int text_width = width - alert_text_left - alert_text_right;
    question->setGeometry(alert_text_left, alert_top, text_width, question->heightForWidth(text_width));
    note->setGeometry(alert_text_left, question->geometry().bottom() + 1 + alert_text_gap, text_width,
        message.isEmpty() ? 0 : note->heightForWidth(text_width));

    const int content_bottom = qMax(alert_top + alert_icon_size, note->y() + note->height());
    const int height =
        qMax(alert_height, content_bottom + alert_above_buttons + alert_button_room + alert_button_below);
    panel->resize(width, height);

    if (!icon.isNull())
    {
        auto* picture = new QLabel(panel);
        picture->setScaledContents(true);
        picture->setPixmap(icon);
        picture->setGeometry(alert_icon_left, alert_top, alert_icon_size, alert_icon_size);
    }

    int right = width - alert_button_right;
    // The theme's pictures of a button leave out the frame's last rows.
    const int button_top =
        height - alert_button_below - alert_button_room + (alert_button_room - alert_button_height) / 2;
    for (auto button = made.crbegin(); button != made.crend(); ++button)
    {
        (*button)->move(right - (*button)->width(), button_top);
        right -= (*button)->width() + alert_button_gap;
    }
}

int AlertSheet::exec()
{
    return run();
}

bool AlertSheet::answerFor(int key, int& result) const
{
    if (key == Qt::Key_Return)
    {
        result = default_index;
        return true;
    }
    // Escape is Cancel's; an alert with only OK has none.
    result = -1;
    return key == Qt::Key_Escape && button_count > 1;
}

static QString sheetWord(const Choices& choices, const char* key, const char* fallback)
{
    return choices.configTable(QStringLiteral("settings"))
        .value(QStringLiteral("words"))
        .toMap()
        .value(QLatin1String(key), QString::fromUtf8(fallback))
        .toString();
}

static int alertOn(QWidget* pane, const Choices& choices, const QString& title, const QString& note,
    const QList<QPair<QString, bool>>& buttons)
{
    const QPixmap icon = QIcon::fromTheme(QStringLiteral("preferences-system")).pixmap(64, 64);
    auto* sheet = new AlertSheet(pane->window(), confirmSheetLooks(choices), title, note, buttons, icon);
    const int answer = sheet->exec();
    sheet->deleteLater();
    return answer;
}

bool askOnSheet(QWidget* pane, const Choices& choices, const QString& question, const QString& note, const QString& yes,
    bool cancel_is_default)
{
    // The default button is the one at the right.
    const QPair<QString, bool> cancel(sheetWord(choices, "display_cancel_button", "Cancel"), cancel_is_default);
    const QPair<QString, bool> go(yes, !cancel_is_default);
    return cancel_is_default ? alertOn(pane, choices, question, note, {go, cancel}) == 0
                             : alertOn(pane, choices, question, note, {cancel, go}) == 1;
}

void tellOnSheet(QWidget* pane, const Choices& choices, const QString& title, const QString& note)
{
    alertOn(pane, choices, title, note, {{sheetWord(choices, "display_ok_button", "OK"), true}});
}

void tellNotSaved(QWidget* pane, const Choices& choices, const QString& problem)
{
    tellOnSheet(pane, choices, sheetWord(choices, "not_saved", "Your change couldn’t be saved."), problem);
}
