// How a program's shortcuts reach the menu bar
// (src/apps/darwin-apps/aqua/src/DBusMenuExporter.cpp, driven through its
// GetLayout as the shell's application-menu reader sees it).
//
// Programs name shortcuts as Mac Qt code does — Ctrl is Command, Meta is
// Control, Alt is Option (docs/re/PARITY.md, docs/re/RE_SPEC_Finder.md) — and
// the exporter sends the names by role, in the order AppKit draws the
// modifiers: Control, Option, Shift, Command (docs/mavericks-porting.md, "Menu shortcuts").
// The shell draws each name with the theme's glyph, so "Ctrl+M" must come
// out as ["Super", "M"] and render as ⌘M, as Mavericks' menus do.

#include <QMenu>
#include <QtTest>

#include "DBusMenuExporter.h"

class TestMenuShortcuts : public QObject
{
    Q_OBJECT

    // The shortcut combinations one action publishes, joined for comparison:
    // one combination per line, its names joined with "+".
    QString published(QAction *action)
    {
        QMenu menu;
        menu.addAction(action);
        DBusMenuExporter exporter({&menu});
        DBusMenuLayoutItem layout;
        exporter.GetLayout(0, -1, QStringList(), layout);
        // The root's only child is the menu itself; its children are the items.
        if (layout.children.isEmpty() || layout.children.first().children.isEmpty())
            return QStringLiteral("<no items>");
        const DBusMenuLayoutItem &item = layout.children.first().children.first();
        const QList<QStringList> combinations =
            item.properties.value(QStringLiteral("shortcut")).value<QList<QStringList>>();
        QStringList lines;
        for (const QStringList &combination : combinations)
            lines << combination.join(QLatin1Char('+'));
        return lines.join(QLatin1Char('\n'));
    }

    QAction *action(const QString &keys)
    {
        QAction *a = new QAction(QStringLiteral("Item"), this);
        a->setShortcut(QKeySequence(keys));
        return a;
    }

  private slots:
    void commandGoesOutAsSuper()
    {
        // ⌘M, as Mavericks' Window menu shows Minimize.
        QCOMPARE(published(action(QStringLiteral("Ctrl+M"))), QStringLiteral("Super+M"));
        QCOMPARE(published(action(QStringLiteral("Ctrl+Q"))), QStringLiteral("Super+Q"));
    }

    void controlGoesOutAsControl()
    {
        QCOMPARE(published(action(QStringLiteral("Meta+M"))), QStringLiteral("Control+M"));
    }

    void modifiersKeepAppKitOrder()
    {
        // ⌃⌘F however the parts are written.
        QCOMPARE(published(action(QStringLiteral("Ctrl+Meta+F"))), QStringLiteral("Control+Super+F"));
        QCOMPARE(published(action(QStringLiteral("Meta+Ctrl+F"))), QStringLiteral("Control+Super+F"));
        // ⇧⌘N and ⌥⌘H.
        QCOMPARE(published(action(QStringLiteral("Ctrl+Shift+N"))), QStringLiteral("Shift+Super+N"));
        QCOMPARE(published(action(QStringLiteral("Ctrl+Alt+H"))), QStringLiteral("Alt+Super+H"));
        // ⌃⌥⇧⌘ all together.
        QCOMPARE(published(action(QStringLiteral("Ctrl+Meta+Alt+Shift+K"))),
                 QStringLiteral("Control+Alt+Shift+Super+K"));
    }

    void plainKeysAndStandardKeys()
    {
        QCOMPARE(published(action(QStringLiteral("F1"))), QStringLiteral("F1"));
        QCOMPARE(published(action(QStringLiteral("Ctrl+,"))), QStringLiteral("Super+,"));
        // "Ctrl++" splits into empty parts; the key is the plus itself.
        QCOMPARE(published(action(QStringLiteral("Ctrl++"))), QStringLiteral("Super++"));
        // Qt's standard keys resolve to Ctrl+… here, which is the Command role.
        QAction copy(QStringLiteral("Copy"));
        copy.setShortcut(QKeySequence::Copy);
        QCOMPARE(published(&copy), QStringLiteral("Super+C"));
    }

    void noShortcutPublishesNothing()
    {
        QAction a(QStringLiteral("Zoom"));
        QCOMPARE(published(&a), QString());
    }
};

QTEST_MAIN(TestMenuShortcuts)

#include "test-menu-shortcuts.moc"
