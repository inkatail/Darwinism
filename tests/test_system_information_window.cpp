// Offscreen interaction checks for the Mavericks System Information window.
// No user settings, windows or screens are read or captured.

#include "window.hpp"
#include "session.hpp"
#include "report.hpp"
#include "report_text.hpp"
#include "menu_style.hpp"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QColorDialog>
#include <QContextMenuEvent>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFontDialog>
#include <QHeaderView>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLineEdit>
#include <QLocale>
#include <QMenu>
#include <QMenuBar>
#include <QPainter>
#include <QPointer>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStandardPaths>
#include <QStyleOptionMenuItem>
#include <QSysInfo>
#include <QTemporaryDir>
#include <QTest>
#include <QTextEdit>
#include <QTextBlock>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>

#include <cmath>
#include <cstdio>
#include <functional>

#define CHECK(condition) do { if (!(condition)) { \
    std::fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #condition); return 1; \
} } while (0)

static QAction* action(SystemInformationWindow& window, const QString& text)
{
    for (QAction* candidate : window.findChildren<QAction*>())
    {
        if (candidate->text() == text)
        {
            return candidate;
        }
    }
    return nullptr;
}

static QAction* menuAction(SystemInformationWindow& window, const QString& menu_title, const QString& text)
{
    for (QMenu* menu : window.findChildren<QMenu*>())
    {
        if (menu->title() != menu_title)
        {
            continue;
        }
        for (QAction* candidate : menu->actions())
        {
            if (candidate->text() == text)
            {
                return candidate;
            }
        }
    }
    return nullptr;
}

static QTreeWidgetItem* sectionItem(QTreeWidget* sidebar, const QString& name)
{
    for (int index = 0; index < sidebar->topLevelItemCount(); ++index)
    {
        QTreeWidgetItem* item = sidebar->topLevelItem(index);
        if (item->text(0) == name)
        {
            return item;
        }
    }
    return nullptr;
}

static const ReportSection* sectionNamed(const QList<ReportSection>& sections, const QString& name)
{
    for (const ReportSection& section : sections)
    {
        if (section.name == name)
        {
            return &section;
        }
    }
    return nullptr;
}

static bool hasPart(const ReportSection* section, const QString& name)
{
    if (!section)
    {
        return false;
    }
    for (const ReportPart& part : section->parts)
    {
        if (part.name == name)
        {
            return true;
        }
    }
    return false;
}

static bool itemTitlesInOrder(const QString& text, const QList<ReportItem>& items)
{
    int previous = -1;
    for (const ReportItem& item : items)
    {
        if (item.name.isEmpty())
        {
            continue;
        }
        const int position = text.indexOf(item.name + QLatin1Char(':'), previous + 1);
        if (position <= previous)
        {
            return false;
        }
        previous = position;
    }
    return true;
}

struct SystemInformationWindowTestAccess
{
    static void showDetails(SystemInformationWindow& window, const ReportItem& item)
    {
        window.showDetails(item);
    }

    static bool shouldUseTextView(int column_count, const QList<ReportItem>& items)
    {
        return SystemInformationWindow::shouldUseTextView(column_count, items);
    }

    static void showItems(SystemInformationWindow& window, const QList<ReportItem>& items,
        const QString& note = QString())
    {
        window.shown_note = note;
        window.showItems(items, -1);
    }

    static void setContentsItems(SystemInformationWindow& window, const QList<ReportItem>& items)
    {
        const QSignalBlocker quiet(window.contents);
        window.contents->clear();
        window.contents->setColumnCount(1);
        window.shown_items.clear();
        window.shown_columns.clear();
        window.fillContents(items, nullptr);
        window.contents->expandAll();
        window.numberRows();
        window.list_shown = true;
        window.contents->setVisible(true);
    }

    static void sortContents(SystemInformationWindow& window, int column, Qt::SortOrder order)
    {
        window.sortContents(column, order);
    }

    static void resetContentsSort(SystemInformationWindow& window)
    {
        window.resetContentsSort();
    }

    static void showPath(SystemInformationWindow& window, int index)
    {
        window.showPath(index);
    }
};

int main(int argc, char** argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication application(argc, argv);
    QFont font = QApplication::font();
    font.setPixelSize(13);
    QApplication::setFont(font);

    // The pixel assertions below describe Mavericks' light facets. Pin an
    // explicit light palette so the ambient desktop's theme (this test can
    // run inside a live dark session) cannot change which branch the custom
    // widgets paint or what the grabs contain.
    QPalette light_palette;
    light_palette.setColor(QPalette::Window, QColor(240, 240, 240));
    light_palette.setColor(QPalette::WindowText, QColor(0, 0, 0));
    light_palette.setColor(QPalette::Base, QColor(255, 255, 255));
    light_palette.setColor(QPalette::Text, QColor(0, 0, 0));
    light_palette.setColor(QPalette::Button, QColor(240, 240, 240));
    light_palette.setColor(QPalette::ButtonText, QColor(0, 0, 0));
    light_palette.setColor(QPalette::Highlight, QColor(48, 140, 198));
    light_palette.setColor(QPalette::HighlightedText, QColor(255, 255, 255));
    QApplication::setPalette(light_palette);

    // The report's app-local menu style uses the recovered CoreUI pixels, not
    // the shared Aqua style's approximate white fill, flat metrics or gradient.
    // The background picture itself comes from the active theme, extracted
    // from the user's own installer by the Theme Installer; no Apple file is
    // compiled into this test. A synthetic facet with the recovered geometry
    // stands in for it, and the style must copy it unchanged.
    QTemporaryDir menu_art_folder;
    CHECK(menu_art_folder.isValid());
    const QString menu_art_path = menu_art_folder.filePath(QStringLiteral("menu-allround.png"));
    {
        QImage facet(20, 20, QImage::Format_ARGB32);
        facet.fill(Qt::transparent);
        QPainter facet_painter(&facet);
        facet_painter.setRenderHint(QPainter::Antialiasing, true);
        facet_painter.setPen(Qt::NoPen);
        facet_painter.setBrush(QColor(247, 247, 247, 251));
        facet_painter.drawRoundedRect(QRectF(0, 0, 20, 20), 5.0, 5.0);
        facet_painter.end();
        CHECK(facet.save(menu_art_path));
    }
    setMavericksReportMenuBackground(menu_art_path);
    MavericksReportMenuStyle menu_style;
    QStyleOption menu_background_option;
    menu_background_option.rect = QRect(0, 0, 20, 20);
    QImage menu_background(20, 20, QImage::Format_ARGB32);
    menu_background.fill(Qt::transparent);
    {
        QPainter painter(&menu_background);
        menu_style.drawPrimitive(QStyle::PE_PanelMenu, &menu_background_option, &painter);
    }
    const QImage expected_background = QImage(menu_art_path).convertToFormat(QImage::Format_ARGB32);
    CHECK(menu_background == expected_background);
    CHECK(menu_background.pixelColor(10, 10) == QColor(247, 247, 247, 251));
    CHECK(menu_background.pixelColor(0, 0).alpha() == 0);

    // Without a theme picture, or with one that does not load, the style
    // paints the recovered interior colour procedurally and keeps working.
    for (const QString& file : {QString(), menu_art_folder.filePath(QStringLiteral("missing.png"))})
    {
        setMavericksReportMenuBackground(file);
        QImage fallback_background(20, 20, QImage::Format_ARGB32);
        fallback_background.fill(Qt::transparent);
        {
            QPainter painter(&fallback_background);
            menu_style.drawPrimitive(QStyle::PE_PanelMenu, &menu_background_option, &painter);
        }
        CHECK(fallback_background.pixelColor(10, 10) == QColor(247, 247, 247, 251));
        CHECK(fallback_background.pixelColor(0, 0).alpha() == 0);
    }
    setMavericksReportMenuBackground(QString());

    QStyleOptionMenuItem selection_option;
    selection_option.rect = QRect(0, 0, 11, 22);
    selection_option.state = QStyle::State_Enabled | QStyle::State_Selected;
    selection_option.menuItemType = QStyleOptionMenuItem::Normal;
    QImage selection(11, 22, QImage::Format_ARGB32);
    selection.fill(Qt::transparent);
    {
        QPainter painter(&selection);
        menu_style.drawControl(QStyle::CE_MenuItem, &selection_option, &painter);
    }
    // REA/IDA recovered CoreUI DrawGradient(10051), not the similarly named
    // menu-selection artifact: two horizontal hairlines and no vertical border.
    for (int x = 0; x < 11; ++x)
    {
        CHECK(selection.pixelColor(x, 0) == QColor(88, 127, 238));
        CHECK(selection.pixelColor(x, 21) == QColor(13, 82, 235));
    }
    const auto expected_gradient = [](int y) {
        // CoreGraphics samples the 20-point axial shade at pixel centers.
        const qreal t = (static_cast<qreal>(y) + 0.5 - 1.0) / 20.0;
        const auto channel = [t](int top, int bottom) {
            return qRound(top + (bottom - top) * t);
        };
        return QColor(channel(99, 33), channel(137, 96), channel(248, 246));
    };
    for (int y = 1; y < 21; ++y)
    {
        const QColor expected = expected_gradient(y);
        CHECK(selection.pixelColor(0, y) == expected);
        CHECK(selection.pixelColor(5, y) == expected);
        CHECK(selection.pixelColor(10, y) == expected);
    }
    CHECK(selection.pixelColor(5, 1) != selection.pixelColor(5, 20));
    for (int y = 0; y < 22; ++y)
    {
        for (int x = 0; x < 11; ++x)
        {
            CHECK(selection.pixelColor(x, y) != QColor(0, 72, 231));
        }
    }

    // Widening changes only the horizontal extent. In particular, the old
    // nine-patch's dark left/right outline must not reappear at the edges.
    selection_option.rect = QRect(0, 0, 31, 22);
    QImage wide_selection(31, 22, QImage::Format_ARGB32);
    wide_selection.fill(Qt::transparent);
    {
        QPainter painter(&wide_selection);
        menu_style.drawControl(QStyle::CE_MenuItem, &selection_option, &painter);
    }
    for (int y = 0; y < 22; ++y)
    {
        CHECK(wide_selection.pixelColor(0, y) == wide_selection.pixelColor(15, y));
        CHECK(wide_selection.pixelColor(30, y) == wide_selection.pixelColor(15, y));
        CHECK(wide_selection.pixelColor(15, y) == selection.pixelColor(5, y));
    }

    QStyleOptionMenuItem separator_option;
    separator_option.rect = QRect(0, 0, 20, 12);
    separator_option.menuItemType = QStyleOptionMenuItem::Separator;
    QImage separator(20, 12, QImage::Format_ARGB32);
    separator.fill(Qt::transparent);
    {
        QPainter painter(&separator);
        menu_style.drawControl(QStyle::CE_MenuItem, &separator_option, &painter);
    }
    CHECK(separator.pixelColor(0, 5).alpha() == 0);
    CHECK(separator.pixelColor(1, 5) == QColor(0, 0, 0, 26));
    CHECK(separator.pixelColor(18, 5) == QColor(0, 0, 0, 26));
    CHECK(separator.pixelColor(19, 5).alpha() == 0);
    CHECK(separator.pixelColor(1, 4).alpha() == 0);
    CHECK(menu_style.sizeFromContents(QStyle::CT_MenuItem, &selection_option, QSize(40, 17), nullptr).height() == 22);
    CHECK(menu_style.sizeFromContents(QStyle::CT_MenuItem, &separator_option, QSize(40, 17), nullptr).height() == 12);
    CHECK(menu_style.pixelMetric(QStyle::PM_MenuVMargin) == 4);
    CHECK(menu_style.pixelMetric(QStyle::PM_MenuPanelWidth) == 0);

    QStyleOptionMenuItem mnemonic_option;
    mnemonic_option.rect = QRect(0, 0, 100, 22);
    mnemonic_option.state = QStyle::State_Enabled;
    mnemonic_option.menuItemType = QStyleOptionMenuItem::Normal;
    mnemonic_option.text = QStringLiteral("A&B");
    QStyleOptionMenuItem plain_option = mnemonic_option;
    plain_option.text = QStringLiteral("AB");
    CHECK(menu_style.sizeFromContents(QStyle::CT_MenuItem, &mnemonic_option, QSize(40, 17), nullptr).width()
        == menu_style.sizeFromContents(QStyle::CT_MenuItem, &plain_option, QSize(40, 17), nullptr).width());
    QImage mnemonic_image(100, 22, QImage::Format_ARGB32);
    QImage plain_image(100, 22, QImage::Format_ARGB32);
    mnemonic_image.fill(Qt::transparent);
    plain_image.fill(Qt::transparent);
    {
        QPainter mnemonic_painter(&mnemonic_image);
        QPainter plain_painter(&plain_image);
        menu_style.drawControl(QStyle::CE_MenuItem, &mnemonic_option, &mnemonic_painter);
        menu_style.drawControl(QStyle::CE_MenuItem, &plain_option, &plain_painter);
    }
    CHECK(mnemonic_image == plain_image);

    QFont menu_font = QApplication::font();
    menu_font.setPixelSize(14);
    menu_font.setHintingPreference(QFont::PreferNoHinting);
    const QFontMetrics menu_metrics(menu_font);
    QStyleOptionMenuItem long_submenu_option;
    long_submenu_option.state = QStyle::State_Enabled;
    long_submenu_option.menuItemType = QStyleOptionMenuItem::SubMenu;
    long_submenu_option.text = QStringLiteral("Spelling and Grammar");
    const int long_text_width = menu_metrics.horizontalAdvance(long_submenu_option.text);
    const QSize long_submenu_size = menu_style.sizeFromContents(
        QStyle::CT_MenuItem, &long_submenu_option, QSize(40, 17), nullptr);
    // AppKit reserves 39 points for the hierarchical image. The title must
    // fit beside it rather than being clipped by a generic smaller margin.
    CHECK(long_submenu_size.width() >= 20 + long_text_width + 39);
    CHECK(long_submenu_size.height() == 22);

    long_submenu_option.rect = QRect(0, 0, long_submenu_size.width(), 22);
    QImage submenu_image(long_submenu_size.width(), 22, QImage::Format_ARGB32);
    submenu_image.fill(Qt::transparent);
    {
        QPainter painter(&submenu_image);
        menu_style.drawControl(QStyle::CE_MenuItem, &long_submenu_option, &painter);
    }
    // REA recovered an 11x11 CoreUI canvas, 10 points from the trailing edge,
    // vertically centered with ceil((22 - 11) / 2) = 6.
    const QRect arrow_canvas(long_submenu_size.width() - 21, 6, 11, 11);
    bool arrow_pixel_seen = false;
    for (int y = 0; y < 22; ++y)
    {
        for (int x = long_submenu_size.width() - 39; x < long_submenu_size.width(); ++x)
        {
            if (submenu_image.pixelColor(x, y).alpha() == 0)
            {
                continue;
            }
            arrow_pixel_seen = true;
            CHECK(arrow_canvas.contains(x, y));
        }
    }
    CHECK(arrow_pixel_seen);

    QStyleOptionMenuItem shortcut_option;
    shortcut_option.state = QStyle::State_Enabled;
    shortcut_option.menuItemType = QStyleOptionMenuItem::Normal;
    shortcut_option.text = QStringLiteral("A long title\tC");
    const int shortcut_width = menu_metrics.horizontalAdvance(QStringLiteral("C")) + 24;
    const QSize shortcut_size = menu_style.sizeFromContents(
        QStyle::CT_MenuItem, &shortcut_option, QSize(40, 17), nullptr);
    CHECK(shortcut_size.width() >= 20 + menu_metrics.horizontalAdvance(QStringLiteral("A long title"))
            + 18 + shortcut_width);

    QMenu styled_root;
    QMenu* styled_submenu = styled_root.addMenu(QStringLiteral("Submenu"));
    QMenu unrelated_menu;
    QStyle* unrelated_style = unrelated_menu.style();
    QPalette dark_palette;
    dark_palette.setColor(QPalette::Active, QPalette::WindowText, Qt::white);
    dark_palette.setColor(QPalette::Active, QPalette::Window, QColor(30, 30, 30));
    styled_root.setPalette(dark_palette);
    styled_submenu->setPalette(dark_palette);
    configureMavericksReportContextMenu(&styled_root);
    CHECK(dynamic_cast<MavericksReportMenuStyle*>(styled_root.style()));
    CHECK(dynamic_cast<MavericksReportMenuStyle*>(styled_submenu->style()));
    CHECK(styled_root.font().pixelSize() == 14 && styled_submenu->font().pixelSize() == 14);
    CHECK(styled_root.testAttribute(Qt::WA_TranslucentBackground));
    CHECK(styled_submenu->testAttribute(Qt::WA_TranslucentBackground));
    CHECK(styled_root.palette().color(QPalette::Active, QPalette::WindowText) == QColor(Qt::black));
    CHECK(styled_root.palette().color(QPalette::Active, QPalette::Window) == QColor(247, 247, 247, 251));
    CHECK(unrelated_menu.style() == unrelated_style);
    styled_root.resize(120, styled_root.sizeHint().height());
    styled_root.show();
    application.processEvents();
    const QImage grabbed_menu = styled_root.grab().toImage().convertToFormat(QImage::Format_ARGB32);
    CHECK(grabbed_menu.pixelColor(0, 0).alpha() == 0);
    CHECK(grabbed_menu.pixelColor(2, 15) == QColor(247, 247, 247, 251));
    styled_root.hide();

    // Recursive reporter items retain final-_items semantics and stable
    // identities even when two devices have exactly the same display name.
    const auto make_item = [](const QString& name) {
        ReportItem item;
        item.name = name;
        return item;
    };
    CHECK(is_thunderbolt_domain(QStringLiteral("domain0")));
    CHECK(is_thunderbolt_domain(QStringLiteral("domain42")));
    CHECK(!is_thunderbolt_domain(QStringLiteral("domain0.0")));
    CHECK(!is_thunderbolt_domain(QStringLiteral("domain")));
    CHECK(!is_thunderbolt_domain(QStringLiteral("domainX")));
    CHECK(!is_thunderbolt_domain(QStringLiteral("0-0")));
    const QStringList device_order = {"domain0", "0-1", "0-2", "0-1-1", "0-2-1", "orphan"};
    QMap<QString, ReportItem> device_items;
    device_items.insert(QStringLiteral("domain0"), make_item(QStringLiteral("Thunderbolt Bus")));
    device_items.insert(QStringLiteral("0-1"), make_item(QStringLiteral("Dock")));
    device_items.insert(QStringLiteral("0-2"), make_item(QStringLiteral("Dock")));
    device_items.insert(QStringLiteral("0-1-1"), make_item(QStringLiteral("Device")));
    device_items.insert(QStringLiteral("0-2-1"), make_item(QStringLiteral("Device")));
    device_items.insert(QStringLiteral("orphan"), make_item(QStringLiteral("Orphan")));
    device_items.insert(QStringLiteral("ignored"), make_item(QStringLiteral("Ignored")));
    QMap<QString, QString> device_parents = {
        {QStringLiteral("domain0"), QStringLiteral("ignored")},
        {QStringLiteral("0-1"), QStringLiteral("domain0")},
        {QStringLiteral("0-2"), QStringLiteral("domain0")},
        {QStringLiteral("0-1-1"), QStringLiteral("0-1")},
        {QStringLiteral("0-2-1"), QStringLiteral("0-2")},
        {QStringLiteral("orphan"), QStringLiteral("missing")},
    };
    const QList<ReportItem> device_roots = rooted_report_items(device_order, device_items, device_parents);
    CHECK(device_roots.size() == 2);
    const ReportItem& bus = device_roots.at(0);
    CHECK(bus.name == QLatin1String("Thunderbolt Bus") && bus.identifier == QLatin1String("domain0"));
    CHECK(bus.has_items && bus.children.size() == 2 && bus.group_row == -1);
    const ReportItem& first_dock = bus.children.at(0);
    const ReportItem& second_dock = bus.children.at(1);
    CHECK(first_dock.name == second_dock.name);
    CHECK(first_dock.identifier == QLatin1String("0-1") && second_dock.identifier == QLatin1String("0-2"));
    CHECK(first_dock.trail == QStringList{"Thunderbolt Bus"});
    CHECK(first_dock.trail_identifiers == QStringList{"domain0"});
    CHECK(second_dock.trail_identifiers == QStringList{"domain0"});
    CHECK(first_dock.children.size() == 1 && second_dock.children.size() == 1);
    const ReportItem& first_device = first_dock.children.at(0);
    const ReportItem& second_device = second_dock.children.at(0);
    CHECK(first_device.trail == QStringList({"Thunderbolt Bus", "Dock"}));
    CHECK(first_device.trail_identifiers == QStringList({"domain0", "0-1"}));
    CHECK(second_device.trail_identifiers == QStringList({"domain0", "0-2"}));
    CHECK(!first_device.has_items && !second_device.has_items);
    CHECK(reportItemKey(first_dock) != reportItemKey(second_dock));
    CHECK(reportItemKey(first_device) != reportItemKey(second_device));
    CHECK(device_roots.at(1).name == QLatin1String("Orphan"));

    // Existing final children reconcile has_items, array-property children do
    // not, and pre-existing child trails are not rewritten by this helper.
    ReportItem preexisting = make_item(QStringLiteral("Root"));
    preexisting.group_row = 7;
    ReportItem tree_final_child = make_item(QStringLiteral("Final"));
    tree_final_child.group_row = -1;
    tree_final_child.trail = QStringList{"Already rooted"};
    preexisting.children.append(tree_final_child);
    ReportItem group_child = make_item(QStringLiteral("Group"));
    group_child.group_row = 3;
    preexisting.children.append(group_child);
    ReportItem tree_present_empty = make_item(QStringLiteral("Present empty"));
    tree_present_empty.has_items = true;
    QMap<QString, ReportItem> preexisting_items = {
        {QStringLiteral("A"), preexisting}, {QStringLiteral("E"), tree_present_empty},
    };
    const QList<ReportItem> preexisting_roots = rooted_report_items(
        {"A", "E"}, preexisting_items, {});
    CHECK(preexisting_roots.size() == 2);
    CHECK(preexisting_roots.at(0).group_row == -1 && preexisting_roots.at(0).has_items);
    CHECK(preexisting_roots.at(0).children.size() == 2);
    CHECK(preexisting_roots.at(0).children.at(0).trail == QStringList{"Already rooted"});
    CHECK(preexisting_roots.at(1).has_items && preexisting_roots.at(1).children.isEmpty());

    // Detail filtering keeps group_row attached to the same property and
    // removes children whose array-valued property itself was filtered out.
    ReportItem detail_parent = make_item(QStringLiteral("Parent"));
    ReportRow keep_row;
    keep_row.label = QStringLiteral("Keep");
    detail_parent.rows.append(keep_row);
    ReportRow removed_row;
    removed_row.label = QStringLiteral("Removed");
    removed_row.detail_level = 1;
    detail_parent.rows.append(removed_row);
    ReportRow shifted_row;
    shifted_row.label = QStringLiteral("Shifted");
    shifted_row.detail_level = 0;
    detail_parent.rows.append(shifted_row);
    ReportItem detail_final = make_item(QStringLiteral("Final"));
    detail_final.group_row = -1;
    ReportItem detail_removed = make_item(QStringLiteral("Removed child"));
    detail_removed.group_row = 1;
    ReportItem detail_shifted = make_item(QStringLiteral("Shifted child"));
    detail_shifted.group_row = 2;
    detail_parent.children = {detail_final, detail_removed, detail_shifted};
    detail_parent.has_items = true;
    const ReportItem filtered_detail = reportItemAtDetail(detail_parent, 0);
    CHECK(filtered_detail.rows.size() == 2);
    CHECK(filtered_detail.rows.at(0).label == QLatin1String("Keep"));
    CHECK(filtered_detail.rows.at(1).label == QLatin1String("Shifted"));
    CHECK(filtered_detail.children.size() == 2);
    CHECK(filtered_detail.children.at(0).name == QLatin1String("Final"));
    CHECK(filtered_detail.children.at(0).group_row == -1);
    CHECK(filtered_detail.children.at(1).name == QLatin1String("Shifted child"));
    CHECK(filtered_detail.children.at(1).group_row == 1);
    CHECK(filtered_detail.has_items);

    // Cycles, incoming branches, self-loops and duplicate order entries never
    // recurse forever or emit a device twice.
    QMap<QString, ReportItem> cycle_items = {
        {QStringLiteral("A"), make_item(QStringLiteral("A"))},
        {QStringLiteral("B"), make_item(QStringLiteral("B"))},
        {QStringLiteral("C"), make_item(QStringLiteral("C"))},
    };
    const QMap<QString, QString> cycle_parents = {
        {QStringLiteral("A"), QStringLiteral("B")},
        {QStringLiteral("B"), QStringLiteral("A")},
        {QStringLiteral("C"), QStringLiteral("A")},
    };
    const QList<ReportItem> cycle_roots = rooted_report_items({"A", "B", "C", "A"}, cycle_items, cycle_parents);
    CHECK(cycle_roots.size() == 1);
    int cycle_count = 0;
    std::function<void(const QList<ReportItem>&)> count_cycle = [&](const QList<ReportItem>& items) {
        for (const ReportItem& item : items)
        {
            ++cycle_count;
            count_cycle(item.children);
        }
    };
    count_cycle(cycle_roots);
    CHECK(cycle_count == 3);
    QMap<QString, ReportItem> self_items = {
        {QStringLiteral("S"), make_item(QStringLiteral("S"))},
        {QStringLiteral("T"), make_item(QStringLiteral("T"))},
    };
    const QList<ReportItem> self_roots = rooted_report_items({"S", "T"}, self_items,
        {{QStringLiteral("S"), QStringLiteral("S")}, {QStringLiteral("T"), QStringLiteral("S")}});
    CHECK(self_roots.size() == 1 && self_roots.at(0).identifier == QLatin1String("S"));
    CHECK(self_roots.at(0).children.size() == 1
        && self_roots.at(0).children.at(0).identifier == QLatin1String("T"));

    // Canonical sysfs ancestry respects path-component boundaries and never
    // falls back to inventing fwX.Y nesting for flat sibling entries.
    QTemporaryDir sysfs_folder;
    CHECK(sysfs_folder.isValid());
    const QString devices_path = sysfs_folder.filePath(QStringLiteral("devices"));
    const QString bus_path = sysfs_folder.filePath(QStringLiteral("bus"));
    CHECK(QDir().mkpath(devices_path + QStringLiteral("/domain0/0-1/0-1-1")));
    CHECK(QDir().mkpath(devices_path + QStringLiteral("/domain0/0-10")));
    CHECK(QDir().mkpath(devices_path + QStringLiteral("/fw0")));
    CHECK(QDir().mkpath(devices_path + QStringLiteral("/fw0.0")));
    CHECK(QDir().mkpath(bus_path));
    const auto link_device = [&](const QString& target, const QString& name) {
        return QFile::link(devices_path + QLatin1Char('/') + target, bus_path + QLatin1Char('/') + name);
    };
    CHECK(link_device(QStringLiteral("domain0"), QStringLiteral("domain0")));
    CHECK(link_device(QStringLiteral("domain0/0-1"), QStringLiteral("0-1")));
    CHECK(link_device(QStringLiteral("domain0/0-1/0-1-1"), QStringLiteral("0-1-1")));
    CHECK(link_device(QStringLiteral("domain0/0-10"), QStringLiteral("0-10")));
    CHECK(link_device(QStringLiteral("fw0"), QStringLiteral("fw0")));
    CHECK(link_device(QStringLiteral("fw0.0"), QStringLiteral("fw0.0")));
    const QStringList sysfs_order = {"domain0", "0-1", "0-1-1", "0-10", "fw0", "fw0.0"};
    const QMap<QString, QString> sysfs_parents = canonical_sysfs_parents(sysfs_order, bus_path);
    CHECK(sysfs_parents.value(QStringLiteral("0-1")) == QLatin1String("domain0"));
    CHECK(sysfs_parents.value(QStringLiteral("0-1-1")) == QLatin1String("0-1"));
    CHECK(sysfs_parents.value(QStringLiteral("0-10")) == QLatin1String("domain0"));
    CHECK(!sysfs_parents.contains(QStringLiteral("fw0")));
    CHECK(!sysfs_parents.contains(QStringLiteral("fw0.0")));
    QMap<QString, ReportItem> firewire_items = {
        {QStringLiteral("fw0"), make_item(QStringLiteral("fw0"))},
        {QStringLiteral("fw0.0"), make_item(QStringLiteral("fw0.0"))},
    };
    const QList<ReportItem> flat_firewire = rooted_report_items({"fw0", "fw0.0"}, firewire_items, sysfs_parents);
    CHECK(flat_firewire.size() == 2);

    // SPFireWireDevice/Unit route _isUnitDirectory children to the separate
    // units property ("Sub-units"), while other children stay in final _items.
    ReportItem firewire_node = make_item(QStringLiteral("fw0"));
    ReportRow guid_row;
    guid_row.label = QStringLiteral("GUID");
    guid_row.value = QStringLiteral("1234");
    firewire_node.rows.append(guid_row);
    QMap<QString, ReportItem> unit_tree_items = {
        {QStringLiteral("fw0"), firewire_node},
        {QStringLiteral("fw0.0"), make_item(QStringLiteral("fw0.0"))},
        {QStringLiteral("fw1"), make_item(QStringLiteral("fw1"))},
    };
    QList<ReportItem> unit_tree = rooted_report_items({"fw0", "fw0.0", "fw1"}, unit_tree_items,
        {{QStringLiteral("fw0.0"), QStringLiteral("fw0")}, {QStringLiteral("fw1"), QStringLiteral("fw0")}});
    CHECK(unit_tree.size() == 1 && unit_tree.at(0).children.size() == 2);
    apply_firewire_unit_properties(unit_tree, QStringLiteral("Sub-units"));
    CHECK(unit_tree.at(0).has_items); // fw1 remains a final-_items child
    CHECK(unit_tree.at(0).rows.size() == 2);
    CHECK(unit_tree.at(0).rows.at(1).heading);
    CHECK(unit_tree.at(0).rows.at(1).label == QLatin1String("Sub-units"));
    CHECK(unit_tree.at(0).children.at(0).group_row == 1);
    CHECK(unit_tree.at(0).children.at(1).group_row == -1);
    CHECK(!unit_tree.at(0).children.at(0).has_items);
    const QString unit_text = ReportText::plainItem(unit_tree.at(0));
    CHECK(unit_text.contains(QLatin1String("Sub-units")));
    CHECK(unit_text.contains(QLatin1String("fw0.0")) && unit_text.contains(QLatin1String("fw1")));

    QList<ReportItem> units_only = rooted_report_items({"fw0", "fw0.0"}, unit_tree_items,
        {{QStringLiteral("fw0.0"), QStringLiteral("fw0")}});
    apply_firewire_unit_properties(units_only, QStringLiteral("Sub-units"));
    CHECK(units_only.size() == 1 && !units_only.at(0).has_items);
    CHECK(units_only.at(0).children.at(0).group_row == 1);

    QTemporaryDir folder;
    CHECK(folder.isValid());
    const QString settings_path = folder.filePath(QStringLiteral("shell.json"));
    QJsonObject system_information;
    system_information.insert(QStringLiteral("name"), QStringLiteral("System Information"));
    system_information.insert(QStringLiteral("words"), QJsonObject());
    QJsonObject config;
    config.insert(QStringLiteral("system_information"), system_information);
    QJsonObject settings;
    settings.insert(QStringLiteral("config"), config);
    settings.insert(QStringLiteral("theme"), QJsonObject());
    settings.insert(QStringLiteral("extensions"), QJsonObject());
    QFile settings_file(settings_path);
    CHECK(settings_file.open(QIODevice::WriteOnly));
    settings_file.write(QJsonDocument(settings).toJson());
    settings_file.close();
    qputenv("DESKTOP_SHELL_SETTINGS", settings_path.toUtf8());

    Session session;
    CHECK(session.iconName() == QLatin1String("com.apple.SystemProfiler"));

    // The application font follows the session's face and size and keeps the
    // no-hinting preference every Aqua program here sets for Lucida Grande's
    // metrics (the menu style sets it on its own face already).
    {
        QTemporaryDir font_folder;
        CHECK(font_folder.isValid());
        const QString font_settings_path = font_folder.filePath(QStringLiteral("shell.json"));
        QJsonObject fonts_choice;
        fonts_choice.insert(QStringLiteral("family"), QStringLiteral("Test Face"));
        QJsonObject font_config;
        font_config.insert(QStringLiteral("fonts"), fonts_choice);
        QJsonObject interface_face;
        interface_face.insert(QStringLiteral("family"), QStringLiteral("Theme Face"));
        interface_face.insert(QStringLiteral("size"), 11);
        QJsonObject theme_fonts;
        theme_fonts.insert(QStringLiteral("interface"), interface_face);
        QJsonObject font_theme;
        font_theme.insert(QStringLiteral("fonts"), theme_fonts);
        QJsonObject font_settings;
        font_settings.insert(QStringLiteral("config"), font_config);
        font_settings.insert(QStringLiteral("theme"), font_theme);
        font_settings.insert(QStringLiteral("extensions"), QJsonObject());
        QFile font_settings_file(font_settings_path);
        CHECK(font_settings_file.open(QIODevice::WriteOnly));
        font_settings_file.write(QJsonDocument(font_settings).toJson());
        font_settings_file.close();
        qputenv("DESKTOP_SHELL_SETTINGS", font_settings_path.toUtf8());

        Session font_session;
        CHECK(font_session.fontFamily() == QLatin1String("Test Face"));
        CHECK(font_session.fontSize() == 11);
        const QFont before = QApplication::font();
        font_session.applyApplicationFont(application);
        CHECK(QApplication::font().family() == QLatin1String("Test Face"));
        CHECK(QApplication::font().pixelSize() == 11);
        CHECK(QApplication::font().hintingPreference() == QFont::PreferNoHinting);
        QApplication::setFont(before);
        qputenv("DESKTOP_SHELL_SETTINGS", settings_path.toUtf8());
    }

    Report report(session);
    const QList<ReportSection> full = report.sections(1);
    const QList<ReportSection> less = report.sections(0);
    const ReportSection* full_software = sectionNamed(full, QStringLiteral("Software"));
    const ReportSection* less_software = sectionNamed(less, QStringLiteral("Software"));
    const ReportSection* full_hardware = sectionNamed(full, QStringLiteral("Hardware"));
    const ReportSection* less_hardware = sectionNamed(less, QStringLiteral("Hardware"));
    CHECK(hasPart(full_software, QStringLiteral("Applications")));
    CHECK(less_software && less_software->parts.size() == 1);
    CHECK(hasPart(less_software, QStringLiteral("Printer Software")));
    CHECK(full_hardware && less_hardware);
    CHECK(full_hardware->parts.size() == less_hardware->parts.size());

    // The cache rows carry the label SPPlatformReporter's verified selection
    // picks for this machine's own topology. Recompute the expectation here
    // from /proc/cpuinfo and sysfs, independently of the report's code:
    // with X logical processors sharing the cache, B logical per package,
    // C packages and D cores per package, L2 is plain when X == B*C, "per
    // Processor" when X == B, "per Core" when X == 1 or B/X == D, and
    // otherwise "per Processor" (C >= 2) or plain (C < 2); L3 chooses
    // between plain and "per Processor" the same way.
    if (full_hardware && !full_hardware->overview.isEmpty())
    {
        const auto read_text = [](const QString& path) {
            QFile file(path);
            if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
            {
                return QString();
            }
            return QString::fromUtf8(file.readAll()).trimmed();
        };
        int logical = 0;
        int cores_in_package = 0;
        QStringList packages;
        for (const QString& line : read_text(QStringLiteral("/proc/cpuinfo")).split(QLatin1Char('\n')))
        {
            if (line.startsWith(QLatin1String("processor")))
            {
                ++logical;
            }
            else if (line.startsWith(QLatin1String("physical id")))
            {
                const QString id = line.section(QLatin1Char(':'), 1).trimmed();
                if (!packages.contains(id))
                {
                    packages.append(id);
                }
            }
            else if (line.startsWith(QLatin1String("cpu cores")) && cores_in_package == 0)
            {
                cores_in_package = line.section(QLatin1Char(':'), 1).trimmed().toInt();
            }
        }
        const int socket_count = qMax(1, packages.size());
        const int logical_per_package = qMax(1, logical / socket_count);
        if (cores_in_package <= 0)
        {
            cores_in_package = 1;
        }
        const ReportItem& hardware_overview = full_hardware->overview.first();
        for (int level = 2; level <= 3; ++level)
        {
            qint64 size = 0;
            int sharing = 0;
            const QString cache_root = QStringLiteral("/sys/devices/system/cpu/cpu0/cache");
            for (const QString& index : QDir(cache_root).entryList(QDir::Dirs | QDir::NoDotAndDotDot))
            {
                const QString base = cache_root + QLatin1Char('/') + index;
                if (read_text(base + QStringLiteral("/level")) != QString::number(level))
                {
                    continue;
                }
                QString size_text = read_text(base + QStringLiteral("/size"));
                qint64 multiplier = 1;
                if (size_text.endsWith(QLatin1Char('K')))
                {
                    size_text.chop(1);
                    multiplier = 1024;
                }
                else if (size_text.endsWith(QLatin1Char('M')))
                {
                    size_text.chop(1);
                    multiplier = 1024 * 1024;
                }
                const qint64 bytes = size_text.toLongLong() * multiplier;
                if (bytes > size)
                {
                    size = bytes;
                    sharing = 0;
                    for (const QString& part : read_text(base + QStringLiteral("/shared_cpu_list"))
                             .split(QLatin1Char(','), Qt::SkipEmptyParts))
                    {
                        const int dash = part.indexOf(QLatin1Char('-'));
                        sharing += dash < 0 ? 1
                            : part.mid(dash + 1).toInt() - part.left(dash).toInt() + 1;
                    }
                }
            }
            QString expected_label;
            if (size > 0 && sharing > 0)
            {
                const bool whole_machine = sharing == logical_per_package * socket_count;
                const bool whole_package = sharing == logical_per_package;
                const bool per_core = level == 2 && !whole_machine && !whole_package
                    && (sharing == 1 || logical_per_package / sharing == cores_in_package);
                const QString plain = level == 2 ? QStringLiteral("L2 Cache") : QStringLiteral("L3 Cache");
                const QString per_processor = level == 2 ? QStringLiteral("L2 Cache (per Processor)")
                    : QStringLiteral("L3 Cache (per Processor)");
                if (whole_machine)
                {
                    expected_label = plain;
                }
                else if (whole_package)
                {
                    expected_label = per_processor;
                }
                else if (per_core)
                {
                    expected_label = QStringLiteral("L2 Cache (per Core)");
                }
                else if (socket_count >= 2)
                {
                    expected_label = per_processor;
                }
                else
                {
                    expected_label = plain;
                }
            }
            const QString prefix = level == 2 ? QStringLiteral("L2 Cache") : QStringLiteral("L3 Cache");
            QStringList found;
            for (const ReportRow& row : hardware_overview.rows)
            {
                if (row.label.startsWith(prefix))
                {
                    found.append(row.label);
                }
            }
            if (expected_label.isEmpty())
            {
                CHECK(found.isEmpty());
            }
            else
            {
                CHECK(found == QStringList{expected_label});
            }
        }
    }
    const QString less_text = report.as_text(0);
    CHECK(less_text.startsWith(ReportText::header(report.hostName(), report.timestamp())));
    const QList<ReportItem> hardware_roots = report.textReports(1, 0, -1);
    CHECK(!hardware_roots.isEmpty());
    for (const ReportItem& root : hardware_roots)
    {
        CHECK(root.name != QLatin1String("Network"));
    }

    const QDateTime stamp(QDate(2013, 10, 22), QTime(14, 5));
    const QString expected_header = QStringLiteral("test-host\n")
        + QLocale::system().toString(stamp, QLocale::ShortFormat) + QStringLiteral("\n\n\n");
    CHECK(ReportText::header(QStringLiteral("test-host"), stamp) == expected_header);

    const auto named_item = [](const QString& name) {
        ReportItem item;
        item.name = name;
        return item;
    };

    // _displayResultsForDataType: distinguishes an absent `_items` key from a
    // present-empty array. Neither case may be inferred from monitor/property
    // arrays, and multiple dictionaries always take the outline path when a
    // column exists.
    const ReportItem single = named_item(QStringLiteral("Single"));
    ReportItem present_empty = single;
    present_empty.has_items = true;
    CHECK(SystemInformationWindowTestAccess::shouldUseTextView(0, {single, single}));
    CHECK(SystemInformationWindowTestAccess::shouldUseTextView(1, {}));
    CHECK(SystemInformationWindowTestAccess::shouldUseTextView(1, {single}));
    CHECK(!SystemInformationWindowTestAccess::shouldUseTextView(1, {present_empty}));
    CHECK(!SystemInformationWindowTestAccess::shouldUseTextView(1, {single, single}));
    CHECK(SystemInformationWindowTestAccess::shouldUseTextView(2, {single}));
    CHECK(!SystemInformationWindowTestAccess::shouldUseTextView(2, {present_empty}));

    ReportItem plain_root = named_item(QStringLiteral("Hardware"));
    plain_root.report_root = true;
    ReportItem overview = named_item(QStringLiteral("Hardware Overview"));
    overview.rows = {
        {QStringLiteral("Model Name"), QStringLiteral("Test Mac"), false, false, 0},
        {QStringLiteral("Displays"), QString(), true, false, 0},
    };
    ReportItem display = named_item(QStringLiteral("Color LCD"));
    display.group_row = 1;
    display.rows = {{QStringLiteral("Resolution"), QStringLiteral("1 x 2"), false, false, 0}};
    overview.children.append(display);
    plain_root.children.append(overview);
    const QString expected_plain = QStringLiteral(
        "Hardware:\n\n"
        "    Hardware Overview:\n\n"
        "      Model Name: Test Mac\n"
        "      Displays:\n"
        "        Color LCD:\n"
        "          Resolution: 1 x 2\n\n");
    CHECK(ReportText::plainItem(plain_root) == expected_plain);

    ReportItem empty_value = named_item(QStringLiteral("Empty"));
    empty_value.rows = {{QStringLiteral("Key"), QString(), false, false, 0}};
    CHECK(ReportText::plainItem(empty_value, 0, true) == QStringLiteral("Empty:\n  Key: \n"));
    ReportItem nul_value = named_item(QStringLiteral("NUL"));
    nul_value.rows = {{QStringLiteral("Key"), QStringLiteral("A") + QChar(0) + QStringLiteral("B"), false, false, 0}};
    CHECK(ReportText::plainItem(nul_value, 0, true).contains(QStringLiteral("A B")));

    ReportSection zulu;
    zulu.name = QStringLiteral("Zulu");
    zulu.overview.append(named_item(QStringLiteral("Overview")));
    ReportPart alpha;
    alpha.name = QStringLiteral("Alpha");
    alpha.items.append(named_item(QStringLiteral("One")));
    zulu.parts.append(alpha);
    ReportPart empty_part;
    empty_part.name = QStringLiteral("Aardvark");
    zulu.parts.append(empty_part);
    ReportSection beta;
    beta.name = QStringLiteral("Beta");
    beta.overview.append(named_item(QStringLiteral("Overview")));
    const QList<ReportSection> synthetic_sections = {zulu, beta};
    const QList<ReportItem> sorted_roots = ReportText::textReports(synthetic_sections);
    CHECK(sorted_roots.size() == 3); // Aardvark has no _items and is skipped.
    CHECK(sorted_roots.at(0).name == QLatin1String("Alpha"));
    CHECK(sorted_roots.at(1).name == QLatin1String("Beta"));
    CHECK(sorted_roots.at(2).name == QLatin1String("Zulu"));
    const QList<ReportItem> selected_root = ReportText::textReports(synthetic_sections, 0, 0);
    CHECK(selected_root.size() == 1 && selected_root.at(0).name == QLatin1String("Alpha"));

    SystemInformationWindow window(session);
    window.show();
    application.processEvents();
    auto* sidebar = window.findChild<QTreeWidget*>(QStringLiteral("sectionList"));
    auto* contents = window.findChild<QTreeWidget*>(QStringLiteral("contentsList"));
    auto* details = window.findChild<QTextEdit*>(QStringLiteral("reportDetails"));
    auto* path_bar = window.findChild<QWidget*>(QStringLiteral("pathBar"));
    CHECK(sidebar && contents && details && path_bar);
    CHECK(path_bar->height() == 20);
    CHECK(details->isReadOnly());
    CHECK(details->acceptRichText());
    CHECK(details->textInteractionFlags() & Qt::TextSelectableByMouse);
    CHECK(details->textInteractionFlags() & Qt::TextSelectableByKeyboard);

    // SPWindow.nib archives neither the text view's NSInset nor the text
    // container's NSPadding, so the AppKit defaults apply: textContainerInset
    // {0, 0} (no document margin; the first line starts at the pane's top
    // edge) and lineFragmentPadding of 5.0 points, scaled like the window's
    // other nib metrics, kept clear on the left and right by the viewport.
    const QFont app_font = QApplication::font();
    const int body_pixels = app_font.pixelSize() > 0 ? app_font.pixelSize()
        : qRound(app_font.pointSizeF() * 4.0 / 3.0);
    const int line_padding = qMax(1, qRound(body_pixels * 5.0 / 13.0));
    CHECK(details->document()->documentMargin() == 0.0);
    CHECK(details->viewport()->pos() == QPoint(line_padding, 0));
    QTextCursor first_cursor(details->document());
    first_cursor.setPosition(0);
    CHECK(details->cursorRect(first_cursor).topLeft() == QPoint(0, 0));

    // Exercise real key input, not just the interaction flags. Command on the
    // desktop is Ctrl, so these are the report's selection and clipboard keys.
    details->setFocus();
    QTextCursor keyboard_cursor = details->textCursor();
    keyboard_cursor.movePosition(QTextCursor::Start);
    details->setTextCursor(keyboard_cursor);
    QTest::keyClick(details, Qt::Key_Right, Qt::ShiftModifier);
    CHECK(details->textCursor().hasSelection());
    CHECK(details->textCursor().selectedText().size() == 1);
    QTest::keyClick(details, Qt::Key_End, Qt::ControlModifier | Qt::ShiftModifier);
    CHECK(details->textCursor().selectionStart() == 0);
    CHECK(details->textCursor().selectionEnd() == details->document()->characterCount() - 1);
    const QString keyboard_text = details->toPlainText();
    QTest::keyClicks(details, QStringLiteral("XYZ"));
    CHECK(details->toPlainText() == keyboard_text);
    application.processEvents();
    QTest::keyClick(details, Qt::Key_C, Qt::ControlModifier);
    QString keyboard_selection = details->textCursor().selectedText();
    keyboard_selection.replace(QChar::ParagraphSeparator, QLatin1Char('\n'));
    CHECK(QApplication::clipboard()->text() == keyboard_selection);
    QTest::keyClick(details, Qt::Key_X, Qt::ControlModifier);
    CHECK(details->toPlainText() == keyboard_text);
    QTest::keyClick(details, Qt::Key_V, Qt::ControlModifier);
    CHECK(details->toPlainText() == keyboard_text);
    keyboard_cursor = details->textCursor();
    keyboard_cursor.clearSelection();
    keyboard_cursor.movePosition(QTextCursor::Start);
    details->setTextCursor(keyboard_cursor);
    QApplication::clipboard()->clear();

    QTextCursor mouse_end = details->textCursor();
    mouse_end.movePosition(QTextCursor::NextWord);
    const QRect mouse_start_rect = details->cursorRect(keyboard_cursor);
    const QRect mouse_end_rect = details->cursorRect(mouse_end);
    const QPoint mouse_start = mouse_start_rect.center();
    const QPoint mouse_end_point = mouse_end_rect.center();
    QTest::mousePress(details->viewport(), Qt::LeftButton, Qt::NoModifier, mouse_start);
    QTest::mouseMove(details->viewport(), mouse_end_point);
    QTest::mouseRelease(details->viewport(), Qt::LeftButton, Qt::NoModifier, mouse_end_point);
    application.processEvents();
    CHECK(details->textCursor().hasSelection());
    keyboard_cursor = details->textCursor();
    keyboard_cursor.clearSelection();
    details->setTextCursor(keyboard_cursor);

    // The text path appends every object to one cleared text storage, then
    // explicitly resets selection to {0,0}; it does not show only item zero.
    ReportItem aggregate_first = named_item(QStringLiteral("Aggregate first"));
    aggregate_first.rows = {{QStringLiteral("Key"), QStringLiteral("one"), false, false, 0}};
    ReportItem aggregate_second = named_item(QStringLiteral("Aggregate second"));
    aggregate_second.rows = {{QStringLiteral("Key"), QStringLiteral("two"), false, false, 0}};
    SystemInformationWindowTestAccess::showItems(window, {aggregate_first, aggregate_second});
    application.processEvents();
    const QString aggregate_text = details->toPlainText();
    const int aggregate_first_pos = aggregate_text.indexOf(QStringLiteral("Aggregate first:"));
    const int aggregate_second_pos = aggregate_text.indexOf(QStringLiteral("Aggregate second:"));
    CHECK(aggregate_first_pos == 0);
    CHECK(aggregate_second_pos > aggregate_first_pos);
    CHECK(aggregate_text.contains(QStringLiteral("one")));
    CHECK(aggregate_text.contains(QStringLiteral("two")));
    CHECK(details->textCursor().position() == 0);
    CHECK(!details->textCursor().hasSelection());

    SystemInformationWindowTestAccess::showItems(window, {});
    application.processEvents();
    CHECK(details->toPlainText() == QLatin1String("No information found."));
    CHECK(!details->toPlainText().endsWith(QLatin1Char('\n')));
    CHECK(details->textCursor().position() == 0);
    const QTextFragment note_fragment = details->document()->begin().begin().fragment();
    CHECK(note_fragment.isValid());
    CHECK(note_fragment.charFormat().fontWeight() != QFont::Bold);
    CHECK(!note_fragment.charFormat().fontItalic());
    CHECK(!note_fragment.charFormat().fontUnderline());
    CHECK(note_fragment.charFormat().font().pixelSize() == details->font().pixelSize());

    // SPDocument places every value at widest-key + indentation + 8 and uses
    // a tab even for the longest key. Check the actual rendered X positions,
    // including the two labels that used to fall back to a literal space.
    window.selectPart(QStringLiteral("Software"));
    application.processEvents();
    QList<int> value_positions;
    bool long_key_seen = false;
    for (QTextBlock block = details->document()->begin(); block.isValid(); block = block.next())
    {
        const QString text = block.text();
        const int tab = text.indexOf(QLatin1Char('\t'));
        if (text.contains(QStringLiteral("64-bit Kernel and Extensions"))
            || text.contains(QStringLiteral("Secure Virtual Memory")))
        {
            long_key_seen = true;
            CHECK(tab >= 0);
        }
        if (tab < 0)
        {
            continue;
        }
        CHECK(text.startsWith(QStringLiteral("  ")));
        QTextCursor value_cursor(details->document());
        value_cursor.setPosition(block.position() + tab + 1);
        value_positions.append(details->cursorRect(value_cursor).x());
    }
    CHECK(long_key_seen);
    CHECK(value_positions.size() >= 7);
    for (int position : value_positions)
    {
        CHECK(position == value_positions.first());
    }

    // Each recursive object measures its own keys. Two array children have
    // different widths, and the final _items child takes the separate +40 path.
    ReportItem nested_item = named_item(QStringLiteral("Layout"));
    nested_item.rows = {
        {QStringLiteral("Short"), QStringLiteral("one"), false, false, 0},
        {QStringLiteral("A much longer key"), QStringLiteral("two"), false, false, 0},
        {QStringLiteral("Child"), QString(), true, false, 0},
        {QStringLiteral("Second"), QString(), true, false, 0},
    };
    ReportItem first_child = named_item(QStringLiteral("First child"));
    first_child.group_row = 2;
    first_child.rows = {
        {QStringLiteral("X"), QStringLiteral("three"), false, false, 0},
        {QStringLiteral("Longer child key"), QStringLiteral("four"), false, false, 0},
    };
    ReportItem second_child = named_item(QStringLiteral("Second child"));
    second_child.group_row = 3;
    second_child.rows = {
        {QStringLiteral("An extremely long second child key"), QStringLiteral("five"), false, false, 0},
        {QStringLiteral("Y"), QStringLiteral("six"), false, false, 0},
    };
    ReportItem final_child = named_item(QStringLiteral("Final child"));
    final_child.rows = {{QStringLiteral("Final key"), QStringLiteral("seven"), false, false, 0}};
    nested_item.children = {first_child, second_child, final_child};
    SystemInformationWindowTestAccess::showDetails(window, nested_item);
    application.processEvents();

    const QFont regular = QApplication::font();
    const qreal font_pixels = regular.pixelSize() > 0 ? regular.pixelSize()
                                                       : regular.pointSizeF() * 4.0 / 3.0;
    const qreal scale = font_pixels / 13.0;
    const qreal gap = qMax<qreal>(1.0, std::ceil(8.0 * scale));
    QFont small = regular;
    if (small.pixelSize() > 0)
    {
        small.setPixelSize(qMax(1, qRound(font_pixels * 11.0 / 13.0)));
    }
    else
    {
        small.setPointSizeF(small.pointSizeF() * 11.0 / 13.0);
    }
    const QFontMetricsF small_measures(small);
    const auto widest_key = [&small_measures](const ReportItem& item) {
        qreal widest = 0.0;
        for (const ReportRow& row : item.rows)
        {
            widest = qMax(widest, small_measures.horizontalAdvance(
                QStringLiteral("  ") + row.label + QLatin1Char(':')));
        }
        return widest;
    };

    QMap<QString, QPair<int, int>> positions;
    int row_count = 0;
    for (QTextBlock block = details->document()->begin(); block.isValid(); block = block.next())
    {
        const QString text = block.text();
        const int tab = text.indexOf(QLatin1Char('\t'));
        if (tab < 0)
        {
            continue;
        }
        ++row_count;
        CHECK(text.startsWith(QStringLiteral("  ")));
        CHECK(block.begin().fragment().charFormat().font().pixelSize() == small.pixelSize());
        CHECK(block.blockFormat().tabPositions().size() == 1);
        QTextCursor start_cursor(details->document());
        start_cursor.setPosition(block.position());
        QTextCursor value_cursor(details->document());
        value_cursor.setPosition(block.position() + tab + 1);
        const int start = details->cursorRect(start_cursor).x();
        const int value = details->cursorRect(value_cursor).x();
        CHECK(std::abs(block.blockFormat().leftMargin()
            - (value - details->document()->documentMargin())) <= 1.0);

        QString group;
        if (text.contains(QStringLiteral("Short:")) || text.contains(QStringLiteral("A much longer key")))
        {
            group = QStringLiteral("parent");
        }
        else if (text.contains(QStringLiteral("Longer child key")) || text.startsWith(QStringLiteral("  X:")))
        {
            group = QStringLiteral("first");
        }
        else if (text.contains(QStringLiteral("An extremely long second")) || text.startsWith(QStringLiteral("  Y:")))
        {
            group = QStringLiteral("second");
        }
        else if (text.contains(QStringLiteral("Final key")))
        {
            group = QStringLiteral("final");
        }
        CHECK(!group.isEmpty());
        if (positions.contains(group))
        {
            CHECK(positions[group].first == start);
            CHECK(positions[group].second == value);
        }
        else
        {
            positions.insert(group, qMakePair(start, value));
        }
    }
    CHECK(row_count == 7);
    CHECK(positions.size() == 4);
    const int parent_start = positions[QStringLiteral("parent")].first;
    const int parent_value = positions[QStringLiteral("parent")].second;
    const int first_start = positions[QStringLiteral("first")].first;
    const int first_value = positions[QStringLiteral("first")].second;
    const int second_start = positions[QStringLiteral("second")].first;
    const int second_value = positions[QStringLiteral("second")].second;
    const int final_start = positions[QStringLiteral("final")].first;
    CHECK(std::abs(parent_value - (details->document()->documentMargin() + widest_key(nested_item) + gap)) <= 1.0);
    CHECK(std::abs((first_start - parent_start) - 20.0 * scale) <= 1.0);
    CHECK(second_start == first_start);
    CHECK(second_value > first_value); // no sharing one indent-level measurement
    CHECK(std::abs(first_value - (details->document()->documentMargin() + 20.0 * scale
        + widest_key(first_child) + gap)) <= 1.0);
    CHECK(std::abs((final_start - parent_start) - 40.0 * scale) <= 1.0);

    const QTextBlock named_title = details->document()->begin();
    const QTextFragment named_title_fragment = named_title.begin().fragment();
    CHECK(named_title_fragment.charFormat().fontWeight() == QFont::Bold);
    CHECK(named_title_fragment.charFormat().font().pixelSize() == small.pixelSize());
    CHECK(small.pixelSize() == details->font().pixelSize()); // 11 pt, not 11*11/13

    QTextDocument root_title_document;
    ReportText::appendRichItem(root_title_document, plain_root, regular, 0.0, false);
    const QTextFragment root_title_fragment = root_title_document.begin().begin().fragment();
    CHECK(root_title_fragment.charFormat().fontWeight() == QFont::Bold);
    CHECK(root_title_fragment.charFormat().font().pixelSize() == regular.pixelSize()); // 13 pt

    ReportItem rich_root = named_item(QStringLiteral("Root"));
    rich_root.report_root = true;
    QTextDocument rich_document;
    ReportText::appendRichRepresentation(rich_document, {rich_root},
        QStringLiteral("test-host"), stamp, regular);
    CHECK(rich_document.toPlainText().startsWith(expected_header));
    CHECK(rich_document.begin().blockFormat().alignment() == Qt::AlignRight);
    const QTextFragment rich_header_fragment = rich_document.begin().begin().fragment();
    CHECK(rich_header_fragment.charFormat().fontWeight() == QFont::Bold);
    CHECK(rich_header_fragment.charFormat().font().pixelSize() == regular.pixelSize());

    window.selectPart(QStringLiteral("Graphics/Displays"));
    application.processEvents();
    const ReportPart* graphics_part = nullptr;
    for (const ReportPart& candidate : full_hardware->parts)
    {
        if (candidate.name == QLatin1String("Graphics/Displays"))
        {
            graphics_part = &candidate;
            break;
        }
    }
    CHECK(graphics_part);
    const int graphics_columns = 1 + (graphics_part->items.isEmpty() ? 0 : graphics_part->extra_columns.size());
    const bool graphics_text = SystemInformationWindowTestAccess::shouldUseTextView(
        graphics_columns, graphics_part->items);
    CHECK(contents->isVisible() == !graphics_text);
    QSplitter* vertical = nullptr;
    for (QSplitter* splitter : window.findChildren<QSplitter*>())
    {
        if (splitter->orientation() == Qt::Vertical)
        {
            vertical = splitter;
        }
    }
    CHECK(vertical);
    CHECK(vertical->handleWidth() == 10);
    CHECK(vertical->sizes().size() == 2);
    if (graphics_text)
    {
        // The original removes the outline from the view hierarchy on this
        // path; the port hides it and gives the text view the available room.
        CHECK(vertical->sizes().at(0) == 0);
        CHECK(!details->toPlainText().isEmpty());
    }
    else
    {
        CHECK(vertical->sizes().at(0) > vertical->sizes().at(1));
        CHECK(std::abs(double(vertical->sizes().at(0)) / vertical->sizes().at(1) - 275.0 / 192.0) < 0.03);
    }

    // SPWindow.nib uses divider style 3 here: AppKit's 10-point CoreUI
    // RodMail gradient and 4x4 dimple, not QStyle's flat, wide grip.
    QSplitterHandle* divider_handle = vertical->handle(1);
    CHECK(divider_handle != nullptr);
    CHECK(divider_handle->property("dividerStyle").toInt() == 3);
    const QImage divider = divider_handle->grab().toImage();
    CHECK(divider.height() == 10);
    CHECK(divider.pixelColor(4, 0) == QColor(0xb1, 0xb1, 0xb1));
    CHECK(divider.pixelColor(4, 1) == QColor(0xfa, 0xfa, 0xfa));
    CHECK(divider.pixelColor(4, 2) == QColor(0xf8, 0xf8, 0xf8));
    CHECK(divider.pixelColor(4, 7) == QColor(0xea, 0xea, 0xea));
    CHECK(divider.pixelColor(4, 8) == QColor(0xe8, 0xe8, 0xe8));
    CHECK(divider.pixelColor(4, 9) == QColor(0xb1, 0xb1, 0xb1));
    const int divider_x = divider.width() / 2;
    const int divider_y = divider.height() / 2;
    CHECK(divider.pixelColor(divider_x - 10, divider_y) == QColor(0xf0, 0xf0, 0xf0));
    CHECK(divider.pixelColor(divider_x, divider_y) != QColor(0xf0, 0xf0, 0xf0));

    QSplitter* horizontal = nullptr;
    for (QSplitter* splitter : window.findChildren<QSplitter*>())
    {
        if (splitter->orientation() == Qt::Horizontal)
        {
            horizontal = splitter;
        }
    }
    CHECK(horizontal != nullptr);
    QSplitterHandle* thin_handle = horizontal->handle(1);
    CHECK(thin_handle != nullptr);
    CHECK(thin_handle->property("dividerStyle").toInt() == 2);
    CHECK(thin_handle->width() == 1);
    CHECK(thin_handle->grab().toImage().pixelColor(0, 0) == QColor(0xcc, 0xcc, 0xcc));

    QAction* detail = action(window, QStringLiteral("Show Less Information"));
    CHECK(detail && detail->isEnabled());
    detail->trigger();
    application.processEvents();
    CHECK(detail->text() == QLatin1String("Show More Information"));
    QTreeWidgetItem* software = sectionItem(sidebar, QStringLiteral("Software"));
    CHECK(software && software->childCount() == 1);
    CHECK(software->child(0)->text(0) == QLatin1String("Printer Software"));
    CHECK(!window.reportText().contains(QStringLiteral("\nApplications:\n")));
    detail->trigger();
    application.processEvents();
    CHECK(detail->text() == QLatin1String("Show Less Information"));
    software = sectionItem(sidebar, QStringLiteral("Software"));
    CHECK(software);
    CHECK(software->childCount() > 1);

    // If the current reporter disappears at the reduced level, refresh keeps
    // the section instead of jumping to buildSidebar's default Hardware root.
    window.selectPart(QStringLiteral("Applications"));
    application.processEvents();
    CHECK(sidebar->currentItem() && sidebar->currentItem()->text(0) == QLatin1String("Applications"));
    detail->trigger();
    application.processEvents();
    QTreeWidgetItem* current_software = sectionItem(sidebar, QStringLiteral("Software"));
    CHECK(current_software && sidebar->currentItem() == current_software);
    detail->trigger();
    application.processEvents();
    CHECK(detail->text() == QLatin1String("Show Less Information"));

    // Every root and reporter remains selectable after the detail-level round
    // trip. Check the real showSection/showPart wiring against the report model
    // on both text and outline pages, not only when Contents has a current row.
    int selections = 0;
    for (int section = 0; section < sidebar->topLevelItemCount(); ++section)
    {
        QTreeWidgetItem* root = sidebar->topLevelItem(section);
        sidebar->setCurrentItem(root);
        application.processEvents();
        ++selections;
        CHECK(section < full.size());
        CHECK(!contents->isVisible());
        CHECK(itemTitlesInOrder(details->toPlainText(), full.at(section).overview));
        if (full.at(section).overview.isEmpty())
        {
            CHECK(details->toPlainText() == session.word("no_information", "No information found."));
        }
        else
        {
            CHECK(!details->toPlainText().isEmpty());
        }
        for (int part = 0; part < root->childCount(); ++part)
        {
            sidebar->setCurrentItem(root->child(part));
            application.processEvents();
            ++selections;
            CHECK(part < full.at(section).parts.size());
            const ReportPart& expected = full.at(section).parts.at(part);
            // Production always supplies at least the name column here. This
            // is the recovered rule written independently of the helper.
            const bool expected_text = expected.items.isEmpty()
                || (expected.items.size() == 1 && !expected.items.last().has_items);
            CHECK(contents->isVisible() == !expected_text);
            if (expected_text)
            {
                CHECK(itemTitlesInOrder(details->toPlainText(), expected.items));
                if (expected.items.isEmpty())
                {
                    const QString note = expected.note.isEmpty()
                        ? session.word("no_information", "No information found.") : expected.note;
                    CHECK(details->toPlainText() == note);
                }
                else
                {
                    CHECK(!details->toPlainText().isEmpty());
                }
            }
            else
            {
                CHECK(contents->currentItem());
                CHECK(details->toPlainText().startsWith(contents->currentItem()->text(0) + QLatin1Char(':')));
            }
        }
    }
    CHECK(selections == 47);

    contents->setFocus();
    application.processEvents();
    QAction* copy = menuAction(window, QStringLiteral("Edit"), QStringLiteral("Copy"));
    CHECK(copy && !copy->isEnabled());
    details->setFocus();
    application.processEvents();
    const QString read_only_text = details->toPlainText();
    QTest::keyClick(details, Qt::Key_X);
    CHECK(details->toPlainText() == read_only_text);
    QAction* edit_cut = menuAction(window, QStringLiteral("Edit"), QStringLiteral("Cut"));
    QAction* edit_paste = menuAction(window, QStringLiteral("Edit"), QStringLiteral("Paste"));
    CHECK(edit_cut && !edit_cut->isEnabled());
    CHECK(edit_paste && !edit_paste->isEnabled());
    details->selectAll();
    application.processEvents();
    CHECK(copy->isEnabled());
    QAction* find_selection = action(window, QStringLiteral("Use Selection for Find"));
    CHECK(find_selection && find_selection->isEnabled());
    QApplication::clipboard()->clear();
    copy->trigger();
    CHECK(QApplication::clipboard()->text() == details->toPlainText());
    QTextCursor unselected = details->textCursor();
    unselected.clearSelection();
    details->setTextCursor(unselected);
    application.processEvents();
    CHECK(!copy->isEnabled());
    CHECK(!find_selection->isEnabled());

    // Selection order does not define report order: selectedRowIndexes is
    // visited in visual order and every selected object is appended.
    SystemInformationWindowTestAccess::setContentsItems(window, {aggregate_first, aggregate_second});
    QTreeWidgetItem* aggregate_row_first = contents->topLevelItem(0);
    QTreeWidgetItem* aggregate_row_second = contents->topLevelItem(1);
    CHECK(aggregate_row_first && aggregate_row_second);
    contents->setCurrentItem(aggregate_row_second);
    application.processEvents();
    aggregate_row_first->setSelected(true);
    application.processEvents();
    CHECK(contents->selectedItems().size() == 2);
    const QString multi_text = details->toPlainText();
    CHECK(multi_text.indexOf(QStringLiteral("Aggregate first:")) == 0);
    CHECK(multi_text.indexOf(QStringLiteral("Aggregate second:"))
        > multi_text.indexOf(QStringLiteral("Aggregate first:")));
    CHECK(details->textCursor().position() == 0);
    CHECK(!details->textCursor().hasSelection());
    contents->clearSelection();
    application.processEvents();
    CHECK(details->toPlainText().isEmpty());

    // A selected row under a collapsed parent is not in selectedRowIndexes.
    // Once the parent opens, the same row participates in the next selection
    // change and its object is appended normally.
    ReportItem collapsible = named_item(QStringLiteral("Collapsible parent"));
    collapsible.has_items = true;
    ReportItem collapsed_child = named_item(QStringLiteral("Collapsed child"));
    collapsible.children.append(collapsed_child);
    SystemInformationWindowTestAccess::setContentsItems(window, {collapsible, aggregate_second});
    QTreeWidgetItem* parent_row = contents->topLevelItem(0);
    QTreeWidgetItem* second_row = contents->topLevelItem(1);
    CHECK(parent_row && second_row && parent_row->childCount() == 1);
    QTreeWidgetItem* child_row = parent_row->child(0);
    parent_row->setExpanded(false);
    contents->clearSelection();
    child_row->setSelected(true);
    second_row->setSelected(true);
    application.processEvents();
    CHECK(child_row->isSelected());
    CHECK(!details->toPlainText().contains(QStringLiteral("Collapsed child:")));
    CHECK(details->toPlainText().contains(QStringLiteral("Aggregate second:")));
    parent_row->setExpanded(true);
    child_row->setSelected(false);
    child_row->setSelected(true);
    application.processEvents();
    CHECK(details->toPlainText().contains(QStringLiteral("Collapsed child:")));
    contents->clearSelection();
    application.processEvents();

    // Rebuilding Contents must not leave Qt's cached (column, order) sort
    // looking completed while the new rows are still in reporter order.
    const auto row_titles = [](QTreeWidget* tree) {
        QStringList titles;
        for (int row = 0; row < tree->topLevelItemCount(); ++row)
        {
            titles.append(tree->topLevelItem(row)->text(0));
        }
        return titles;
    };

    // _displayResultsForDataType: calls sortTableColumn: for the first column
    // after every report display, and preparation clears the old indicator.
    // The synthetic reset check needs no particular hardware report.
    SystemInformationWindowTestAccess::setContentsItems(window,
        {named_item(QStringLiteral("Zulu")), named_item(QStringLiteral("Alpha")),
         named_item(QStringLiteral("Mike"))});
    SystemInformationWindowTestAccess::sortContents(window, 0, Qt::DescendingOrder);
    CHECK(row_titles(contents) == QStringList({QStringLiteral("Zulu"), QStringLiteral("Mike"),
                                               QStringLiteral("Alpha")}));
    SystemInformationWindowTestAccess::resetContentsSort(window);
    CHECK(row_titles(contents) == QStringList({QStringLiteral("Alpha"), QStringLiteral("Mike"),
                                               QStringLiteral("Zulu")}));

    SystemInformationWindowTestAccess::setContentsItems(window,
        {named_item(QStringLiteral("Zulu")), named_item(QStringLiteral("Alpha")),
         named_item(QStringLiteral("Mike"))});
    SystemInformationWindowTestAccess::sortContents(window, 0, Qt::DescendingOrder);
    SystemInformationWindowTestAccess::sortContents(window, 0, Qt::AscendingOrder);
    CHECK(row_titles(contents) == QStringList({QStringLiteral("Alpha"), QStringLiteral("Mike"),
                                               QStringLiteral("Zulu")}));
    SystemInformationWindowTestAccess::setContentsItems(window,
        {named_item(QStringLiteral("Beta")), named_item(QStringLiteral("Zulu")),
         named_item(QStringLiteral("Alpha"))});
    SystemInformationWindowTestAccess::sortContents(window, 0, Qt::AscendingOrder);
    CHECK(row_titles(contents) == QStringList({QStringLiteral("Alpha"), QStringLiteral("Beta"),
                                               QStringLiteral("Zulu")}));

    // SPWindowController's comparator uses localized, case-insensitive,
    // numeric comparison (CFString flags 0x71), not raw Unicode order.
    SystemInformationWindowTestAccess::setContentsItems(window,
        {named_item(QStringLiteral("item10")), named_item(QStringLiteral("banana")),
         named_item(QStringLiteral("Item2")), named_item(QStringLiteral("apple")),
         named_item(QStringLiteral("item1"))});
    SystemInformationWindowTestAccess::sortContents(window, 0, Qt::DescendingOrder);
    SystemInformationWindowTestAccess::sortContents(window, 0, Qt::AscendingOrder);
    const QStringList natural_order({QStringLiteral("apple"), QStringLiteral("banana"),
        QStringLiteral("item1"), QStringLiteral("Item2"), QStringLiteral("item10")});
    CHECK(row_titles(contents) == natural_order);
    SystemInformationWindowTestAccess::resetContentsSort(window);
    CHECK(row_titles(contents) == natural_order);
    contents->setCurrentItem(contents->topLevelItem(0));
    details->selectAll();
    CHECK(details->textCursor().hasSelection());
    contents->header()->sectionClicked(0);
    // sortTableColumn: ends with outlineViewSelectionDidChange:, which resets
    // the detail selection to {0,0} after rebuilding the selected objects.
    CHECK(details->textCursor().position() == 0 && !details->textCursor().hasSelection());
    CHECK(row_titles(contents) == QStringList({QStringLiteral("item10"), QStringLiteral("Item2"),
        QStringLiteral("item1"), QStringLiteral("banana"), QStringLiteral("apple")}));
    contents->header()->sectionClicked(0);
    CHECK(row_titles(contents) == natural_order);

    // The recovered comparator returns equality for case and numeric peers;
    // it does not invent a second comparison against the name column.
    SystemInformationWindowTestAccess::setContentsItems(window,
        {named_item(QStringLiteral("A")), named_item(QStringLiteral("a")),
         named_item(QStringLiteral("item02")), named_item(QStringLiteral("Item2"))});
    SystemInformationWindowTestAccess::sortContents(window, 0, Qt::DescendingOrder);
    SystemInformationWindowTestAccess::sortContents(window, 0, Qt::AscendingOrder);
    const auto row_named = [](QTreeWidget* tree, const QString& title) -> QTreeWidgetItem* {
        for (int row = 0; row < tree->topLevelItemCount(); ++row)
        {
            if (tree->topLevelItem(row)->text(0) == title)
            {
                return tree->topLevelItem(row);
            }
        }
        return nullptr;
    };
    QTreeWidgetItem* upper = row_named(contents, QStringLiteral("A"));
    QTreeWidgetItem* lower = row_named(contents, QStringLiteral("a"));
    QTreeWidgetItem* padded = row_named(contents, QStringLiteral("item02"));
    QTreeWidgetItem* numeric = row_named(contents, QStringLiteral("Item2"));
    CHECK(upper && lower && padded && numeric);
    CHECK(!(*upper < *lower) && !(*lower < *upper));
    CHECK(!(*padded < *numeric) && !(*numeric < *padded));

    // sortTableColumn: sorts only the report's top-level _items array. Child
    // arrays keep reporter order instead of being recursively alphabetized.
    ReportItem zulu_parent = named_item(QStringLiteral("Zulu parent"));
    zulu_parent.has_items = true;
    zulu_parent.children = {named_item(QStringLiteral("Zulu child")),
                            named_item(QStringLiteral("Alpha child"))};
    ReportItem alpha_parent = named_item(QStringLiteral("Alpha parent"));
    alpha_parent.has_items = true;
    alpha_parent.children = {named_item(QStringLiteral("Beta child")),
                             named_item(QStringLiteral("Alpha child"))};
    SystemInformationWindowTestAccess::setContentsItems(window, {zulu_parent, alpha_parent});
    SystemInformationWindowTestAccess::sortContents(window, 0, Qt::AscendingOrder);
    CHECK(contents->topLevelItem(0)->text(0) == QLatin1String("Alpha parent"));
    CHECK(contents->topLevelItem(1)->text(0) == QLatin1String("Zulu parent"));
    CHECK(contents->topLevelItem(0)->child(0)->text(0) == QLatin1String("Beta child"));
    CHECK(contents->topLevelItem(0)->child(1)->text(0) == QLatin1String("Alpha child"));
    CHECK(contents->topLevelItem(1)->child(0)->text(0) == QLatin1String("Zulu child"));
    CHECK(contents->topLevelItem(1)->child(1)->text(0) == QLatin1String("Alpha child"));

    // Detaching and reinserting rows must not collapse expanded branches.
    QTreeWidgetItem* alpha_row = contents->topLevelItem(0);
    QTreeWidgetItem* zulu_row = contents->topLevelItem(1);
    alpha_row->setExpanded(true);
    zulu_row->setExpanded(true);
    SystemInformationWindowTestAccess::sortContents(window, 0, Qt::DescendingOrder);
    CHECK(alpha_row->isExpanded() && zulu_row->isExpanded());

    // Current and selected rows are independent in ExtendedSelection. Sorting
    // must not select a current row that was deliberately left unselected.
    QTreeWidgetItem* selected_child = alpha_row->child(0);
    contents->clearSelection();
    selected_child->setSelected(true);
    contents->setCurrentItem(zulu_row, 0, QItemSelectionModel::NoUpdate);
    CHECK(contents->currentItem() == zulu_row && !zulu_row->isSelected());
    CHECK(selected_child->isSelected());
    SystemInformationWindowTestAccess::sortContents(window, 0, Qt::AscendingOrder);
    CHECK(contents->currentItem() == zulu_row && !zulu_row->isSelected());
    CHECK(selected_child->isSelected());
    CHECK(alpha_row->isExpanded() && zulu_row->isExpanded());

    // SPWindow.nib allows multiple selection in Contents, but not in the
    // sections outline. Select All follows the first responder accordingly.
    QAction* select_all = action(window, QStringLiteral("Select All"));
    CHECK(select_all);
    CHECK(contents->selectionMode() == QAbstractItemView::ExtendedSelection);
    CHECK(sidebar->selectionMode() == QAbstractItemView::SingleSelection);
    contents->setFocus();
    if (contents->topLevelItemCount() > 1)
    {
        contents->setCurrentItem(contents->topLevelItem(0));
        select_all->trigger();
        application.processEvents();
        CHECK(contents->selectedItems().size() > 1);
    }
    sidebar->setFocus();
    application.processEvents();
    QTreeWidgetItem* section_current = sidebar->currentItem();
    const int section_selected = sidebar->selectedItems().size();
    select_all->trigger();
    application.processEvents();
    CHECK(sidebar->currentItem() == section_current);
    CHECK(sidebar->selectedItems().size() == section_selected);
    details->setFocus();
    details->setTextCursor(unselected);
    application.processEvents();

    for (QAction* candidate : window.findChildren<QAction*>())
    {
        if (!candidate->shortcut().isEmpty())
        {
            CHECK(candidate->shortcutContext() == Qt::WindowShortcut);
        }
    }

    QAction* hide_others = action(window, QStringLiteral("Hide Others"));
    QAction* show_all = action(window, QStringLiteral("Show All"));
    QAction* about_mac = action(window, QStringLiteral("About This Mac"));
    QAction* speak_serial = action(window, QStringLiteral("Speak Serial Number"));
    CHECK(speak_serial && speak_serial->shortcut() == QKeySequence(QStringLiteral("Ctrl+4")));
    CHECK(hide_others && !hide_others->isEnabled()); // offscreen has no foreign-toplevel protocol
    CHECK(show_all && show_all->isEnabled()); // the local half still works
    CHECK(about_mac);
    CHECK(about_mac->isEnabled()
        == !QStandardPaths::findExecutable(QStringLiteral("darwinism-about")).isEmpty());
    QMenu* window_menu = nullptr;
    for (QMenu* menu : window.findChildren<QMenu*>())
    {
        if (menu->title() == QLatin1String("Window"))
        {
            window_menu = menu;
            break;
        }
    }
    CHECK(window_menu);
    QMetaObject::invokeMethod(window_menu, "aboutToShow", Qt::DirectConnection);
    QAction* current_document = nullptr;
    for (QAction* entry : window_menu->actions())
    {
        if (entry->text() == window.windowTitle())
        {
            current_document = entry;
            break;
        }
    }
    CHECK(current_document && current_document->isCheckable());
    // Reopening Window deletes and rebuilds only its dynamic trailing items;
    // repeated validation must not accumulate documents or delete fixed items.
    QMetaObject::invokeMethod(window_menu, "aboutToShow", Qt::DirectConnection);
    int document_entries = 0;
    for (QAction* entry : window_menu->actions())
    {
        if (entry->text() == window.windowTitle())
        {
            ++document_entries;
        }
    }
    CHECK(document_entries == 1);
    for (const QString& fixed : {QStringLiteral("Minimize"), QStringLiteral("Zoom"),
             QStringLiteral("About This Mac"), QStringLiteral("Network Utility"),
             QStringLiteral("Bring All to Front")})
    {
        CHECK(menuAction(window, QStringLiteral("Window"), fixed));
    }

    // An exec'ing context menu owns key input. In particular, the window
    // shortcuts must not close the report out from under that popup.
    QPointer<QMenu> report_menu = window.findChild<QMenu*>(QStringLiteral("reportContextMenu"));
    CHECK(report_menu);
    CHECK(dynamic_cast<MavericksReportMenuStyle*>(report_menu->style()));
    CHECK(report_menu->testAttribute(Qt::WA_TranslucentBackground));
    CHECK(!dynamic_cast<MavericksReportMenuStyle*>(window.menuBar()->style()));
    for (QMenu* bar_menu : window.menuBar()->findChildren<QMenu*>())
    {
        CHECK(!dynamic_cast<MavericksReportMenuStyle*>(bar_menu->style()));
    }
    // Seven ordinary rows and one separator, plus four pixels above and below.
    CHECK(report_menu->sizeHint().height() == 7 * 22 + 12 + 2 * 4);
    const QFontMetrics report_menu_metrics(report_menu->font());
    CHECK(report_menu->sizeHint().width()
        >= 20 + report_menu_metrics.horizontalAdvance(QStringLiteral("Spelling and Grammar")) + 39);
    const QList<QAction*> context_entries = report_menu->actions();
    CHECK(context_entries.size() == 8);
    CHECK(context_entries.at(0)->text() == QLatin1String("Cut"));
    CHECK(context_entries.at(1)->text() == QLatin1String("Copy"));
    CHECK(context_entries.at(2)->text() == QLatin1String("Paste"));
    CHECK(context_entries.at(3)->isSeparator());
    CHECK(context_entries.at(4)->text() == QLatin1String("Font"));
    CHECK(context_entries.at(5)->text() == QLatin1String("Spelling and Grammar"));
    CHECK(context_entries.at(6)->text() == QLatin1String("Substitutions"));
    CHECK(context_entries.at(7)->text() == QLatin1String("Speech"));
    for (QAction* entry : context_entries)
    {
        CHECK(entry->text() != QLatin1String("Select All"));
    }
    QMenu* font_menu = window.findChild<QMenu*>(QStringLiteral("reportFontMenu"));
    QMenu* spelling_menu = window.findChild<QMenu*>(QStringLiteral("reportSpellingMenu"));
    QMenu* substitutions_menu = window.findChild<QMenu*>(QStringLiteral("reportSubstitutionsMenu"));
    QMenu* speech_menu = window.findChild<QMenu*>(QStringLiteral("reportSpeechMenu"));
    for (QMenu* submenu : {font_menu, spelling_menu, substitutions_menu, speech_menu})
    {
        CHECK(submenu && dynamic_cast<MavericksReportMenuStyle*>(submenu->style()));
        CHECK(submenu->testAttribute(Qt::WA_TranslucentBackground));
        CHECK(submenu->font().pixelSize() == 14);
    }
    CHECK(font_menu && font_menu->actions().size() == 7);
    // NSTextView keeps the panel commands enabled for selectable rich text,
    // but greys font-trait changes while the report is not editable.
    CHECK(font_menu->actions().at(0)->isEnabled());
    CHECK(!font_menu->actions().at(1)->isEnabled());
    CHECK(!font_menu->actions().at(2)->isEnabled());
    CHECK(!font_menu->actions().at(3)->isEnabled());
    CHECK(!font_menu->actions().at(4)->isEnabled());
    CHECK(font_menu->actions().at(5)->isEnabled());
    CHECK(font_menu->actions().at(6)->isEnabled());
    CHECK(spelling_menu && spelling_menu->actions().size() == 6);
    CHECK(substitutions_menu && substitutions_menu->actions().size() == 8);
    // AppKit validateUserInterfaceItem: routes orderFrontSubstitutionsPanel:
    // through isEditable, unlike showGuessPanel:'s isSelectable branch.
    CHECK(!substitutions_menu->actions().at(0)->isEnabled());
    CHECK(speech_menu && speech_menu->actions().size() == 2);
    CHECK(speech_menu->actions().at(0)->text() == QLatin1String("Start Speaking"));
    CHECK(speech_menu->actions().at(1)->text() == QLatin1String("Stop Speaking"));
    CHECK(!speech_menu->actions().at(1)->isEnabled());
    bool popup_seen = false;
    QObject::connect(report_menu, &QMenu::aboutToShow, [&]() {
        popup_seen = true;
        QTimer::singleShot(0, report_menu, [report_menu]() {
            QTest::keyClick(report_menu, Qt::Key_W, Qt::ControlModifier);
            QTest::keyClick(report_menu, Qt::Key_Q, Qt::ControlModifier);
            QTest::keyClick(report_menu, Qt::Key_Escape);
            report_menu->close();
        });
    });
    QTimer context_timer;
    context_timer.setInterval(10);
    int context_ticks = 0;
    QObject::connect(&context_timer, &QTimer::timeout, [&]() {
        if (++context_ticks > 200)
        {
            context_timer.stop();
            if (report_menu)
            {
                report_menu->close();
            }
        }
    });
    context_timer.start();
    // Offscreen QTest does not synthesize a context-menu event from a right
    // click, so send the event directly to exercise the actual menu handler.
    QContextMenuEvent context_event(QContextMenuEvent::Mouse, QPoint(5, 5), details->mapToGlobal(QPoint(5, 5)));
    QApplication::sendEvent(details->viewport(), &context_event);
    context_timer.stop();
    application.processEvents();
    CHECK(popup_seen);
    CHECK(window.isVisible());

    // Keyboard invocation must not hit-test a synthetic mouse position and
    // destroy the range that the menu's Copy/Speech actions will consume.
    details->setFocus();
    details->selectAll();
    const int keyboard_anchor = details->textCursor().anchor();
    const int keyboard_position = details->textCursor().position();
    popup_seen = false;
    context_timer.start();
    QContextMenuEvent keyboard_context(QContextMenuEvent::Keyboard,
        QPoint(5, 5), details->mapToGlobal(QPoint(5, 5)));
    QApplication::sendEvent(details->viewport(), &keyboard_context);
    context_timer.stop();
    application.processEvents();
    CHECK(popup_seen);
    CHECK(details->textCursor().anchor() == keyboard_anchor);
    CHECK(details->textCursor().position() == keyboard_position);
    CHECK(details->textCursor().hasSelection());

    // A mouse context click inside an existing range also preserves it.
    popup_seen = false;
    context_timer.start();
    QContextMenuEvent inside_context(QContextMenuEvent::Mouse,
        QPoint(5, 5), details->mapToGlobal(QPoint(5, 5)));
    QApplication::sendEvent(details->viewport(), &inside_context);
    context_timer.stop();
    application.processEvents();
    CHECK(popup_seen);
    CHECK(details->textCursor().anchor() == keyboard_anchor);
    CHECK(details->textCursor().position() == keyboard_position);

    // Clicking outside a small range moves the caret and clears that range.
    QTextCursor tiny_selection(details->document());
    tiny_selection.setPosition(0);
    tiny_selection.setPosition(1, QTextCursor::KeepAnchor);
    details->setTextCursor(tiny_selection);
    QTextCursor document_end(details->document());
    document_end.movePosition(QTextCursor::End);
    const QPoint outside_point = details->cursorRect(document_end).center();
    popup_seen = false;
    context_timer.start();
    QContextMenuEvent outside_context(QContextMenuEvent::Mouse,
        outside_point, details->mapToGlobal(outside_point));
    QApplication::sendEvent(details->viewport(), &outside_context);
    context_timer.stop();
    application.processEvents();
    CHECK(popup_seen);
    CHECK(!details->textCursor().hasSelection());

    window.selectPart(QStringLiteral("Graphics/Displays"));
    application.processEvents();
    details->moveCursor(QTextCursor::Start);
    QAction* find = action(window, QStringLiteral("Find…"));
    CHECK(find);
    find->trigger();
    application.processEvents();
    QPointer<QDialog> panel = window.findChild<QDialog*>(QStringLiteral("findPanel"));
    CHECK(panel && panel->isVisible() && !panel->isModal());
    CHECK(panel->minimumSize() == panel->maximumSize());
    auto* field = panel->findChild<QLineEdit*>(QStringLiteral("findField"));
    auto* next = panel->findChild<QPushButton*>(QStringLiteral("findNext"));
    auto* done = panel->findChild<QPushButton*>(QStringLiteral("findDone"));
    CHECK(field && next && done);
    const QString selected_part = sidebar->currentItem() ? sidebar->currentItem()->text(0) : QString();
    const QString needle = details->toPlainText().section(QLatin1Char('\n'), 0, 0).trimmed();
    CHECK(!selected_part.isEmpty());
    CHECK(!needle.isEmpty());
    field->clear();
    field->setFocus();
    QTest::keyClicks(field, QStringLiteral("Test"));
    CHECK(field->text() == QLatin1String("Test"));
    QTest::keyClick(field, Qt::Key_A, Qt::ControlModifier);
    CHECK(field->selectedText() == QLatin1String("Test"));
    QTest::keyClick(field, Qt::Key_C, Qt::ControlModifier);
    CHECK(QApplication::clipboard()->text() == QLatin1String("Test"));
    const QString report_before_find_editing = details->toPlainText();
    QTest::keyClick(field, Qt::Key_X, Qt::ControlModifier);
    CHECK(field->text().isEmpty());
    CHECK(details->toPlainText() == report_before_find_editing);
    QTest::keyClick(field, Qt::Key_V, Qt::ControlModifier);
    CHECK(field->text() == QLatin1String("Test"));
    CHECK(details->toPlainText() == report_before_find_editing);
    field->setText(needle);
    field->setFocus();
    field->selectAll();
    application.processEvents();
    QAction* edit_copy = menuAction(window, QStringLiteral("Edit"), QStringLiteral("Copy"));
    QAction* edit_select_all = menuAction(window, QStringLiteral("Edit"), QStringLiteral("Select All"));
    CHECK(edit_copy && edit_copy->isEnabled());
    CHECK(edit_cut && edit_cut->isEnabled());
    CHECK(edit_select_all && edit_select_all->isEnabled());
    CHECK(find_selection && !find_selection->isEnabled());
    QApplication::clipboard()->setText(QStringLiteral("clipboard"));
    application.processEvents();
    CHECK(edit_paste && edit_paste->isEnabled());
    edit_copy->trigger();
    CHECK(QApplication::clipboard()->text() == needle);
    edit_select_all->trigger();
    CHECK(field->selectedText() == needle);
    next->click();
    application.processEvents();
    CHECK(details->textCursor().selectedText() == needle);
    CHECK(sidebar->currentItem() && sidebar->currentItem()->text(0) == selected_part);

    // Find Next keeps its menu key equivalent while the separate floating
    // panel and its field are key, as AppKit's standard find panel does.
    details->moveCursor(QTextCursor::Start);
    CHECK(!details->textCursor().hasSelection());
    panel->activateWindow();
    field->setFocus();
    application.processEvents();
    CHECK(QApplication::activeWindow() == panel);
    QTest::keyClick(field, Qt::Key_G, Qt::ControlModifier);
    application.processEvents();
    CHECK(details->textCursor().selectedText() == needle);
    done->click();
    application.processEvents();
    CHECK(!panel || !panel->isVisible());

    // The computer path cell represents SPHardwareDataType in the original.
    QString computer = QSysInfo::machineHostName();
    if (computer.isEmpty())
    {
        computer = QStringLiteral("Computer");
    }
    bool computer_clicked = false;
    for (QToolButton* button : window.findChildren<QToolButton*>())
    {
        if (button->text() == computer && button->isVisible())
        {
            // Exercise mouseReleaseEvent and the direct clicked() chain, not
            // only QAbstractButton::click(); showPath defers sender deletion.
            QTest::mouseClick(button, Qt::LeftButton, Qt::NoModifier, button->rect().center());
            computer_clicked = true;
            break;
        }
    }
    application.processEvents();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    CHECK(computer_clicked);
    CHECK(sidebar->currentItem() && sidebar->currentItem()->text(0) == QLatin1String("Hardware"));

    // NSPathCell shares a shortage between the middle components instead of
    // hiding them or adding scroll arrows. The current (last) component keeps
    // its full width, and a later resize restores all the full-size titles.
    window.selectPart(QStringLiteral("Graphics/Displays"));
    window.resize(400, 322);
    application.processEvents();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    CHECK(window.width() == 400);
    const QList<QToolButton*> path_components = window.findChildren<QToolButton*>(QStringLiteral("pathComponent"));
    CHECK(path_components.size() >= 2);
    CHECK(!window.findChild<QToolButton*>(QStringLiteral("pathLeft")));
    CHECK(!window.findChild<QToolButton*>(QStringLiteral("pathRight")));
    auto* steps = window.findChild<QWidget*>(QStringLiteral("pathSteps"));
    CHECK(steps);
    bool narrowed_middle = false;
    for (int index = 0; index < path_components.size(); ++index)
    {
        QToolButton* button = path_components.at(index);
        CHECK(button->isVisible());
        if (index == path_components.size() - 1)
        {
            CHECK(button->width() == button->sizeHint().width());
            CHECK(button->x() + button->width() <= steps->width());
        }
        else if (index > 0 && button->width() < button->sizeHint().width())
        {
            narrowed_middle = true;
        }
    }
    if (path_components.size() >= 4)
    {
        CHECK(narrowed_middle);
    }
    window.resize(1000, 498);
    application.processEvents();
    for (QToolButton* button : path_components)
    {
        CHECK(button->width() == button->sizeHint().width());
    }
    window.resize(751, 498);
    application.processEvents();

    // Open and cancel the real print dialog offscreen. This checks the two
    // accessory choices without printing or requiring a physical printer.
    window.selectPart(QStringLiteral("Graphics/Displays"));
    application.processEvents();
    bool print_seen = false;
    bool print_choices_ok = false;
    QTimer timer;
    timer.setInterval(10);
    int ticks = 0;
    QObject::connect(&timer, &QTimer::timeout, [&]() {
        if (auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget()))
        {
            print_seen = true;
            auto* current = dialog->findChild<QRadioButton*>(QStringLiteral("printCurrentSection"));
            auto* entire = dialog->findChild<QRadioButton*>(QStringLiteral("printEntireReport"));
            print_choices_ok = current && entire && current->isChecked() && !entire->isChecked()
                && current->text() == QLatin1String("Current section")
                && entire->text() == QLatin1String("Entire report");
            timer.stop();
            dialog->reject();
        }
        else if (++ticks > 200)
        {
            timer.stop();
        }
    });
    timer.start();
    QAction* print = action(window, QStringLiteral("Print…"));
    CHECK(print && print->isEnabled());
    print->trigger();
    timer.stop();
    application.processEvents();
    CHECK(print_seen);
    CHECK(print_choices_ok);

    // The context menu's panel commands really format the selected rich text;
    // they are not merely enabled placeholders. The report stays read-only.
    details->setFocus();
    details->selectAll();
    application.processEvents();
    const QFont old_font = details->currentFont();
    QFont new_font = old_font;
    new_font.setPointSize(18);
    bool font_seen = false;
    QTimer font_timer;
    font_timer.setInterval(10);
    int font_ticks = 0;
    QObject::connect(&font_timer, &QTimer::timeout, [&]() {
        if (auto* dialog = qobject_cast<QFontDialog*>(QApplication::activeModalWidget()))
        {
            font_seen = true;
            dialog->setCurrentFont(new_font);
            dialog->accept();
            font_timer.stop();
        }
        else if (++font_ticks > 200)
        {
            font_timer.stop();
        }
    });
    font_timer.start();
    QAction* show_fonts = menuAction(window, QStringLiteral("Font"), QStringLiteral("Show Fonts"));
    CHECK(show_fonts && show_fonts->isEnabled());
    show_fonts->trigger();
    font_timer.stop();
    application.processEvents();
    CHECK(font_seen);
    CHECK(details->currentFont().pointSize() == new_font.pointSize());
    CHECK(details->currentFont() != old_font);
    CHECK(details->isReadOnly());

    const QColor new_color(12, 34, 56);
    bool color_seen = false;
    QTimer color_timer;
    color_timer.setInterval(10);
    int color_ticks = 0;
    QObject::connect(&color_timer, &QTimer::timeout, [&]() {
        if (auto* dialog = qobject_cast<QColorDialog*>(QApplication::activeModalWidget()))
        {
            color_seen = true;
            dialog->setCurrentColor(new_color);
            dialog->accept();
            color_timer.stop();
        }
        else if (++color_ticks > 200)
        {
            color_timer.stop();
        }
    });
    color_timer.start();
    QAction* show_colors = menuAction(window, QStringLiteral("Font"), QStringLiteral("Show Colors"));
    CHECK(show_colors && show_colors->isEnabled());
    show_colors->trigger();
    color_timer.stop();
    application.processEvents();
    CHECK(color_seen);
    CHECK(details->textColor() == new_color);
    CHECK(details->isReadOnly());

    // Real keyboard navigation scrolls the report and Ctrl+Home returns to its
    // start. Widget-width wrapping must not create a horizontal scroll range.
    window.resize(600, 400);
    vertical->setSizes({120, 80});
    application.processEvents();
    QTextCursor scroll_cursor = details->textCursor();
    scroll_cursor.movePosition(QTextCursor::Start);
    details->setTextCursor(scroll_cursor);
    details->setFocus();
    CHECK(details->verticalScrollBar()->maximum() > 0);
    CHECK(details->horizontalScrollBar()->maximum() == 0);
    QTest::keyClick(details, Qt::Key_End, Qt::ControlModifier);
    application.processEvents();
    CHECK(details->textCursor().position() == details->document()->characterCount() - 1);
    CHECK(details->verticalScrollBar()->value() > 0);
    QTest::keyClick(details, Qt::Key_Home, Qt::ControlModifier);
    application.processEvents();
    CHECK(details->textCursor().position() == 0);
    QTest::keyClick(details, Qt::Key_PageDown);
    application.processEvents();
    CHECK(details->textCursor().position() > 0 || details->verticalScrollBar()->value() > 0);

    // Two docks with the same visible name still have different path links.
    // Clicking the parent of the second dock's child must select the second
    // dock, not the first row that happens to have the same title.
    ReportItem first_path_dock = make_item(QStringLiteral("Dock"));
    first_path_dock.identifier = QStringLiteral("0-1");
    ReportItem first_path_device = make_item(QStringLiteral("Device"));
    first_path_device.identifier = QStringLiteral("0-1-1");
    first_path_device.trail = QStringList{"Dock"};
    first_path_device.trail_identifiers = QStringList{"0-1"};
    first_path_dock.children.append(first_path_device);
    ReportItem second_path_dock = make_item(QStringLiteral("Dock"));
    second_path_dock.identifier = QStringLiteral("0-2");
    ReportItem second_path_device = make_item(QStringLiteral("Device"));
    second_path_device.identifier = QStringLiteral("0-2-1");
    second_path_device.trail = QStringList{"Dock"};
    second_path_device.trail_identifiers = QStringList{"0-2"};
    second_path_dock.children.append(second_path_device);
    SystemInformationWindowTestAccess::setContentsItems(window, {first_path_dock, second_path_dock});
    SystemInformationWindowTestAccess::showPath(window, 3);
    application.processEvents();
    QToolButton* second_dock_step = nullptr;
    for (QToolButton* button : window.findChildren<QToolButton*>(QStringLiteral("pathComponent")))
    {
        if (button->isVisible() && button->text() == QLatin1String("Dock"))
        {
            second_dock_step = button;
            break;
        }
    }
    CHECK(second_dock_step);
    QTest::mouseClick(second_dock_step, Qt::LeftButton);
    application.processEvents();
    CHECK(contents->currentItem() && contents->currentItem()->data(0, Qt::UserRole + 2).toInt() == 2);

    std::fprintf(stderr, "System Information window interaction checks passed (%d selections)\n", selections);
    return 0;
}
