// The search of the menus in the Help menu (src/shell/MenuSearch.js).
//
//   qmltestrunner -input tests/tst_menu_search.qml

import QtQuick
import QtTest
import "../src/shell/MenuSearch.js" as MenuSearch

TestCase {
    name: "MenuSearch"

    readonly property var menus: [
        { title: "file title", label: "File", items: [
            { id: 1, label: "New Window" },
            { id: 2, separator: true, label: "" },
            { id: 3, label: "Close", enabled: false },
            { id: 4, label: "Save…", alternates: [{ id: 6, label: "Save" }, { id: 5, label: "Save As…" }] },
            { id: 7, label: "Open Recent", children: [{ id: 8, label: "Notes" }, { id: 9, label: "renewal" }] }
        ] },
        { title: "view title", label: "View", items: [{ id: 10, label: "Show Żółw" }] }
    ]

    function labels(text, most) {
        return MenuSearch.found(MenuSearch.entries(menus), text, most ?? 10).map(entry => entry.label)
    }

    function test_entriesAreNamedWithTheirMenu() {
        compare(MenuSearch.entries(menus).map(entry => entry.label),
                ["File > New Window", "File > Save…", "File > Save As…", "File > Open Recent", "Open Recent > Notes",
                 "Open Recent > renewal", "View > Show Żółw"])
    }

    function test_entriesTellTheWay() {
        const found = MenuSearch.found(MenuSearch.entries(menus), "notes", 10)[0]
        compare(found.title, "file title")
        compare(found.path, [7, 8])
        compare(found.id, 8)
    }

    function test_wordsMatchAtTheirBeginning() {
        compare(labels("new"), ["File > New Window"])
        compare(labels("w fi"), ["File > New Window"])
        compare(labels("ółw"), [])
        compare(labels("żół"), ["View > Show Żółw"])
        compare(labels("  "), [])
    }

    function test_quotedTextMatchesAnywhere() {
        compare(labels("\"new\""), ["File > New Window", "Open Recent > renewal"])
        compare(labels("\"new win"), ["File > New Window"])
    }

    function test_onlySoManyAreGiven() {
        compare(labels("file", 2).length, 2)
        compare(labels("open")[0], "File > Open Recent")
    }

    function test_aMenuInsideItselfEnds() {
        const loop = { id: 1, label: "Again" }
        loop.children = [loop, { id: 2, label: "End" }]
        compare(MenuSearch.entries([{ title: null, label: "Menu", items: [loop] }]).length, 19)
    }
}
