#include "settings-toolbar.hpp"

#include <QFile>
#include <QHash>
#include <QHelpEvent>
#include <QKeyEvent>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QToolTip>

#include <cmath>
#include <QWindow>

namespace settings_toolbar
{
static const qreal double_density = 1.25;

QColor read_color(const QVariant& value, const QColor& otherwise)
{
    if (!value.isValid())
    {
        return otherwise;
    }
    const QString text = value.toString();
    // Theme files write #rrggbbaa (CSS order); QColor(QString) reads 8 digits
    // as #aarrggbb.
    if (text.size() == 9 && text.startsWith(QLatin1Char('#')))
    {
        bool ok = false;
        const uint number = text.mid(1).toUInt(&ok, 16);
        if (ok)
        {
            return QColor(
                int((number >> 24) & 0xff), int((number >> 16) & 0xff), int((number >> 8) & 0xff), int(number & 0xff));
        }
    }
    return QColor(text);
}

static QList<QColor> read_colors(const QVariant& value)
{
    QList<QColor> colors;
    for (const QVariant& one : value.toList())
    {
        colors.append(read_color(one));
    }
    return colors;
}

Fill fill_from(const QVariant& value)
{
    Fill fill;
    if (!value.isValid())
    {
        return fill;
    }
    if (value.typeId() == QMetaType::QVariantList)
    {
        // A gradient, its colours spread evenly.
        fill.gradient = read_colors(value);
        return fill;
    }
    if (value.typeId() != QMetaType::QVariantMap)
    {
        fill.color = read_color(value);
        return fill;
    }

    const QVariantMap table = value.toMap();
    fill.color = read_color(table.value(QStringLiteral("color")));
    fill.gradient = read_colors(table.value(QStringLiteral("gradient")));
    for (const QVariant& position : table.value(QStringLiteral("positions")).toList())
    {
        fill.positions.append(position.toDouble());
    }
    fill.image = table.value(QStringLiteral("image")).toString();
    const QVariantList slice = table.value(QStringLiteral("slice")).toList();
    if (slice.size() == 4)
    {
        // top, right, bottom, left.
        fill.slice = QMargins(slice[3].toInt(), slice[0].toInt(), slice[1].toInt(), slice[2].toInt());
    }
    fill.radius = table.value(QStringLiteral("radius")).toInt();
    if (const QVariantMap border = table.value(QStringLiteral("border")).toMap(); !border.isEmpty())
    {
        fill.border_color = read_color(border.value(QStringLiteral("color")));
        fill.border_width = border.value(QStringLiteral("width"), 1).toDouble();
    }
    return fill;
}

static QSize read_size(const QVariant& value, const QSize& otherwise)
{
    const QVariantList numbers = value.toList();
    if (numbers.size() != 2)
    {
        return otherwise;
    }
    return QSize(numbers[0].toInt(), numbers[1].toInt());
}

Looks looks_from(const QVariantMap& table, const QString& directory)
{
    Looks looks;
    looks.directory = directory;
    looks.present = !table.isEmpty();
    if (!looks.present)
    {
        return looks;
    }

    const auto integer = [&table](const char* key, int otherwise) {
        const QVariant value = table.value(QLatin1String(key));
        return value.isValid() ? value.toInt() : otherwise;
    };
    const auto text = [&table](const char* key, const QString& otherwise = QString()) {
        const QVariant value = table.value(QLatin1String(key));
        return value.isValid() ? value.toString() : otherwise;
    };
    const auto fill = [&table](const char* key, const Fill& otherwise = Fill()) {
        const QVariant value = table.value(QLatin1String(key));
        return value.isValid() ? fill_from(value) : otherwise;
    };

    looks.height = integer("height", 0);
    looks.margin = integer("margin", 6);
    looks.gap = integer("gap", 8);
    looks.controls_top = integer("controls_top", 2);
    looks.text_size = integer("text_size", 11);
    // A size the theme leaves out, or writes as nothing, keeps the usual one.
    const auto sized = [](const QSize& size, const QSize& otherwise) {
        return size.isEmpty() ? otherwise : size;
    };
    looks.back_forward_size =
        sized(read_size(table.value(QStringLiteral("back_forward_size")), looks.back_forward_size), QSize(52, 22));
    looks.show_all_size =
        sized(read_size(table.value(QStringLiteral("show_all_size")), looks.show_all_size), QSize(52, 22));
    looks.search_field_size =
        sized(read_size(table.value(QStringLiteral("search_field_size")), looks.search_field_size), QSize(148, 23));
    looks.search_field =
        fill("search_field", Fill{QColor(Qt::white), {}, {}, QString(), QMargins(), 11, QColor(0x9a, 0x9a, 0x9e), 1});

    looks.back_forward = fill("back_forward");
    looks.back_forward_pressed = fill("back_forward_pressed", looks.back_forward);
    looks.back_forward_inactive = fill("back_forward_inactive", looks.back_forward);
    looks.separator = fill("separator", Fill{QColor(0x9a, 0x9a, 0x9a), {}, {}, QString(), QMargins(), 0, QColor(), 0});
    looks.separator_width = integer("separator_width", 1);
    const QVariantList inset = table.value(QStringLiteral("separator_inset")).toList();
    if (inset.size() == 2)
    {
        looks.separator_top = inset[0].toInt();
        looks.separator_bottom = inset[1].toInt();
    }

    looks.show_all = fill("show_all", looks.back_forward);
    looks.show_all_pressed = fill("show_all_pressed", looks.back_forward_pressed);
    looks.show_all_inactive = fill("show_all_inactive", looks.back_forward_inactive);

    looks.back_glyph = text("back_glyph");
    looks.back_glyph_disabled = text("back_glyph_disabled");
    looks.forward_glyph = text("forward_glyph");
    looks.forward_glyph_disabled = text("forward_glyph_disabled");
    looks.search_icon = text("search_icon");

    looks.arrow_color = read_color(table.value(QStringLiteral("arrow_color")), looks.arrow_color);
    looks.show_all_text_color = read_color(table.value(QStringLiteral("show_all_text_color")), QColor(Qt::black));
    looks.search_text_color = read_color(table.value(QStringLiteral("search_text_color")), QColor(Qt::black));
    looks.focus_color = read_color(table.value(QStringLiteral("focus_color")));
    looks.focus_ring_outside = table.value(QStringLiteral("focus_ring_outside"), 0).toDouble();
    for (const QVariant& strength :
        table.value(QStringLiteral("focus_ring"), QVariantList{0.86, 0.86, 0.55, 0.55, 0.33, 0.33, 0.18, 0.18})
            .toList())
    {
        looks.focus_ring.append(strength.toDouble());
    }
    looks.light_below = integer("light_below", 0);
    return looks;
}

QPixmap picture(const QString& path, qreal device_pixel_ratio)
{
    if (path.isEmpty())
    {
        return QPixmap();
    }
    // Read once: a repaint of a hovered control asks again.
    static QHash<QString, QPixmap> kept;
    const QString key = path + QLatin1Char('|') + QString::number(device_pixel_ratio, 'f', 2);
    if (const auto found = kept.constFind(key); found != kept.constEnd())
    {
        return *found;
    }

    QPixmap read;
    if (device_pixel_ratio > double_density)
    {
        QString double_path = path;
        const int dot = double_path.lastIndexOf(QLatin1Char('.'));
        if (dot > 0)
        {
            double_path.insert(dot, QStringLiteral("@2x"));
        }
        if (QFile::exists(double_path))
        {
            read = QPixmap(double_path);
            if (!read.isNull())
            {
                read.setDevicePixelRatio(2.0);
            }
        }
    }
    if (read.isNull())
    {
        read = QPixmap(path);
    }
    kept.insert(key, read);
    return read;
}

// The theme's picture in a box: its corners keep their size, its edges stretch
// one way, and its middle both.
static void paint_picture(QPainter& painter, const QRectF& box, const QPixmap& picture, const QMargins& slice)
{
    if (picture.isNull() || box.isEmpty())
    {
        return;
    }
    const qreal ratio = picture.devicePixelRatio();
    const qreal width = picture.width() / ratio;
    const qreal height = picture.height() / ratio;
    if (slice.isNull() || width <= 0 || height <= 0)
    {
        painter.drawPixmap(box, picture, QRectF(0, 0, picture.width(), picture.height()));
        return;
    }

    // Corners shrink for a box smaller than they are.
    qreal left = qreal(slice.left());
    qreal right = qreal(slice.right());
    qreal top = qreal(slice.top());
    qreal bottom = qreal(slice.bottom());
    if (left + right > box.width())
    {
        const qreal share = box.width() / (left + right);
        left *= share;
        right *= share;
    }
    if (top + bottom > box.height())
    {
        const qreal share = box.height() / (top + bottom);
        top *= share;
        bottom *= share;
    }

    // Columns and rows of the picture and of the box, in logical pixels.
    const qreal source_x[4] = {0, qreal(slice.left()), width - qreal(slice.right()), width};
    const qreal source_y[4] = {0, qreal(slice.top()), height - qreal(slice.bottom()), height};
    const qreal box_x[4] = {box.left(), box.left() + left, box.right() - right, box.right()};
    const qreal box_y[4] = {box.top(), box.top() + top, box.bottom() - bottom, box.bottom()};

    for (int column = 0; column < 3; column++)
    {
        if (box_x[column + 1] - box_x[column] <= 0 || source_x[column + 1] - source_x[column] <= 0)
        {
            continue;
        }
        for (int row = 0; row < 3; row++)
        {
            if (box_y[row + 1] - box_y[row] <= 0 || source_y[row + 1] - source_y[row] <= 0)
            {
                continue;
            }
            const QRectF source(source_x[column] * ratio, source_y[row] * ratio,
                (source_x[column + 1] - source_x[column]) * ratio, (source_y[row + 1] - source_y[row]) * ratio);
            const QRectF target(
                box_x[column], box_y[row], box_x[column + 1] - box_x[column], box_y[row + 1] - box_y[row]);
            painter.drawPixmap(target, picture, source);
        }
    }
}

void paint_fill(QPainter& painter, const QRectF& box, const Fill& fill, const QString& directory)
{
    if (!fill.image.isEmpty() && !directory.isEmpty())
    {
        paint_picture(painter, box,
            picture(directory + QLatin1Char('/') + fill.image, painter.device()->devicePixelRatioF()), fill.slice);
        return;
    }

    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    if (!fill.gradient.isEmpty())
    {
        QLinearGradient gradient(box.topLeft(), box.bottomLeft());
        for (int index = 0; index < fill.gradient.size(); index++)
        {
            const qreal position =
                index < fill.positions.size()
                    ? fill.positions[index]
                    : (fill.gradient.size() > 1 ? qreal(index) / qreal(fill.gradient.size() - 1) : 0.0);
            gradient.setColorAt(qBound(0.0, position, 1.0), fill.gradient[index]);
        }
        if (fill.radius > 0)
        {
            QPainterPath path;
            path.addRoundedRect(box, fill.radius, fill.radius);
            painter.fillPath(path, gradient);
        }
        else
        {
            painter.fillRect(box, gradient);
        }
    }
    else if (fill.color.isValid())
    {
        if (fill.radius > 0)
        {
            QPainterPath path;
            path.addRoundedRect(box, fill.radius, fill.radius);
            painter.fillPath(path, fill.color);
        }
        else
        {
            painter.fillRect(box, fill.color);
        }
    }
    if (fill.border_width > 0 && fill.border_color.isValid())
    {
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(fill.border_color, fill.border_width));
        const qreal inset = fill.border_width / 2;
        const QRectF border = box.adjusted(inset, inset, -inset, -inset);
        if (fill.radius > 0)
        {
            const qreal radius = qMax<qreal>(0, fill.radius - inset);
            painter.drawRoundedRect(border, radius, radius);
        }
        else
        {
            painter.drawRect(border);
        }
    }
    painter.restore();
}

// --- Back and Forward -----------------------------------------------------------

HistoryPair::HistoryPair(Looks looks, QWidget* parent) : QWidget(parent), looks(std::move(looks))
{
    setFixedSize(this->looks.back_forward_size);
    setFocusPolicy(Qt::NoFocus);
    setAccessibleName(QStringLiteral("Back and Forward"));
}

void HistoryPair::setCanGoBack(bool can)
{
    can_go_back = can;
    update();
}

void HistoryPair::setCanGoForward(bool can)
{
    can_go_forward = can;
    update();
}

void HistoryPair::setWords(const QString& back, const QString& forward)
{
    back_word = back;
    forward_word = forward;
}

bool HistoryPair::window_active() const
{
    return window() != nullptr && window()->isActiveWindow();
}

int HistoryPair::half_at(const QPoint& point) const
{
    if (!rect().contains(point))
    {
        return -1;
    }
    return point.x() < width() / 2 ? 0 : 1;
}

bool HistoryPair::usable(int half) const
{
    return half == 0 ? can_go_back : half == 1 ? can_go_forward : false;
}

void HistoryPair::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    if (window() != watched_window)
    {
        if (watched_window)
        {
            watched_window->removeEventFilter(this);
        }
        watched_window = window();
        if (watched_window)
        {
            watched_window->installEventFilter(this);
        }
    }
}

bool HistoryPair::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == watched_window &&
        (event->type() == QEvent::ActivationChange || event->type() == QEvent::WindowActivate ||
            event->type() == QEvent::WindowDeactivate))
    {
        update();
    }
    return QWidget::eventFilter(watched, event);
}

bool HistoryPair::event(QEvent* event)
{
    if (event->type() == QEvent::ToolTip)
    {
        auto* help = static_cast<QHelpEvent*>(event);
        const int half = half_at(help->pos());
        if (half >= 0)
        {
            QToolTip::showText(help->globalPos(), half == 0 ? back_word : forward_word, this);
            return true;
        }
    }
    return QWidget::event(event);
}

void HistoryPair::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    const bool active = window_active();

    paint_fill(painter, QRectF(rect()), active ? looks.back_forward : looks.back_forward_inactive, looks.directory);

    // A pressed half darkens on its own, its part of the capsule only.
    if (pressed >= 0 && active)
    {
        painter.save();
        painter.setClipRect(QRectF(pressed == 0 ? QRectF(0, 0, width() / 2, height())
                                                : QRectF(width() / 2, 0, width() - width() / 2, height())));
        paint_fill(painter, QRectF(rect()), looks.back_forward_pressed, looks.directory);
        painter.restore();
    }

    // The line between the halves stays off the capsule's own border.
    const qreal separator_height = height() - looks.separator_top - looks.separator_bottom;
    if (looks.separator_width > 0 && separator_height > 0)
    {
        const QRectF separator(
            (width() - looks.separator_width) / 2.0, looks.separator_top, looks.separator_width, separator_height);
        paint_fill(painter, separator, looks.separator, looks.directory);
    }

    const qreal ratio = painter.device()->devicePixelRatioF();
    for (int half = 0; half < 2; half++)
    {
        const QString normal = half == 0 ? looks.back_glyph : looks.forward_glyph;
        const QString greyed = half == 0 ? looks.back_glyph_disabled : looks.forward_glyph_disabled;
        const bool usable_here = usable(half);
        const QString path = (!active || !usable_here) && !greyed.isEmpty() ? greyed : normal;
        const QPixmap glyph = picture(!path.isEmpty() ? looks.directory + QLatin1Char('/') + path : QString(), ratio);
        // Each in the middle of its half, as far from the line as the other.
        const qreal half_width = width() / 2;
        const QRectF half_box(
            half == 0 ? width() / 2.0 - half_width : width() / 2.0, 0, half_width, height() - looks.light_below);
        if (!glyph.isNull())
        {
            const QSizeF size = glyph.deviceIndependentSize();
            const QRectF target(
                QPointF(half_box.center().x() - size.width() / 2, half_box.center().y() - size.height() / 2), size);
            painter.drawPixmap(target, glyph, QRectF(0, 0, glyph.width(), glyph.height()));
            continue;
        }
        // No picture: a plain triangle, as the theme's arrow colour gives it.
        QColor colour = looks.arrow_color;
        colour.setAlphaF(usable_here && active ? 1.0 : 0.35);
        painter.setPen(Qt::NoPen);
        painter.setBrush(colour);
        const QPointF middle = half_box.center();
        const QPolygonF arrow =
            half == 0 ? QPolygonF({QPointF(middle.x() + 2.5, middle.y() - 4.5), QPointF(middle.x() - 3.0, middle.y()),
                            QPointF(middle.x() + 2.5, middle.y() + 4.5)})
                      : QPolygonF({QPointF(middle.x() - 2.5, middle.y() - 4.5), QPointF(middle.x() + 3.0, middle.y()),
                            QPointF(middle.x() - 2.5, middle.y() + 4.5)});
        painter.drawPolygon(arrow);
    }
}

void HistoryPair::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton)
    {
        const int half = half_at(event->pos());
        if (half >= 0 && usable(half))
        {
            pressed = half;
            update();
            return;
        }
    }
    QWidget::mousePressEvent(event);
}

void HistoryPair::mouseReleaseEvent(QMouseEvent* event)
{
    const int was_pressed = pressed;
    pressed = -1;
    update();
    if (event->button() == Qt::LeftButton && was_pressed >= 0 && half_at(event->pos()) == was_pressed &&
        usable(was_pressed))
    {
        if (was_pressed == 0 && backChosen)
        {
            backChosen();
        }
        else if (was_pressed == 1 && forwardChosen)
        {
            forwardChosen();
        }
        return;
    }
    QWidget::mouseReleaseEvent(event);
}

void HistoryPair::leaveEvent(QEvent* event)
{
    pressed = -1;
    update();
    QWidget::leaveEvent(event);
}

// --- Show All -------------------------------------------------------------------

ShowAllButton::ShowAllButton(Looks looks, QWidget* parent) : QAbstractButton(parent), looks(std::move(looks))
{
    setFixedSize(this->looks.show_all_size);
    setFocusPolicy(Qt::TabFocus);
}

bool ShowAllButton::window_active() const
{
    return window() != nullptr && window()->isActiveWindow();
}

void ShowAllButton::showEvent(QShowEvent* event)
{
    QAbstractButton::showEvent(event);
    if (window() != watched_window)
    {
        if (watched_window)
        {
            watched_window->removeEventFilter(this);
        }
        watched_window = window();
        if (watched_window)
        {
            watched_window->installEventFilter(this);
        }
    }
}

bool ShowAllButton::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == watched_window &&
        (event->type() == QEvent::ActivationChange || event->type() == QEvent::WindowActivate ||
            event->type() == QEvent::WindowDeactivate))
    {
        update();
    }
    return QAbstractButton::eventFilter(watched, event);
}

void ShowAllButton::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    const bool active = window_active();

    const Fill& capsule = !isEnabled() ? looks.show_all_inactive : isDown() ? looks.show_all_pressed : looks.show_all;
    paint_fill(painter, QRectF(rect()), active ? capsule : looks.show_all_inactive, looks.directory);

    QFont face = font();
    face.setPixelSize(looks.text_size);
    painter.setFont(face);
    QColor colour = looks.show_all_text_color;
    if (!isEnabled())
    {
        colour.setAlphaF(0.45);
    } else if (!active)
    {
        // The same strength as an inactive window's title.
        colour.setAlphaF(0.58);
    }
    painter.setPen(colour);
    // Centred to the screen's own pixels; the toolkit would round to points.
    const qreal ratio = devicePixelRatioF();
    const QFontMetricsF metrics(face, this);
    const qreal left = std::floor((width() - metrics.horizontalAdvance(text())) / 2 * ratio) / ratio;
    const QRect line = rect().adjusted(0, 0, 0, -looks.light_below);
    const int top = line.top() + (line.height() - fontMetrics().height()) / 2;
    painter.drawText(QPointF(left, top + QFontMetrics(face).ascent()), text());
}

// --- The search field -----------------------------------------------------------

namespace
{
// NSSearchField's light while it has the keyboard, strongest on the field's
// rim and fading both ways: lines of half a point, one inside the other.
class FocusRing : public QWidget
{
  public:
    FocusRing(const Looks& looks, const QWidget* field, QWidget* parent)
        : QWidget(parent), looks(looks), field(field), room(int(std::ceil(looks.focus_ring_outside)))
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setFocusPolicy(Qt::NoFocus);
    }

    void follow()
    {
        const QSize size = field->size() - QSize(0, looks.light_below);
        setGeometry(
            QRect(field->mapTo(parentWidget(), QPoint(0, 0)), size).marginsAdded(QMargins(room, room, room, room)));
        setVisible(field->isVisible() && field->hasFocus() && window()->isActiveWindow());
        raise();
    }

  protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setBrush(Qt::NoBrush);
        QColor color = looks.focus_color.isValid() ? looks.focus_color : palette().color(QPalette::Highlight);
        const qreal line = 0.5;
        qreal inset = room - looks.focus_ring_outside + line / 2;
        for (const qreal strength : looks.focus_ring)
        {
            color.setAlphaF(float(strength));
            const QRectF box = QRectF(rect()).adjusted(inset, inset, -inset, -inset);
            painter.setPen(QPen(color, line));
            painter.drawRoundedRect(box, box.height() / 2, box.height() / 2);
            inset += line;
        }
    }

  private:
    const Looks looks;
    const QWidget* field;
    int room;
};

// Where the words start, after the magnifier.
constexpr int words_left = 23;
} // namespace

void SearchField::place_ring()
{
    if (ring)
    {
        static_cast<FocusRing*>(ring.data())->follow();
    }
}

void SearchField::moveEvent(QMoveEvent* event)
{
    QLineEdit::moveEvent(event);
    place_ring();
}

void SearchField::resizeEvent(QResizeEvent* event)
{
    QLineEdit::resizeEvent(event);
    place_ring();
}

void SearchField::focusInEvent(QFocusEvent* event)
{
    QLineEdit::focusInEvent(event);
    place_ring();
}

void SearchField::focusOutEvent(QFocusEvent* event)
{
    QLineEdit::focusOutEvent(event);
    place_ring();
}

SearchField::SearchField(Looks looks, QWidget* parent) : QLineEdit(parent), looks(std::move(looks))
{
    setFrame(false);
    setClearButtonEnabled(true);
    // Room for the magnifier at the left and the clear button at the right.
    setTextMargins(words_left, 0, 18, this->looks.light_below);
    QFont face = font();
    face.setPixelSize(this->looks.text_size);
    setFont(face);
    QPalette shown = palette();
    shown.setColor(QPalette::Text, this->looks.search_text_color);
    shown.setColor(QPalette::PlaceholderText, QColor(0x7d, 0x7d, 0x82));
    setPalette(shown);
    // The field's own fill is the theme's picture.
    setStyleSheet(QStringLiteral("QLineEdit { background: transparent; border: none; }"));
}

void SearchField::setSearchWord(const QString& search_word)
{
    word = search_word;
    setAccessibleName(search_word);
    update();
}

bool SearchField::window_active() const
{
    return window() != nullptr && window()->isActiveWindow();
}

void SearchField::showEvent(QShowEvent* event)
{
    QLineEdit::showEvent(event);
    if (window() != watched_window)
    {
        if (watched_window)
        {
            watched_window->removeEventFilter(this);
        }
        watched_window = window();
        if (watched_window)
        {
            watched_window->installEventFilter(this);
            delete ring;
            ring = new FocusRing(looks, this, watched_window);
        }
    }
    place_ring();
}

bool SearchField::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == watched_window &&
        (event->type() == QEvent::ActivationChange || event->type() == QEvent::WindowActivate ||
            event->type() == QEvent::WindowDeactivate))
    {
        update();
        place_ring();
    }
    return QLineEdit::eventFilter(watched, event);
}

int SearchField::word_width() const
{
    return fontMetrics().horizontalAdvance(word);
}

void SearchField::paint_magnifier(QPainter& painter, const QPointF& center)
{
    const qreal ratio = painter.device()->devicePixelRatioF();
    const QPixmap icon = picture(
        !looks.search_icon.isEmpty() ? looks.directory + QLatin1Char('/') + looks.search_icon : QString(), ratio);
    if (!icon.isNull())
    {
        const QSizeF size = icon.deviceIndependentSize();
        const QRectF target(QPointF(center.x() - size.width() / 2, center.y() - size.height() / 2), size);
        painter.drawPixmap(target, icon, QRectF(0, 0, icon.width(), icon.height()));
        return;
    }
    // No picture: a plain magnifying glass in the text's colour.
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    QColor colour = looks.search_text_color;
    colour.setAlphaF(0.55);
    painter.setPen(QPen(colour, 1.4, Qt::SolidLine, Qt::RoundCap));
    painter.drawEllipse(QRectF(center.x() - 4.0, center.y() - 5.0, 8.0, 8.0));
    painter.drawLine(QPointF(center.x() + 2.5, center.y() + 3.0), QPointF(center.x() + 5.0, center.y() + 5.5));
    painter.restore();
}

void SearchField::paintEvent(QPaintEvent* event)
{
    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    paint_fill(painter, QRectF(rect()), looks.search_field, looks.directory);
    painter.end();

    QLineEdit::paintEvent(event);

    QPainter words(this);
    words.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    // NSSearchField keeps its magnifier at the field's left end, waiting or
    // not; the word it names itself with follows it while the field is empty.
    paint_magnifier(words, QPointF(magnifier_center, height() / 2.0));
    if (text().isEmpty())
    {
        QColor colour(0x7d, 0x7d, 0x82);
        colour.setAlphaF(0.85);
        words.setPen(colour);
        words.drawText(QRect(words_left, 0, word_width() + 2, height() - looks.light_below),
            Qt::AlignLeft | Qt::AlignVCenter, word);
    }
}

void SearchField::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Escape && !text().isEmpty())
    {
        clear();
        return;
    }
    QLineEdit::keyPressEvent(event);
}
} // namespace settings_toolbar
