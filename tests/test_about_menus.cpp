#include <QAction>
#include <QKeyEvent>
#include <QMenu>
#include <QMenuBar>
#include <QPointer>
#include <QQuickWindow>
#include <QtTest>

#include "launcher.hpp"
#include "menus.hpp"
#include "panel.hpp"

namespace
{
QVariantMap settings()
{
    QVariantMap names;
    names.insert(QStringLiteral("darwinism-about"), QStringLiteral("System Information"));
    QVariantMap apps;
    apps.insert(QStringLiteral("names"), names);
    QVariantMap theme;
    theme.insert(QStringLiteral("apps"), apps);
    QVariantMap config;
    QVariantMap result;
    result.insert(QStringLiteral("theme"), theme);
    result.insert(QStringLiteral("config"), config);
    return result;
}

QStringList titles(const QList<QAction*>& actions)
{
    QStringList result;
    for (const QAction* action : actions)
    {
        result.append(action->isSeparator() ? QStringLiteral("---") : action->text());
    }
    return result;
}
}

class TestAboutMenus : public QObject
{
    Q_OBJECT

  private slots:
    void structureMatchesSPApp();
    void nameFollowsThePanel();
    void quickWindowShortcutsWork();
    void informationAboutKeepsTheMenus();
    void panelShortcutClosesOnlyThePanel();
    void applicationCommandsIncludeThePanel();
    void applicationCommandsPreserveMainKey();
    void storageAloneCanZoom();
    void zoomRequiresResizableMavericksStorage();
};

void TestAboutMenus::structureMatchesSPApp()
{
    QQuickWindow window;
    Launcher launcher;
    AboutMenus menus(&window, settings(), &launcher, false);
    const QList<QAction*> top = menus.menuBar()->actions();
    QCOMPARE(top.size(), 5);
    QCOMPARE(top.at(0)->text(), QStringLiteral("System Information"));
    QCOMPARE(top.at(1)->text(), QStringLiteral("File"));
    QCOMPARE(top.at(2)->text(), QStringLiteral("Edit"));
    QCOMPARE(top.at(3)->text(), QStringLiteral("Window"));
    QCOMPARE(top.at(4)->text(), QStringLiteral("Help"));

    QCOMPARE(titles(top.at(0)->menu()->actions()), QStringList({
        QStringLiteral("About System Information"), QStringLiteral("---"), QStringLiteral("Services"),
        QStringLiteral("---"), QStringLiteral("Hide System Information"), QStringLiteral("Hide Others"),
        QStringLiteral("Show All"), QStringLiteral("---"),
    }));
    QCOMPARE(titles(top.at(1)->menu()->actions()), QStringList({
        QStringLiteral("Show System Report"), QStringLiteral("Open…"), QStringLiteral("Open Recent"),
        QStringLiteral("---"), QStringLiteral("Close"), QStringLiteral("Save…"), QStringLiteral("---"),
        QStringLiteral("Refresh Information"), QStringLiteral("Show Less Information"), QStringLiteral("---"),
        QStringLiteral("Send to Apple…"), QStringLiteral("Speak Serial Number"), QStringLiteral("---"),
        QStringLiteral("Print…"),
    }));
    QCOMPARE(titles(top.at(2)->menu()->actions()), QStringList({
        QStringLiteral("Cut"), QStringLiteral("Copy"), QStringLiteral("Paste"), QStringLiteral("Delete"),
        QStringLiteral("Select All"), QStringLiteral("---"), QStringLiteral("Find"),
    }));
    QCOMPARE(titles(top.at(2)->menu()->actions().constLast()->menu()->actions()), QStringList({
        QStringLiteral("Find…"), QStringLiteral("Find Next"), QStringLiteral("Find Previous"),
        QStringLiteral("Use Selection for Find"), QStringLiteral("Jump to Selection"),
    }));
    QCOMPARE(titles(top.at(3)->menu()->actions()), QStringList({
        QStringLiteral("Minimize"), QStringLiteral("Zoom"), QStringLiteral("---"),
        QStringLiteral("About This Mac"), QStringLiteral("Network Utility"), QStringLiteral("---"),
        QStringLiteral("Bring All to Front"),
    }));

    const QList<QAction*> file = top.at(1)->menu()->actions();
    QVERIFY(file.at(0)->isEnabled());
    QVERIFY(!file.at(1)->isEnabled());
    QVERIFY(file.at(4)->isEnabled());
    QCOMPARE(file.at(0)->shortcut(), QKeySequence(QStringLiteral("Ctrl+N")));
    QCOMPARE(file.at(4)->shortcut(), QKeySequence(QStringLiteral("Ctrl+W")));
    const QList<QAction*> window_items = top.at(3)->menu()->actions();
    QVERIFY(!window_items.at(1)->isEnabled());
    QVERIFY(window_items.at(3)->isEnabled());
    QCOMPARE(window_items.at(3)->shortcut(), QKeySequence(QStringLiteral("Ctrl+I")));
    QVERIFY(!titles(window_items).contains(QStringLiteral("Quit System Information")));
}

void TestAboutMenus::nameFollowsThePanel()
{
    QVariantMap value = settings();
    QCOMPARE(AboutMenus::applicationMenuName(value, QStringLiteral("darwinism-about")),
        QStringLiteral("System Information"));

    QVariantMap chosen;
    chosen.insert(QStringLiteral("darwinism-about"), QStringLiteral("Custom Profiler"));
    QVariantMap config = value.value(QStringLiteral("config")).toMap();
    config.insert(QStringLiteral("app_names"), chosen);
    value.insert(QStringLiteral("config"), config);
    QCOMPARE(AboutMenus::applicationMenuName(value, QStringLiteral("darwinism-about")),
        QStringLiteral("Custom Profiler"));

    value = settings();
    QVariantMap theme = value.value(QStringLiteral("theme")).toMap();
    theme.remove(QStringLiteral("apps"));
    value.insert(QStringLiteral("theme"), theme);
    QCOMPARE(AboutMenus::applicationMenuName(value, QStringLiteral("darwinism-about")),
        QStringLiteral("System Information"));
}

void TestAboutMenus::quickWindowShortcutsWork()
{
    QQuickWindow window;
    Launcher launcher;
    AboutMenus menus(&window, settings(), &launcher, false);
    window.show();
    QVERIFY(window.isVisible());

    QKeyEvent close(QEvent::KeyPress, Qt::Key_W, Qt::ControlModifier);
    QVERIFY(QCoreApplication::sendEvent(&window, &close));
    QVERIFY(close.isAccepted());
    QVERIFY(!window.isVisible());

    window.show();
    QKeyEvent about(QEvent::KeyPress, Qt::Key_I, Qt::ControlModifier);
    QVERIFY(QCoreApplication::sendEvent(&window, &about));
    QVERIFY(about.isAccepted());
    QVERIFY(window.isVisible());
}

void TestAboutMenus::informationAboutKeepsTheMenus()
{
    QQuickWindow window;
    window.show();
    Launcher launcher;
    AboutMenus menus(&window, settings(), &launcher, false);
    QAction* about = menus.menuBar()->actions().constFirst()->menu()->actions().constFirst();
    about->trigger();

    QPointer<AboutPanel> panel;
    QTRY_VERIFY((panel = qobject_cast<AboutPanel*>(QApplication::activeWindow())) != nullptr);
    QVERIFY(panel->isVisible());
    QCOMPARE(menus.menuBar()->actions().size(), 5);
    QVERIFY(panel->windowHandle() != nullptr);
    const QList<QAction*> window_items = menus.menuBar()->actions().at(3)->menu()->actions();
    QTRY_VERIFY(!window_items.constFirst()->isEnabled());

    // The exported menu belongs to the application, but Close follows the
    // key window's responder chain rather than always closing the QML window.
    // Even a shell menu taking focus must not erase that routing information.
    QWindow shell_menu;
    shell_menu.show();
    shell_menu.requestActivate();
    QTRY_VERIFY(QGuiApplication::focusWindow() == &shell_menu);
    QAction* close = menus.menuBar()->actions().at(1)->menu()->actions().at(4);
    close->trigger();
    QTRY_VERIFY(!panel || !panel->isVisible());
    QVERIFY(window.isVisible());
}

void TestAboutMenus::panelShortcutClosesOnlyThePanel()
{
    QQuickWindow window;
    window.show();
    Launcher launcher;
    AboutMenus menus(&window, settings(), &launcher, false);
    menus.menuBar()->actions().constFirst()->menu()->actions().constFirst()->trigger();

    QPointer<AboutPanel> panel;
    QTRY_VERIFY((panel = qobject_cast<AboutPanel*>(QApplication::activeWindow())) != nullptr);
    QKeyEvent close(QEvent::KeyPress, Qt::Key_W, Qt::ControlModifier);
    QVERIFY(QCoreApplication::sendEvent(panel, &close));
    QVERIFY(close.isAccepted());
    QTRY_VERIFY(!panel || !panel->isVisible());
    QVERIFY(window.isVisible());
}

void TestAboutMenus::applicationCommandsPreserveMainKey()
{
    QQuickWindow window;
    window.show();
    Launcher launcher;
    AboutMenus menus(&window, settings(), &launcher, false);
    const QList<QAction*> application = menus.menuBar()->actions().constFirst()->menu()->actions();
    application.constFirst()->trigger();

    QPointer<AboutPanel> panel;
    QTRY_VERIFY((panel = qobject_cast<AboutPanel*>(QApplication::activeWindow())) != nullptr);
    window.requestActivate();
    QTRY_VERIFY(QGuiApplication::focusWindow() == &window);

    application.at(4)->trigger(); // Hide with the main window key
    QTRY_VERIFY(!window.isVisible());
    QTRY_VERIFY(!panel || !panel->isVisible());
    application.at(6)->trigger(); // Show All
    QTRY_VERIFY(window.isVisible());
    QTRY_VERIFY(panel && panel->isVisible());
    QTRY_VERIFY(QGuiApplication::focusWindow() == &window);
    panel->close();
}

void TestAboutMenus::storageAloneCanZoom()
{
    QQuickWindow window;
    window.setProperty("activeTab", 2);
    window.setProperty("mavericksStorageResizable", true);
    window.setMinimumWidth(586);
    window.setMaximumWidth(586);
    window.setMinimumHeight(226);
    window.setMaximumHeight(10000);
    window.resize(586, 514);
    window.show();
    Launcher launcher;
    AboutMenus menus(&window, settings(), &launcher, false);
    const QList<QAction*> windowItems = menus.menuBar()->actions().at(3)->menu()->actions();
    QAction* zoom = windowItems.at(1);
    QVERIFY(zoom->isEnabled());

    zoom->trigger();
    QTRY_VERIFY(window.height() > 514);
    QCOMPARE(window.width(), 586);
    QVERIFY(window.visibility() != QWindow::Maximized);
    zoom->trigger();
    QTRY_COMPARE(window.height(), 514);
    QCOMPARE(window.width(), 586);

    menus.menuBar()->actions().constFirst()->menu()->actions().constFirst()->trigger();
    QPointer<AboutPanel> panel;
    QTRY_VERIFY((panel = qobject_cast<AboutPanel*>(QApplication::activeWindow())) != nullptr);
    QVERIFY(!zoom->isEnabled());
    panel->close();
}

void TestAboutMenus::zoomRequiresResizableMavericksStorage()
{
    QQuickWindow window;
    window.setProperty("activeTab", 2);
    window.setProperty("mavericksStorageResizable", false);
    window.show();
    Launcher launcher;
    AboutMenus menus(&window, settings(), &launcher, false);
    QAction* zoom = menus.menuBar()->actions().at(3)->menu()->actions().at(1);
    QVERIFY(!zoom->isEnabled());
}

void TestAboutMenus::applicationCommandsIncludeThePanel()
{
    QQuickWindow window;
    window.show();
    Launcher launcher;
    AboutMenus menus(&window, settings(), &launcher, false);
    const QList<QAction*> application = menus.menuBar()->actions().constFirst()->menu()->actions();
    application.constFirst()->trigger();

    QPointer<AboutPanel> panel;
    QTRY_VERIFY((panel = qobject_cast<AboutPanel*>(QApplication::activeWindow())) != nullptr);
    application.at(4)->trigger(); // Hide System Information
    QTRY_VERIFY(!window.isVisible());
    QTRY_VERIFY(!panel || !panel->isVisible());

    // Wayland can transiently focus the main window while the panel's native
    // surface is hidden. That must not erase the pre-Hide responder target.
    window.show();
    window.requestActivate();
    QTRY_VERIFY(QGuiApplication::focusWindow() == &window);
    window.hide();
    QTRY_VERIFY(!window.isVisible());

    application.at(6)->trigger(); // Show All
    QTRY_VERIFY(window.isVisible());
    QTRY_VERIFY(panel && panel->isVisible());
    QTRY_VERIFY(QApplication::activeWindow() == panel);
    panel->close();
}

QTEST_MAIN(TestAboutMenus)
#include "test_about_menus.moc"
