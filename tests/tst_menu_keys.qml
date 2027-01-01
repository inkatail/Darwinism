// The shortcuts that light up a menu's title (src/shell/MenuShortcuts.js).
//
//   qmltestrunner -input tests/tst_menu_keys.qml

import QtQuick
import QtTest
import "../src/shell/MenuShortcuts.js" as MenuShortcuts

TestCase {
    name: "MenuShortcuts"

    function test_submenusAndAlternatesCount() {
        compare(MenuShortcuts.of([
            { label: "Save", shortcut: ["Control", "S"], alternates: [{ shortcut: ["Control", "Alt", "S"] }] },
            { separator: true, shortcut: [] },
            { label: "Find", shortcut: [], children: [{ label: "Next", shortcut: ["Control", "G"] }] }
        ]), [["Control", "S"], ["Control", "Alt", "S"], ["Control", "G"]])
    }

    function test_greyedEntriesAreLeftOut() {
        compare(MenuShortcuts.of([
            { label: "Save", enabled: false, shortcut: ["Control", "S"] },
            { label: "Find", enabled: false, children: [{ label: "Next", shortcut: ["Control", "G"] }] }
        ]), [])
    }

    function test_commandIsTheControlKey() {
        compare(MenuShortcuts.asPressed(["Control", "Shift", "Super", "F"], true),
                ["Super", "Shift", "Control", "F"])
        compare(MenuShortcuts.asPressed(["Control", "F"], false), ["Control", "F"])
    }
}
