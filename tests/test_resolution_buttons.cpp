// The Displays pane's five resolution pictures and the settings' small tables,
// with pictures made here (docs/re/RE_SPEC_DisplaysPane.md, "Display tab").

#include <QApplication>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include "choices.hpp"
#include "nib-controls.hpp"
#include "resolution-buttons.hpp"

namespace
{
class TestResolutionButtons : public QObject
{
    Q_OBJECT

  private:
    QTemporaryDir directory;

    // Writes what the session would, with `display` as [settings.display].
    void writeSettings(const QVariantMap& display)
    {
        const QVariantMap theme{{"settings", QVariantMap{{"display", display}}},
            {"controls", QVariantMap{{"highlight_color", "#3875d7"}, {"highlight_text_color", "#ffffff"},
                             {"text_highlight_inactive_color", "#d4d4d4"}}}};
        const QVariantMap settings{{"theme", theme}, {"theme_directory", directory.path()},
            {"user_choices_file", directory.filePath(QStringLiteral("choices.json"))}};
        QFile file(directory.filePath(QStringLiteral("shell.json")));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(QJsonDocument(QJsonObject::fromVariantMap(settings)).toJson());
        qputenv("DESKTOP_SHELL_SETTINGS", file.fileName().toUtf8());
    }

  private slots:
    void withoutPicturesTheyAreNotUsable()
    {
        writeSettings({});
        const Choices none;
        QVERIFY(!ResolutionButtons(none, {}, nullptr).usable());

        writeSettings({{"resolution_pictures", QVariantList{"missing.png"}}});
        const Choices missing;
        QVERIFY(!ResolutionButtons(missing, {}, nullptr).usable());
    }

    void largestTextIsAtTheLeft()
    {
        QVariantList pictures;
        for (int number = 1; number <= 5; number++)
        {
            const QString name = QStringLiteral("size-%1.png").arg(number);
            QImage picture(50, 50, QImage::Format_ARGB32);
            picture.fill(QColor(number * 40, 0, 0));
            QVERIFY(picture.save(directory.filePath(name)));
            pictures.append(name);
        }
        writeSettings({{"resolution_pictures", pictures}});
        const Choices choices;
        ResolutionButtons buttons(choices, {}, nullptr);
        QVERIFY(buttons.usable());
        QCOMPARE(buttons.count(), 5);
        const QImage drawn = buttons.grab().toImage();
        QCOMPARE(drawn.pixelColor(42 + 25, 21 + 25).red(), 200);
        QCOMPARE(drawn.pixelColor(42 + 4 * 63 + 25, 21 + 25).red(), 40);

        QSignalSpy picked(&buttons, &ResolutionButtons::picked);
        const auto list = buttons.findChildren<QAbstractButton*>();
        for (QAbstractButton* button : list)
        {
            if (button->x() == 42 + 63)
            {
                button->click();
            }
        }
        QCOMPARE(picked.size(), 1);
        QCOMPARE(picked[0][0].toInt(), 1);
        QCOMPARE(buttons.chosen(), 1);
    }

    void aTablesSelectionIsGreyWithoutTheKeyboard()
    {
        writeSettings({});
        const Choices choices;
        TableList list(choices, nullptr);
        list.setItemDelegate(new TableRows(&list));
        list.addItem(QStringLiteral("1280 × 800"));
        QCOMPARE(list.selectionColor(), QColor("#d4d4d4"));
        // 17 for the row and 2 between two rows.
        QCOMPARE(list.sizeHintForRow(0), 19);
    }
};
} // namespace

int main(int argc, char** argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication application(argc, argv);
    TestResolutionButtons test;
    return QTest::qExec(&test, argc, argv);
}

#include "test_resolution_buttons.moc"
