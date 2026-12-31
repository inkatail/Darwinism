// The settings window's sheets: the geometry of the nib and of AppKit's alerts, the
// theme's look read into ConfirmSheetLooks, and AppKit's slide timing.
// Pictures are made here; nothing of the original is needed.

#include <QApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QMainWindow>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#include <QToolBar>

#include <algorithm>

#include "choices.hpp"
#include "confirm-sheet.hpp"

namespace
{
class TestConfirmSheet : public QObject
{
    Q_OBJECT

  private:
    // A look of plain colours, so nothing depends on a theme's pictures.
    static ConfirmSheetLooks paintedLooks()
    {
        ConfirmSheetLooks looks;
        looks.background = QColor("#ededed");
        looks.bottom_radius = 4;
        looks.rim = {QColor("#00000026"), QColor("#00000042"), QColor("#00000054")};
        looks.buttons_described = true;
        looks.button = settings_toolbar::fill_from(QVariantMap{{"color", "#ffffff"}, {"radius", 4}});
        looks.button_pressed = settings_toolbar::fill_from(QVariantMap{{"color", "#e0e0e0"}, {"radius", 4}});
        looks.button_default = settings_toolbar::fill_from(QVariantMap{{"color", "#3a6ea5"}, {"radius", 4}});
        looks.button_default_pressed = settings_toolbar::fill_from(QVariantMap{{"color", "#2f5c8c"}, {"radius", 4}});
        looks.button_baseline_row = 19;
        looks.shadow_color = QColor("#0000004d");
        looks.shadow_offset = QPoint(0, 10);
        looks.shadow_blur = 14;
        return looks;
    }

    // The texts from the top down.
    static QList<SheetText*> textsOf(const QWidget& sheet)
    {
        QList<SheetText*> texts;
        for (QWidget* child : sheet.findChildren<QWidget*>())
        {
            if (auto* text = dynamic_cast<SheetText*>(child))
            {
                texts.append(text);
            }
        }
        std::sort(
            texts.begin(), texts.end(), [](const QWidget* one, const QWidget* other) { return one->y() < other->y(); });
        return texts;
    }

  private slots:
    void slideTimeFollowsAppKit()
    {
        // docs/re/APPKIT_FACTS.md, "Animation of windows and sheets":
        // min(0.35, 181 ln(d/100 + 1) / 750) s, d the sheet's height.
        QCOMPARE(confirmSheetSlideMs(100), 167);
        QCOMPARE(confirmSheetSlideMs(200), 265);
        QCOMPARE(confirmSheetSlideMs(158), 229); // the nib panel's height
        QCOMPARE(confirmSheetSlideMs(327), 350); // the cap
        QCOMPARE(confirmSheetSlideMs(1000), 350);
    }

    void theDefaultButtonPulsesAsAppKitDoes()
    {
        // docs/re/APPKIT_FACTS.md, "Buttons": (1 - cos(2 pi t / 1 s)) / 2.
        QCOMPARE(SheetButton::pulseAt(0, 1000), 0.0);
        QVERIFY(qAbs(SheetButton::pulseAt(250, 1000) - 0.5) < 1e-6);
        QVERIFY(qAbs(SheetButton::pulseAt(500, 1000) - 1.0) < 1e-6);
        QVERIFY(qAbs(SheetButton::pulseAt(750, 1000) - 0.5) < 1e-6);
        QCOMPARE(SheetButton::pulseAt(1000, 1000), 0.0);
    }

    void looksComeFromTheTheme()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QVariantMap theme{
            {"controls", QVariantMap{{"window_color", "#ededed"}, {"text_color", "#000000"}}},
            {"window", QVariantMap{{"frame", QVariantMap{{"corner_radius", 4}, {"bottom_corner_radius", 4},
                                                 {"rim", QVariantList{"#00000026", "#00000042", "#00000054"}}}}}},
            {"dialog",
                QVariantMap{{"button", QVariantMap{{"image", "images/controls/button.png"},
                                           {"slice", QVariantList{12, 20, 8, 20}}}},
                    {"button_pressed", QVariantMap{{"image", "images/controls/button-pressed.png"},
                                           {"slice", QVariantList{12, 20, 8, 20}}}},
                    {"button_default", QVariantMap{{"image", "images/controls/button-default.png"},
                                           {"slice", QVariantList{12, 20, 8, 20}}}},
                    {"button_default_pressed", QVariantMap{{"image", "images/controls/button-default-pressed.png"},
                                                   {"slice", QVariantList{12, 20, 8, 20}}}},
                    {"button_default_pulse", QVariantMap{{"image", "images/controls/button-default-pulse.png"},
                                                 {"slice", QVariantList{12, 20, 8, 20}}}},
                    {"button_pulse_ms", 800}, {"button_height", 32}, {"button_text_baseline_row", 19}}},
            {"menu", QVariantMap{{"shadow",
                         QVariantMap{{"color", "#0000004d"}, {"offset", QVariantList{0, 10}}, {"blur", 14}}}}},
        };
        const QVariantMap settings{{"theme", theme}, {"theme_directory", directory.path()},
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
        QCOMPARE(looks.button_default_pressed.image, QStringLiteral("images/controls/button-default-pressed.png"));
        QCOMPARE(looks.button_default_pulse.image, QStringLiteral("images/controls/button-default-pulse.png"));
        QCOMPARE(looks.pulse_ms, 800);
        QCOMPARE(looks.pictures, directory.path());
        QCOMPARE(looks.button_height, 32);
        QCOMPARE(looks.button_baseline_row, 19);
        QCOMPARE(looks.shadow_color, QColor(0, 0, 0, 0x4d));
        QCOMPARE(looks.shadow_offset, QPoint(0, 10));
        QCOMPARE(looks.shadow_blur, 14);
        QVERIFY(looks.top_shadow.isEmpty());
        QCOMPARE(looks.background_blur, 0);
    }

    void aSheetsOwnTableWins()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QVariantMap sheet{{"background", "#ececece6"}, {"background_blur", 4}, {"corner_radius", 0},
            {"top_shadow", QVariantList{"#0000003c", "#00000010"}},
            {"shadow", QVariantMap{{"color", "#00000099"}, {"offset", QVariantList{0, 4}}, {"blur", 4}}}};
        const QVariantMap theme{
            {"controls", QVariantMap{{"window_color", "#ededed"}}},
            {"window", QVariantMap{{"frame", QVariantMap{{"corner_radius", 4}, {"rim", "#00000026"}}}}},
            {"menu", QVariantMap{{"shadow", QVariantMap{{"color", "#0000004d"}, {"blur", 14}}}}},
            {"dialog", QVariantMap{{"sheet", sheet}}},
        };
        const QVariantMap settings{{"theme", theme}, {"theme_directory", directory.path()},
            {"user_choices_file", directory.filePath(QStringLiteral("choices.json"))}};
        QFile file(directory.filePath(QStringLiteral("shell.json")));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(QJsonDocument(QJsonObject::fromVariantMap(settings)).toJson());
        file.close();
        qputenv("DESKTOP_SHELL_SETTINGS", file.fileName().toUtf8());

        Choices choices;
        const ConfirmSheetLooks looks = confirmSheetLooks(choices);
        QCOMPARE(looks.background, QColor(0xec, 0xec, 0xec, 0xe6));
        QCOMPARE(looks.background_blur, 4);
        QCOMPARE(looks.bottom_radius, 0);
        // A rim it leaves out is none, not the window's.
        QVERIFY(looks.rim.isEmpty());
        QCOMPARE(looks.top_shadow, (QList<QColor>{QColor(0, 0, 0, 0x3c), QColor(0, 0, 0, 0x10)}));
        QCOMPARE(looks.shadow_color, QColor(0, 0, 0, 0x99));
        QCOMPARE(looks.shadow_offset, QPoint(0, 4));
        QCOMPARE(looks.shadow_blur, 4);
    }

    void alertButtonsGrowInStepsOfSix()
    {
        // sizeButtonForThemeLayout (docs/re/APPKIT_FACTS.md, "Alerts").
        QCOMPARE(alertButtonWidth(10), 91);
        QCOMPARE(alertButtonWidth(39), 91);
        QCOMPARE(alertButtonWidth(42), 96);
        QCOMPARE(alertButtonWidth(45), 96);
        QCOMPARE(alertButtonWidth(46), 102);
    }

    void alertsKeepAppKitsDistances()
    {
        QWidget host;
        host.resize(668, 496);
        const ConfirmSheetLooks looks = paintedLooks();
        QPixmap icon(64, 64);
        icon.fill(Qt::gray);
        AlertSheet sheet(&host, looks, QStringLiteral("Really?"), QStringLiteral("It cannot be undone."),
            {{QStringLiteral("No"), false}, {QStringLiteral("Yes"), true}}, icon);
        sheet.show();

        const auto* picture = sheet.findChild<QLabel*>();
        QVERIFY(picture != nullptr);
        QCOMPARE(picture->geometry(), QRect(24, 16, 64, 64));
        QCOMPARE(picture->parentWidget()->size(), QSize(420, 131));
        const QList<SheetText*> texts = textsOf(sheet);
        QCOMPARE(texts.size(), 2);
        QCOMPARE(texts[0]->geometry(), QRect(104, 16, 290, 17));
        QVERIFY(texts[0]->font().bold());
        QCOMPARE(texts[1]->geometry(), QRect(104, 41, 290, 14));
        QCOMPARE(texts[1]->font().pixelSize(), 11);

        const QList<QAbstractButton*> buttons = sheet.findChildren<QAbstractButton*>();
        QCOMPARE(buttons.size(), 2);
        QCOMPARE(buttons[1]->geometry(), QRect(420 - 14 - 91, 87, 91, 32));
        QCOMPARE(buttons[0]->geometry(), QRect(420 - 14 - 91 - 2 - 91, 87, 91, 32));
        QVERIFY(!sheet.grab().isNull());
    }

    void longTextsMakeAnAlertHigherNotWider()
    {
        QWidget host;
        host.resize(668, 496);
        AlertSheet sheet(&host, paintedLooks(), QStringLiteral("many words ").repeated(20),
            QStringLiteral("and more ").repeated(40), {{QStringLiteral("OK"), true}});
        const QList<SheetText*> texts = textsOf(sheet);
        const QWidget* panel = texts[0]->parentWidget();
        QCOMPARE(panel->width(), 420);
        QVERIFY(texts[0]->height() >= 2 * 17);
        QCOMPARE(texts[1]->y(), 16 + texts[0]->height() + 8);
        // 6 above the button's 34 points, 11 below them.
        QCOMPARE(panel->height(), texts[1]->geometry().bottom() + 1 + 6 + 34 + 11);
    }

    void answersComeFromTheKeysAndCloseWaits()
    {
        QMainWindow host;
        QToolBar* bar = host.addToolBar(QStringLiteral("bar"));
        bar->setFixedHeight(32);
        host.setCentralWidget(new QWidget);
        host.resize(668, 496);
        host.show();
        QVERIFY(QTest::qWaitForWindowExposed(&host));

        const auto answer = [&host](const QList<QPair<QString, bool>>& buttons, const QList<int>& keys) {
            AlertSheet sheet(&host, ConfirmSheetLooks(), QStringLiteral("Really?"), QString(), buttons);
            QTimer::singleShot(0, &sheet, [&]() {
                QCOMPARE(sheet.attachedTop(), 32);
                QVERIFY(!host.close());
                QVERIFY(host.isVisible());
                for (const int key : keys)
                {
                    QTest::keyClick(&sheet, Qt::Key(key));
                }
            });
            return sheet.exec();
        };
        const QList<QPair<QString, bool>> two{{QStringLiteral("No"), false}, {QStringLiteral("Yes"), true}};
        QCOMPARE(answer(two, {Qt::Key_Return}), 1);
        QCOMPARE(answer(two, {Qt::Key_Escape}), -1);
        // The only button is not a Cancel, so Escape does nothing.
        QCOMPARE(answer({{QStringLiteral("OK"), true}}, {Qt::Key_Escape, Qt::Key_Enter}), 0);
        QVERIFY(host.close());
    }

    void aThemeWithoutDialogButtonsKeepsStockButtons()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QVariantMap settings{{"theme", QVariantMap{}}, {"theme_directory", directory.path()},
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
        const ConfirmSheetLooks looks = paintedLooks();
        QWidget host;
        host.resize(668, 496);
        ConfirmSheet sheet(&host, QVariantMap(), looks);
        sheet.show();

        // The panel and its fields, at ConfirmationPanel.nib's places.
        const QList<SheetText*> texts = textsOf(sheet);
        QCOMPARE(texts.size(), 3);
        const SheetText* title = texts[0];
        const SheetText* body = texts[1];
        const SheetText* countdown = texts[2];
        QCOMPARE(title->geometry(), QRect(18, 20, 354, 17));
        QCOMPARE(body->geometry(), QRect(18, 45, 354, 26));
        QCOMPARE(countdown->geometry(), QRect(18, 78, 354, 17));
        QVERIFY(title->font().bold());
        QCOMPARE(title->font().pixelSize(), 13);
        QCOMPARE(body->font().pixelSize(), 10);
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
