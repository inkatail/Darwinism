// The settings window's frame: its menus, how the overview is laid out, the
// spotlight a search throws on it, and the time a change of page takes. The
// pictures are made here; nothing of the original is needed.

#include <QAbstractButton>
#include <QAction>
#include <QButtonGroup>
#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTimeEdit>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QPainter>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>

#include <algorithm>

#include "choices.hpp"
#include "dock-menu.hpp"
#include "general-pane.hpp"
#include "notifications-pane.hpp"
#include "overview.hpp"
#include "page-motion.hpp"
#include "search-results.hpp"
#include "settings-window.hpp"
#include "spotlight-shade.hpp"

namespace
{
const int light_side = 110;

// A black square with a round hole that keeps `kept` of the black.
void write_light(const QString& path, int kept)
{
    for (const int scale : {1, 2})
    {
        QImage image(light_side * scale, light_side * scale, QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::black);
        QPainter painter(&image);
        painter.setCompositionMode(QPainter::CompositionMode_Source);
        painter.setBrush(QColor(0, 0, 0, kept));
        painter.setPen(Qt::NoPen);
        painter.drawEllipse(image.rect().adjusted(10 * scale, 10 * scale, -10 * scale, -10 * scale));
        painter.end();
        QString name = path;
        QVERIFY(image.save(scale == 1 ? name : name.replace(QStringLiteral(".png"), QStringLiteral("@2x.png"))));
    }
}

// Sea Lion's own numbers (make_theme.py).
QVariantMap sea_lion_looks()
{
    return {{"columns", 8}, {"icon_size", 40}, {"cell_pitch", 82}, {"first_cell_middle", 47}, {"line_pitch", 92},
        {"group_bottom", 20}, {"group_gap", 0}, {"icon_top", 22}, {"label_baseline", 79.5}, {"stripe", "#ededed"},
        {"stripe_alternate", "#e5e5e5"}, {"line_colors", QStringList{"#d4d4d4", "#cdcdcd"}},
        {"light_line_colors", QStringList{"#efefef", "#f4f4f4"}}, {"spotlight_found", "found.png"},
        {"spotlight_chosen", "chosen.png"}, {"spotlight_middle", 56}, {"spotlight_shade", 0.25},
        {"spotlight_fade_ms", 20}, {"spotlight_blinks", 2}, {"spotlight_blink_ms", 30}, {"alphabetical_line_pitch", 80},
        {"alphabetical_bottom", 40}};
}

QVariantMap sea_lion_motion()
{
    return {{"kind", "resize"}, {"growth_ms", 80}, {"growth_per_point", 0.25}, {"shortest_ms", 250}, {"factor", 0.777},
        {"curve", "sine"}};
}

QList<QList<Overview::Entry>> two_groups()
{
    return {{{"theme", "General", "none", "look"}, {"dock", "Dock", "none", "magnification"}},
        {{"sound", "Sound", "none", "volume"}, {"energy", "Energy\nSaver", "none", "battery"}}};
}

QStringList shown_names(const Overview& overview)
{
    QList<QAbstractButton*> cells;
    for (QObject* child : overview.children())
    {
        auto* cell = qobject_cast<QAbstractButton*>(child);
        if (cell && !cell->isHidden())
        {
            cells << cell;
        }
    }
    std::sort(cells.begin(), cells.end(), [](QAbstractButton* first, QAbstractButton* second) {
        return std::pair(first->y(), first->x()) < std::pair(second->y(), second->x());
    });
    QStringList names;
    for (QAbstractButton* cell : cells)
    {
        names << cell->accessibleName();
    }
    return names;
}

QStringList titles(const QMenu* menu)
{
    QStringList titles;
    for (const QAction* action : menu->actions())
    {
        titles << (action->isSeparator() ? QStringLiteral("-") : action->text());
    }
    return titles;
}
} // namespace

class TestSettingsFrame : public QObject
{
    Q_OBJECT

  private:
    QTemporaryDir directory;

    QString choicesPath() const { return directory.filePath(QStringLiteral("choices.json")); }

    QJsonObject heldSettings() const
    {
        QFile file(choicesPath());
        return file.open(QIODevice::ReadOnly)
                   ? QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("settings")).toObject()
                   : QJsonObject();
    }

    QMenu* menu(const SettingsWindow& window, const QString& title) const
    {
        for (const QAction* action : window.menuBar()->actions())
        {
            if (action->text() == title)
            {
                return action->menu();
            }
        }
        return nullptr;
    }

    static QAction* item(const QMenu* menu, const QString& title)
    {
        for (QAction* action : menu->actions())
        {
            if (action->text() == title)
            {
                return action;
            }
        }
        return nullptr;
    }

  private slots:
    void initTestCase()
    {
        QVERIFY(directory.isValid());
        write_light(directory.filePath(QStringLiteral("found.png")), 89);
        write_light(directory.filePath(QStringLiteral("chosen.png")), 0);
        const QVariantMap theme{{"settings", QVariantMap{{"overview", sea_lion_looks()}}},
            {"animation", QVariantMap{{"settings_page", sea_lion_motion()}}}};
        const QVariantMap config{{"settings",
            QVariantMap{{"name", "System Preferences"}, {"order", "categories"}, {"hidden_panes", QStringList()},
                {"search_terms",
                    QVariantMap{{"dock", QVariantList{QVariantMap{{"title", "Dock size"}, {"index", "qqbig"}},
                                             QVariantMap{{"word", "test_label"}, {"index", "qqother"}},
                                             QVariantMap{{"word", "no_such_word"}, {"index", "qqnone"}}}}}},
                {"words", QVariantMap{{"test_label", "Hide\nit:"}, {"menu_show_all", "Show All Preferences"},
                              {"menu_customize", "Customize..."}}}}}};
        const QVariantMap settings{{"desktop", "sea-lion"}, {"config", config}, {"theme", theme},
            {"theme_directory", directory.path()}, {"user_choices_file", choicesPath()}};
        QFile file(directory.filePath(QStringLiteral("shell.json")));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(QJsonDocument(QJsonObject::fromVariantMap(settings)).toJson());
        qputenv("DESKTOP_SHELL_SETTINGS", file.fileName().toUtf8());
    }

    void init() { QFile::remove(choicesPath()); }

    // As NSPrefPanesManager's menus: every pane not hidden, the open one ticked.
    void menusListThePanes()
    {
        Choices choices;
        SettingsWindow window(choices);
        auto* served = window.findChild<DockMenu*>();
        QVERIFY(served);
        const auto labels = [&](const QString& ticked) {
            DockMenuItem root;
            served->GetLayout(0, -1, {}, root);
            QStringList found;
            for (const QDBusVariant& child : root.children)
            {
                const auto item = child.variant().value<DockMenuItem>();
                const QString label = item.properties.value("label").toString();
                if (item.properties.value("visible").toBool())
                {
                    found << label;
                }
                if ((item.properties.value("toggle-state").toInt() == 1) != (label == ticked))
                {
                    found << "wrong tick: " + label;
                }
            }
            return found;
        };
        QStringList expected;
        for (const auto& [name, title] : SettingsWindow::shownPanes(choices))
        {
            expected << title;
        }
        QVERIFY(expected.size() > 20);
        QCOMPARE(labels(QString()), expected);

        window.showPane("sound");
        QCOMPARE(labels("Sound"), expected);
        // Its own entry again: still open, still ticked.
        const int place = int(expected.indexOf("Sound")) + 1;
        served->Event(place, "clicked", QDBusVariant(QString()), 0);
        QTest::qWait(10);
        QCOMPARE(labels("Sound"), expected);
        served->Event(int(expected.indexOf("Network")) + 1, "clicked", QDBusVariant(QString()), 0);
        QTRY_COMPARE(window.windowTitle(), "Network");
        QCOMPARE(labels("Network"), expected);

        choices.set("settings", "hidden_panes", QStringList{"sound"});
        QVERIFY(!SettingsWindow::shownPanes(choices).contains({"sound", "Sound"}));
        SettingsWindow without(choices);
        served = without.findChild<DockMenu*>();
        expected.removeOne("Sound");
        QCOMPARE(labels(QString()), expected);
    }

    void timing_is_the_frameworks()
    {
        const QVariantMap motion = sea_lion_motion();
        // int(80 * ln(150 / 4 + 1)) = 292, times 0.777.
        QCOMPARE(page_timing(motion, 150).resize_ms, 227);
        QCOMPARE(page_timing(motion, -150).resize_ms, page_timing(motion, 150).resize_ms);
        QCOMPARE(page_timing(motion, 150).fade_ms, page_timing(motion, 150).resize_ms);
        // Never under 250 ms times 0.777.
        QCOMPARE(page_timing(motion, 10).resize_ms, 194);
        QCOMPARE(page_timing(motion, 0).resize_ms, 0);
        QCOMPARE(page_timing(motion, 0).fade_ms, 194);
        QCOMPARE(page_curve(motion).type(), QEasingCurve::InOutSine);
    }

    void timing_without_growth_is_by_duration()
    {
        const QVariantMap motion{{"kind", "resize"}, {"duration_ms", 200}};
        QCOMPARE(page_timing(motion, 300).resize_ms, 400);
        QCOMPARE(page_timing(motion, 0).fade_ms, 100);
        QCOMPARE(page_curve(motion).type(), QEasingCurve::InOutQuad);
    }

    void stripes_and_lines_are_the_themes()
    {
        Overview overview(two_groups(), sea_lion_looks(), directory.path());
        overview.resize(overview.sizeHint());
        QCOMPARE(overview.size(), QSize(668, 224));
        const QImage drawn = overview.grab().toImage();
        const int x = 660;
        QCOMPARE(drawn.pixelColor(x, 110), QColor("#ededed"));
        QCOMPARE(drawn.pixelColor(x, 111), QColor("#d4d4d4"));
        QCOMPARE(drawn.pixelColor(x, 112), QColor("#efefef"));
        QCOMPARE(drawn.pixelColor(x, 113), QColor("#e5e5e5"));
    }

    void overview_is_arranged()
    {
        Overview overview(two_groups(), sea_lion_looks(), directory.path());
        QCOMPARE(shown_names(overview), QStringList({"General", "Dock", "Sound", "Energy Saver"}));

        overview.arrange({true, {}, false});
        QCOMPARE(shown_names(overview), QStringList({"Dock", "Energy Saver", "General", "Sound"}));
        // One line, and what 100 points reach under the 80 of its pitch, and 20.
        QCOMPARE(overview.sizeHint().height(), 120);

        // A group with nothing left in it takes no stripe.
        overview.arrange({false, {"sound", "energy"}, false});
        QCOMPARE(shown_names(overview), QStringList({"General", "Dock"}));
        QCOMPARE(overview.sizeHint().height(), 112);

        overview.arrange({false, {"sound"}, true});
        QCOMPARE(shown_names(overview).size(), 4);
        QSignalSpy kept(&overview, &Overview::keptChanged);
        for (QCheckBox* box : overview.findChildren<QCheckBox*>())
        {
            QVERIFY(!box->isHidden());
            QCOMPARE(box->isChecked(), box->accessibleName() != QLatin1String("Sound"));
            if (box->accessibleName() == QLatin1String("Dock"))
            {
                box->click();
            }
        }
        QCOMPARE(kept.size(), 1);
        QCOMPARE(kept.first(), QVariantList({"dock", false}));
    }

    void lights_cut_the_shade()
    {
        SpotlightShade shade(sea_lion_looks(), directory.path(), nullptr);
        QVERIFY(shade.usable());
        shade.resize(400, 120);
        shade.shine({{QPointF(60, 56), false}, {QPointF(300, 56), true}});
        const QImage mask = shade.mask();
        QCOMPARE(mask.pixelColor(60, 56).alpha(), 89);
        QCOMPARE(mask.pixelColor(300, 56).alpha(), 0);
        QCOMPARE(mask.pixelColor(180, 56).alpha(), 255);
        // Two lights on one spot let through what both do.
        shade.shine({{QPointF(60, 56), false}, {QPointF(70, 56), false}});
        QVERIFY(qAbs(shade.mask().pixelColor(65, 56).alpha() - 89 * 89 / 255) <= 1);
    }

    void a_search_lights_what_it_finds()
    {
        Overview overview(two_groups(), sea_lion_looks(), directory.path());
        overview.resize(overview.sizeHint());
        overview.show();
        const auto at = [&overview](int x, int y) { return overview.grab().toImage().pixelColor(x, y).red(); };
        const int right = 660;
        overview.mark(QStringLiteral("dock"), QStringLiteral("dock"));
        // A quarter of black over the first stripe.
        QTRY_VERIFY(qAbs(at(right, 100) - qRound(0xed * 0.75)) <= 1);
        // Nothing is left of the shade beside the chosen one's icon.
        QCOMPARE(at(47 + 82 + 28, 56), 0xed);
        overview.mark(QString());
        QTRY_COMPARE(at(right, 100), 0xed);
    }

    void results_come_likeliest_first()
    {
        const QList<QList<Overview::Entry>> groups{{{"a", "Mail & Sound", "none", ""}, {"b", "Soundscape", "none", ""},
            {"c", "Displays", "none", "sound"}, {"d", "Sound", "none", ""}, {"e", "Dock", "none", ""}}};
        Overview overview(groups, sea_lion_looks(), directory.path());
        QStringList names;
        for (const Overview::Entry& entry : overview.found(QStringLiteral("sound")))
        {
            names << entry.name;
        }
        QCOMPARE(names, QStringList({"d", "b", "a", "c"}));
    }

    void terms_are_found_by_their_words()
    {
        const QList<QList<Overview::Entry>> groups{
            {{"sound", "Sound", "none", "audio", {{"Output volume", "louder"}, {"Mute", "volume"}}},
                {"dock", "Dock", "none", ""}}};
        Overview overview(groups, sea_lion_looks(), directory.path());
        const auto titles = [&overview](const char* text) {
            QStringList found;
            for (const Overview::Entry& entry : overview.found(QLatin1String(text)))
            {
                found << entry.name + QLatin1Char('/') + entry.title;
            }
            return found;
        };
        QCOMPARE(titles("vol"), QStringList({"sound/Output volume", "sound/Mute"}));
        // Every word, only the last of them unfinished.
        QCOMPARE(titles("volume out"), QStringList({"sound/Output volume"}));
        QCOMPARE(titles("vol output"), QStringList());
        // From a word's start, not from its middle.
        QCOMPARE(titles("ound"), QStringList());
        QCOMPARE(titles("&"), QStringList());
    }

    void arrows_and_names_go_to_panes()
    {
        QList<QList<Overview::Entry>> groups{
            {}, {{"i", "Ink", "none", ""}}, {{"j", "Japan", "none", ""}, {"k", "Kiosk", "none", ""}}};
        for (const char* name : {"a", "b", "c"})
        {
            groups[0].append(
                {QLatin1String(name), QString(QLatin1String(name)).toUpper() + QStringLiteral("pane"), "none", ""});
        }
        Overview overview(groups, sea_lion_looks(), directory.path());
        overview.show();
        overview.activateWindow();
        const auto at = [&overview]() {
            const auto* focused = qobject_cast<QAbstractButton*>(overview.focusWidget());
            return focused ? focused->accessibleName() : QString();
        };
        const auto press = [&overview](Qt::Key key) { QTest::keyClick(overview.focusWidget(), key); };
        QVERIFY(overview.focusPane(QStringLiteral("bp")));
        QCOMPARE(at(), QStringLiteral("Bpane"));
        // Past the second line, which has nothing in this column, and round again.
        press(Qt::Key_Down);
        QCOMPARE(at(), QStringLiteral("Kiosk"));
        press(Qt::Key_Down);
        QCOMPARE(at(), QStringLiteral("Bpane"));
        press(Qt::Key_Up);
        QCOMPARE(at(), QStringLiteral("Kiosk"));
        press(Qt::Key_Left);
        QCOMPARE(at(), QStringLiteral("Japan"));
        press(Qt::Key_Left);
        QCOMPARE(at(), QStringLiteral("Ink"));
        QVERIFY(!overview.focusPane(QStringLiteral("x")));
        QCOMPARE(at(), QStringLiteral("Ink"));
    }

    void typing_a_name_goes_to_its_pane()
    {
        Choices choices;
        SettingsWindow window(choices);
        window.show();
        auto* overview = window.findChild<Overview*>();
        overview->setFocus();
        const auto at = [&window]() {
            const auto* focused = qobject_cast<QAbstractButton*>(window.focusWidget());
            return focused ? focused->accessibleName() : QString();
        };
        QTest::keyClicks(overview, QStringLiteral("d"));
        QVERIFY(at().startsWith(QLatin1Char('D')));
        QTest::keyClicks(window.focusWidget(), QStringLiteral("o"));
        QVERIFY(at().startsWith(QLatin1String("Do")));
        // Half a second later another name begins.
        QTest::qWait(600);
        QTest::keyClicks(window.focusWidget(), QStringLiteral("s"));
        QVERIFY(at().startsWith(QLatin1Char('S')));
        // Space opens it.
        const QString title = at();
        QTest::keyClick(window.focusWidget(), Qt::Key_Space);
        QTRY_COMPARE(window.windowTitle(), title);
    }

    void the_chosen_light_blinks_twice()
    {
        Overview overview(two_groups(), sea_lion_looks(), directory.path());
        overview.resize(overview.sizeHint());
        overview.show();
        overview.mark(QStringLiteral("dock"), QStringLiteral("dock"));
        const auto beside_icon = [&overview]() { return overview.grab().toImage().pixelColor(157, 56).red(); };
        QTRY_VERIFY(overview.grab().toImage().pixelColor(660, 100).red() < 0xed - 50);
        QCOMPARE(beside_icon(), 0xed);
        bool done = false;
        overview.blinkChosen([&done]() { done = true; });
        QVERIFY(beside_icon() < 0xed);
        QVERIFY(!done);
        int changes = 1;
        int last = beside_icon();
        QElapsedTimer waited;
        waited.start();
        while (!done && waited.elapsed() < 3000)
        {
            QTest::qWait(3);
            const int now = beside_icon();
            changes += now != last;
            last = now;
        }
        QVERIFY(done);
        QCOMPARE(changes, 4);
        QCOMPARE(last, 0xed);
    }

    void results_are_listed_under_the_field()
    {
        Choices choices;
        SettingsWindow window(choices);
        window.show();
        auto* search = window.findChild<QLineEdit*>();
        auto* results = window.findChild<SearchResults*>();
        auto* list = results->findChild<QListWidget*>();
        search->setFocus();
        QTest::keyClicks(search, QStringLiteral("d"));
        QVERIFY(results->isVisible());
        QVERIFY(list->count() > 1);
        QVERIFY(results->selected().isEmpty());
        QCOMPARE(list->sizeHintForRow(0), 20);
        QVERIFY(list->width() >= search->width());
        // Nothing is selected, so Return has nothing to open.
        QTest::keyClick(search, Qt::Key_Return);
        QVERIFY(results->isVisible());
        QTest::keyClick(search, Qt::Key_Down);
        QTest::keyClick(search, Qt::Key_Down);
        QCOMPARE(list->currentRow(), 1);
        QTest::keyClick(search, Qt::Key_Up);
        QCOMPARE(list->currentRow(), 0);
        const QString title = list->currentItem()->text();
        QTest::keyClick(search, Qt::Key_Return);
        QVERIFY(!results->isVisible());
        QTRY_COMPARE(window.windowTitle(), title);
        // The words stay until Show All.
        QCOMPARE(search->text(), QStringLiteral("d"));
        item(menu(window, "View"), "Show All Preferences")->trigger();
        QCOMPARE(search->text(), QString());

        // Named in full, it's selected at once; found nowhere, there is no list.
        search->setText(QStringLiteral("sound"));
        QCOMPARE(results->selected(), QStringLiteral("sound"));
        // The config's terms, under their own titles or a label's words.
        search->setText(QStringLiteral("qq"));
        QCOMPARE(list->count(), 2);
        QCOMPARE(list->item(0)->text(), QStringLiteral("Dock size"));
        QCOMPARE(list->item(1)->text(), QStringLiteral("Hide it"));
        QCOMPARE(list->item(1)->data(Qt::UserRole).toString(), QStringLiteral("dock"));
        search->setText(QStringLiteral("zzzz"));
        QVERIFY(!results->isVisible());
    }

    void without_pictures_a_search_pales()
    {
        QVariantMap looks = sea_lion_looks();
        looks.insert("spotlight_found", "missing.png");
        Overview overview(two_groups(), looks, directory.path());
        overview.resize(overview.sizeHint());
        overview.show();
        overview.mark(QStringLiteral("dock"));
        QCOMPARE(overview.grab().toImage().pixelColor(660, 100), QColor("#ededed"));
    }

    void menus_are_the_nibs()
    {
        Choices choices;
        SettingsWindow window(choices);
        QStringList bar;
        for (const QAction* action : window.menuBar()->actions())
        {
            bar << action->text();
        }
        QCOMPARE(bar, QStringList({"System Preferences", "Edit", "View", "Window", "Help"}));
        // The menu bar adds Quit.
        QCOMPARE(
            titles(menu(window, "System Preferences")), QStringList({"About System Preferences", "-", "Services", "-",
                                                            "Hide System Preferences", "Hide Others", "Show All"}));
        QCOMPARE(titles(menu(window, "Help")), QStringList({"System Preferences Help"}));
        QCOMPARE(titles(menu(window, "Edit")),
            QStringList({"Undo", "Redo", "-", "Cut", "Copy", "Paste", "Clear", "Select All"}));
        QCOMPARE(titles(menu(window, "View")).first(9),
            QStringList({"Back", "Forward", "Show All Preferences", "Customize...", "-", "Organize by Categories",
                "Organize Alphabetically", "Search", "-"}));
        QCOMPARE(titles(menu(window, "Window")), QStringList({"Close", "Minimize"}));

        // Command is Ctrl in all of the desktop's programs.
        const QMenu* view = menu(window, "View");
        QCOMPARE(item(view, "Back")->shortcut(), QKeySequence("Ctrl+["));
        QCOMPARE(item(view, "Forward")->shortcut(), QKeySequence("Ctrl+]"));
        QCOMPARE(item(view, "Show All Preferences")->shortcut(), QKeySequence("Ctrl+L"));
        QCOMPARE(item(view, "Search")->shortcut(), QKeySequence("Ctrl+F"));
        QCOMPARE(item(menu(window, "Edit"), "Redo")->shortcut(), QKeySequence("Ctrl+Shift+Z"));
        QVERIFY(item(view, "Organize by Categories")->isChecked());
    }

    void edit_works_on_the_search_field()
    {
        Choices choices;
        SettingsWindow window(choices);
        window.show();
        auto* search = window.findChild<QLineEdit*>();
        QVERIFY(search);
        search->setFocus();
        QTRY_VERIFY(item(menu(window, "Edit"), "Clear")->isEnabled());
        search->setText(QStringLiteral("dock"));
        item(menu(window, "Edit"), "Select All")->trigger();
        QCOMPARE(search->selectedText(), QStringLiteral("dock"));
        item(menu(window, "Edit"), "Clear")->trigger();
        QCOMPARE(search->text(), QString());
    }

    void organizing_and_customizing_are_kept()
    {
        Choices choices;
        SettingsWindow window(choices);
        window.show();
        const QMenu* view = menu(window, "View");
        auto* overview = window.findChild<Overview*>();
        item(view, "Organize Alphabetically")->trigger();
        QCOMPARE(heldSettings().value("order").toString(), QStringLiteral("alphabetical"));
        QStringList names = shown_names(*overview);
        QStringList sorted = names;
        std::sort(sorted.begin(), sorted.end(),
            [](const QString& first, const QString& second) { return first.localeAwareCompare(second) < 0; });
        QCOMPARE(names, sorted);

        item(view, "Customize...")->trigger();
        QVERIFY(!window.findChild<QLineEdit*>()->isEnabled());
        QVERIFY(!item(view, "Organize by Categories")->isEnabled());
        QCheckBox* box = overview->findChildren<QCheckBox*>().first();
        const QString left_out = box->accessibleName();
        box->click();
        QCOMPARE(heldSettings().value("hidden_panes").toArray().size(), 1);
        item(view, "Customize...")->trigger();
        QVERIFY(window.findChild<QLineEdit*>()->isEnabled());
        QVERIFY(!shown_names(*overview).contains(left_out));

        // A pane left out of the overview still opens by name.
        window.showPane(heldSettings().value("hidden_panes").toArray().first().toString());
        QCOMPARE(window.windowTitle(), left_out);
    }

    // LookPref.nib's page: its size, its choices, and what a new OS X has set.
    void general_is_the_nibs()
    {
        Choices choices;
        SettingsWindow window(choices);
        window.show();
        window.showPane(QStringLiteral("general"));
        QCOMPARE(window.windowTitle(), QStringLiteral("General"));
        auto* pane = window.findChild<GeneralPane*>();
        QVERIFY(pane);
        QCOMPARE(pane->size(), QSize(668, 442));
        QCOMPARE(pane->mapTo(pane->parentWidget(), QPoint(0, 0)), QPoint(0, 0));

        const auto listed = [pane](const char* name) {
            const auto* menu = pane->findChild<QComboBox*>(QLatin1String(name));
            QStringList titles;
            for (int index = 0; menu && index < menu->count(); index++)
            {
                titles << menu->itemText(index);
            }
            return titles;
        };
        QCOMPARE(listed("general_appearance"), QStringList({"Blue", "Graphite"}));
        QCOMPARE(listed("general_highlight"),
            QStringList({"Graphite", "Silver", "Blue", "Gold", "Red", "Orange", "Green", "Purple", "Other…"}));
        QCOMPARE(listed("general_sidebar"), QStringList({"Small", "Medium", "Large"}));
        QCOMPARE(listed("general_recent"), QStringList({"None", "5", "10", "15", "20", "30", "50"}));

        const auto chosen = [pane](const char* name) {
            return pane->findChild<QComboBox*>(QLatin1String(name))->currentText();
        };
        QCOMPARE(chosen("general_appearance"), QStringLiteral("Blue"));
        QCOMPARE(chosen("general_highlight"), QStringLiteral("Blue"));
        QCOMPARE(chosen("general_sidebar"), QStringLiteral("Medium"));
        QCOMPARE(chosen("general_recent"), QStringLiteral("10"));
        const auto radios = [pane](const char* name) { return pane->findChild<QButtonGroup*>(QLatin1String(name)); };
        QCOMPARE(radios("general_scroll_bars")->buttons().size(), 3);
        QCOMPARE(radios("general_scroll_bars")->checkedId(), 0);
        QCOMPARE(radios("general_scroll_click")->buttons().size(), 2);
        QCOMPARE(radios("general_scroll_click")->checkedId(), 0);
        QVERIFY(!pane->findChild<QCheckBox*>("general_ask_changes")->isChecked());
        QVERIFY(pane->findChild<QCheckBox*>("general_close_windows")->isChecked());
        QVERIFY(pane->findChild<QCheckBox*>("general_smoothing")->isChecked());
        // The page is drawn without any of the theme's pictures.
        QVERIFY(!pane->grab().isNull());
    }

    // NotificationCenterPref.nib's page, its list, and what the choices write.
    void notifications_are_the_nibs()
    {
        const auto kept = [this] {
            QFile file(choicesPath());
            return file.open(QIODevice::ReadOnly)
                ? QJsonDocument::fromJson(file.readAll()).object()["notifications"].toObject()
                : QJsonObject();
        };
        Choices choices;
        const auto sender = [](const char* name) { return QVariantMap{{"name", name}, {"icon", ""}}; };
        choices.set("notifications", "seen",
            QVariantMap{{"zz-one", sender("AAA One")}, {"zz-two", sender("AAA Two")}, {"zz-three", sender("AAA Zed")}});
        SettingsWindow window(choices);
        window.show();
        window.showPane(QStringLiteral("notifications"));
        auto* pane = window.findChild<NotificationsPane*>();
        QVERIFY(pane);
        QCOMPARE(pane->size(), QSize(668, 490));
        QCOMPARE(pane->mapTo(pane->parentWidget(), QPoint(0, 0)), QPoint(0, 0));

        auto* list = pane->findChild<QListWidget*>("notifications_list");
        const auto shown = [list] {
            QStringList titles;
            for (int row = 0; row < list->count(); row++)
            {
                titles << list->item(row)->text();
            }
            return titles;
        };
        const auto ours = [&shown] { return shown().filter(QStringLiteral("AAA")); };
        QCOMPARE(shown().first(), QStringLiteral("Do Not Disturb"));
        QCOMPARE(shown().at(1), QStringLiteral("In Notification Center"));
        QCOMPARE(shown().last(), QStringLiteral("Not In Notification Center"));
        QCOMPARE(ours(), QStringList({"AAA One", "AAA Two", "AAA Zed"}));
        QCOMPARE(list->currentRow(), 0);
        QCOMPARE(list->sizeHintForRow(0), 41);
        QCOMPARE(list->sizeHintForRow(1), 31);

        // Do Not Disturb: the hours of a new OS X, and FaceTime's boxes greyed.
        const auto box = [pane](const char* name) { return pane->findChild<QCheckBox*>(QLatin1String(name)); };
        QVERIFY(!box("notifications_quiet_scheduled")->isChecked());
        QVERIFY(box("notifications_quiet_mirroring")->isChecked());
        QVERIFY(!box("notifications_calls")->isEnabled());
        auto* from = pane->findChild<QTimeEdit*>("notifications_quiet_from");
        QCOMPARE(from->time(), QTime(22, 0));
        QCOMPARE(pane->findChild<QTimeEdit*>("notifications_quiet_to")->time(), QTime(7, 0));
        box("notifications_quiet_scheduled")->click();
        from->setTime(QTime(21, 30));
        QCOMPARE(kept()["quiet_scheduled"].toBool(), true);
        QCOMPARE(kept()["quiet_from"].toInt(), 21 * 60 + 30);

        // A program's page.
        list->setCurrentRow(int(shown().indexOf(QStringLiteral("AAA Two"))));
        QVERIFY(box("notifications_badge")->isVisible());
        QVERIFY(!box("notifications_preview")->isVisible());
        box("notifications_sound")->click();
        QTest::mouseClick(pane->findChild<QWidget*>("notifications_style"), Qt::LeftButton, {}, QPoint(300, 40));
        QCOMPARE(kept()["programs"].toObject()["zz-two"].toObject(), (QJsonObject{{"sound", false}, {"style", "alert"}}));

        // Out of the list and back to its top.
        box("notifications_in_list")->click();
        QCOMPARE(shown().last(), QStringLiteral("AAA Two"));
        QCOMPARE(list->currentItem()->text(), QStringLiteral("AAA Two"));
        pane->moveProgram(QStringLiteral("zz-two"), 2);
        QCOMPARE(shown().at(2), QStringLiteral("AAA Two"));
        QCOMPARE(kept()["order"].toArray().first().toString(), QStringLiteral("zz-two"));
        QVERIFY(kept()["programs"].toObject()["zz-two"].toObject()["in_list"].toBool());
        // Nothing goes above the first heading.
        pane->moveProgram(QStringLiteral("zz-one"), 1);
        QCOMPARE(shown().at(2), QStringLiteral("AAA Two"));
        QVERIFY(!pane->grab().isNull());
    }

    void general_keeps_the_look()
    {
        // No session here, so the command that would apply it must not be found.
        const QByteArray path = qgetenv("PATH");
        qputenv("PATH", "/nonexistent");
        const auto restore = qScopeGuard([&path]() { qputenv("PATH", path); });
        Choices choices;
        SettingsWindow window(choices);
        window.show();
        window.showPane(QStringLiteral("general"));
        auto* pane = window.findChild<GeneralPane*>();
        auto* appearance = pane->findChild<QComboBox*>(QStringLiteral("general_appearance"));
        appearance->showPopup();
        auto* opened = appearance->findChild<QMenu*>();
        QVERIFY(opened);
        QVERIFY(opened->actions().at(0)->isChecked());
        // This theme has no other colouring and no highlight colours.
        QVERIFY(!opened->actions().at(1)->isEnabled());
        appearance->hidePopup();
        auto* highlight = pane->findChild<QComboBox*>(QStringLiteral("general_highlight"));
        QCOMPARE(highlight->currentText(), QStringLiteral("Blue"));
        QVERIFY(!highlight->model()->flags(highlight->model()->index(0, 0)).testFlag(Qt::ItemIsEnabled));
        pane->findChild<QCheckBox*>("general_ask_changes")->click();
        QVERIFY(!QFile::exists(choicesPath()));

        Q_EMIT appearance->activated(1);
        Q_EMIT highlight->activated(7);
        QFile file(choicesPath());
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QJsonObject kept = QJsonDocument::fromJson(file.readAll()).object();
        QCOMPARE(kept.keys(), QStringList{QStringLiteral("appearance")});
        QCOMPARE(kept["appearance"].toObject(), (QJsonObject{{"color", "graphite"}, {"highlight", "purple"}}));
        file.close();
        // Blue is the theme's own.
        Q_EMIT highlight->activated(2);
        QCOMPARE(choices.value("appearance", "highlight").toString(), QString());

        // "Other…" takes the last mixed colour at once, 0.5 grey at first, and its
        // panel counts without an OK.
        const auto highlighted = [&choices]() { return choices.value("appearance", "highlight").toString(); };
        Q_EMIT highlight->activated(8);
        QCOMPARE(highlighted(), QStringLiteral("#7f7f7f"));
        auto* mixer = pane->findChild<QColorDialog*>(QStringLiteral("general_highlight_other"));
        QVERIFY(mixer && mixer->isVisible() && !mixer->isModal());
        QVERIFY(mixer->testOption(QColorDialog::NoButtons));
        mixer->setCurrentColor(QColor(0x12, 0x34, 0x56));
        QTRY_COMPARE(highlighted(), QStringLiteral("#123456"));
        QCOMPARE(highlight->currentIndex(), 8);
        // A name chosen right after a pick wins over it.
        mixer->setCurrentColor(QColor(0x65, 0x43, 0x21));
        Q_EMIT highlight->activated(7);
        QTest::qWait(400);
        QCOMPARE(highlighted(), QStringLiteral("purple"));
        Q_EMIT highlight->activated(8);
        QCOMPARE(highlighted(), QStringLiteral("#123456"));
        QCOMPARE(mixer->currentColor(), QColor(0x12, 0x34, 0x56));
        // Closing the panel right after a pick keeps it.
        mixer->setCurrentColor(QColor(0x65, 0x43, 0x21));
        mixer->close();
        QCOMPARE(highlighted(), QStringLiteral("#654321"));
        QFile::remove(choicesPath());
    }

    void general_sidebar_size_is_kept()
    {
        Choices choices;
        SettingsWindow window(choices);
        window.show();
        window.showPane(QStringLiteral("general"));
        auto* pane = window.findChild<GeneralPane*>();
        auto* sidebar = pane->findChild<QComboBox*>(QStringLiteral("general_sidebar"));
        QCOMPARE(sidebar->currentText(), QStringLiteral("Medium"));

        auto* bars = pane->findChild<QButtonGroup*>(QStringLiteral("general_scroll_bars"));
        QCOMPARE(bars->checkedId(), 0);
        bars->button(2)->click();
        QCOMPARE(choices.value("interface", "scroll_bars").toString(), QStringLiteral("always"));

        sidebar->setCurrentIndex(0);
        Q_EMIT sidebar->activated(0);
        QCOMPARE(choices.value(QStringLiteral("appearance"), QStringLiteral("sidebar_icon_size")).toInt(), 1);
        sidebar->setCurrentIndex(2);
        Q_EMIT sidebar->activated(2);
        QCOMPARE(choices.value(QStringLiteral("appearance"), QStringLiteral("sidebar_icon_size")).toInt(), 3);

        QFile file(choicesPath());
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QJsonObject kept = QJsonDocument::fromJson(file.readAll()).object();
        QCOMPARE(
            kept.value(QStringLiteral("appearance")).toObject().value(QStringLiteral("sidebar_icon_size")).toInt(), 3);
        file.close();

        // A newly opened pane takes the saved mode, not a hardcoded Medium.
        GeneralPane renewed(choices);
        QCOMPARE(
            renewed.findChild<QComboBox*>(QStringLiteral("general_sidebar"))->currentText(), QStringLiteral("Large"));
        QFile::remove(choicesPath());
    }

    void size_is_fixed_and_closing_quits()
    {
        Choices choices;
        SettingsWindow window(choices);
        window.show();
        // What the decoration greys the zoom button by.
        QCOMPARE(window.minimumSize(), window.maximumSize());
        window.showPane(QStringLiteral("dock"));
        QTest::qWait(500);
        QCOMPARE(window.minimumSize(), window.maximumSize());

        // Closing the only window ends the event loop, and so the program.
        QApplication::setQuitOnLastWindowClosed(true);
        QTimer::singleShot(0, &window, &QWidget::close);
        const int gave_up = 1;
        QTimer::singleShot(5000, &window, []() { QCoreApplication::exit(gave_up); });
        QCOMPARE(QApplication::exec(), 0);
    }
};

int main(int argc, char** argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication application(argc, argv);
    TestSettingsFrame test;
    return QTest::qExec(&test, argc, argv);
}

#include "test_settings_frame.moc"
