// Menu titles, order and shortcuts of the Terminal port against MainMenu.nib
// of Terminal 2.4 (OS X 10.9.5), and the escaping of
// -[NSString stringByEscapingPathAndInitialTilde:]. Facts and the shortcut
// policy are in docs/re/RE_SPEC_Terminal.md §2/§3.
#include "TermView.h"
#include "TermWindow.h"
#include "Prefs.h"

#include "AquaApp.h"
#include "AquaStyle.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMenu>
#include <QMenuBar>
#include <QtTest>

class TestTermMenus : public QObject
{
    Q_OBJECT

    static QStringList items(QMenu *m)
    {
        QStringList out;
        for (QAction *a : m->actions())
            if (!a->isSeparator() && !a->text().isEmpty())
                out << a->text();
        return out;
    }

    static QMenu *menu(QMenuBar *bar, const QString &title)
    {
        for (QAction *a : bar->actions())
            if (a->menu() && a->text() == title)
                return a->menu();
        return nullptr;
    }

    static QAction *find(QMenu *m, const QString &text)
    {
        for (QAction *a : m->actions())
            if (a->text() == text)
                return a;
        return nullptr;
    }

private slots:
    void initTestCase()
    {
        // A shell settings JSON whose theme carries [terminal.profiles], as
        // the Theme Installer's make_theme.py writes them. Set before any
        // Profiles::instance() call so the singleton loads with them.
        // (Built with the JSON API: moc miscounts braces in raw strings.)
        const QJsonObject homebrew{
            {QStringLiteral("font"), QJsonObject{{QStringLiteral("family"), QStringLiteral("Andale Mono")},
                                                  {QStringLiteral("size"), 12}}},
            {QStringLiteral("antialias"), false},
            {QStringLiteral("background"), QStringLiteral("#000000")},
            {QStringLiteral("background_alpha"), 0.9},
            {QStringLiteral("text"), QStringLiteral("#28fe14")},
            {QStringLiteral("bold_text"), QStringLiteral("#00ff00")},
            {QStringLiteral("selection"), QStringLiteral("#0900e9")},
            {QStringLiteral("selection_alpha"), 0.65},
            {QStringLiteral("cursor"), QStringLiteral("#38fe27")},
            {QStringLiteral("blink_cursor"), true},
            {QStringLiteral("cursor_shape"), 0},
        };
        const QJsonObject manPage{
            {QStringLiteral("font"), QJsonObject{{QStringLiteral("family"), QStringLiteral("Menlo")},
                                                  {QStringLiteral("size"), 11}}},
            {QStringLiteral("rows"), 48},
        };
        const QJsonObject testProfile{
            {QStringLiteral("background"), QStringLiteral("#112233")},
            {QStringLiteral("text"), QStringLiteral("#ffffff")},
        };
        const QJsonObject root{
            {QStringLiteral("theme"), QJsonObject{
                {QStringLiteral("terminal"), QJsonObject{
                    {QStringLiteral("default_profile"), QStringLiteral("Pro")},
                    {QStringLiteral("profiles"), QJsonObject{
                        {QStringLiteral("Homebrew"), homebrew},
                        {QStringLiteral("Man Page"), manPage},
                        {QStringLiteral("Test Profile"), testProfile},
                    }},
                }},
            }},
        };
        const QString path = QDir::temp().filePath(QStringLiteral("darwinism-terminal-test-shell.json"));
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QJsonDocument(root).toJson());
        f.close();
        qputenv("DESKTOP_SHELL_SETTINGS", path.toUtf8());
    }

    void themeProfiles()
    {
        // The theme's profile tables override the built-in approximations
        // key by key, and add profiles the built-ins lack.
        const Profile homebrew = Profiles::instance().get(QStringLiteral("Homebrew"));
        QCOMPARE(homebrew.boldText, QColor(0x00, 0xff, 0x00));
        QCOMPARE(homebrew.text, QColor(0x28, 0xfe, 0x14));
        QVERIFY(qAbs(homebrew.background.alphaF() - 0.9) < 0.01);
        QVERIFY(qAbs(homebrew.selection.alphaF() - 0.65) < 0.01);
        QCOMPARE(homebrew.fontPointSize, 12.0);
        QVERIFY(!homebrew.antialias);
        QVERIFY(homebrew.blinkCursor);
        QCOMPARE(Profiles::instance().get(QStringLiteral("Man Page")).rows, 48);
        QVERIFY(Profiles::instance().names().contains(QStringLiteral("Test Profile")));
        QCOMPARE(Profiles::instance().get(QStringLiteral("Test Profile")).background, QColor(0x11, 0x22, 0x33));
        // The theme's default profile, with no user choice saved.
        QCOMPARE(Profiles::instance().defaultName(), QStringLiteral("Pro"));
        // A key the theme does not carry keeps the built-in value.
        QCOMPARE(Profiles::instance().get(QStringLiteral("Basic")).background, QColor(Qt::white));
    }

    void menuStructure()
    {
        TermWindow w;
        QMenuBar *bar = w.menuBar();
        QCOMPARE(items(menu(bar, QStringLiteral("Shell"))),
                 QStringList({QStringLiteral("New Window"), QStringLiteral("New Tab"), QStringLiteral("New Command…"),
                              QStringLiteral("New Remote Connection…"), QStringLiteral("Close Window"), QStringLiteral("Close Tab"),
                              QStringLiteral("Use Settings as Default"), QStringLiteral("Export Text As…"),
                              QStringLiteral("Export Selected Text As…"), QStringLiteral("Show Inspector"), QStringLiteral("Edit Title"),
                              QStringLiteral("Send Reset"), QStringLiteral("Send Hard Reset"), QStringLiteral("Print Selection…"),
                              QStringLiteral("Print…")}));
        QCOMPARE(items(menu(bar, QStringLiteral("Edit"))),
                 QStringList({QStringLiteral("Undo"), QStringLiteral("Redo"), QStringLiteral("Cut"), QStringLiteral("Copy"),
                              QStringLiteral("Paste"), QStringLiteral("Paste Escaped Text"), QStringLiteral("Paste Selection"),
                              QStringLiteral("Paste Escaped Selection"), QStringLiteral("Select All"), QStringLiteral("Clear All"),
                              QStringLiteral("Clear Scrollback"), QStringLiteral("Find"), QStringLiteral("Special Characters…")}));
        QCOMPARE(items(menu(bar, QStringLiteral("View"))),
                 QStringList({QStringLiteral("Show Tab Bar"), QStringLiteral("Bigger"), QStringLiteral("Smaller"),
                              QStringLiteral("Scroll to Top"), QStringLiteral("Scroll to Bottom"), QStringLiteral("Page Up"),
                              QStringLiteral("Page Down"), QStringLiteral("Line Up"), QStringLiteral("Line Down"),
                              QStringLiteral("Enter Full Screen")}));
        QCOMPARE(items(menu(bar, QStringLiteral("Window"))),
                 QStringList({QStringLiteral("Minimize"), QStringLiteral("Zoom"), QStringLiteral("Cycle Through Windows"),
                              QStringLiteral("Return to Default Size"), QStringLiteral("Select Next Tab"),
                              QStringLiteral("Select Previous Tab"), QStringLiteral("Move Tab to New Window"),
                              QStringLiteral("Merge All Windows"), QStringLiteral("Bring All to Front")}));
        QCOMPARE(items(menu(bar, QStringLiteral("Help"))),
                 QStringList({QStringLiteral("Terminal Help"), QStringLiteral("Open man Page for Selection"),
                              QStringLiteral("Search man Page Index for Selection")}));
    }

    void shortcuts()
    {
        TermWindow w;
        QMenuBar *bar = w.menuBar();
        const struct {
            const char *menu;
            const char *item;
            const char *key;
        } cases[] = {
            {"Shell", "New Command…", "Ctrl+Shift+Alt+N"},
            {"Shell", "New Remote Connection…", "Ctrl+Shift+Alt+K"},
            {"Shell", "Close Window", "Ctrl+Shift+Alt+W"},
            {"Shell", "Close Tab", "Ctrl+Shift+W"},
            {"Shell", "Export Text As…", "Ctrl+Shift+S"},
            {"Shell", "Export Selected Text As…", "Ctrl+Shift+Alt+S"},
            {"Shell", "Show Inspector", "Ctrl+Shift+I"},
            {"Shell", "Edit Title", "Ctrl+Shift+Alt+I"},
            {"Shell", "Send Reset", "Ctrl+Shift+R"},
            {"Shell", "Send Hard Reset", "Ctrl+Alt+R"},
            {"Shell", "Print Selection…", "Ctrl+Alt+P"},
            {"Shell", "Print…", "Ctrl+Shift+P"},
            {"Edit", "Undo", "Ctrl+Shift+Z"},
            {"Edit", "Redo", "Ctrl+Shift+Alt+Z"},
            {"Edit", "Cut", "Ctrl+Shift+X"},
            {"Edit", "Copy", "Ctrl+Shift+C"},
            {"Edit", "Paste", "Ctrl+Shift+V"},
            {"Edit", "Paste Escaped Text", "Ctrl+Meta+V"},
            {"Edit", "Paste Selection", "Ctrl+Shift+Alt+V"},
            {"Edit", "Paste Escaped Selection", "Ctrl+Meta+Shift+V"},
            {"Edit", "Select All", "Ctrl+Shift+A"},
            {"Edit", "Clear All", "Ctrl+Shift+K"},
            {"Edit", "Clear Scrollback", "Ctrl+Alt+K"},
            {"View", "Show Tab Bar", "Ctrl+Shift+Alt+T"},
            {"View", "Bigger", "Ctrl++"},
            {"View", "Smaller", "Ctrl+-"},
            {"View", "Scroll to Top", "Ctrl+Home"},
            {"View", "Scroll to Bottom", "Ctrl+End"},
            {"View", "Page Up", "Ctrl+PgUp"},
            {"View", "Page Down", "Ctrl+PgDown"},
            {"View", "Line Up", "Ctrl+Up"},
            {"View", "Line Down", "Ctrl+Down"},
            {"View", "Enter Full Screen", "Ctrl+Meta+F"},
            {"Window", "Minimize", "Ctrl+Shift+M"},
            {"Window", "Cycle Through Windows", "Ctrl+`"},
            {"Window", "Select Next Tab", "Ctrl+Shift+]"},
            {"Window", "Select Previous Tab", "Ctrl+Shift+["},
            {"Help", "Open man Page for Selection", "Ctrl+Meta+Shift+/"},
            {"Help", "Search man Page Index for Selection", "Ctrl+Meta+Alt+/"},
        };
        for (const auto &c : cases) {
            QMenu *m = menu(bar, QString::fromUtf8(c.menu));
            QVERIFY2(m, c.menu);
            QAction *a = find(m, QString::fromUtf8(c.item));
            QVERIFY2(a, c.item);
            QCOMPARE(a->shortcut(), QKeySequence(QString::fromLatin1(c.key)));
        }
        // Find submenu items.
        QMenu *edit = menu(bar, QStringLiteral("Edit"));
        QMenu *findMenu = nullptr;
        for (QAction *a : edit->actions())
            if (a->text() == QLatin1String("Find"))
                findMenu = a->menu();
        QVERIFY(findMenu);
        QCOMPARE(find(findMenu, QStringLiteral("Find…"))->shortcut(), QKeySequence(QStringLiteral("Ctrl+Shift+F")));
        QCOMPARE(find(findMenu, QStringLiteral("Find Next"))->shortcut(), QKeySequence(QStringLiteral("Ctrl+Shift+G")));
        QCOMPARE(find(findMenu, QStringLiteral("Find Previous"))->shortcut(), QKeySequence(QStringLiteral("Ctrl+Shift+Alt+G")));
        QCOMPARE(find(findMenu, QStringLiteral("Use Selection for Find"))->shortcut(), QKeySequence(QStringLiteral("Ctrl+Shift+E")));
        QCOMPARE(find(findMenu, QStringLiteral("Jump to Selection"))->shortcut(), QKeySequence(QStringLiteral("Ctrl+Shift+J")));
        // The shared app menu's conflicting bindings move to Ctrl+Shift.
        QMenu *app = menu(bar, QStringLiteral("Terminal"));
        QVERIFY(app);
        QCOMPARE(find(app, QStringLiteral("Hide Terminal"))->shortcut(), QKeySequence(QStringLiteral("Ctrl+Shift+H")));
        QCOMPARE(find(app, QStringLiteral("Quit Terminal"))->shortcut(), QKeySequence(QStringLiteral("Ctrl+Shift+Q")));
        QCOMPARE(find(app, QStringLiteral("Hide Others"))->shortcut(), QKeySequence(QStringLiteral("Ctrl+Alt+H")));
    }

    void newWindowShortcutFires()
    {
        // The hidden window-level action and the New Window submenu's first
        // item both carry Ctrl+Shift+N; this pins that the shortcut still
        // resolves to exactly one new window.
        TermWindow w;
        w.show();
        w.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&w));
        const int before = TermWindow::all().size();
        QTest::keyClick(&w, Qt::Key_N, Qt::ControlModifier | Qt::ShiftModifier);
        QTest::qWait(50);
        QCOMPARE(TermWindow::all().size(), before + 1);
    }

    void panels()
    {
        // Both panels construct and show. Their geometry is NOT the nibs'
        // yet: TTAppPreferences.nib is a fixed 637×456 NSPanel and
        // TTInspector.nib a 262×435 utility panel, while the port's layouts
        // are roomier (the preferences layout alone needs ~781×640), so the
        // original sizes are only requested as initial sizes and the windows
        // stay resizable until the compact layouts are ported
        // (RE_SPEC_Terminal.md §3).
        PrefsWindow::showPrefs();
        bool prefsShown = false;
        for (QWidget *w : QApplication::topLevelWidgets())
            if (auto *aw = qobject_cast<Aqua::Window *>(w))
                if (aw->windowTitle() == QLatin1String("Settings") && aw->isVisible())
                    prefsShown = true;
        QVERIFY(prefsShown);
        Inspector *inspector = Inspector::instance();
        inspector->show();
        QVERIFY(inspector->isVisible());
    }

    void escaping()
    {
        // -[NSString stringByEscapingPathAndInitialTilde:] character set.
        QCOMPARE(TermView::escapePath(QStringLiteral("a b"), true), QStringLiteral("a\\ b"));
        QCOMPARE(TermView::escapePath(QStringLiteral("~x"), false), QStringLiteral("~x"));
        QCOMPARE(TermView::escapePath(QStringLiteral("~x"), true), QStringLiteral("\\~x"));
        // '^' is not in the original set; ':' and ',' are.
        QCOMPARE(TermView::escapePath(QStringLiteral("^:,"), true), QStringLiteral("^\\:\\,"));
        QCOMPARE(TermView::escapePath(QStringLiteral("a\nb"), true), QStringLiteral("a\\\nb"));
        QCOMPARE(TermView::escapePath(QStringLiteral("100%"), true), QStringLiteral("100\\%"));
        const QString set = QStringLiteral("\\!|&;<>()$'` \t\n*?[]#~=%{},:\"");
        for (const QChar ch : set) {
            const QString in = QStringLiteral("a") + ch + QStringLiteral("b");
            QCOMPARE(TermView::escapePath(in, true), QStringLiteral("a\\") + ch + QStringLiteral("b"));
        }
    }
};

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    Aqua::install();
    TestTermMenus tc;
    return QTest::qExec(&tc, argc, argv);
}

#include "TermMenuTests.moc"
