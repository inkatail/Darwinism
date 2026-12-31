#include "menu_style.hpp"

#include <QApplication>
#include <QDebug>
#include <QFontMetrics>
#include <QHash>
#include <QImage>
#include <QLinearGradient>
#include <QMenu>
#include <QPainter>
#include <QStyleOptionMenuItem>

namespace
{
QString background_file;
QImage background_image;
bool background_loaded = false;

constexpr int item_height = 22;
constexpr int separator_height = 12;
constexpr int menu_vertical_margin = 4;
constexpr int menu_text_left = 20;
constexpr int menu_text_right = 18;
constexpr int menu_submenu_right = 39;
constexpr int menu_icon_width = 21;
constexpr int menu_shortcut_gap = 24;
constexpr int submenu_arrow_width = 11;
constexpr int submenu_arrow_height = 11;
constexpr int submenu_arrow_right_margin = 10;

QFont menuFont(const QWidget* widget)
{
    QFont font = widget ? widget->font() : QApplication::font();
    // 10.9's menu font is 14 points at the reference 72 dpi scale. The port's
    // widgets use pixel metrics, so 14 px is the corresponding 1x facet.
    font.setPixelSize(14);
    font.setHintingPreference(QFont::PreferNoHinting);
    return font;
}

const QImage& menuBackground()
{
    if (!background_loaded)
    {
        background_loaded = true;
        if (!background_file.isEmpty())
        {
            background_image = QImage(background_file);
            if (background_image.isNull())
            {
                qWarning() << "system-information: cannot load the menu background picture"
                           << background_file << "- using the plain fallback";
            }
        }
    }
    return background_image;
}

void drawNinePatch(QPainter* painter, const QRect& target, const QImage& image,
    int left, int top, int right, int bottom)
{
    if (target.isEmpty() || image.isNull())
    {
        return;
    }
    if (target.width() < left + right || target.height() < top + bottom
        || image.width() < left + right || image.height() < top + bottom)
    {
        painter->drawImage(target, image);
        return;
    }

    const int source_x[] = {0, left, image.width() - right};
    const int source_y[] = {0, top, image.height() - bottom};
    const int source_w[] = {left, image.width() - left - right, right};
    const int source_h[] = {top, image.height() - top - bottom, bottom};
    const int target_x[] = {target.left(), target.left() + left, target.left() + target.width() - right};
    const int target_y[] = {target.top(), target.top() + top, target.top() + target.height() - bottom};
    const int target_w[] = {left, target.width() - left - right, right};
    const int target_h[] = {top, target.height() - top - bottom, bottom};
    for (int row = 0; row < 3; ++row)
    {
        for (int column = 0; column < 3; ++column)
        {
            if (source_w[column] <= 0 || source_h[row] <= 0 || target_w[column] <= 0 || target_h[row] <= 0)
            {
                continue;
            }
            painter->drawImage(QRect(target_x[column], target_y[row], target_w[column], target_h[row]), image,
                QRect(source_x[column], source_y[row], source_w[column], source_h[row]));
        }
    }
}

void drawMenuSelection(QPainter* painter, const QRect& bounds)
{
    if (bounds.isEmpty())
    {
        return;
    }

    // HIStandardMenuView::DrawItem passes orientation zero, so HIToolbox
    // flips the context around the item. CoreUI DrawGradient(10051) then
    // paints only two horizontal hairlines (flags 8 and 1), never the
    // vertical edges. These are the default Aqua colors in device space.
    constexpr int hairline = 1;
    painter->fillRect(QRect(bounds.left(), bounds.top(), bounds.width(), hairline),
        QColor(88, 127, 238));
    painter->fillRect(QRect(bounds.left(), bounds.bottom() - hairline + 1, bounds.width(), hairline),
        QColor(13, 82, 235));

    const QRect interior = bounds.adjusted(0, hairline, 0, -hairline);
    if (interior.isEmpty())
    {
        return;
    }
    // CoreUI's axial shade ends at the exclusive bottom edge. After the
    // HIToolbox flip, color 331 is at the visual top and color 330 below it.
    QLinearGradient gradient(bounds.left(), interior.top(),
        bounds.left(), interior.top() + interior.height());
    gradient.setColorAt(0.0, QColor(99, 137, 248));
    gradient.setColorAt(1.0, QColor(33, 96, 246));
    painter->fillRect(interior, gradient);
}

QString shortcutText(const QString& qt)
{
    if (qt.isEmpty())
    {
        return qt;
    }
    QStringList parts = qt.split(QLatin1Char('+'));
    QString key = parts.takeLast();
    if (key.isEmpty() && qt.endsWith(QLatin1Char('+')))
    {
        key = QStringLiteral("+");
    }
    // Programs name shortcuts as Mac Qt code does: Ctrl is Command, Meta is
    // Control (docs/re/PARITY.md). The glyphs follow the roles, in the order
    // AppKit draws the modifiers: Control, Option, Shift, Command.
    QString modifiers;
    if (parts.contains(QLatin1String("Meta")))
    {
        modifiers += QChar(0x2303);
    }
    if (parts.contains(QLatin1String("Alt")))
    {
        modifiers += QChar(0x2325);
    }
    if (parts.contains(QLatin1String("Shift")))
    {
        modifiers += QChar(0x21e7);
    }
    if (parts.contains(QLatin1String("Ctrl")))
    {
        modifiers += QChar(0x2318);
    }
    static const QHash<QString, QString> names = {
        {QStringLiteral("Backspace"), QString(QChar(0x232b))}, {QStringLiteral("Del"), QString(QChar(0x2326))},
        {QStringLiteral("Delete"), QString(QChar(0x2326))}, {QStringLiteral("Return"), QString(QChar(0x21a9))},
        {QStringLiteral("Enter"), QString(QChar(0x2324))}, {QStringLiteral("Esc"), QString(QChar(0x238b))},
        {QStringLiteral("Tab"), QString(QChar(0x21e5))}, {QStringLiteral("Left"), QString(QChar(0x2190))},
        {QStringLiteral("Right"), QString(QChar(0x2192))}, {QStringLiteral("Up"), QString(QChar(0x2191))},
        {QStringLiteral("Down"), QString(QChar(0x2193))}, {QStringLiteral("PgUp"), QString(QChar(0x21de))},
        {QStringLiteral("PgDown"), QString(QChar(0x21df))}, {QStringLiteral("Home"), QString(QChar(0x2196))},
        {QStringLiteral("End"), QString(QChar(0x2198))}, {QStringLiteral("Space"), QStringLiteral("Space")},
    };
    return modifiers + names.value(key, key);
}

int itemTextLeft(const QStyleOptionMenuItem* item)
{
    return menu_text_left + (item && !item->icon.isNull() ? menu_icon_width : 0);
}

int itemTextRightMargin(const QStyleOptionMenuItem* item)
{
    return item && item->menuItemType == QStyleOptionMenuItem::SubMenu ? menu_submenu_right
                                                                       : menu_text_right;
}

int shortcutWidth(const QFontMetrics& metrics, const QString& shortcut)
{
    return shortcut.isEmpty() ? 0 : metrics.horizontalAdvance(shortcut) + menu_shortcut_gap;
}

QRect submenuArrowRect(const QRect& bounds)
{
    // REA's __HIThemeDrawMenuItemInternalWithRenderer measures an 11x11
    // CoreUI image, puts it 10 points from the trailing edge and centers it
    // vertically with ceil((item height - image height) / 2).
    const int x = bounds.right() - submenu_arrow_right_margin - submenu_arrow_width + 1;
    const int y = bounds.top() + qMax(0, (bounds.height() - submenu_arrow_height + 1) / 2);
    return QRect(x, y, submenu_arrow_width, submenu_arrow_height);
}

void drawSubmenuArrow(QPainter* painter, const QRect& canvas, const QColor& color)
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setPen(Qt::NoPen);
    painter->setBrush(color);
    // CoreUI supplies the actual image; this polygon remains a port approximation.
    // It now stays inside the recovered image canvas and position.
    const QPointF center = QRectF(canvas).center();
    const qreal half = 4.0;
    painter->drawPolygon(QPolygonF()
        << QPointF(center.x() - half * 0.6, center.y() - half)
        << QPointF(center.x() - half * 0.6, center.y() + half)
        << QPointF(center.x() + half * 0.7, center.y()));
    painter->restore();
}

} // namespace

MavericksReportMenuStyle::MavericksReportMenuStyle(QObject* parent)
    : QProxyStyle(QStringLiteral("fusion"))
{
    setParent(parent);
}

int MavericksReportMenuStyle::pixelMetric(PixelMetric metric, const QStyleOption* option,
    const QWidget* widget) const
{
    switch (metric)
    {
    case PM_MenuPanelWidth:
    case PM_MenuDesktopFrameWidth:
    case PM_MenuHMargin:
        return 0;
    case PM_MenuVMargin:
        // HIThemeDrawMenuBackgroundWithRenderer expands the content rectangle
        // by four points above and below before drawing the menu background.
        return menu_vertical_margin;
    default:
        return QProxyStyle::pixelMetric(metric, option, widget);
    }
}

QSize MavericksReportMenuStyle::sizeFromContents(ContentsType type, const QStyleOption* option,
    const QSize& size, const QWidget* widget) const
{
    if (type != CT_MenuItem)
    {
        return QProxyStyle::sizeFromContents(type, option, size, widget);
    }
    const auto* item = qstyleoption_cast<const QStyleOptionMenuItem*>(option);
    if (item && item->menuItemType == QStyleOptionMenuItem::Separator)
    {
        return QSize(size.width(), separator_height);
    }

    int width = size.width() + 46;
    if (item)
    {
        const QFontMetrics metrics(menuFont(widget));
        QString text = item->text;
        QString shortcut;
        const int tab = text.indexOf(QLatin1Char('\t'));
        if (tab >= 0)
        {
            shortcut = shortcutText(text.mid(tab + 1));
            text = text.left(tab);
        }
        text.remove(QLatin1Char('&'));
        // Keep measurement and drawing on the same horizontal layout. In
        // particular, AppKit reserves 39 points for a hierarchical item;
        // using the old generic 34 here clipped long submenu titles.
        width = qMax(width, itemTextLeft(item) + metrics.horizontalAdvance(text)
                            + itemTextRightMargin(item) + shortcutWidth(metrics, shortcut));
    }
    // NSMenuItemCell calcSize: max(14, title/image height) + 5. The recovered
    // 14 px menu font has a 17 px line; the port uses the resulting 22 px row.
    return QSize(width, item_height);
}

void MavericksReportMenuStyle::drawPrimitive(PrimitiveElement element, const QStyleOption* option,
    QPainter* painter, const QWidget* widget) const
{
    if (element == PE_FrameMenu)
    {
        // The recovered allround artifact has antialiased edges and no border.
        return;
    }
    if (element == PE_PanelMenu)
    {
        // CoreUI image 943: 20x20, slicing columns 4/12/4 and rows 5/11/4.
        // Its interior is #F7F7F7 with alpha 251/255, not an opaque fill.
        const QImage& background = menuBackground();
        if (!background.isNull())
        {
            drawNinePatch(painter, option->rect, background, 4, 5, 4, 4);
            return;
        }
        // No theme picture (the Theme Installer has not run, or the theme
        // carries none): paint the recovered interior colour at its recovered
        // alpha with the artifact's rounded corners, procedurally, so no
        // Apple file is needed in this repository.
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing, true);
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor(247, 247, 247, 251));
        painter->drawRoundedRect(QRectF(option->rect), 5.0, 5.0);
        painter->restore();
        return;
    }
    QProxyStyle::drawPrimitive(element, option, painter, widget);
}

void MavericksReportMenuStyle::drawControl(ControlElement element, const QStyleOption* option,
    QPainter* painter, const QWidget* widget) const
{
    if (element != CE_MenuItem)
    {
        QProxyStyle::drawControl(element, option, painter, widget);
        return;
    }
    const auto* item = qstyleoption_cast<const QStyleOptionMenuItem*>(option);
    if (!item)
    {
        return;
    }
    const QRect bounds = option->rect;
    if (item->menuItemType == QStyleOptionMenuItem::Separator)
    {
        // Light CoreUI separator: one black 0.1-alpha line, one pixel high,
        // vertically centered and inset by one pixel on each side.
        const int y = bounds.top() + (bounds.height() - 1) / 2;
        painter->fillRect(QRect(bounds.left() + 1, y, bounds.width() - 2, 1), QColor(0, 0, 0, 26));
        return;
    }

    const bool enabled = option->state & State_Enabled;
    const bool selected = (option->state & State_Selected) && enabled;
    if (selected)
    {
        drawMenuSelection(painter, bounds);
    }

    const QColor foreground = selected ? QColor(Qt::white)
        : enabled ? QColor(Qt::black) : QColor(160, 160, 160);
    painter->save();
    painter->setFont(menuFont(widget));
    painter->setPen(foreground);

    // HIThemeDrawMenuItem returns a content rectangle with two pixels removed
    // at the bottom; an icon changes that to one at the top and three below.
    QRect content = bounds.adjusted(0, 0, 0, -2);
    if (!item->icon.isNull())
    {
        content = bounds.adjusted(0, 1, 0, -3);
    }
    if (item->checked && item->checkType != QStyleOptionMenuItem::NotCheckable)
    {
        painter->drawText(QRect(bounds.left() + 5, content.top(), 14, content.height()),
            Qt::AlignCenter | Qt::TextSingleLine, QString(QChar(0x2713)));
    }

    QString text = item->text;
    QString shortcut;
    const int tab = text.indexOf(QLatin1Char('\t'));
    if (tab >= 0)
    {
        shortcut = shortcutText(text.mid(tab + 1));
        text = text.left(tab);
    }
    text.remove(QLatin1Char('&'));
    const int left = bounds.left() + itemTextLeft(item);
    if (!item->icon.isNull())
    {
        const int icon_size = 16;
        item->icon.paint(painter, QRect(bounds.left() + menu_text_left,
                                     content.top() + (content.height() - icon_size) / 2,
                                     icon_size, icon_size),
            Qt::AlignCenter, enabled ? QIcon::Normal : QIcon::Disabled);
    }
    const int right_margin = itemTextRightMargin(item);
    const int shortcut_width = shortcutWidth(painter->fontMetrics(), shortcut);
    const int right = bounds.right() - right_margin - shortcut_width;
    const QRect text_rect(left, content.top(), qMax(0, right - left + 1), content.height());
    painter->setClipRect(text_rect);
    painter->drawText(text_rect, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, text);
    painter->setClipping(false);
    if (!shortcut.isEmpty())
    {
        painter->drawText(QRect(bounds.left(), content.top(), bounds.width() - right_margin, content.height()),
            Qt::AlignRight | Qt::AlignVCenter | Qt::TextSingleLine, shortcut);
    }
    if (item->menuItemType == QStyleOptionMenuItem::SubMenu)
    {
        drawSubmenuArrow(painter, submenuArrowRect(bounds), foreground);
    }
    painter->restore();
}

void setMavericksReportMenuBackground(const QString& file)
{
    background_file = file;
    background_image = QImage();
    background_loaded = false;
}

void configureMavericksReportContextMenu(QMenu* menu)
{
    if (!menu)
    {
        return;
    }
    QList<QMenu*> menus = menu->findChildren<QMenu*>();
    menus.prepend(menu);
    for (QMenu* current : menus)
    {
        if (current->property("_mavericks_report_menu").toBool())
        {
            continue;
        }
        current->setProperty("_mavericks_report_menu", true);
        current->setStyle(new MavericksReportMenuStyle(current));
        current->setFont(menuFont(current));
        current->setAttribute(Qt::WA_TranslucentBackground, true);
        current->setAttribute(Qt::WA_OpaquePaintEvent, false);
        current->setAutoFillBackground(false);

        // Mavericks keeps this light Aqua facet even when the desktop's menu
        // bar is dark. Do not inherit a Linux dark palette into this menu.
        QPalette palette = current->palette();
        for (QPalette::ColorGroup group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled})
        {
            const QColor text = group == QPalette::Disabled ? QColor(160, 160, 160) : QColor(Qt::black);
            palette.setColor(group, QPalette::Window, QColor(247, 247, 247, 251));
            palette.setColor(group, QPalette::WindowText, text);
            palette.setColor(group, QPalette::Text, text);
            palette.setColor(group, QPalette::ButtonText, text);
            palette.setColor(group, QPalette::HighlightedText, QColor(Qt::white));
        }
        current->setPalette(palette);
    }
}
