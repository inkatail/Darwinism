// The confirmation sheet of ConfirmationPanel.nib, hosted inside the window
// it belongs to. AppKit presents the document-modal panel (style mask 65:
// titled | doc-modal) as a sheet attached under the parent's title bar, with
// no title bar and no traffic lights of its own. Qt has no sheets and the
// compositor draws no attached panels, so the sheet is an overlay over the
// window's whole content — exactly the room below the title bar — with the
// 390x158 panel centered at its top, its fields at the nib's places. One
// detail stays out of reach without compositor-level sheet support: the
// parent window keeps its active title bar while the sheet is up.

#include "confirm-sheet.hpp"

#include <QEventLoop>
#include <QFontMetrics>
#include <QKeyEvent>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QTimer>
#include <QVariantAnimation>

#include <cmath>

#include "choices.hpp"
#include "pane-parts.hpp"

// How long a new mode is shown before it is undone, unless kept. OS X counts
// the same 15 seconds (Display.monitorPanel's _confirmationSecs).
static const int keep_seconds = 15;

int confirmSheetSlideMs(int height)
{
    // AppKit's animationResizeTime: with d the sheet's height, min(0.35,
    // 181 ln(d/100 + 1) / 750) s — docs/re/APPKIT_FACTS.md, "Animation of
    // windows and sheets", whose examples this reproduces (100 pt 167 ms,
    // 200 pt 265 ms, 327 pt the 350 ms cap).
    return qMin(350, qRound(181.0 * std::log(height / 100.0 + 1.0) / 750.0 * 1000.0));
}

ConfirmSheetLooks confirmSheetLooks(const Choices& choices)
{
    ConfirmSheetLooks looks;
    const QVariantMap controls = choices.themeTable(QStringLiteral("controls"));
    looks.background = settings_toolbar::read_color(controls.value(QStringLiteral("window_color")));

    const QVariantMap frame =
        choices.themeTable(QStringLiteral("window")).value(QStringLiteral("frame")).toMap();
    looks.bottom_radius = frame
                              .value(QStringLiteral("bottom_corner_radius"),
                                     frame.value(QStringLiteral("corner_radius")))
                              .toInt();
    const QVariant rim = frame.value(QStringLiteral("rim"));
    if (rim.typeId() == QMetaType::QVariantList)
    {
        for (const QVariant& line : rim.toList())
        {
            looks.rim.append(settings_toolbar::read_color(line));
        }
    }
    else if (rim.isValid())
    {
        looks.rim.append(settings_toolbar::read_color(rim));
    }

    const QVariantMap dialog = choices.themeTable(QStringLiteral("dialog"));
    looks.pictures = choices.themeDirectory();
    looks.button = settings_toolbar::fill_from(dialog.value(QStringLiteral("button")));
    looks.button_pressed = settings_toolbar::fill_from(dialog.value(QStringLiteral("button_pressed")));
    looks.button_default = settings_toolbar::fill_from(dialog.value(QStringLiteral("button_default")));
    looks.button_default_pressed =
        settings_toolbar::fill_from(dialog.value(QStringLiteral("button_default_pressed")));
    looks.buttons_described = dialog.contains(QStringLiteral("button"));
    looks.button_baseline_row = dialog.value(QStringLiteral("button_text_baseline_row")).toInt();

    // The shadow on the content under the sheet: no sheet shadow was
    // measured, so the menu's — the closest contract an attached overlay
    // has — is reused ([INFERRED], RE_SPEC_DisplaysPane.md §7).
    const QVariantMap shadow =
        choices.themeTable(QStringLiteral("menu")).value(QStringLiteral("shadow")).toMap();
    looks.shadow_color = settings_toolbar::read_color(shadow.value(QStringLiteral("color")));
    looks.shadow_blur = shadow.value(QStringLiteral("blur")).toInt();
    const QVariantList offset = shadow.value(QStringLiteral("offset")).toList();
    if (offset.size() == 2)
    {
        looks.shadow_offset = QPoint(offset[0].toInt(), offset[1].toInt());
    }
    return looks;
}

// The panel's outline at `outside` pixels beyond its edge: square top
// corners (the sheet hangs from the title bar there), rounded bottom ones.
// The top edge is not pushed out, so a ring between two of these has no line
// along the top.
static QPainterPath sheetPath(const QRectF& box, qreal radius, qreal outside = 0)
{
    const QRectF b = box.adjusted(-outside, 0, outside, outside);
    const qreal r = radius + outside;
    QPainterPath path;
    if (r <= 0)
    {
        path.addRect(b);
        return path;
    }
    path.moveTo(b.left(), b.top());
    path.lineTo(b.right(), b.top());
    path.lineTo(b.right(), b.bottom() - r);
    path.quadTo(b.right(), b.bottom(), b.right() - r, b.bottom());
    path.lineTo(b.left() + r, b.bottom());
    path.quadTo(b.left(), b.bottom(), b.left(), b.bottom() - r);
    path.closeSubpath();
    return path;
}

SheetButton::SheetButton(const QString& text, bool defaultButton, const ConfirmSheetLooks& looks,
                         QWidget* parent)
    : QAbstractButton(parent), looks(looks), default_button(defaultButton)
{
    setText(text);
    setFocusPolicy(Qt::NoFocus);
}

void SheetButton::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    const settings_toolbar::Fill& fill = isDown()
        ? (default_button ? looks.button_default_pressed : looks.button_pressed)
        : (default_button ? looks.button_default : looks.button);
    settings_toolbar::paint_fill(painter, QRectF(rect()), fill, looks.pictures);

    painter.setPen(palette().color(QPalette::ButtonText));
    const QFontMetrics metrics(font());
    const qreal x = (width() - metrics.horizontalAdvance(text())) / 2.0;
    // The theme names the row of the button's box the label's baseline sits
    // on, counting from 1; without it the label is centered in the box.
    const qreal baseline = looks.button_baseline_row > 0
        ? looks.button_baseline_row - 1
        : (height() + metrics.ascent() - metrics.descent()) / 2.0;
    painter.drawText(QPointF(x, baseline), text());
}

ConfirmSheet::ConfirmSheet(QWidget* host, const QVariantMap& words, const ConfirmSheetLooks& looks)
    : QWidget(host), looks(looks), words(words), seconds_left(keep_seconds)
{
    setGeometry(host->rect());
    setFocusPolicy(Qt::StrongFocus);
    host->installEventFilter(this);

    // The panel itself paints nothing: the overlay draws its body, rim and
    // shadow, and the panel only holds the fields.
    panel = new QWidget(this);
    panel->setGeometry(0, 0, 390, 158);

    auto* title = new QLabel(word("display_confirm_title", "Confirm new display setting"), panel);
    QFont bold = title->font();
    bold.setBold(true); // the nib's .LucidaGrandeUI-Bold 13 pt; the family's own Bold face
    title->setFont(bold);
    title->setGeometry(18, 20, 195, 17);

    auto* body = new QLabel(
        word("display_confirm_body", "Click Confirm to use the new display setting.  Click Revert to revert to "
                                     "the previous display setting."),
        panel);
    body->setWordWrap(true);
    body->setFont(scaled_font(body->font(), 10.0 / 13.0));
    // The nib's field is 354 wide but wraps its text at 350.
    body->setGeometry(18, 45, 350, 26);

    countdown = new QLabel(panel);
    countdown->setFont(scaled_font(countdown->font(), 10.0 / 13.0));
    countdown->setGeometry(18, 78, 354, 17);

    // ConfirmationPanel.nib puts Revert at {{192,13},{92,32}} and Confirm
    // at {{284,13},{92,32}} (bottom-left origin): two adjacent 92x32
    // buttons, Revert on the left, 14 px from the right edge. Revert carries
    // the Return key equivalent, so it is the default button and takes the
    // theme's default fills; a theme without [dialog] button fills keeps the
    // toolkit's own buttons.
    QAbstractButton* revert;
    QAbstractButton* confirm;
    if (looks.buttons_described)
    {
        revert = new SheetButton(word("display_revert_button", "Revert"), true, looks, panel);
        confirm = new SheetButton(word("display_confirm_button", "Confirm"), false, looks, panel);
    }
    else
    {
        auto* stockRevert = new QPushButton(word("display_revert_button", "Revert"), panel);
        auto* stockConfirm = new QPushButton(word("display_confirm_button", "Confirm"), panel);
        stockRevert->setFocusPolicy(Qt::NoFocus);
        stockConfirm->setFocusPolicy(Qt::NoFocus);
        revert = stockRevert;
        confirm = stockConfirm;
    }
    revert->setGeometry(192, 113, 92, 32);
    confirm->setGeometry(284, 113, 92, 32);
    connect(revert, &QAbstractButton::clicked, this, [this]() { finish(false); });
    connect(confirm, &QAbstractButton::clicked, this, [this]() { finish(true); });

    showCountdown();
    tick = new QTimer(this);
    tick->setInterval(1000);
    connect(tick, &QTimer::timeout, this, [this]() {
        if (--seconds_left < 1)
        {
            finish(false);
            return;
        }
        showCountdown();
    });
}

bool ConfirmSheet::exec()
{
    panel->move((width() - panel->width()) / 2, -panel->height());
    show();
    raise();
    setFocus();
    tick->start();
    // The slide down from under the title bar, on AppKit's sheet timing
    // (confirmSheetSlideMs) and its sin² curve, which is InOutSine.
    auto* slide = new QVariantAnimation(this);
    slide->setDuration(confirmSheetSlideMs(panel->height()));
    slide->setEasingCurve(QEasingCurve::InOutSine);
    slide->setStartValue(-panel->height());
    slide->setEndValue(0);
    connect(slide, &QVariantAnimation::valueChanged, this, [this](const QVariant& top) {
        panel->move((width() - panel->width()) / 2, top.toInt());
        // A move damages only the panel's own rect, but the rim and the
        // shadow live outside it and the painter is clipped to the damage:
        // repaint the whole overlay so they are drawn at every frame.
        update();
    });
    slide->start(QAbstractAnimation::DeleteWhenStopped);

    QEventLoop loop;
    loop_ = &loop;
    loop.exec();
    loop_ = nullptr;
    return kept_;
}

bool ConfirmSheet::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == parentWidget() && event->type() == QEvent::Resize)
    {
        setGeometry(parentWidget()->rect());
        panel->move((width() - panel->width()) / 2, panel->y());
        raise();
    }
    return QWidget::eventFilter(watched, event);
}

void ConfirmSheet::keyPressEvent(QKeyEvent* event)
{
    // Return and Escape both revert: a screen that shows nothing leaves
    // no choice but undoing it (BlackScreenWarning).
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter || event->key() == Qt::Key_Escape)
    {
        finish(false);
        return;
    }
    QWidget::keyPressEvent(event);
}

// The panel's chrome — shadow, rim hairline, body — shared by the
// confirmation sheet and the NSBeginAlertSheet alerts: the same attached
// overlay over the window's content, so the same theme contracts apply.
static void paintSheetChrome(QPainter& painter, const QRectF& box, const ConfirmSheetLooks& looks,
                             const QWidget* widget)
{
    if (box.bottom() <= 0)
    {
        // Still fully under the title bar: nothing of the sheet shows.
        return;
    }
    painter.setRenderHint(QPainter::Antialiasing);

    // The shadow on the content under the sheet: stacked outlines, each a
    // pixel further out, standing in for the blur ([INFERRED] parameters).
    if (looks.shadow_blur > 0 && looks.shadow_color.isValid())
    {
        QColor ring = looks.shadow_color;
        ring.setAlphaF(ring.alphaF() / looks.shadow_blur);
        painter.setPen(Qt::NoPen);
        painter.setBrush(ring);
        for (int i = looks.shadow_blur; i >= 1; --i)
        {
            painter.drawPath(sheetPath(box.translated(looks.shadow_offset), looks.bottom_radius, i));
        }
    }

    // The rim: the window hairline of [window.frame] rim, one pixel wide
    // just outside the edge, whose three colours are for above, beside and
    // below a window (deco-theme.hpp's rim_part_t). It is stroked half a
    // pixel outside the frame with a one-pixel pen, as the decoration strokes
    // it around a window. The sheet has no edge above — it hangs from the
    // title bar — so only the side and bottom colours are used, the bottom
    // one along the bottom edge and around the rounded corners, as the
    // decoration's bottom rim picture does.
    if (!looks.rim.isEmpty())
    {
        const qreal r = looks.bottom_radius;
        QPen pen;
        pen.setWidthF(1.0);
        pen.setCapStyle(Qt::FlatCap);
        pen.setColor(looks.rim[looks.rim.size() >= 3 ? 1 : 0]);
        painter.setPen(pen);
        painter.drawLine(QPointF(box.left() - 0.5, box.top()), QPointF(box.left() - 0.5, box.bottom() - r));
        painter.drawLine(QPointF(box.right() + 0.5, box.top()), QPointF(box.right() + 0.5, box.bottom() - r));
        pen.setColor(looks.rim.back());
        QPainterPath hairline;
        hairline.moveTo(box.left() - 0.5, box.bottom() - r);
        hairline.quadTo(box.left() - 0.5, box.bottom() + 0.5, box.left() + r, box.bottom() + 0.5);
        hairline.lineTo(box.right() - r, box.bottom() + 0.5);
        hairline.quadTo(box.right() + 0.5, box.bottom() + 0.5, box.right() + 0.5, box.bottom() - r);
        painter.strokePath(hairline, pen);
    }

    // The body: the window's own background colour.
    QColor background = looks.background;
    if (!background.isValid())
    {
        background = widget->palette().color(QPalette::Window);
    }
    painter.fillPath(sheetPath(box, looks.bottom_radius), background);
}

void ConfirmSheet::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    paintSheetChrome(painter, panel->geometry(), looks, this);
}

QString ConfirmSheet::word(const char* key, const char* fallback) const
{
    return words.value(QLatin1String(key), QString::fromUtf8(fallback)).toString();
}

void ConfirmSheet::showCountdown()
{
    const char* key = seconds_left < 2 ? "display_countdown_one" : "display_countdown";
    const QString format = word(key, seconds_left < 2 ? "Will automatically revert in %1 second."
                                                        : "Will automatically revert in %1 seconds.");
    countdown->setText(format.arg(seconds_left));
}

void ConfirmSheet::finish(bool kept)
{
    if (loop_ == nullptr)
    {
        return;
    }
    kept_ = kept;
    tick->stop();
    hide();
    loop_->quit();
}

// --- NSBeginAlertSheet alerts ---------------------------------------------
//
// AppKit presents these on the document window as a sheet too, with the panel
// sized to its text and the application icon at the left of the texts. The
// margins below are the alert layout this port settled on ([INFERRED] — the
// exact AppKit margins are unmeasured, docs/re/RE_SPEC_DisplaysPane.md §9):
// 18 pt text inset, 20 pt title top, 13 pt bold title, 10 pt message, 92x32
// buttons 14 pt from the right and bottom edges, 12 pt between them.

static const int alert_text_inset = 18;
static const int alert_title_top = 20;
static const int alert_icon_size = 64;
static const int alert_icon_gap = 16;

AlertSheet::AlertSheet(QWidget* host, const ConfirmSheetLooks& looks, const QString& title, const QString& message,
                       const QList<QPair<QString, bool>>& buttons, const QPixmap& icon)
    : QWidget(host), looks(looks)
{
    setGeometry(host->rect());
    setFocusPolicy(Qt::StrongFocus);
    host->installEventFilter(this);

    panel = new QWidget(this);

    const bool has_icon = !icon.isNull();
    const int text_x = alert_text_inset + (has_icon ? alert_icon_size + alert_icon_gap : 0);

    auto* title_label = new QLabel(title, panel);
    QFont bold = title_label->font();
    bold.setBold(true);
    title_label->setFont(bold);

    auto* message_label = new QLabel(message, panel);
    message_label->setWordWrap(true);
    message_label->setFont(scaled_font(message_label->font(), 10.0 / 13.0));

    // NSBeginAlertSheet's alert sizes itself to its text: 390 pt is the
    // floor, and a long title grows the panel instead of clipping.
    const int title_w = title_label->fontMetrics().horizontalAdvance(title);
    const int message_w = message.isEmpty() ? 0 : 350;
    const int text_w = qMax(title_w, message_w);
    const int panel_w = qBound(390, text_x + text_w + alert_text_inset, qMax(390, host->width() - 40));
    const int message_h = message.isEmpty() ? 0 : 26;

    title_label->setGeometry(text_x, alert_title_top, panel_w - text_x - alert_text_inset, 17);
    if (!message.isEmpty())
    {
        message_label->setGeometry(text_x, alert_title_top + 25, panel_w - text_x - alert_text_inset, message_h);
    }
    else
    {
        message_label->hide();
    }

    if (has_icon)
    {
        auto* icon_label = new QLabel(panel);
        icon_label->setPixmap(icon.scaled(alert_icon_size, alert_icon_size, Qt::KeepAspectRatio,
                                          Qt::SmoothTransformation));
        icon_label->setGeometry(alert_text_inset, alert_title_top, alert_icon_size, alert_icon_size);
        icon_label->show();
    }

    const int button_y = alert_title_top + 25 + message_h + 14;
    panel->setFixedSize(panel_w, button_y + 32 + 13);
    int x = panel_w - 14;
    for (int i = buttons.size() - 1; i >= 0; --i)
    {
        QAbstractButton* button;
        if (looks.buttons_described)
        {
            button = new SheetButton(buttons[i].first, buttons[i].second, looks, panel);
        }
        else
        {
            auto* stock = new QPushButton(buttons[i].first, panel);
            stock->setFocusPolicy(Qt::NoFocus);
            button = stock;
        }
        button->setFixedSize(92, 32);
        x -= 92;
        button->move(x, button_y);
        x -= 12;
        connect(button, &QAbstractButton::clicked, this, [this, i]() { finish(i); });
        if (buttons[i].second)
        {
            default_index = i;
        }
    }
}

int AlertSheet::exec()
{
    panel->move((width() - panel->width()) / 2, -panel->height());
    show();
    raise();
    setFocus();
    auto* slide = new QVariantAnimation(this);
    slide->setDuration(confirmSheetSlideMs(panel->height()));
    slide->setEasingCurve(QEasingCurve::InOutSine);
    slide->setStartValue(-panel->height());
    slide->setEndValue(0);
    connect(slide, &QVariantAnimation::valueChanged, this, [this](const QVariant& top) {
        panel->move((width() - panel->width()) / 2, top.toInt());
        // A move damages only the panel's own rect, but the rim and the
        // shadow live outside it and the painter is clipped to the damage:
        // repaint the whole overlay so they are drawn at every frame.
        update();
    });
    slide->start(QAbstractAnimation::DeleteWhenStopped);

    QEventLoop loop;
    loop_ = &loop;
    loop.exec();
    loop_ = nullptr;
    return result_;
}

bool AlertSheet::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == parentWidget() && event->type() == QEvent::Resize)
    {
        setGeometry(parentWidget()->rect());
        panel->move((width() - panel->width()) / 2, panel->y());
        raise();
    }
    return QWidget::eventFilter(watched, event);
}

void AlertSheet::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Escape)
    {
        finish(-1);
        return;
    }
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)
    {
        finish(default_index);
        return;
    }
    QWidget::keyPressEvent(event);
}

void AlertSheet::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    paintSheetChrome(painter, panel->geometry(), looks, this);
}

void AlertSheet::finish(int index)
{
    if (loop_ == nullptr)
    {
        return;
    }
    result_ = index;
    // Hide immediately: the caller may present another sheet (the countdown
    // ConfirmSheet) before the deferred deletion runs, and a visible overlay
    // would show through behind it.
    hide();
    loop_->quit();
}
