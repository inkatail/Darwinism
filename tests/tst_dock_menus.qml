// The dock's menus against Mavericks' (docs/re/RE_SPEC_Dock_MenuBar.md).
//
//   qmltestrunner -input tests/tst_dock_menus.qml

import QtQuick
import QtTest
import "../src/shell" as Shell
import "../src/shell/DockLayout.js" as DockLayout
import "../src/shell/WindowTitle.js" as WindowTitle

TestCase {
    id: testCase
    name: "DockMenus"
    when: windowShown
    visible: true
    width: 400
    height: 200

    // What DockFolders tells the menus.
    QtObject {
        id: folders
        readonly property var orders: ["name", "added", "modified", "created", "kind"]
        readonly property var displays: ["folder", "stack"]
        readonly property var views: ["fan", "grid", "list", "auto"]
        function isProgramFolder(folder) { return folder?.programs === true }
        function displayOf(folder) { return folder.display ?? "stack" }
        function viewOf(folder) { return folder.view ?? "list" }
        function openWholeLabel(folder) { return "Open in Finder" }
    }

    Shell.DockMenus {
        id: menus
        config: ({ menu_extras: false, settings_command: ["settings"], actions_when_closed: false,
                   trash_empty: {}, trash_empty_securely: {} })
        words: ({ settings: "Dock Preferences…", show_in_file_manager: "Show in Finder" })
        dockFolders: folders
        minimizeEffect: "genie"
        trashIsEmpty: false
    }

    readonly property var state: ({ opensAtLogin: false, canReveal: true, canHide: true, offersRelaunch: false })
    function place(more) {
        return Object.assign({ isSeparator: false, isTrash: false, window: null, entry: null }, more)
    }
    function program(more) {
        return Object.assign({ entry: { actions: [{ name: "New Window" }] }, windows: [], running: false,
                               alwaysRunning: false, hiddenAway: false,
                               titleOf: window => window.title }, more)
    }
    // Submenus as [label, items], "-" for a separator.
    function names(items) {
        return items.map(item => item.separator ? "-"
            : item.children.length > 0 ? [item.label, names(item.children)] : item.label)
    }

    function test_runningProgram() {
        const tile = program({ running: true, windows: [{ title: "One", activated: true, minimized: false },
                                                        { title: "Two", activated: false, minimized: true }] })
        const items = menus.forPlace(place({ entry: {}, listedAs: "x", kept: true }), tile, state)
        compare(names(items), ["One", "Two", "-", "New Window", "-",
            ["Options", ["Keep in Dock", "Open at Login", "Show in Finder"]], "-",
            "Show All Windows", "Hide", "Quit"])
        verify(items[0].checked)
        verify(!items[1].checked)
        compare(items[1].mark, "◆")
        verify(items[5].children[0].checked)
        compare(items[8].alternates[0].label, "Hide Others")
        compare(items[9].alternates[0].label, "Force Quit")
    }

    function test_recentDocumentsHeadTheMenu() {
        const recents = [{ name: "a.txt", path: "/a.txt" }, { name: "b.txt", path: "/b.txt" }]
        const idle = menus.forPlace(place({ entry: {}, listedAs: "x", kept: true }), program({}),
                                    Object.assign({}, state, { recents: recents }))
        compare(names(idle).slice(0, 3), ["a.txt", "b.txt", "-"])
        compare(idle[1].id, menus.recentBaseId + 1)
        compare(idle[1].path, "/b.txt")
    }

    // docs/re/RE_SPEC_Dock_MenuBar.md, "Dock: menus": the
    // Finder's menu is there without a window.
    function test_alwaysRunningWithoutWindows() {
        const given = [{ id: 1, label: "New Finder Window", enabled: true }]
        const items = menus.forPlace(place({ entry: {}, listedAs: "x", kept: true }),
                                     program({ alwaysRunning: true, programMenu: given }), state)
        compare(names(items), ["New Finder Window", "-", "Show All Windows", "Hide"])
        compare(items[0].id, menus.programBaseId)
    }
    function test_windowIcon() {
        const tile = program({ running: true, windows: [{ title: "One", activated: true, minimized: false }] })
        menus.windowIcon = "file:///window.png"
        const items = menus.forPlace(place({ entry: {}, listedAs: "x", kept: true }), tile, state)
        menus.windowIcon = ""
        compare(items[0].icon, "file:///window.png")
        compare(items[items.length - 1].icon, undefined)
    }
    // What a choice means is told by where its range of ids begins.
    function test_displaysAreNotAmongTheRanges() {
        verify(menus.assignDisplayBaseId > menus.showRecentsId)
        verify(menus.assignDisplayBaseId < menus.windowBaseId)
    }

    function test_hungProgram() {
        const tile = program({ running: true, windows: [{ title: "One", activated: true, minimized: false }] })
        const items = menus.forPlace(place({ entry: {}, listedAs: "x", kept: true }), tile,
                                     Object.assign({}, state, { hung: true }))
        compare(names(items), ["Not responding", "-",
            ["Options", ["Keep in Dock", "Open at Login", "Show in Finder"]], "-", "Force Quit"])
        verify(!items[0].enabled)
        compare(items[4].id, menus.forceQuitId)
    }

    function test_assignTo() {
        const asked = more => names(menus.forPlace(place({ entry: {}, listedAs: "x", kept: true }), program({}),
            Object.assign({}, state, { desktops: 3, desktop: 1 }, more)))[0][1].slice(3)
        compare(asked({}), ["-", "Assign to", "All desktops", "This desktop", "None"])
        compare(asked({ assigned: 1 }), ["-", "Assign to", "All desktops", "This desktop", "None"])
        compare(asked({ assigned: 2 }), ["-", "Assign to", "All desktops", "This desktop", "Desktop 3", "None"])
        // The Dashboard is not counted, nor chosen.
        compare(asked({ assigned: 2, firstDesktop: 1 }),
                ["-", "Assign to", "All desktops", "This desktop", "Desktop 2", "None"])
        compare(asked({ desktops: 2, firstDesktop: 1 }), [])
        // Several displays: one item each, and the other desktop where it is bound.
        const displays = [{ name: "A", desktop: 1 }, { name: "B", desktop: 2 }]
        compare(asked({ displays: displays, firstDesktop: 1 }),
                ["-", "Assign to", "All desktops", "Desktop on display 1", "Desktop on display 2", "None"])
        compare(asked({ displays: displays, firstDesktop: 1, assigned: { output: "B", desktop: 1 } }),
                ["-", "Assign to", "All desktops", "Desktop on display 1", "Desktop on display 2",
                 "Desktop 1 on display 2", "None"])
        // The file manager has no other options.
        const finder = menus.forPlace(place({ entry: {} }), program({ running: true, alwaysRunning: true }),
                                      Object.assign({}, state, { desktops: 2, desktop: 0, assigned: -1 }))
        const options = finder.find(item => item.label === "Options").children
        compare(names(options), ["Assign to", "All desktops", "This desktop", "None"])
        verify(options[1].checked)
    }

    function test_looksAtTheSide() {
        const looks = { base: [1, 2], reflection: { opacity: 1 }, label: { gap: 3, padding: 4 },
                        shelf: { shape: "slab", face: 1 },
                        side: { base: [0, 8], reflection: false, label: { gap: 9 }, shelf: { shape: "side" } } }
        const side = DockLayout.sideLooks(looks)
        compare(side.base, [0, 8])
        compare(side.reflection, undefined)
        compare(side.label, { gap: 9, padding: 4 })
        compare(side.shelf, { shape: "side" })
        compare(DockLayout.sized([0.4, 0, 8], 10), 4)
        compare(DockLayout.sized([0.4, 0, 8], 64), 8)
    }

    function test_windowTitles() {
        compare(WindowTitle.of("home — Finder", ["Finder"]), "home")
        compare(WindowTitle.of("Page — Mozilla Firefox", ["Firefox"]), "Page")
        compare(WindowTitle.of("a - b.txt", ["TextEdit", undefined]), "a - b.txt")
        compare(WindowTitle.of("Finder", ["Finder"]), "Finder")
    }

    function test_programsOwnMenu() {
        const given = [{ id: 7, label: "Dock", enabled: true, checkable: true, checked: true },
                       { id: 8, separator: true }, { id: 9, label: "Sound", enabled: false }]
        const items = menus.forPlace(place({ entry: {}, listedAs: "x", kept: true }),
                                     program({ running: true, windows: [], programMenu: given }), state)
        compare(names(items).slice(0, 5), ["Dock", "-", "Sound", "-",
            ["Options", ["Keep in Dock", "Open at Login", "Show in Finder"]]])
        verify(items[0].checked)
        verify(!items[2].enabled)
        compare(items[2].id, menus.programBaseId + 2)
        const closed = Object.assign({}, state, { closedMenu: [{ label: "Sound", command: ["settings", "sound"] }] })
        const idle = menus.forPlace(place({ entry: {}, listedAs: "x", kept: true }), program({}), closed)
        compare(names(idle)[0], "Sound")
        verify(idle[0].enabled)
    }

    function test_hiddenProgram() {
        const tile = program({ running: true, hiddenAway: true, windows: [{ title: "One", minimized: true }] })
        const items = menus.forPlace(place({ entry: {}, listedAs: "x", kept: false }), tile, state)
        compare(names(items).slice(-3), ["Show All Windows", "Show", "Quit"])
    }

    function test_closedProgram() {
        compare(names(menus.forPlace(place({ entry: {}, listedAs: "x", kept: true }), program({}), state)),
                [["Options", ["Remove from Dock", "Open at Login", "Show in Finder"]], "-",
                 "Show Recents", "Open"])
    }

    function test_fileManager() {
        const tile = program({ running: true, alwaysRunning: true, entry: { actions: [] },
                               windows: [{ title: "Home", minimized: false }] })
        compare(names(menus.forPlace(place({ entry: {}, listedAs: "x" }), tile, state)),
                ["Home", "-", "Show All Windows", "Hide"])
        const held = Object.assign({}, state, { offersRelaunch: true })
        compare(names(menus.forPlace(place({ entry: {}, listedAs: "x" }), tile, held)),
                ["Home", "-", "Show All Windows", "Hide", "Relaunch"])
    }

    function test_separator() {
        const items = menus.forPlace(place({ isSeparator: true }), null, state)
        compare(names(items), ["Turn Hiding On", "Turn Magnification On",
            ["Position on Screen", ["Left", "Bottom", "Right"]],
            ["Minimize Using", ["Genie Effect", "Scale Effect"]], "-", "Dock Preferences…"])
        verify(items[3].children[0].checked)
    }

    function test_trash() {
        const items = menus.forPlace(place({ isTrash: true }), null, state)
        compare(names(items).length, 3)
        compare(items[2].alternates[0].modifier, Qt.MetaModifier)
    }

    function test_folder() {
        const custom = { name: "Downloads", folder: "~/Downloads", view: "auto" }
        const items = menus.forPlace(place({ custom: custom }), null, state)
        compare(names(items), ["Sort by", "Name", "Date Added", "Date Modified", "Date Created", "Kind", "-",
            "Display as", "Folder", "Stack", "-",
            "View content as", "Fan", "Grid", "List", "Automatic", "-",
            ["Options", ["Remove from Dock", "Show in Finder"]], "-", "Open “Downloads”"])
        verify(items[15].checked)
        const list = menus.folderList(custom, [], { forFolderEntry: () => "" })
        compare(names(list.items).length, 2)
        compare(list.items[0].label, "Options")
        compare(list.items[1].label, "Open in Finder")
    }

    // --- An item with a modifier key held -------------------------------------------

    Shell.MenuBox {
        id: box
        settings: ({ theme_directory: "", theme: { menu: {}, fonts: { menu: { family: "DejaVu Sans", size: 12 } } } })
        looks: ({ padding: 4, item_height: 19, separator_height: 12, separator_line_row: 6, text_inset: 21,
                  shortcut_gap: 20, shortcut_end_inset: 10, text_baseline_row: 14, text_color: "#000000",
                  disabled_text_color: "#808080", highlight_text_color: "#ffffff", separator_color: "#dddddd",
                  highlight: { color: "#0000ff" }, background: { color: "#ffffff" }, check_mark: "✓",
                  submenu_arrow: "▸", key_symbols: {} })
        items: {
            const quit = menus.entry(menus.quitId, "Quit")
            quit.alternates = [{ modifier: Qt.AltModifier, id: menus.forceQuitId, label: "Force Quit" }]
            return [quit]
        }
    }
    SignalSpy {
        id: chosen
        target: box
        signalName: "chosen"
    }

    // --- The mark that the arrow keys move -------------------------------------------

    Shell.MenuBox {
        id: marked
        settings: box.settings
        looks: box.looks
        items: ["Off", "First", "-", "Middle", "Last", "Off"].map((label, index) => ({
            id: index + 1, label: label, separator: label === "-", enabled: label !== "Off" && label !== "-"
        }))
    }

    function test_markStopsAtTheEnds() {
        const marks = []
        const go = by => { marked.moveMark(by); marks.push(marked.hoveredIndex) }
        marked.hoveredIndex = -1
        for (const by of [1, -1, 1, 1, 1]) {
            go(by)
        }
        compare(marks, [1, 1, 3, 4, 4])
        // Without a mark, up starts at the bottom.
        marked.hoveredIndex = -1
        go(-1)
        compare(marks[5], 4)
        marked.markEnd(-1)
        compare(marked.hoveredIndex, 1)
        marked.markEnd(1)
        compare(marked.hoveredIndex, 4)
    }

    // --- Entries that come and go with Option ----------------------------------------

    Shell.MenuBox {
        id: places
        settings: box.settings
        looks: box.looks
        items: [{ id: 1, label: "Home" }, { id: 2, label: "Library", when: "option" },
                { id: 3, label: "Arrange By", when: "no-option" }, { id: 4, label: "Computer" }]
    }

    function test_entriesOnlyWithOrWithoutOption() {
        const there = () => places.items.filter(one => places.isThere(one)).map(one => one.id)
        places.modifiers = 0
        compare(there(), [1, 3, 4])
        const height = places.height
        verify(height > 0)
        places.modifiers = Qt.AltModifier
        compare(there(), [1, 2, 4])
        tryCompare(places, "height", height)
        places.modifiers = Qt.ShiftModifier
        compare(there(), [1, 3, 4])
    }

    function test_alternateWithOption() {
        const width = box.width
        verify(width > 0)
        box.hoveredIndex = 0
        box.chooseMarked()
        compare(chosen.signalArguments[0][0], menus.quitId)
        box.modifiers = Qt.AltModifier
        compare(box.width, width)
        box.chooseMarked()
        compare(chosen.signalArguments[1][0], menus.forceQuitId)
        // Only that key and no other with it.
        box.modifiers = Qt.AltModifier | Qt.MetaModifier
        compare(box.asHeld(box.items[0]).id, menus.quitId)
        box.modifiers = 0
    }

    // --- The label ------------------------------------------------------------------

    Shell.DockLabel {
        id: label
        looks: ({ background: "#1e1e1e99", text_color: "#ffffff", height: 20, padding: 10, pointer_width: 11,
                  pointer_height: 6, fade_out_ms: 1, max_text_width: 100,
                  text_shadow: { color: "#000000", offset_y: 1, blur: 2 } })
        font: ({ family: "DejaVu Sans", size: 14, bold: true })
        wanted: true
        text: "Short"
    }

    function test_longNameIsCut() {
        verify(label.width < 120)
        label.text = "A name that is far too long for the room it has"
        compare(label.width, 120)
    }

    // The pointer's room is towards the tile, beside the bubble at a side.
    function test_labelPointsAtTheTile() {
        const width = label.width
        compare(label.height, 26)
        for (const position of ["left", "right"]) {
            label.dockPosition = position
            compare(label.width, width + 6)
            compare(label.height, 20)
            compare(label.children[0].x, position === "left" ? 6 : 0)
            compare(label.children[1].x, position === "left" ? 0 : width)
        }
        label.dockPosition = "bottom"
        compare(label.children[1].y, 20)
    }

    // --- Asking for attention ----------------------------------------------------------

    Shell.AttentionBounce {
        id: hops
        size: 50
        looks: ({ cycle_ms: 2000, hops: [[500, 1.0], [326, 0.5], [212, 0.25]], height: [1.0, 1],
                  first_ms: 60000, again_every_ms: 60000, again_ms: 3000 })
    }
    Shell.AttentionBounce {
        id: quick
        size: 50
        looks: ({ cycle_ms: 40, hops: [[20, 1.0]], height: [1.0, 0],
                  first_ms: 200, again_every_ms: 400, again_ms: 100 })
    }

    function test_hopsShrink() {
        compare(hops.heightAt(250), 51)
        compare(hops.heightAt(500 + 163), 25.5)
        compare(hops.heightAt(826 + 106), 12.75)
        compare(hops.heightAt(500), 0)
        compare(hops.heightAt(1500), 0)
    }

    function test_asksRestsAndAsksAgain() {
        quick.wanted = true
        verify(quick.asks)
        wait(300)
        verify(!quick.asks)
        compare(quick.lift, 0)
        wait(350)
        verify(quick.asks)
        wait(150)
        verify(!quick.asks)
        // 300 ms of rest, so that it begins every 400 ms.
        wait(250)
        verify(quick.asks)
        quick.wanted = false
        verify(!quick.asks)
        tryCompare(quick, "lift", 0)
    }
}
