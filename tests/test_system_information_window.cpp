// Offscreen interaction checks for the Mavericks System Information window.
// No user settings, windows or screens are read or captured.

#include "window.hpp"
#include "session.hpp"
#include "report.hpp"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QContextMenuEvent>
#include <QDialog>
#include <QFile>
#include <QHeaderView>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLineEdit>
#include <QMenu>
#include <QPointer>
#include <QPushButton>
#include <QRadioButton>
#include <QSplitter>
#include <QSysInfo>
#include <QTemporaryDir>
#include <QTest>
#include <QTextEdit>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>

#include <cmath>
#include <cstdio>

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

int main(int argc, char** argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication application(argc, argv);
    QFont font = QApplication::font();
    font.setPixelSize(13);
    QApplication::setFont(font);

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
    const QString less_text = report.as_text(0);
    CHECK(!less_text.contains(QStringLiteral("  Applications:\n")));
    CHECK(less_text.contains(QStringLiteral("  Printer Software:\n")));
    const QString hardware_text = report.as_text(1, 0, -1);
    CHECK(hardware_text.startsWith(QStringLiteral("Hardware:\n")));
    CHECK(!hardware_text.contains(QStringLiteral("Network:\n")));

    SystemInformationWindow window(session);
    window.show();
    application.processEvents();
    auto* sidebar = window.findChild<QTreeWidget*>(QStringLiteral("sectionList"));
    auto* contents = window.findChild<QTreeWidget*>(QStringLiteral("contentsList"));
    auto* details = window.findChild<QTextEdit*>(QStringLiteral("reportDetails"));
    auto* path_bar = window.findChild<QWidget*>(QStringLiteral("pathBar"));
    CHECK(sidebar && contents && details && path_bar);
    CHECK(path_bar->height() == 20);

    window.selectPart(QStringLiteral("Graphics/Displays"));
    application.processEvents();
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
    CHECK(vertical->sizes().at(0) > vertical->sizes().at(1));
    CHECK(std::abs(double(vertical->sizes().at(0)) / vertical->sizes().at(1) - 275.0 / 192.0) < 0.03);

    QAction* detail = action(window, QStringLiteral("Show Less Information"));
    CHECK(detail && detail->isEnabled());
    detail->trigger();
    application.processEvents();
    CHECK(detail->text() == QLatin1String("Show More Information"));
    QTreeWidgetItem* software = sectionItem(sidebar, QStringLiteral("Software"));
    CHECK(software && software->childCount() == 1);
    CHECK(software->child(0)->text(0) == QLatin1String("Printer Software"));
    CHECK(!window.reportText().contains(QStringLiteral("  Applications:\n")));
    detail->trigger();
    application.processEvents();
    CHECK(detail->text() == QLatin1String("Show Less Information"));
    software = sectionItem(sidebar, QStringLiteral("Software"));
    CHECK(software);
    CHECK(software->childCount() > 1);

    // Every root and reporter remains selectable after the detail-level round
    // trip, and a nonempty Contents selection still owns the displayed text.
    int selections = 0;
    for (int section = 0; section < sidebar->topLevelItemCount(); ++section)
    {
        QTreeWidgetItem* root = sidebar->topLevelItem(section);
        sidebar->setCurrentItem(root);
        application.processEvents();
        ++selections;
        for (int part = 0; part < root->childCount(); ++part)
        {
            sidebar->setCurrentItem(root->child(part));
            application.processEvents();
            ++selections;
            if (contents->currentItem())
            {
                CHECK(details->toPlainText().startsWith(contents->currentItem()->text(0) + QLatin1Char(':')));
            }
        }
    }
    CHECK(selections >= 47);

    contents->setFocus();
    application.processEvents();
    QAction* copy = action(window, QStringLiteral("Copy"));
    CHECK(copy && !copy->isEnabled());
    details->setFocus();
    details->selectAll();
    application.processEvents();
    CHECK(copy->isEnabled());
    QApplication::clipboard()->clear();
    copy->trigger();
    CHECK(QApplication::clipboard()->text() == details->toPlainText());
    QTextCursor unselected = details->textCursor();
    unselected.clearSelection();
    details->setTextCursor(unselected);
    application.processEvents();
    CHECK(!copy->isEnabled());

    for (QAction* candidate : window.findChildren<QAction*>())
    {
        if (!candidate->shortcut().isEmpty())
        {
            CHECK(candidate->shortcutContext() == Qt::WindowShortcut);
        }
    }

    // An exec'ing context menu owns key input. In particular, the window
    // shortcuts must not close the report out from under that popup.
    QPointer<QMenu> report_menu;
    for (QMenu* menu : window.findChildren<QMenu*>())
    {
        const QList<QAction*> entries = menu->actions();
        if (menu->title().isEmpty() && entries.size() == 2
            && entries.at(0)->text() == QLatin1String("Copy")
            && entries.at(1)->text() == QLatin1String("Select All"))
        {
            report_menu = menu;
        }
    }
    CHECK(report_menu);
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
    QContextMenuEvent context_event(QContextMenuEvent::Mouse, QPoint(5, 5), details->mapToGlobal(QPoint(5, 5)));
    QApplication::sendEvent(details->viewport(), &context_event);
    context_timer.stop();
    application.processEvents();
    CHECK(popup_seen);
    CHECK(window.isVisible());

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
    field->setText(QStringLiteral("GeForce"));
    next->click();
    application.processEvents();
    CHECK(details->textCursor().selectedText() == QLatin1String("GeForce"));
    CHECK(sidebar->currentItem() && sidebar->currentItem()->text(0) == QLatin1String("Graphics/Displays"));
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
        if (button->text() == computer)
        {
            button->click();
            computer_clicked = true;
            break;
        }
    }
    application.processEvents();
    CHECK(computer_clicked);
    CHECK(sidebar->currentItem() && sidebar->currentItem()->text(0) == QLatin1String("Hardware"));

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

    std::fprintf(stderr, "System Information window interaction checks passed (%d selections)\n", selections);
    return 0;
}
