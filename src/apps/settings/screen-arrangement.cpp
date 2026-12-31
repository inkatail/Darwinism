#include "screen-arrangement.hpp"

#include <QApplication>
#include <QMouseEvent>
#include <QPainter>

#include <algorithm>
#include <cmath>

#include "screen-layout.hpp"
#include "settings-toolbar.hpp"

static const int picture_width_px = 460;
static const int picture_height_px = 170;
// The width the screens are centred in, wider than the view (initAll).
static const int drawn_width_px = 588;
static const int menu_bar_px = 7;
// A screen this many of the desktop's pixels from lining up with another's edge lines up with it.
static const int line_up_px = 32;

ScreenArrangement::ScreenArrangement(const QVariantMap& looks, QWidget* parent) : QWidget(parent)
{
    const auto color = [&](const char* key, const QColor& plain) {
        return settings_toolbar::read_color(looks.value(QLatin1String(key)), plain);
    };
    const QPalette colors = palette();
    background = color("arrangement_background", colors.color(QPalette::Base));
    border = color("arrangement_border", colors.color(QPalette::Mid));
    screen_color = color("arrangement_screen", colors.color(QPalette::Highlight));
    held_line = color("arrangement_held", colors.color(QPalette::Text));
    bar_color = color("arrangement_menu_bar", colors.color(QPalette::Base));
    held_bar_color = color("arrangement_menu_bar_held", colors.color(QPalette::Midlight));
    line = color("arrangement_line", colors.color(QPalette::Text));
}

void ScreenArrangement::setScreens(const QList<ArrangedScreen>& found)
{
    // Not while one is held, which would move under the pointer: kept for when it is let go.
    if (held >= 0)
    {
        waiting = found;
        has_waiting = true;
        return;
    }
    screens = found;
    fit();
    update();
}

void ScreenArrangement::setMain(const QString& name)
{
    main = name;
    update();
}

void ScreenArrangement::setPicked(const QString& name)
{
    picked_name = name;
}

QSize ScreenArrangement::sizeHint() const
{
    return QSize(picture_width_px, picture_height_px);
}

void ScreenArrangement::fit()
{
    if (screens.isEmpty())
    {
        return;
    }
    QRect all = screens.first().at;
    QSize widest;
    QSize together;
    for (const ArrangedScreen& screen : screens)
    {
        all = all.united(screen.at);
        widest = widest.expandedTo(screen.at.size());
        together += screen.at.size();
    }
    // Small enough that the largest screen could be moved to either side of
    // all the others in a row or a column (DefaultDrawAllDisplaysProc).
    const QSize room = widest + together;
    ratio = std::min(double(drawn_width_px) / std::max(1, room.width()), double(height()) / std::max(1, room.height()));
    offset = QPointF((drawn_width_px - (all.x() * 2 + all.width()) * ratio) / 2,
        (height() - (all.y() * 2 + all.height()) * ratio) / 2);
}

QRectF ScreenArrangement::drawn(const QRect& at) const
{
    const auto placed = [](double value) { return std::floor(value + 0.5); };
    const QPointF corner(placed(at.x() * ratio + offset.x()), placed(at.y() * ratio + offset.y()));
    const QPointF end(
        placed((at.x() + at.width()) * ratio + offset.x()), placed((at.y() + at.height()) * ratio + offset.y()));
    return QRectF(corner, end);
}

QRectF ScreenArrangement::menuBarOf(const QRectF& screen) const
{
    return QRectF(screen.x(), screen.y(), screen.width(), menu_bar_px);
}

QPoint ScreenArrangement::besideOthers(const QRect& wanted, int index) const
{
    QList<QRect> others;
    for (int other = 0; other < screens.size(); other++)
    {
        if (other != index)
        {
            others << screens[other].at;
        }
    }
    return others.isEmpty() ? wanted.topLeft() : snapped(wanted, others, line_up_px);
}

int ScreenArrangement::screenAt(const QPointF& point) const
{
    // The one drawn last is on top.
    for (int index = screens.size() - 1; index >= 0; index--)
    {
        if (drawn(screens[index].at).contains(point))
        {
            return index;
        }
    }
    return -1;
}

void ScreenArrangement::paintEvent(QPaintEvent*)
{
    if (held < 0)
    {
        fit();
    }
    QPainter painter(this);
    const auto frame = [&](const QRectF& box, const QColor& color) {
        painter.fillRect(QRectF(box.x(), box.y(), box.width(), 1), color);
        painter.fillRect(QRectF(box.x(), box.bottom() - 1, box.width(), 1), color);
        painter.fillRect(QRectF(box.x(), box.y() + 1, 1, box.height() - 2), color);
        painter.fillRect(QRectF(box.right() - 1, box.y() + 1, 1, box.height() - 2), color);
    };
    painter.fillRect(rect(), background);

    // The held screen is drawn last, over the others.
    const int marked = holding_menu_bar ? screenAt(menu_bar_at) : held;
    QList<int> order;
    for (int index = 0; index < screens.size(); index++)
    {
        if (index != marked)
        {
            order.append(index);
        }
    }
    if (marked >= 0)
    {
        order.append(marked);
    }
    for (const int index : std::as_const(order))
    {
        const QRectF box = drawn(screens[index].at);
        painter.fillRect(box, screen_color);
        if (index == marked)
        {
            frame(box.adjusted(1, 1, -1, -1), held_line);
            frame(box.adjusted(2, 2, -2, -2), held_line);
        }
        frame(box, line);
        // While it is dragged the menu bar shows on the screen it would land on.
        if (holding_menu_bar ? index == marked : screens[index].name == main)
        {
            painter.fillRect(menuBarOf(box), index == marked ? held_bar_color : bar_color);
            frame(menuBarOf(box), line);
        }
    }
    if (holding_menu_bar && dragged)
    {
        QRectF bar = menuBarOf(drawn(screens[held].at));
        bar.moveTopLeft((bar.topLeft() + menu_bar_at - pressed_at).toPoint());
        painter.fillRect(bar, bar_color);
        frame(bar, line);
    }
    frame(rect(), border);
}

void ScreenArrangement::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton)
    {
        return;
    }
    fit();
    held = screenAt(event->position());
    if (held < 0)
    {
        return;
    }
    pressed_at = event->position();
    menu_bar_at = pressed_at;
    held_from = screens[held].at.topLeft();
    dragged = false;
    holding_menu_bar = screens[held].name == main && menuBarOf(drawn(screens[held].at)).contains(pressed_at);
    if (screens[held].name != picked_name)
    {
        picked_name = screens[held].name;
        emit picked(picked_name);
    }
    update();
}

void ScreenArrangement::mouseMoveEvent(QMouseEvent* event)
{
    if (held < 0)
    {
        return;
    }
    const QPointF moved = event->position() - pressed_at;
    if (!dragged && moved.manhattanLength() < QApplication::startDragDistance())
    {
        return;
    }
    dragged = true;
    if (holding_menu_bar)
    {
        menu_bar_at = event->position();
    }
    else
    {
        // It goes along the others' edges, never over them or away from them.
        QRect wanted = screens[held].at;
        wanted.moveTopLeft(held_from + (moved / ratio).toPoint());
        screens[held].at.moveTopLeft(besideOthers(wanted, held));
    }
    update();
}

void ScreenArrangement::mouseReleaseEvent(QMouseEvent* event)
{
    if (held < 0 || event->button() != Qt::LeftButton)
    {
        return;
    }
    int index = held;
    held = -1;
    // Screens plugged in or taken out meanwhile: the held one, if still there, keeps where it was dragged.
    if (has_waiting)
    {
        has_waiting = false;
        const ArrangedScreen moved = screens[index];
        screens = waiting;
        index = -1;
        for (int one = 0; one < screens.size(); one++)
        {
            if (screens[one].name == moved.name)
            {
                index = one;
                screens[one].at.moveTopLeft(moved.at.topLeft());
            }
        }
        if (index < 0)
        {
            holding_menu_bar = false;
            fit();
            update();
            return;
        }
    }
    if (holding_menu_bar)
    {
        holding_menu_bar = false;
        const int onto = screenAt(event->position());
        if (dragged && onto >= 0 && screens[onto].name != main)
        {
            main = screens[onto].name;
            emit mainChosen(main);
        }
        update();
        return;
    }
    if (!dragged || screens.size() < 2)
    {
        update();
        return;
    }

    QRect& moved = screens[index].at;
    moved.moveTopLeft(besideOthers(moved, index));
    QMap<QString, QRect> all;
    for (const ArrangedScreen& screen : screens)
    {
        all.insert(screen.name, screen.at);
    }
    fit();
    update();
    if (moved.topLeft() != held_from)
    {
        emit arranged(all);
    }
}
