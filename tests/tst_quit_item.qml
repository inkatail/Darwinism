// The one Quit in the application's menu (src/shell/QuitItem.js).
//
//   qmltestrunner -input tests/tst_quit_item.qml

import QtQuick
import QtTest
import "../src/shell/QuitItem.js" as QuitItem

TestCase {
    name: "QuitItem"

    readonly property var line: ({ id: -1, label: "", separator: true, shortcut: [], children: [] })
    readonly property var quit: ({ id: 0, label: "Quit Notes", separator: false, shortcut: ["Super", "Q"], children: [] })

    function entry(id, label, shortcut) {
        return { id: id, label: label, enabled: true, separator: label === "", shortcut: shortcut ?? [], children: [] }
    }
    function ids(entries) {
        return QuitItem.placed(entries, quit, line, "Quit %1").map(one => one.id)
    }

    function test_theProgramsOwnGivesWay() {
        const about = entry(1, "About Notes")
        const hide = entry(3, "Hide Notes", ["Control", "H"])
        compare(ids([about, entry(2, ""), hide, entry(4, ""), entry(5, "Quit Notes", ["Control", "Q"])]), [1, 2, 3, -1, 0])
        // Darwinism programs publish Command as "Super" (docs/re/PARITY.md).
        compare(ids([about, entry(5, "Quit Notes", ["Super", "Q"])]), [1, -1, 0])
        // Under another name, without a key, or in another language.
        compare(ids([about, entry(5, "Quit Bandstand")]), [1, -1, 0])
        compare(ids([about, entry(5, "Zakończ", ["Control", "Q"])]), [1, -1, 0])
        // Not last: the lines around it become one.
        compare(ids([about, entry(2, ""), entry(5, "Quit"), entry(6, ""), hide]), [1, 2, 3, -1, 0])
    }

    function test_menusWithoutOne() {
        compare(ids([]), [0])
        compare(ids([entry(1, "About Notes"), entry(2, "")]), [1, -1, 0])
        compare(ids([entry(5, "Quit Notes", ["Control", "Q"])]), [0])
        // Not every Q, nor every word that begins alike.
        compare(ids([entry(1, "Quit Process", ["Control", "Alt", "Q"]), entry(2, "Quitting Time")]), [2, -1, 0])
        compare(ids([entry(2, "Quitting Time"), entry(3, "Quick Look", ["Control", "Y"])]), [2, 3, -1, 0])
    }

    function test_own() {
        const own = entry(5, "Quit Notes", ["Control", "Q"])
        compare(QuitItem.own([entry(1, "Quit All"), own], "Quit %1").id, 5)
        const ownSuper = entry(6, "Quit Notes", ["Super", "Q"])
        compare(QuitItem.own([entry(1, "Quit All"), ownSuper], "Quit %1").id, 6)
        compare(QuitItem.own([entry(1, "About")], "Quit %1"), null)
    }

    function test_keys() {
        compare(QuitItem.keys("<super> KEY_Q"), ["Super", "Q"])
        compare(QuitItem.keys("<super> <ctrl> KEY_F | KEY_F11"), ["Control", "Super", "F"])
        compare(QuitItem.keys("<alt> KEY_F4"), ["Alt", "F4"])
        compare(QuitItem.keys(""), [])
        compare(QuitItem.keys(undefined), [])
    }
}
