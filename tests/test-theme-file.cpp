// Reading a theme's window frame the way the compositor does
// (src/compositor/decoration/theme-file.cpp): the themes that come with the
// desktop are valid, and a mistake in a theme is refused with its place named.

#include <QtTest>

#include <stdexcept>

#include <cairo.h>

#include "theme-file.hpp"
#include "fill-painter.hpp"

class TestThemeFile : public QObject
{
    Q_OBJECT

  private:
    // A copy of the plain theme with `change` applied to its text, in a
    // folder of its own.
    static QString changed_plain_theme(QTemporaryDir& folder, const QString& from, const QString& to)
    {
        QFile original(QStringLiteral(THEMES_DIR "/plain/theme.toml"));
        if (!original.open(QIODevice::ReadOnly))
        {
            qFatal("cannot read the plain theme");
        }
        QString text = QString::fromUtf8(original.readAll());
        if (!text.contains(from))
        {
            qFatal("the plain theme has no \"%s\" to change", qPrintable(from));
        }
        text.replace(from, to);

        QFile changed(folder.filePath(QStringLiteral("theme.toml")));
        if (!changed.open(QIODevice::WriteOnly))
        {
            qFatal("cannot write the changed theme");
        }
        changed.write(text.toUtf8());
        return folder.path();
    }

    // A round button picture of one flat colour, drawn by the test itself:
    // no extracted artwork ever enters the repository.
    static void write_circle_png(const QString& path, int size, const QColor& color)
    {
        cairo_surface_t* surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, size, size);
        cairo_t* cr = cairo_create(surface);
        cairo_set_source_rgb(cr, color.redF(), color.greenF(), color.blueF());
        cairo_arc(cr, size / 2.0, size / 2.0, size / 2.0 - 1.0, 0, 2 * M_PI);
        cairo_fill(cr);
        cairo_destroy(cr);
        if (cairo_surface_write_to_png(surface, path.toUtf8().constData()) != CAIRO_STATUS_SUCCESS)
        {
            qFatal("cannot write %s", qPrintable(path));
        }
        cairo_surface_destroy(surface);
    }

    // Paints a fill the way decoration_theme_t::render_button() does and
    // returns the middle pixel, straight (not premultiplied).
    static QColor painted_center(const themed::fill_t& fill, int width, int height)
    {
        cairo_surface_t* surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height);
        cairo_t* cr = cairo_create(surface);
        themed::paint_fill(cr, fill, 0, 0, width, height, 1.0);
        cairo_destroy(cr);
        cairo_surface_flush(surface);
        const unsigned char* data = cairo_image_surface_get_data(surface);
        const int stride = cairo_image_surface_get_stride(surface);
        const unsigned char* pixel = data + (height / 2) * stride + (width / 2) * 4;
        // CAIRO_FORMAT_ARGB32 stores native-endian premultiplied BGRA.
        const int blue = pixel[0];
        const int green = pixel[1];
        const int red = pixel[2];
        const int alpha = pixel[3];
        cairo_surface_destroy(surface);
        if (alpha == 0)
        {
            return QColor(0, 0, 0, 0);
        }
        return QColor(red * 255 / alpha, green * 255 / alpha, blue * 255 / alpha, alpha);
    }

  private slots:
    void the_shipped_themes_are_valid_data()
    {
        QTest::addColumn<QString>("theme");
        QTest::newRow("plain") << QStringLiteral("plain");
    }

    void the_shipped_themes_are_valid()
    {
        QFETCH(QString, theme);
        const themed::window_theme_t read =
            themed::load_window_theme((QStringLiteral(THEMES_DIR "/") + theme).toStdString());
        QVERIFY(read.titlebar_height > 0);
        QVERIFY(read.button_width > 0);
        QVERIFY(!read.close.looks.empty());
        QVERIFY(!read.title_font_bold);
        // The plain theme stays neutral: no joined-title style of its own.
        QVERIFY(!read.title_color_joined.has_value());
        QVERIFY(!read.title_bold_joined.has_value());
        QVERIFY(!read.title_emboss_color_joined.has_value());
    }

    void a_picture_replaced_on_disk_is_drawn_once_forgotten()
    {
        QTemporaryDir folder;
        const QString path = folder.filePath(QStringLiteral("button.png"));
        const QString late_path = folder.filePath(QStringLiteral("late.png"));
        themed::fill_t button;
        button.kind = themed::fill_t::kind_t::IMAGE;
        button.image_path = path.toStdString();
        themed::fill_t late = button;
        late.image_path = late_path.toStdString();

        write_circle_png(path, 16, QColor(255, 0, 0));
        QCOMPARE(painted_center(button, 16, 16), QColor(255, 0, 0));
        const QColor missing = painted_center(late, 16, 16);

        // As an import does while the session runs.
        write_circle_png(path, 16, QColor(0, 0, 255));
        write_circle_png(late_path, 16, QColor(0, 255, 0));
        QCOMPARE(painted_center(button, 16, 16), QColor(255, 0, 0));
        QCOMPARE(painted_center(late, 16, 16), missing);

        themed::forget_pictures();
        QCOMPARE(painted_center(button, 16, 16), QColor(0, 0, 255));
        QCOMPARE(painted_center(late, 16, 16), QColor(0, 255, 0));
    }

    void the_title_font_weight_is_read()
    {
        QTemporaryDir folder;
        const QString theme = changed_plain_theme(folder,
            QStringLiteral("window_title = { family = \"DejaVu Sans\", size = 13 }"),
            QStringLiteral("window_title = { family = \"DejaVu Sans\", size = 13, bold = true }"));
        const themed::window_theme_t read = themed::load_window_theme(theme.toStdString());
        QVERIFY(read.title_font_bold);
    }

    void the_utility_title_font_is_read()
    {
        QTemporaryDir folder;
        const QString theme = changed_plain_theme(folder,
            QStringLiteral("window_title = { family = \"DejaVu Sans\", size = 13 }"),
            QStringLiteral("window_title = { family = \"DejaVu Sans\", size = 13 }\nwindow_title_utility = { family = \"DejaVu Sans\", size = 11 }"));
        const themed::window_theme_t read = themed::load_window_theme(theme.toStdString());
        QCOMPARE(read.title_font_size_utility, 11.0);
        QCOMPARE(QString::fromStdString(read.title_font_family_utility), QStringLiteral("DejaVu Sans"));
        // A theme without the key falls back to the plain title font.
        const themed::window_theme_t plain =
            themed::load_window_theme((QStringLiteral(THEMES_DIR "/plain")).toStdString());
        QCOMPARE(plain.title_font_size_utility, 0.0);
        QVERIFY(plain.title_font_family_utility.empty());
    }

    void the_joined_title_style_is_read()
    {
        QTemporaryDir folder;
        const QString theme = changed_plain_theme(folder,
            QStringLiteral("title_align = \"left\""),
            QStringLiteral("title_align = \"left\"\ntitle_color_joined = \"#4d4d4d\"\ntitle_bold_joined = false\ntitle_emboss_color_joined = \"#ffffffcc\"\ntitle_color_bottom = \"#4d4d4d\"\nhighlight_hairline = true"));
        const themed::window_theme_t read = themed::load_window_theme(theme.toStdString());
        QVERIFY(read.title_color_joined.has_value());
        QVERIFY(read.title_bold_joined.has_value());
        QVERIFY(!*read.title_bold_joined);
        QVERIFY(read.title_emboss_color_joined.has_value());
        QVERIFY(read.title_color_bottom.has_value());
        QVERIFY(!read.title_color_inactive_bottom.has_value());
        QVERIFY(read.titlebar_highlight_hairline);
    }

    void a_misspelt_key_is_refused_by_name()
    {
        QTemporaryDir folder;
        const QString theme = changed_plain_theme(folder, QStringLiteral("[window.buttons.close]\n"),
            QStringLiteral("[window.buttons.close]\nnormall = { color = \"#000000\" }\n"));
        try
        {
            themed::load_window_theme(theme.toStdString());
            QFAIL("a theme with an unknown key was accepted");
        }
        catch (const std::exception& error)
        {
            QVERIFY2(QString::fromUtf8(error.what()).contains(QStringLiteral("normall")), error.what());
        }
    }

    void a_style_changes_only_what_it_names()
    {
        QTemporaryDir folder;
        const QString theme = changed_plain_theme(folder, QStringLiteral("[window.buttons.close]\n"),
            QStringLiteral("[window.styles.metal.titlebar]\nheight = 77\nbackground = { color = \"#112233\" }\n\n"
                           "[window.buttons.close]\n"));
        const auto ordinary = themed::load_window_theme(theme.toStdString());
        const auto metal = themed::load_window_theme(theme.toStdString(), "metal");
        const auto unknown = themed::load_window_theme(theme.toStdString(), "wood");
        QVERIFY(ordinary.titlebar_height != 77);
        QCOMPARE(metal.titlebar_height, 77);
        QCOMPARE(metal.titlebar_background_joined.color.red, metal.titlebar_background.color.red);
        QCOMPARE(metal.button_width, ordinary.button_width);
        QCOMPARE(unknown.titlebar_height, ordinary.titlebar_height);
    }

    void a_program_has_a_joined_bar_of_its_own()
    {
        QTemporaryDir folder;
        const QString theme = changed_plain_theme(folder, QStringLiteral("[window.buttons.close]\n"),
            QStringLiteral("[window.titlebar.background_joined_for]\nabout = { color = \"#ff0000\" }\n\n"
                           "[window.styles.metal.titlebar]\nbackground = { color = \"#112233\" }\n\n"
                           "[window.buttons.close]\n"));
        const auto ordinary = themed::load_window_theme(theme.toStdString());
        QCOMPARE(ordinary.titlebar_background_joined_for.size(), 1u);
        QCOMPARE(ordinary.titlebar_background_joined_for.at("about").color.red, 1.0);
        QVERIFY(ordinary.titlebar_background_joined_inactive_for.empty());
        // It does not go with another style's bar.
        QVERIFY(themed::load_window_theme(theme.toStdString(), "metal").titlebar_background_joined_for.empty());
    }

    void a_misspelt_key_of_a_style_is_refused()
    {
        QTemporaryDir folder;
        const QString theme = changed_plain_theme(folder, QStringLiteral("[window.buttons.close]\n"),
            QStringLiteral("[window.styles.metal.titlebar]\nheigth = 77\n\n[window.buttons.close]\n"));
        QVERIFY_THROWS_EXCEPTION(std::exception, themed::load_window_theme(theme.toStdString(), "metal"));
    }

    void a_tool_bar_is_known_by_its_first_row()
    {
        const auto plain = themed::load_window_theme(THEMES_DIR "/plain");
        QVERIFY(plain.tool_bar_top.has_value());
        QCOMPARE(qRound(plain.tool_bar_top->color.red * 255), 0xe4);
        QCOMPARE(qRound(plain.tool_bar_top->color_inactive.red * 255), 0xe4);

        QTemporaryDir folder;
        const auto lined =
            themed::load_window_theme(changed_plain_theme(folder, QStringLiteral("fill = [\"#e4e4e4\"]\n"),
                QStringLiteral("fill = [\"#e4e4e4\"]\ntop_line = \"#102030\"\nfill_inactive = [\"#d0d0d0\"]\n"))
                    .toStdString());
        QCOMPARE(qRound(lined.tool_bar_top->color.blue * 255), 0x30);
        QCOMPARE(qRound(lined.tool_bar_top->color_inactive.red * 255), 0xd0);
    }

    void a_tool_bar_in_the_windows_colour_is_not_looked_for()
    {
        QTemporaryDir folder;
        const QString theme = changed_plain_theme(
            folder, QStringLiteral("fill = [\"#e4e4e4\"]\n"), QStringLiteral("fill = [\"#efefef\"]\n"));
        QVERIFY(!themed::load_window_theme(theme.toStdString()).tool_bar_top.has_value());
    }

    void a_missing_theme_is_refused()
    {
        QVERIFY_THROWS_EXCEPTION(std::exception, themed::load_window_theme("/nonexistent"));
    }

    void the_button_state_follows_the_window_and_the_pointer()
    {
        using themed::button_state_t;
        // The unhovered, unpressed close button of the active window: NORMAL.
        QCOMPARE(themed::button_state_for(true, false, false, true), button_state_t::NORMAL);
        // The same button in a background window: INACTIVE.
        QCOMPARE(themed::button_state_for(true, false, false, false), button_state_t::INACTIVE);
        // Pressing and hovering win over "window inactive".
        QCOMPARE(themed::button_state_for(true, true, false, false), button_state_t::PRESSED);
        QCOMPARE(themed::button_state_for(true, false, true, false), button_state_t::HOVER);
        QCOMPARE(themed::button_state_for(true, false, true, true), button_state_t::HOVER);
        // A button that does nothing is DISABLED in the active window and
        // looks like the others in a background one.
        QCOMPARE(themed::button_state_for(false, false, false, true), button_state_t::DISABLED);
        QCOMPARE(themed::button_state_for(false, false, false, false), button_state_t::INACTIVE);
        QCOMPARE(themed::button_state_for(false, true, true, true), button_state_t::DISABLED);
    }

    // The regression test for the classic About panel's traffic lights: with
    // the window active and the pointer away, the close button must render
    // its NORMAL look (red on Sea Lion), not a grey one, while the minimize
    // and zoom buttons of the fixed-size utility panel render DISABLED grey.
    void the_active_utility_close_button_renders_its_normal_look()
    {
        QTemporaryDir folder;
        QDir().mkpath(folder.filePath(QStringLiteral("images")));
        const QColor red(233, 74, 67);
        const QColor grey(226, 226, 226);
        write_circle_png(folder.filePath(QStringLiteral("images/close-normal.png")), 17, red);
        write_circle_png(folder.filePath(QStringLiteral("images/grey.png")), 17, grey);

        // The plain theme plus utility-window button tables, as an import
        // writes them (make_theme.py's utility_button_tables()).
        QString theme = changed_plain_theme(folder,
            QStringLiteral("[window.buttons]\nsize = [16, 16]\nspacing = 4\nedge_inset = 6\n"),
            QStringLiteral("[window.buttons]\nsize = [16, 16]\nspacing = 4\nedge_inset = 6\n"
                "fullscreen_edge_inset = 3\nsize_utility = [17, 17]\nspacing_utility = 1\nedge_inset_utility = 3\n"));
        {
            QFile file(theme + QStringLiteral("/theme.toml"));
            QVERIFY(file.open(QIODevice::Append | QIODevice::Text));
            file.write(R"(
[window.buttons.close_utility]
normal   = { image = "images/close-normal.png" }
hover    = { image = "images/close-normal.png" }
pressed  = { image = "images/close-normal.png" }
inactive = { image = "images/grey.png" }
disabled = { image = "images/grey.png" }

[window.buttons.minimize_utility]
normal   = { image = "images/grey.png" }
inactive = { image = "images/grey.png" }
disabled = { image = "images/grey.png" }

[window.buttons.maximize_utility]
normal   = { image = "images/grey.png" }
inactive = { image = "images/grey.png" }
disabled = { image = "images/grey.png" }
)");
        }

        const themed::window_theme_t read = themed::load_window_theme(theme.toStdString());
        QCOMPARE(read.fullscreen_edge_inset, 3);
        QCOMPARE(read.button_width_utility, 17);
        QCOMPARE(read.button_height_utility, 17);
        QCOMPARE(read.close_utility.looks.size(), size_t(5));

        // The state the compositor picks for an unhovered close button of
        // the active, fixed-size utility panel (button_t::current_state()).
        const themed::button_state_t close_state =
            themed::button_state_for(true, false, false, true);
        QCOMPARE(close_state, themed::button_state_t::NORMAL);
        const QColor close = painted_center(
            read.close_utility.look_for(close_state), read.button_width_utility, read.button_height_utility);
        QVERIFY2(close.red() > 200 && close.green() < 120 && close.blue() < 120,
            qPrintable(QStringLiteral("the active utility close button is not red: %1").arg(close.name())));

        // Minimize and zoom do nothing on this panel: DISABLED, and grey.
        for (const themed::button_theme_t* button : {&read.minimize_utility, &read.maximize_utility})
        {
            const themed::button_state_t state = themed::button_state_for(false, false, false, true);
            QCOMPARE(state, themed::button_state_t::DISABLED);
            const QColor painted = painted_center(
                button->look_for(state), read.button_width_utility, read.button_height_utility);
            QVERIFY2(qAbs(painted.red() - painted.green()) <= 2 && qAbs(painted.green() - painted.blue()) <= 2,
                qPrintable(QStringLiteral("a disabled utility button is not grey: %1").arg(painted.name())));
        }

        // A background window's close button takes the INACTIVE look.
        const QColor inactive = painted_center(read.close_utility.look_for(
            themed::button_state_for(true, false, false, false)),
            read.button_width_utility, read.button_height_utility);
        QVERIFY2(qAbs(inactive.red() - inactive.green()) <= 2 && qAbs(inactive.green() - inactive.blue()) <= 2,
            qPrintable(QStringLiteral("the inactive utility close button is not grey: %1").arg(inactive.name())));

        // The plain theme stays neutral: no utility artwork of its own.
        const themed::window_theme_t plain =
            themed::load_window_theme((QStringLiteral(THEMES_DIR "/plain")).toStdString());
        QVERIFY(plain.close_utility.looks.empty());
        QVERIFY(plain.minimize_utility.looks.empty());
        QVERIFY(plain.maximize_utility.looks.empty());
        QVERIFY(!plain.corner_radius_utility.has_value());
        QVERIFY(!plain.bottom_corner_radius_utility.has_value());
    }

    // Utility windows (NSUtilityWindowMask) draw a perfect rectangle on
    // 10.9.5: all four corners square (0px), verified by raw-pixel
    // measurement of the reference screenshot
    // (docs/re/RE_SPEC_Mavericks_Chrome.md §2). 0 is a real value here, so
    // the keys are std::optional: unset means "use the regular radius".
    void the_utility_corner_radii_parse_as_optional_zero()
    {
        QTemporaryDir folder;
        QString theme = changed_plain_theme(folder,
            QStringLiteral("corner_radius = 5\nresize_corner = 16\n"),
            QStringLiteral("corner_radius = 5\ncorner_radius_utility = 0\n"
                "bottom_corner_radius = 4\nbottom_corner_radius_utility = 0\nresize_corner = 16\n"));

        const themed::window_theme_t read = themed::load_window_theme(theme.toStdString());
        QVERIFY(read.corner_radius_utility.has_value());
        QCOMPARE(*read.corner_radius_utility, 0.0);
        QVERIFY(read.bottom_corner_radius_utility.has_value());
        QCOMPARE(*read.bottom_corner_radius_utility, 0.0);
        QCOMPARE(read.bottom_corner_radius, 4.0);
        QCOMPARE(read.corner_radius, 5.0);
    }
};

QTEST_APPLESS_MAIN(TestThemeFile)
#include "test-theme-file.moc"
