// The display-mode confirmation sheet: the nib's geometry and fonts, the
// theme's look read into ConfirmSheetLooks, and AppKit's slide timing.
// Pictures are made here; nothing of the original is needed.

#include <QApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTest>

#include "choices.hpp"
#include "confirm-sheet.hpp"

namespace
{
class TestConfirmSheet : public QObject
{
    Q_OBJECT

  private slots:
    void slideTimeFollowsAppKit()
    {
        // docs/re/APPKIT_FACTS.md, "Animation of windows and sheets":
        // min(0.35, 181 ln(d/100 + 1) / 750) s, d the sheet's height.
        QCOMPARE(confirmSheetSlideMs(100), 167);
        QCOMPARE(confirmSheetSlideMs(200), 265);
        QCOMPARE(confirmSheetSlideMs(158), 229); // the nib panel's height
        QCOMPARE(confirmSheetSlideMs(327), 350);  // the cap
        QCOMPARE(confirmSheetSlideMs(1000), 350);
    }

    void looksComeFromTheTheme()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QVariantMap theme{
            {"controls", QVariantMap{{"window_color", "#ededed"}, {"text_color", "#000000"}}},
            {"window",
             QVariantMap{{"frame", QVariantMap{{"corner_radius", 4}, {"bottom_corner_radius", 4},
                                               {"rim", QVariantList{"#00000026", "#00000042", "#00000054"}}}}}},
            {"dialog",
             QVariantMap{{"button", QVariantMap{{"image", "images/controls/button.png"},
                                                 {"slice", QVariantList{12, 20, 8, 20}}}},
                         {"button_pressed", QVariantMap{{"image", "images/controls/button-pressed.png"},
                                                        {"slice", QVariantList{12, 20, 8, 20}}}},
                         {"button_default", QVariantMap{{"image", "images/controls/button-default.png"},
                                                        {"slice", QVariantList{12, 20, 8, 20}}}},
                         {"button_default_pressed",
                          QVariantMap{{"image", "images/controls/button-default-pressed.png"},
                                      {"slice", QVariantList{12, 20, 8, 20}}}},
                         {"button_text_baseline_row", 19}}},
            {"menu", QVariantMap{{"shadow", QVariantMap{{"color", "#0000004d"},
                                                        {"offset", QVariantList{0, 10}}, {"blur", 14}}}}},
        };
        const QVariantMap settings{{"theme", theme},
                                   {"theme_directory", directory.path()},
                                   {"user_choices_file", directory.filePath(QStringLiteral("choices.json"))}};
        QFile file(directory.filePath(QStringLiteral("shell.json")));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(QJsonDocument(QJsonObject::fromVariantMap(settings)).toJson());
        file.close();
        qputenv("DESKTOP_SHELL_SETTINGS", file.fileName().toUtf8());

        Choices choices;
        const ConfirmSheetLooks looks = confirmSheetLooks(choices);
        QCOMPARE(looks.background, QColor("#ededed"));
        QCOMPARE(looks.bottom_radius, 4);
        QCOMPARE(looks.rim.size(), 3);
        // read_color takes #rrggbbaa; QColor's own string form would read
        // eight digits as #aarrggbb, so the alphas are compared directly.
        QCOMPARE(looks.rim[0], QColor(0, 0, 0, 0x26));
        QCOMPARE(looks.rim[2], QColor(0, 0, 0, 0x54));
        QVERIFY(looks.buttons_described);
        QCOMPARE(looks.button.image, QStringLiteral("images/controls/button.png"));
        QCOMPARE(looks.button.slice, QMargins(20, 12, 20, 8)); // left, top, right, bottom
        QCOMPARE(looks.button_default.image, QStringLiteral("images/controls/button-default.png"));
        QCOMPARE(looks.button_default_pressed.image,
                 QStringLiteral("images/controls/button-default-pressed.png"));
        QCOMPARE(looks.pictures, directory.path());
        QCOMPARE(looks.button_baseline_row, 19);
        QCOMPARE(looks.shadow_color, QColor(0, 0, 0, 0x4d));
        QCOMPARE(looks.shadow_offset, QPoint(0, 10));
        QCOMPARE(looks.shadow_blur, 14);
    }

    void aThemeWithoutDialogButtonsKeepsStockButtons()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QVariantMap settings{{"theme", QVariantMap{}},
                                   {"theme_directory", directory.path()},
                                   {"user_choices_file", directory.filePath(QStringLiteral("choices.json"))}};
        QFile file(directory.filePath(QStringLiteral("shell.json")));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(QJsonDocument(QJsonObject::fromVariantMap(settings)).toJson());
        file.close();
        qputenv("DESKTOP_SHELL_SETTINGS", file.fileName().toUtf8());

        Choices choices;
        const ConfirmSheetLooks looks = confirmSheetLooks(choices);
        QVERIFY(!looks.buttons_described);
        QVERIFY(!looks.background.isValid());
        QCOMPARE(looks.bottom_radius, 0);
        QVERIFY(looks.rim.isEmpty());
        QCOMPARE(looks.shadow_blur, 0);
    }

    void sheetFieldsKeepTheNibsPlaces()
    {
        ConfirmSheetLooks looks;
        looks.background = QColor("#ededed");
        looks.bottom_radius = 4;
        looks.rim = {QColor("#00000026"), QColor("#00000042"), QColor("#00000054")};
        looks.buttons_described = true;
        looks.button = settings_toolbar::fill_from(QVariantMap{{"color", "#ffffff"}, {"radius", 4}});
        looks.button_pressed = settings_toolbar::fill_from(QVariantMap{{"color", "#e0e0e0"}, {"radius", 4}});
        looks.button_default = settings_toolbar::fill_from(QVariantMap{{"color", "#3a6ea5"}, {"radius", 4}});
        looks.button_default_pressed =
            settings_toolbar::fill_from(QVariantMap{{"color", "#2f5c8c"}, {"radius", 4}});
        looks.button_baseline_row = 19;
        looks.shadow_color = QColor("#0000004d");
        looks.shadow_offset = QPoint(0, 10);
        looks.shadow_blur = 14;

        QWidget host;
        host.resize(668, 496);
        ConfirmSheet sheet(&host, QVariantMap(), looks);
        sheet.show();

        // The panel and its fields, at ConfirmationPanel.nib's places.
        const QList<QLabel*> labels = sheet.findChildren<QLabel*>();
        QCOMPARE(labels.size(), 3);
        QLabel* title = nullptr;
        QLabel* body = nullptr;
        QLabel* countdown = nullptr;
        for (QLabel* label : labels)
        {
            if (label->geometry() == QRect(18, 20, 195, 17))
                title = label;
            else if (label->geometry() == QRect(18, 45, 350, 26))
                body = label;
            else if (label->geometry() == QRect(18, 78, 354, 17))
                countdown = label;
        }
        QVERIFY(title && body && countdown);
        QVERIFY(title->font().bold());
        QCOMPARE(title->font().pixelSize(), 13);
        QCOMPARE(body->font().pixelSize(), 10);
        QVERIFY(body->wordWrap());
        QCOMPARE(countdown->font().pixelSize(), 10);
        QCOMPARE(countdown->text(), QStringLiteral("Will automatically revert in 15 seconds."));

        // Revert left, Confirm right, both 92x32; Revert is the default
        // button (the nib gives it the Return key equivalent).
        QList<SheetButton*> buttons;
        for (QAbstractButton* button : sheet.findChildren<QAbstractButton*>())
        {
            if (auto* sheetButton = dynamic_cast<SheetButton*>(button))
            {
                buttons.append(sheetButton);
            }
        }
        QCOMPARE(buttons.size(), 2);
        SheetButton* revert = nullptr;
        SheetButton* confirm = nullptr;
        for (SheetButton* button : buttons)
        {
            if (button->geometry() == QRect(192, 113, 92, 32))
                revert = button;
            else if (button->geometry() == QRect(284, 113, 92, 32))
                confirm = button;
        }
        QVERIFY(revert && confirm);
        QCOMPARE(revert->text(), QStringLiteral("Revert"));
        QCOMPARE(confirm->text(), QStringLiteral("Confirm"));
        QVERIFY(revert->isDefaultButton());
        QVERIFY(!confirm->isDefaultButton());

        // Every part paints without the theme's pictures (color fills here).
        QVERIFY(!sheet.grab().isNull());
        QVERIFY(!revert->grab().isNull());
        QVERIFY(!confirm->grab().isNull());
    }

    void stockButtonsWithoutThemeFills()
    {
        ConfirmSheetLooks looks; // nothing described
        QWidget host;
        host.resize(668, 496);
        ConfirmSheet sheet(&host, QVariantMap(), looks);
        sheet.show();
        QCOMPARE(sheet.findChildren<QAbstractButton*>().size(), 2);
        bool painted = false;
        for (QAbstractButton* button : sheet.findChildren<QAbstractButton*>())
        {
            if (dynamic_cast<SheetButton*>(button))
            {
                painted = true;
            }
        }
        QVERIFY(!painted);
        QCOMPARE(sheet.findChildren<QPushButton*>().size(), 2);
        QVERIFY(!sheet.grab().isNull());
    }
};
} // namespace

int main(int argc, char** argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication application(argc, argv);
    // As the program sets it from [fonts] interface: 13 px, so the sheet's
    // 10 pt fields scale from a known base.
    QFont font = application.font();
    font.setPixelSize(13);
    QApplication::setFont(font);
    TestConfirmSheet test;
    return QTest::qExec(&test, argc, argv);
}

#include "test_confirm_sheet.moc"
