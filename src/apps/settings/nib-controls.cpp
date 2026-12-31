#include "nib-controls.hpp"

#include <QPainter>

#include <cmath>

#include "choices.hpp"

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
        const qreal room = width() - QFontMetricsF(font()).horizontalAdvance(line);
        const qreal left =
            alignment() & Qt::AlignRight ? room : (alignment() & Qt::AlignHCenter ? std::round(room / 2) : 0);
        painter.drawText(QPointF(left, line_top), line);
        line_top += line_height;
    }
}

// One of a table's pictures, which all have its `slice`.
static settings_toolbar::Fill sliced_fill(const QVariantMap& looks, const char* key)
{
    const QVariant image = looks.value(QLatin1String(key));
    if (!image.isValid())
    {
        return {};
    }
    return settings_toolbar::fill_from(
        QVariantMap{{QStringLiteral("image"), image}, {QStringLiteral("slice"), looks.value(QStringLiteral("slice"))}});
}

static bool has_picture(const QString& directory, const settings_toolbar::Fill& fill)
{
    return !fill.image.isEmpty() && !settings_toolbar::picture(directory + QLatin1Char('/') + fill.image, 1).isNull();
}

// The visible part of a push button in its frame.
static const int push_button_top = 4;
static const int push_button_height = 22;
static const int push_button_baseline = 19;

PushButton::PushButton(const QString& text, const QString& directory, const QVariantMap& looks, QWidget* parent)
    : Marked<QPushButton>(text, parent), directory(directory), normal(sliced_fill(looks, "normal")),
      pressed(sliced_fill(looks, "pressed")), disabled(sliced_fill(looks, "disabled"))
{
    setFocusPolicy(Qt::TabFocus);
}

void PushButton::paintEvent(QPaintEvent* event)
{
    if (!has_picture(directory, normal))
    {
        Marked<QPushButton>::paintEvent(event);
        return;
    }
    const settings_toolbar::Fill& wanted = !isEnabled() ? disabled : (isDown() ? pressed : normal);
    QPainter painter(this);
    settings_toolbar::paint_fill(painter, QRectF(0, push_button_top, width(), push_button_height),
        has_picture(directory, wanted) ? wanted : normal, directory);
    painter.setPen(palette().color(isEnabled() ? QPalette::Active : QPalette::Disabled, QPalette::ButtonText));
    painter.drawText(
        QPointF((width() - QFontMetricsF(font()).horizontalAdvance(text())) / 2, push_button_baseline), text());
    paintMark(painter, QRectF(6, push_button_top, width() - 12, push_button_height - 1), 4);
}

// A strip's picture is 24 high and has 2 empty points at each side of the
// capsule. A segment is 25 points wider than its title.
static const int strip_picture_height = 24;
static const int strip_picture_side = 2;
static const int strip_title_room = 25;
static const int strip_face_top = 1;
static const int strip_face_height = 20;
static const int strip_baseline = 16;

TabStrip::TabStrip(const QString& directory, const QVariantMap& looks, QWidget* parent)
    : Marked<QTabBar>(parent), directory(directory)
{
    // Without both pictures the style draws the strip.
    if (has_picture(directory, sliced_fill(looks, "normal")) && has_picture(directory, sliced_fill(looks, "selected")))
    {
        normal = sliced_fill(looks, "normal");
        selected = sliced_fill(looks, "selected");
    }
    selected_text = settings_toolbar::read_color(
        looks.value(QStringLiteral("selected_text_color")), palette().color(QPalette::ButtonText));
    setFocusPolicy(Qt::TabFocus);
    setDrawBase(false);
    setExpanding(false);
    setUsesScrollButtons(false);
}

QSize TabStrip::tabSizeHint(int index) const
{
    if (normal.image.isEmpty())
    {
        return QTabBar::tabSizeHint(index);
    }
    const int ends = (index == 0 ? strip_picture_side : 0) + (index == count() - 1 ? strip_picture_side : 0);
    return QSize(qRound(QFontMetricsF(font()).horizontalAdvance(tabText(index))) + strip_title_room + ends,
        strip_picture_height);
}

void TabStrip::paintEvent(QPaintEvent* event)
{
    if (normal.image.isEmpty())
    {
        QTabBar::paintEvent(event);
        return;
    }
    QPainter painter(this);
    // The line between two segments is the edge of the picture beside it.
    const auto edge = [this](const settings_toolbar::Fill& fill) {
        const QImage image =
            settings_toolbar::picture(directory + QLatin1Char('/') + fill.image, devicePixelRatioF()).toImage();
        return image.pixelColor(qRound(strip_picture_side * image.devicePixelRatio()), image.height() / 2);
    };
    for (int index = 0; index < count(); index++)
    {
        const bool chosen = index == currentIndex();
        const settings_toolbar::Fill& fill = chosen ? selected : normal;
        const QRect segment(tabRect(index).x(), 0, tabRect(index).width(), strip_picture_height);
        // Only the strip's two ends show the picture's.
        const int hidden_left = index == 0 ? 0 : fill.slice.left();
        const int hidden_right = index == count() - 1 ? 0 : fill.slice.right();
        painter.save();
        painter.setClipRect(segment);
        settings_toolbar::paint_fill(painter, segment.adjusted(-hidden_left, 0, hidden_right, 0), fill, directory);
        painter.restore();
        const QRect line(segment.right(), strip_face_top, 1, strip_face_height);
        if (index < count() - 1 && currentIndex() != index + 1)
        {
            painter.fillRect(line, edge(fill));
        }
        if (chosen && index > 0)
        {
            painter.fillRect(line.translated(segment.left() - segment.right(), 0), edge(fill));
        }

        const qreal room =
            segment.width() - (index == 0 ? strip_picture_side : 0) - (index == count() - 1 ? strip_picture_side : 0);
        const qreal left = segment.left() + (index == 0 ? strip_picture_side : 0) +
                           (room - QFontMetricsF(font()).horizontalAdvance(tabText(index))) / 2;
        painter.setPen(chosen ? selected_text : palette().color(QPalette::Active, QPalette::ButtonText));
        painter.drawText(QPointF(left, strip_baseline), tabText(index));
        if (chosen)
        {
            paintMark(painter, QRectF(segment.left(), strip_face_top, segment.width(), strip_face_height), 4);
        }
    }
}

TableList::TableList(const Choices& choices, QWidget* parent) : QListWidget(parent)
{
    const QStringList edges = choices.themeTable(QStringLiteral("settings"))
                                  .value(QStringLiteral("notifications"))
                                  .toMap()
                                  .value(QStringLiteral("list_frame"))
                                  .toStringList();
    const QColor plain = palette().color(QPalette::Mid);
    top_edge = settings_toolbar::read_color(edges.value(0), plain);
    other_edges = settings_toolbar::read_color(edges.value(1), plain);
    const QVariantMap controls = choices.themeTable(QStringLiteral("controls"));
    selection = settings_toolbar::read_color(
        controls.value(QStringLiteral("highlight_color")), palette().color(QPalette::Active, QPalette::Highlight));
    selected_text = settings_toolbar::read_color(controls.value(QStringLiteral("highlight_text_color")),
        palette().color(QPalette::Active, QPalette::HighlightedText));
    resting_selection = settings_toolbar::read_color(controls.value(QStringLiteral("text_highlight_inactive_color")),
        palette().color(QPalette::Inactive, QPalette::Highlight));
    setFrameStyle(QFrame::Box | QFrame::Plain);
    setLineWidth(1);
    setFocusPolicy(Qt::StrongFocus);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    setItemDelegate(new TableRows(this));
}

QColor TableList::selectionColor() const
{
    return hasFocus() && isActiveWindow() ? selection : resting_selection;
}

QColor TableList::selectedTextColor() const
{
    return hasFocus() && isActiveWindow() ? selected_text : palette().color(QPalette::Active, QPalette::Text);
}

bool TableList::event(QEvent* event)
{
    // The style would draw a sunken frame here.
    if (event->type() == QEvent::Paint)
    {
        QPainter painter(this);
        painter.fillRect(rect(), other_edges);
        painter.fillRect(QRect(0, 0, width(), 1), top_edge);
        return true;
    }
    return QListWidget::event(event);
}

static const int table_row_height = 19;
static const int table_text_left = 3;
static const int table_baseline = 15;

QSize TableRows::sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    return QSize(QStyledItemDelegate::sizeHint(option, index).width(), table_row_height);
}

void TableRows::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    const bool chosen = option.state & QStyle::State_Selected;
    if (chosen)
    {
        // The last line of the room between two rows stays free.
        painter->fillRect(option.rect.adjusted(0, 0, 0, -1), list->selectionColor());
    }
    painter->setFont(option.font);
    painter->setPen(chosen ? list->selectedTextColor() : list->palette().color(QPalette::Active, QPalette::Text));
    const int room = option.rect.width() - 2 * table_text_left;
    painter->drawText(option.rect.topLeft() + QPoint(table_text_left, table_baseline),
        QFontMetrics(option.font).elidedText(index.data().toString(), Qt::ElideRight, room));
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
