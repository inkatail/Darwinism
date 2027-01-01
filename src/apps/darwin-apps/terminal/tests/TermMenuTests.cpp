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
#include <QStackedWidget>
#include <QtTest>

#include <memory>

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

    // -[TTView menuForEvent:] shows what fits the text under the pointer.
    void contextMenuFitsTheText()
    {
        TermWindow window;
        const auto titles = [&](const QString &text) {
            const std::unique_ptr<QMenu> menu(window.textMenu(TermView::targetFor(text, QDir::tempPath())));
            return items(menu.get());
        };
        const QStringList always{QStringLiteral("Copy"), QStringLiteral("Paste"), QStringLiteral("Show Inspector")};
        QCOMPARE(titles(QStringLiteral("  ")), always);
        const QString web = QStringLiteral("Search with Google");
        QCOMPARE(titles(QStringLiteral("printf")),
                 QStringList({QStringLiteral("Open man Page"), QStringLiteral("Search man Page Index"),
                              QStringLiteral("Look Up “printf”"), web}) + always);
        QCOMPARE(titles(QStringLiteral("https://example.org/a.")).first(), QStringLiteral("Open URL"));
        QCOMPARE(titles(QDir::tempPath()).mid(0, 3),
                 QStringList({QStringLiteral("New Window at Folder"), QStringLiteral("New Tab at Folder"), QStringLiteral("Search man Page Index")}));
        QCOMPARE(titles(QStringLiteral("abcdefghijklmnopqrstuvwxyz")).at(2), QStringLiteral("Look Up “abcdefghijklmnopqrstuvwx…”"));
    }

    void tabMenusHaveTheNibsItems()
    {
        TermWindow window;
        const std::unique_ptr<QMenu> tab(window.tabMenu(window.current()));
        QCOMPARE(items(tab.get()).mid(1), QStringList({QStringLiteral("New Tab with Same Command"), QStringLiteral("Inspect Tab"),
                                          QStringLiteral("Close Tab"), QStringLiteral("Close Other Tabs"), QStringLiteral("Move Tab to New Window")}));
        QVERIFY(!find(tab.get(), QStringLiteral("Close Other Tabs"))->isEnabled());
        const std::unique_ptr<QMenu> edge(window.edgeMenu());
        QCOMPARE(items(edge.get()), QStringList({QStringLiteral("New Tab"), QStringLiteral("Show Inspector")}));
    }

    void titleListsTheFoldersAbove()
    {
        TermWindow window;
        window.titleBar()->setProxyPath(QStringLiteral("/usr/share"));
        const std::unique_ptr<QMenu> menu(window.titleBar()->pathMenu());
        QCOMPARE(items(menu.get()).mid(0, 2), QStringList({QStringLiteral("share"), QStringLiteral("usr")}));
        QCOMPARE(menu->actions().size(), 4);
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

    void profileDefaults()
    {
        // What -[TTBuiltinProfile init] sets (RE_SPEC_Terminal.md §2).
        const Profile plain;
        QCOMPARE(plain.columns, 80);
        QCOMPARE(plain.rows, 24);
        QCOMPARE(plain.scrollback, 0);
        QCOMPARE(plain.onExit, Profile::DontClose);
        QCOMPARE(plain.cursorShape, Profile::Block);
        QVERIFY(!plain.blinkCursor && plain.boldFonts && !plain.brightBold && plain.ansiColors);
        QVERIFY(plain.audibleBell && !plain.visualBell && plain.scrollOnInput && plain.setLocale);
        QVERIFY(plain.pasteNewlinesAsReturns && !plain.deleteSendsControlH);
        QVERIFY(plain.titleProcess && plain.titleSize && !plain.titleShell && !plain.titleTty && !plain.titleSettings);
        QCOMPARE(plain.termType, QStringLiteral("xterm-256color"));
        const Profile basic = Profiles::builtIns().first();
        QCOMPARE(basic.ansi[1], QColor(153, 0, 0));
        QCOMPARE(basic.ansi[10], QColor(0, 217, 0));
        QCOMPARE(basic.ansi[12], QColor(0, 0, 255));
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
                 QStringList({QStringLiteral("Show Tab Bar"), QStringLiteral("Split Pane"),
                              QStringLiteral("Close Split Pane"), QStringLiteral("Bigger"), QStringLiteral("Smaller"),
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
            {"View", "Split Pane", "Ctrl+Shift+D"},
            {"View", "Close Split Pane", "Ctrl+Shift+Alt+D"},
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
            {"Help", "Open man Page for Selection", "Ctrl+Meta+?"},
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
        // TTAppPreferences.nib is a fixed panel, 637 wide; the Inspector's
        // layout is still roomier than its nib (RE_SPEC_Terminal.md §3).
        PrefsWindow::showPrefs();
        PrefsWindow *prefs = nullptr;
        for (QWidget *w : QApplication::topLevelWidgets())
            if (auto *one = qobject_cast<PrefsWindow *>(w))
                prefs = one;
        QVERIFY(prefs && prefs->isVisible());
        QCOMPARE(prefs->minimumSize(), prefs->maximumSize());
        QCOMPARE(prefs->findChild<QStackedWidget *>()->width(), 637);
        Inspector *inspector = Inspector::instance();
        inspector->show();
        QVERIFY(inspector->isVisible());
    }

    // What Advanced and Text set, as a program in the window gets it.
    void typesAsSet()
    {
        QCOMPARE(TermView::escapeEightBit("a\xc5\x9b"), QByteArray("a\x16\xc5\x16\x9b"));
        const QString command = QStringLiteral("stty raw -echo; printf '\\033=ready'; head -c 7 | od -An -tx1; sleep 5");
        Profile profile;
        QVERIFY(profile.blinkText && !profile.escapeNonAscii && !profile.keypadMode);
        profile.escapeNonAscii = profile.keypadMode = true;
        TermView view{profile};
        view.resize(600, 400);
        view.show();
        QVERIFY(view.start(QDir::tempPath(), command));
        QTRY_VERIFY(view.allText().contains(QStringLiteral("ready")) && !view.allText().contains(QStringLiteral("033")));
        QTest::keyClick(&view, Qt::Key_1, Qt::KeypadModifier);
        QKeyEvent letter(QEvent::KeyPress, 0, Qt::NoModifier, QStringLiteral("ś"));
        QCoreApplication::sendEvent(&view, &letter);
        QTRY_VERIFY(view.allText().contains(QStringLiteral("1b 4f 71 16 c5 16 9b")));
    }

    // Blinking text comes and goes; without the setting it stays.
    void textBlinks()
    {
        for (const bool on : {true, false}) {
            Profile profile;
            profile.blinkText = on;
            TermView view{profile};
            view.resize(400, 200);
            view.show();
            QVERIFY(view.start(QDir::tempPath(), QStringLiteral("printf '\\033[?25l\\033[5mXXXXXXXX'; sleep 5")));
            QTRY_VERIFY(view.allText().contains(QStringLiteral("XXXXXXXX\n")) || view.allText().trimmed().endsWith(QStringLiteral("XXXXXXXX")));
            QTest::qWait(50);
            const QImage first = view.grab().toImage();
            if (on)
                QTRY_VERIFY_WITH_TIMEOUT(view.grab().toImage() != first, 1500);
            else {
                QTest::qWait(700);
                QCOMPARE(view.grab().toImage(), first);
            }
        }
    }

    // Each pane has a selection of its own, and the menu's Copy, Split and
    // Close are about the one clicked last. Typing stays with the lowest.
    void panesSelectOnTheirOwn()
    {
        TermView view{Profile()};
        view.resize(600, 400);
        view.show();
        QVERIFY(view.start(QDir::tempPath(), QStringLiteral("printf 'alpha beta\\ngamma'; sleep 5")));
        QTRY_VERIFY(view.allText().contains(QStringLiteral("gamma")));
        view.splitPane();
        auto *pane = view.findChild<TermPane *>();
        QVERIFY(pane);
        QVERIFY(!view.chosenPane());

        QTest::mouseDClick(pane, Qt::LeftButton, {}, QPoint(12, 8));
        QCOMPARE(view.chosenPane(), pane);
        QCOMPARE(view.selectedText(), QStringLiteral("alpha"));
        QTest::mouseRelease(pane, Qt::LeftButton, {}, QPoint(12, 8));

        const QPoint inLiveText(12, view.height() - 30);
        QTest::mouseClick(&view, Qt::LeftButton, {}, inLiveText);
        QVERIFY(!view.chosenPane());
        QVERIFY(!view.hasSelection());

        // Back in the upper one its selection is still there, until a click.
        view.choosePane(pane);
        QCOMPARE(view.selectedText(), QStringLiteral("alpha"));
        view.closePane(pane);
        QVERIFY(!view.chosenPane());
        QVERIFY(!view.isSplit());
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
