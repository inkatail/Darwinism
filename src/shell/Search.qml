// Search: a field that drops from the panel, listing applications, settings
// panes and home folder files matching the name typed, by kind, then any web
// searches from the config. `toggle()` opens and closes it. Theme: [search];
// wording, kinds, folders and web searches: the config's [search]. What the
// user leaves out in Settings, Spotlight: the choices' [search] table.
//
// Files are found with `find`, restarted shortly after each change, not
// through an index.

import QtQuick
import QtQuick.Effects
import Quickshell
import Quickshell.Io
import Quickshell.Wayland
import Shell.Native
import "ApplicationMatch.js" as ApplicationMatch
import "ApplicationName.js" as ApplicationName
import "SearchResults.js" as SearchResults
import "StartProgram.js" as StartProgram
import "ThemeValues.js" as ThemeValues

PanelWindow {
    id: search

    IconSource {
        id: themeIcons
        choices: search.choices
    }

    // UserChoices, for user-chosen app icons; may be null.
    property var choices: null

    required property var settings

    readonly property var theme: settings.theme
    readonly property var looks: theme.search ?? ({})
    readonly property var menuLooks: theme.menu
    readonly property var wishes: settings.config.search ?? ({})
    readonly property string themeDirectory: settings.theme_directory

    property bool open: false
    function toggle() {
        open = !open
    }
    // What was typed stays for a while, selected, so the box can be looked at
    // again; without `keep_text_seconds` it goes at once.
    readonly property int keepTextSeconds: wishes.keep_text_seconds ?? 0
    onOpenChanged: {
        chosenKey = ""
        blink.stop()
        markHidden = false
        if (open) {
            forgetText.stop()
            field.forceActiveFocus()
            field.selectAll()
            settingsPanes.running = settingsPanes.command.length > 0
        } else if (keepTextSeconds > 0) {
            forgetText.restart()
        } else {
            field.text = ""
        }
    }
    Timer {
        id: forgetText
        interval: search.keepTextSeconds * 1000
        onTriggered: field.text = ""
    }

    visible: open && keepShown.canShow
    KeepShown {
        id: keepShown
        target: search
    }

    // Full-screen unblurred click-catcher; the blurred Spotlight box lives in
    // boxWindow below so Wayfire only blurs the box region.
    anchors {
        left: true
        right: true
        top: true
        bottom: true
    }
    exclusionMode: ExclusionMode.Ignore
    WlrLayershell.layer: WlrLayer.Overlay
    WlrLayershell.keyboardFocus: WlrKeyboardFocus.None
    color: "transparent"

    mask: Region {
        item: search.open ? searchOutside : null

        Region {
            x: boxWindow.margins.left
            y: boxWindow.margins.top
            width: search.open ? boxWindow.width : 0
            height: search.open ? boxWindow.height : 0
            intersection: Intersection.Subtract
        }
    }

    MouseArea {
        id: searchOutside
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
        onPressed: search.open = false
    }

    // --- What is found ----------------------------------------------------------

    readonly property string wanted: field.text.trim()
    readonly property string wantedLowerCase: wanted.toLowerCase()
    readonly property int mostOfAKind: wishes.most_of_a_kind ?? 5
    // One letter is in nearly every name, so files wait for this many.
    readonly property int fewestLettersForFiles: 2

    // Names starting with the text come first, then shorter ones.
    function closerMatchFirst(firstName, secondName) {
        const firstBegins = firstName.toLowerCase().startsWith(wantedLowerCase)
        const secondBegins = secondName.toLowerCase().startsWith(wantedLowerCase)
        if (firstBegins !== secondBegins) {
            return firstBegins ? -1 : 1
        }
        if (firstName.length !== secondName.length) {
            return firstName.length - secondName.length
        }
        return firstName.localeCompare(secondName)
    }

    readonly property var foundApplications: {
        if (wanted === "") {
            return []
        }
        // Found by name first, then by what they are or their keywords.
        const matches = []
        for (const entry of DesktopEntries.applications.values) {
            const strength = entry.noDisplay ? 0 : ApplicationMatch.strength(entry, search.wantedLowerCase, search.choices)
            if (strength > 0) {
                matches.push({ entry: entry, strength: strength })
            }
        }
        matches.sort((first, second) => second.strength - first.strength
                                         || search.closerMatchFirst(ApplicationName.of(first.entry, search.choices),
                                                                  ApplicationName.of(second.entry, search.choices)))
        return matches.slice(0, mostOfAKind).map(match => match.entry)
    }

    // Paths from `find`; folders end with a slash.
    property var foundPaths: []

    // Debounced, so typing a word does not start a search per letter.
    Timer {
        id: afterTyping
        interval: 250
        onTriggered: {
            finder.running = false
            insideFinder.running = false
            search.foundInside = []
            if (search.wanted.length >= search.fewestLettersForFiles) {
                finder.running = true
            } else {
                search.foundPaths = []
            }
            insideFinder.running = search.wanted.length > search.fewestLettersForFiles
                && (search.wishes.contents_command ?? []).length > 0
        }
    }
    onWantedChanged: {
        chosenKey = ""
        afterTyping.restart()
    }

    // The settings program's panes: [{ label, command, icon }].
    property var foundPanes: []
    Process {
        id: settingsPanes
        command: search.wishes.settings_panes_command ?? []
        stdout: StdioCollector {
            onStreamFinished: {
                try {
                    search.foundPanes = JSON.parse(text)
                } catch (problem) {
                    console.warn(`search: ${settingsPanes.command.join(" ")} printed no panes: ${problem}`)
                }
            }
        }
    }

    Process {
        id: finder
        // The text as find's patterns take it literally.
        function escaped(text) {
            return text.replace(/[*?\[\]\\]/g, "\\$&")
        }
        // Under the configured folders (home if none), skipping hidden ones, a few
        // levels deep, and .desktop files, which are applications or shortcuts.
        readonly property var folders: (search.wishes.folders ?? ["~"]).map(
            folder => folder.startsWith("~") ? Quickshell.env("HOME") + folder.substring(1) : folder)
        readonly property string pattern: "*" + escaped(search.wanted) + "*"
        readonly property var leftOut: (search.choices?.value("search", "exclude") ?? []).reduce(
            (tests, folder) => tests.concat(["-path", escaped(folder), "-prune", "-o"]), [])
        command: ["find"].concat(folders).concat([
            "-mindepth", "1", "-maxdepth", String(search.wishes.depth ?? 4),
            "-name", ".*", "-prune", "-o"]).concat(leftOut).concat([
            "-iname", pattern, "-not", "-name", "*.desktop",
            "(", "-type", "d", "-printf", "%p/\\n", "-o", "-type", "f", "-print", ")"])
        stdout: StdioCollector {
            onStreamFinished: search.foundPaths = text.split("\n").filter(line => line !== "")
        }
    }

    // Files with the text inside them, after those with it in their name.
    property var foundInside: []
    Process {
        id: insideFinder
        command: (search.wishes.contents_command ?? []).concat([search.wanted]).concat(finder.folders)
        stdout: StdioCollector {
            onStreamFinished: search.foundInside = text.split("\n").filter(line => line !== "")
        }
    }
    readonly property bool looking: finder.running || insideFinder.running

    function lastPart(path) {
        const trimmed = path.endsWith("/") ? path.slice(0, -1) : path
        return trimmed.substring(trimmed.lastIndexOf("/") + 1)
    }

    // [{ kind, label }] in the order shown. "other" takes the files of every
    // kind the list leaves out.
    readonly property var kinds: wishes.kinds ?? [
        { kind: "applications", label: wishes.applications_label ?? "Applications" },
        { kind: "other", label: wishes.files_label ?? "Files" },
        { kind: "folders", label: wishes.folders_label ?? "Folders" }
    ]
    // The user's own order, and the kinds the user unticked.
    readonly property var shownKinds: {
        const order = choices?.value("search", "order") ?? []
        const hidden = choices?.value("search", "hidden") ?? []
        const rank = kind => order.includes(kind) ? order.indexOf(kind) : order.length
        return kinds.map((entry, place) => ({ entry: entry, place: place }))
            .sort((first, second) => rank(first.entry.kind) - rank(second.entry.kind) || first.place - second.place)
            .map(ranked => ranked.entry)
            .filter(entry => !hidden.includes(entry.kind))
    }

    // The paths found by kind, the closest first: { kind: [path] }.
    readonly property var pathsByKind: {
        const listed = kinds.map(entry => entry.kind)
        const byKind = {}
        for (const path of foundPaths) {
            const group = fileKinds.groupOf(path)
            const kind = listed.includes(group) ? group : "other"
            byKind[kind] = (byKind[kind] ?? []).concat(path)
        }
        for (const kind of Object.keys(byKind)) {
            byKind[kind].sort((first, second) => closerMatchFirst(lastPart(first), lastPart(second)))
        }
        const leftOut = choices?.value("search", "exclude") ?? []
        for (const path of foundInside) {
            const group = fileKinds.groupOf(path)
            const kind = listed.includes(group) ? group : "other"
            if (!foundPaths.includes(path) && !leftOut.some(folder => path.startsWith(folder + "/"))) {
                byKind[kind] = (byKind[kind] ?? []).concat(path)
            }
        }
        return byKind
    }

    FileKind {
        id: fileKinds
    }

    // The file type's icon, else its family's, else a plain document.
    function fileIcon(path) {
        const icons = fileKinds.iconsFor(path)
        const own = themeIcons.find(icons.icon)
        return own !== "" ? own : themeIcons.path(icons.genericIcon, "text-x-generic")
    }

    function openPath(path) {
        Quickshell.execDetached((wishes.open_command ?? ["gio", "open"]).concat([path]))
    }

    function run(command, text) {
        Quickshell.execDetached(command.map(part => part.replace("%s", encodeURIComponent(text))))
    }

    // An application to work a sum out further with, if one is installed.
    function calculatorEntry() {
        return DesktopEntries.applications.values.find(
            entry => !entry.noDisplay && Array.from(entry.categories ?? []).includes("Calculator")) ?? null
    }

    // The results of one kind: { name, icon, key, open(), reveal() }.
    function entriesOf(kind) {
        if (kind === "applications") {
            return foundApplications.map(entry => ({
                name: ApplicationName.of(entry, search.choices),
                icon: themeIcons.forEntry(entry, "application-x-executable"),
                key: "application " + entry.id,
                open: () => StartProgram.start(Quickshell, entry, null)
            }))
        }
        if (kind === "settings") {
            return foundPanes.filter(pane => (" " + pane.label.toLowerCase()).includes(" " + wantedLowerCase))
                .slice(0, mostOfAKind).map(pane => ({
                    name: pane.label,
                    icon: themeIcons.path(pane.icon ?? "preferences-system", "preferences-system"),
                    key: "pane " + pane.label,
                    open: () => Quickshell.execDetached(pane.command)
                }))
        }
        return (pathsByKind[kind] ?? []).slice(0, mostOfAKind).map(path => ({
            name: lastPart(path),
            icon: kind === "folders" ? themeIcons.path("folder") : fileIcon(path),
            key: "path " + path,
            path: path,
            open: () => search.openPath(path),
            reveal: () => Quickshell.execDetached((search.wishes.reveal_command
                ?? ["darwinism-file-action", "reveal"]).concat([path]))
        }))
    }

    // Everything shown under the field, for at most `room` results.
    function rowsWithin(groups, room) {
        const typed = wanted
        const shared = SearchResults.share(groups, room)
        const result = []
        const add = (heading, entries) => entries.forEach((entry, number) => {
            result.push(Object.assign({}, entry, { heading: number === 0 ? heading : "", isText: false }))
        })
        const addText = (label, open) => result.push({ name: label, icon: "", key: "text " + label, heading: "",
                                                       isText: true, open: open })

        if (shared.length > 0 && (wishes.show_all_label ?? "") !== "") {
            addText(wishes.show_all_label, () => search.run(search.wishes.show_all_command, typed))
        }
        // The top hit is repeated first if the config has a heading for it.
        const best = (wishes.top_hit_label ?? "") !== "" ? SearchResults.topHit(shared, typed) : null
        if (best !== null) {
            add(wishes.top_hit_label, [Object.assign({}, best, { key: "top hit", isBest: true })])
        }
        const answer = (wishes.calculator_label ?? "") !== "" ? SearchResults.calculate(typed) : ""
        if (answer !== "") {
            const calculator = calculatorEntry()
            add(wishes.calculator_label, [{
                name: typed + " = " + answer,
                icon: calculator !== null ? themeIcons.forEntry(calculator, "accessories-calculator")
                                          : themeIcons.path("accessories-calculator", "applications-other"),
                key: "sum",
                copied: answer,
                open: () => {
                    Quickshell.clipboardText = answer
                    if (calculator !== null) {
                        StartProgram.start(Quickshell, calculator, null)
                    }
                }
            }])
        }
        shared.forEach(group => add(group.label, group.entries))
        // "%s" in a web search's label and address stands for the text typed.
        add(wishes.web_label ?? "Web", (wishes.web ?? []).map(entry => ({
            name: entry.label.replace("%s", () => typed),
            icon: themeIcons.path(entry.icon ?? "applications-internet", "web-browser"),
            key: "web " + entry.address,
            open: () => search.openPath(entry.address.replace("%s", () => encodeURIComponent(typed)))
        })))
        if ((wishes.preferences_label ?? "") !== "") {
            addText(wishes.preferences_label, () => search.run(search.wishes.preferences_command, typed))
        }
        return result
    }

    // Rows { heading, name, icon, key, isText, open(), reveal() }; heading only
    // on a kind's first row, `isText` for a line without an icon.
    readonly property var rows: {
        if (wanted === "") {
            return []
        }
        const groups = shownKinds.map(entry => ({ kind: entry.kind, label: entry.label, entries: entriesOf(entry.kind) }))
            .filter(group => group.entries.length > 0)
        let room = groups.reduce((sum, group) => sum + group.entries.length, 0)
        let result = rowsWithin(groups, room)
        // As many as the screen has room for, less from the longest kinds first.
        while (room > groups.length && heightOf(result) > mostHeight) {
            const over = Math.ceil((heightOf(result) - mostHeight) / (rowHeight + rowGap))
            room = Math.max(groups.length, room - over)
            result = rowsWithin(groups, room)
        }
        return result
    }

    // The row the user moved to, by its key; empty while the box marks one
    // itself: the best, else the first result.
    property string chosenKey: ""
    readonly property int marked: {
        const chosen = chosenKey === "" ? -1 : rows.findIndex(row => row.key === chosenKey)
        if (chosen >= 0) {
            return chosen
        }
        const best = rows.findIndex(row => row.isBest === true)
        return best >= 0 ? best : rows.findIndex(row => !row.isText && !row.key.startsWith("web "))
    }
    function mark(index) {
        if (blink.running || index < 0 || index >= rows.length) {
            return
        }
        chosenKey = rows[index].key
    }
    // To the kind before or after the marked row's.
    function markKind(step) {
        for (let index = marked + step; index >= 0 && index < rows.length; index += step) {
            if (rows[index].heading !== "") {
                mark(index)
                return
            }
        }
    }
    function markFirst(begins) {
        mark(rows.findIndex(row => row.key.startsWith(begins)))
    }

    // Hidden for a moment and shown again before the row opens, as a menu's
    // item is; then `then` runs and the box goes.
    property bool markHidden: false
    property var afterBlink: null
    readonly property int blinkMs: theme.animation?.search?.blink_ms ?? 0
    SequentialAnimation {
        id: blink
        PropertyAction { target: search; property: "markHidden"; value: true }
        PauseAnimation { duration: search.blinkMs }
        PropertyAction { target: search; property: "markHidden"; value: false }
        PauseAnimation { duration: search.blinkMs }
        ScriptAction {
            script: {
                const then = search.afterBlink
                search.afterBlink = null
                search.open = false
                then()
            }
        }
    }
    function openMarked(reveal) {
        const row = rows[marked]
        if (row === undefined || blink.running) {
            return
        }
        if (reveal && row.reveal === undefined && !row.isText) {
            return
        }
        afterBlink = reveal && row.reveal !== undefined ? row.reveal : row.open
        blink.start()
    }

    // The keys the box takes for itself; true if it was one of them.
    function takeKey(event) {
        const command = (event.modifiers & (Qt.ControlModifier | Qt.MetaModifier)) !== 0
        const isReturn = event.key === Qt.Key_Return || event.key === Qt.Key_Enter
        if (isReturn) {
            openMarked(command)
        } else if (event.key === Qt.Key_Escape) {
            // Empties the field first, and closes the box the next time.
            if (field.text !== "" && (wishes.escape_empties_first ?? false)) {
                field.text = ""
            } else {
                open = false
            }
        } else if (event.key === Qt.Key_Down) {
            command ? markKind(1) : mark(marked + 1)
        } else if (event.key === Qt.Key_Up) {
            command ? markKind(-1) : mark(Math.max(0, marked - 1))
        } else if (event.key === Qt.Key_PageDown) {
            mark(rows.length - 1)
        } else if (event.key === Qt.Key_PageUp) {
            mark(0)
        } else if (!command) {
            return false
        } else if (event.key === Qt.Key_O) {
            openMarked(false)
        } else if (event.key === Qt.Key_R) {
            openMarked(true)
        } else if (event.key === Qt.Key_I && rows[marked]?.path !== undefined) {
            Quickshell.execDetached((wishes.info_command ?? ["darwinism-file-action", "info"])
                .concat([rows[marked].path]))
            open = false
        } else if (event.key === Qt.Key_T) {
            markFirst("top hit")
            openMarked(false)
        } else if (event.key === Qt.Key_B && rows.some(row => row.key.startsWith("web "))) {
            markFirst("web ")
            openMarked(false)
        } else if (event.key === Qt.Key_Comma && (wishes.preferences_command ?? []).length > 0) {
            run(wishes.preferences_command, wanted)
            open = false
        } else if (event.key === Qt.Key_C && field.selectedText === "" && rows[marked]?.copied !== undefined) {
            Quickshell.clipboardText = rows[marked].copied
        } else {
            return false
        }
        return true
    }

    // --- What is shown ----------------------------------------------------------

    // A font from this part's theme table, else the menus' font.
    component SearchText: Text {
        property var face: search.theme.fonts.search ?? search.theme.fonts.menu
        font.family: face.family
        font.pixelSize: face.size
        font.bold: face.bold ?? false
        elide: Text.ElideRight
        renderType: Text.NativeRendering
        font.hintingPreference: Font.PreferNoHinting
    }

    // placement "centered": a box in the upper middle of the screen, rounded
    // all round (Spotlight since OS X 10.10); the default hangs from the panel.
    readonly property bool centered: (looks.placement ?? "panel") === "centered"
    // headings "above": a kind's name is a row of its own over its results,
    // rather than a column beside them.
    readonly property bool headingsAbove: (looks.headings ?? "beside") === "above"
    readonly property real headingRowHeight: looks.heading_row_height ?? 22
    readonly property real headingWidth: headingsAbove ? 0 : (looks.heading_width ?? 110)
    readonly property real rowHeight: looks.row_height ?? 22
    readonly property real iconSize: looks.icon_size ?? 16
    readonly property real rowGap: looks.row_gap ?? 0
    readonly property real kindGap: looks.kind_gap ?? 10
    // Lines without an icon may be lower than the results, and stand apart.
    readonly property real textRowHeight: looks.text_row_height ?? rowHeight
    readonly property real paddingAbove: looks.results_padding ?? 6
    readonly property real paddingBelow: looks.results_padding_below ?? paddingAbove
    // No higher than this share of the screen under the panel.
    readonly property real mostHeight: (looks.most_height_share ?? 0.9)
        * Math.min(looks.most_screen_height ?? 100000, boxWindow.screenH - (theme.panel?.height ?? 0))

    function gapAbove(shownRows, index) {
        if (index === 0) {
            return 0
        }
        const row = shownRows[index]
        const before = shownRows[index - 1]
        if (row.isText !== before.isText) {
            return row.isText ? (looks.text_row_gap_above ?? kindGap) : (looks.text_row_gap_below ?? kindGap)
        }
        return row.heading !== "" ? kindGap : rowGap
    }
    function heightOf(shownRows) {
        return shownRows.reduce((sum, row, index) => sum + gapAbove(shownRows, index)
            + (row.isText ? textRowHeight : rowHeight)
            + (headingsAbove && row.heading !== "" ? headingRowHeight : 0),
            header.height + (shownRows.length > 0 ? paddingAbove + paddingBelow : 0))
    }

    // The middle of a row, from the results' top.
    function rowMiddle(shownRows, index) {
        if (shownRows[index] === undefined) {
            return 0
        }
        const until = shownRows.slice(0, index + 1)
        return heightOf(until) - header.height - paddingBelow
            - (shownRows[index].isText ? textRowHeight : rowHeight) / 2
    }

    // Drawn like a menu's marked item unless the theme gives its own colours.
    readonly property var markFill: looks.highlight ?? menuLooks.highlight
    readonly property color markTextColor: ThemeValues.color(
        looks.highlight_text_color ?? menuLooks.highlight_text_color)

    // --- A look at the marked result ----------------------------------------------
    //
    // After a rest on it, or at once while going on within the same kind.
    // Programs, settings, sums and web searches have none.
    readonly property string previewWanted: open && !blink.running && looks.preview !== undefined
        ? (rows[marked]?.path ?? "") : ""
    readonly property int markedKind: {
        let index = marked
        while (index > 0 && rows[index]?.heading === "") {
            index--
        }
        return index
    }
    property string previewPath: ""
    property int previewKind: -1
    onPreviewWantedChanged: {
        previewSoon.stop()
        if (previewWanted !== "" && previewPath !== "" && previewKind === markedKind) {
            previewPath = previewWanted
        } else {
            previewPath = ""
            if (previewWanted !== "") {
                previewSoon.start()
            }
        }
    }
    Timer {
        id: previewSoon
        interval: search.looks.preview?.delay_ms ?? 500
        onTriggered: {
            search.previewKind = search.markedKind
            search.previewPath = search.previewWanted
        }
    }
    PanelWindow {
        id: previewWindow
        screen: search.screen
        WlrLayershell.namespace: "desktop-search-preview"
        WlrLayershell.layer: WlrLayer.Overlay
        WlrLayershell.keyboardFocus: WlrKeyboardFocus.None
        exclusionMode: ExclusionMode.Ignore
        color: "transparent"
        visible: search.previewPath !== "" && previewKeepShown.canShow
        KeepShown {
            id: previewKeepShown
            target: previewWindow
        }
        // Only to look at: presses go to what is under it.
        mask: Region {}
        anchors {
            left: true
            top: true
        }
        // Room for the shadow.
        readonly property int pad: 24
        // The middle of the marked row on the screen.
        readonly property real rowMiddle: boxWindow.boxScreenY + results.y + search.rowMiddle(search.rows, search.marked)
        readonly property real top: Math.max(boxWindow.boxScreenY,
            Math.min(boxWindow.screenH - look.height - 8, rowMiddle - look.height / 2))
        margins.left: Math.max(0, boxWindow.boxScreenX - look.width - pad)
        margins.top: Math.max(0, top - pad)
        implicitWidth: look.width + pad
        implicitHeight: look.height + 2 * pad

        SearchPreview {
            id: look
            x: previewWindow.pad
            y: previewWindow.top - previewWindow.margins.top
            looks: search.looks.preview ?? ({})
            theme: search.theme
            path: search.previewPath
            icon: search.rows[search.marked]?.icon ?? ""
            pointAt: previewWindow.rowMiddle - previewWindow.top
            layer.enabled: true
            layer.effect: MultiEffect {
                shadowEnabled: true
                shadowColor: ThemeValues.color(search.looks.preview?.shadow_color ?? "#00000080")
                shadowBlur: 0.6
                shadowVerticalOffset: 4
            }
        }
    }

    PanelWindow {
        id: boxWindow
        screen: search.screen
        WlrLayershell.namespace: "desktop-search"
        WlrLayershell.layer: WlrLayer.Overlay
        WlrLayershell.keyboardFocus: search.open ? WlrKeyboardFocus.Exclusive : WlrKeyboardFocus.None
        visible: (search.open || box.opacity > 0) && boxKeepShown.canShow
        KeepShown {
            id: boxKeepShown
            target: boxWindow
        }
        exclusionMode: ExclusionMode.Ignore
        color: "transparent"
        anchors {
            left: true
            top: true
        }

        readonly property int pad: 40
        readonly property int topPad: search.centered ? pad : 0
        readonly property real screenW: Math.max(1, search.screen?.width ?? search.width)
        readonly property real screenH: Math.max(1, search.screen?.height ?? search.height)
        readonly property real boxW: search.looks.width ?? 420
        readonly property real boxScreenX: search.centered
            ? Math.round((screenW - boxW) / 2)
            : Math.round(screenW - boxW - (search.looks.right_inset ?? 12))
        readonly property real boxScreenY: search.centered
            ? Math.round(screenH * (search.looks.top_share ?? 0.25))
            : (search.theme.panel?.height ?? 0)

        margins.left: Math.max(0, boxScreenX - pad)
        margins.top: Math.max(0, boxScreenY - topPad)
        implicitWidth: Math.min(screenW - margins.left,
                                Math.max(1, Math.ceil(boxW) + (boxScreenX - margins.left) + pad))
        implicitHeight: Math.min(screenH - margins.top,
                                 Math.max(1, Math.ceil(box.height) + (boxScreenY - margins.top) + pad))

        onVisibleChanged: {
            if (visible && search.open) {
                field.forceActiveFocus()
            }
        }

        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
            onPressed: search.open = false
        }

        Item {
            id: box
            width: boxWindow.boxW
            x: boxWindow.boxScreenX - boxWindow.margins.left
            y: boxWindow.boxScreenY - boxWindow.margins.top
            height: header.height + results.height
            // Comes at once, and may fade as it goes.
            opacity: search.open ? 1 : 0
            Behavior on opacity {
                enabled: !search.open
                NumberAnimation { duration: search.theme.animation?.search?.close_duration_ms ?? 0 }
            }

        // Keeps presses on the box from closing it.
        MouseArea {
            anchors.fill: parent
        }
        BoxFrame {
            looks: Object.assign({}, search.menuLooks, search.looks.box ?? ({}))
            themeDirectory: search.themeDirectory
            squareTopLeft: !search.centered
            squareTopRight: !search.centered
        }

        Rectangle {
            visible: search.looks.heading_column_color !== undefined && !search.headingsAbove
            y: header.height
            width: search.headingWidth
            height: results.height
            bottomLeftRadius: search.menuLooks.corner_radius
            color: ThemeValues.color(search.looks.heading_column_color ?? "#00000000")
        }
        Rectangle {
            visible: search.looks.divider_color !== undefined && !search.headingsAbove
            x: search.headingWidth
            y: header.height
            width: 1
            height: results.height
            color: ThemeValues.color(search.looks.divider_color ?? "#00000000")
        }

        Item {
            id: header
            width: parent.width
            height: search.looks.header_height ?? 32

            Fill {
                anchors.fill: parent
                fill: search.looks.header_background ?? ({ color: "#00000000" })
                themeDirectory: search.themeDirectory
            }
            Rectangle {
                visible: search.looks.header_line_color !== undefined
                         && (!search.centered || search.rows.length > 0)
                anchors.bottom: parent.bottom
                width: parent.width
                height: 1
                color: ThemeValues.color(search.looks.header_line_color ?? "#00000000")
            }
            // While files are still being looked for; not for a quick search.
            BusySign {
                visible: search.looks.busy_sign !== undefined && busySoon.passed && search.looking
                looks: search.looks.busy_sign ?? ({})
                x: looks.inset ?? 10
                anchors.verticalCenter: parent.verticalCenter
            }
            Timer {
                id: busySoon
                property bool passed: false
                interval: 150
                running: search.looking
                onRunningChanged: passed = running ? false : passed
                onTriggered: passed = true
            }
            // The label, with an optional shadow one row lower.
            SearchText {
                visible: search.looks.header_text_shadow_color !== undefined
                face: label.face
                width: label.width
                horizontalAlignment: Text.AlignRight
                y: label.y + 1
                text: label.text
                color: ThemeValues.color(search.looks.header_text_shadow_color ?? "#00000000")
            }
            SearchText {
                id: label
                face: search.theme.fonts.search_label ?? search.theme.fonts.menu
                width: Math.max(0, search.headingWidth - (search.looks.label_gap ?? 8))
                horizontalAlignment: Text.AlignRight
                anchors.verticalCenter: parent.verticalCenter
                text: search.headingsAbove ? "" : (search.wishes.label ?? "")
                color: ThemeValues.color(search.looks.header_text_color ?? "#ffffff")
            }

            Item {
                id: fieldBox
                x: search.headingWidth + (search.looks.field_inset ?? 10)
                width: parent.width - x - (search.looks.field_right ?? 8)
                height: search.looks.field_height ?? 22
                y: search.looks.field_top ?? Math.round((header.height - height) / 2)

                Fill {
                    anchors.fill: parent
                    fill: search.looks.field ?? ({ color: "#ffffff", radius: 4 })
                    themeDirectory: search.themeDirectory
                }
                // The magnifier at the field's start, if the theme sizes it.
                Image {
                    id: fieldIcon
                    readonly property color iconColor: ThemeValues.color(search.looks.heading_color ?? "#808080")
                    visible: search.looks.field_icon_size !== undefined
                    x: search.looks.field_icon_inset ?? 10
                    anchors.verticalCenter: parent.verticalCenter
                    width: search.looks.field_icon_size ?? 0
                    height: width
                    sourceSize: Qt.size(width * 2, height * 2)
                    source: {
                        if (!visible) {
                            return ""
                        }
                        const symbolic = themeIcons.find("edit-find-symbolic")
                        return symbolic !== "" ? symbolic : themeIcons.path("edit-find")
                    }
                    opacity: iconColor.a
                    layer.enabled: true
                    layer.effect: MultiEffect {
                        brightness: 1.0
                        colorization: 1.0
                        colorizationColor: Qt.rgba(fieldIcon.iconColor.r, fieldIcon.iconColor.g, fieldIcon.iconColor.b, 1)
                    }
                }
                SearchText {
                    visible: search.centered && field.text === ""
                    x: field.x
                    y: field.y
                    width: field.width
                    font.family: field.font.family
                    font.pixelSize: field.font.pixelSize
                    text: search.wishes.placeholder ?? search.wishes.label ?? ""
                    color: ThemeValues.color(search.looks.heading_color ?? "#808080")
                }
                TextInput {
                    id: field
                    x: search.looks.field_text_inset ?? 10
                    width: clearButton.x - x
                    // Centred unless the theme gives the baseline row.
                    y: search.looks.field_text_baseline_row !== undefined
                        ? Math.round(search.looks.field_text_baseline_row - baselineOffset)
                        : Math.round((fieldBox.height - height) / 2)
                    clip: true
                    color: ThemeValues.color(search.looks.field_text_color ?? "#000000")
                    readonly property var face: search.theme.fonts.search ?? search.theme.fonts.menu
                    font.family: face.family
                    font.pixelSize: search.looks.field_font_size ?? face.size
                    font.hintingPreference: Font.PreferNoHinting
                    renderType: Text.NativeRendering

                    Keys.onPressed: event => event.accepted = search.takeKey(event)
                }

                // Empties the field; shown while there is text.
                Rectangle {
                    id: clearButton
                    readonly property var buttonLooks: search.looks.clear_button ?? ({})
                    readonly property real crossLength: buttonLooks.cross_length ?? 7
                    visible: field.text !== ""
                    width: buttonLooks.size ?? 14
                    height: width
                    radius: width / 2
                    x: parent.width - width - (buttonLooks.right_inset ?? 4)
                    anchors.verticalCenter: parent.verticalCenter
                    color: ThemeValues.color(buttonLooks.color ?? "#b0b0b0")

                    Repeater {
                        model: [45, -45]
                        Rectangle {
                            required property int modelData
                            anchors.centerIn: parent
                            width: clearButton.crossLength
                            height: clearButton.buttonLooks.cross_thickness ?? 1.5
                            rotation: modelData
                            antialiasing: true
                            color: ThemeValues.color(clearButton.buttonLooks.cross_color ?? "#ffffff")
                        }
                    }
                    MouseArea {
                        anchors.fill: parent
                        onClicked: field.text = ""
                    }
                }
            }
        }

        // A new kind begins after a larger gap than a row of the same kind.
        Column {
            id: results
            y: header.height
            width: parent.width
            topPadding: search.rows.length > 0 ? search.paddingAbove : 0
            bottomPadding: search.rows.length > 0 ? search.paddingBelow : 0

            Repeater {
                model: search.rows

                Item {
                    id: row
                    required property int index
                    required property var modelData
                    readonly property bool isMarked: index === search.marked && !search.markHidden
                    readonly property real gapAbove: search.gapAbove(search.rows, index)
                    readonly property real ownHeight: modelData.isText ? search.textRowHeight : search.rowHeight
                    readonly property real headingAbove:
                        search.headingsAbove && modelData.heading !== "" ? search.headingRowHeight : 0
                    width: results.width
                    height: ownHeight + gapAbove + headingAbove

                    Rectangle {
                        visible: row.index > 0 && row.headingAbove > 0 && search.looks.header_line_color !== undefined
                        x: search.looks.icon_inset ?? 9
                        y: Math.floor(row.gapAbove / 2)
                        width: parent.width - 2 * x
                        height: 1
                        color: ThemeValues.color(search.looks.header_line_color ?? "#00000000")
                    }

                    SearchText {
                        visible: row.headingAbove > 0
                        face: search.theme.fonts.search_heading ?? search.theme.fonts.menu
                        x: search.looks.icon_inset ?? 9
                        y: row.gapAbove
                        height: row.headingAbove
                        verticalAlignment: Text.AlignVCenter
                        text: row.modelData.heading
                        color: ThemeValues.color(search.looks.heading_color ?? "#808080")
                    }

                    Item {
                        y: row.gapAbove + row.headingAbove
                        width: parent.width
                        height: row.ownHeight

                        Fill {
                            anchors.fill: parent
                            visible: row.isMarked
                            fill: search.markFill
                            themeDirectory: search.themeDirectory
                        }
                        SearchText {
                            visible: !search.headingsAbove
                            face: search.theme.fonts.search_heading ?? search.theme.fonts.menu
                            width: Math.max(0, search.headingWidth - (search.looks.heading_gap ?? 8))
                            horizontalAlignment: Text.AlignRight
                            anchors.verticalCenter: parent.verticalCenter
                            text: row.modelData.heading
                            color: row.isMarked ? search.markTextColor
                                : ThemeValues.color(search.looks.heading_color ?? "#808080")
                        }
                        Image {
                            visible: !row.modelData.isText
                            x: search.headingWidth + (search.looks.icon_inset ?? 9)
                            anchors.verticalCenter: parent.verticalCenter
                            width: search.iconSize
                            height: search.iconSize
                            sourceSize: Qt.size(search.iconSize, search.iconSize)
                            source: row.modelData.icon
                        }
                        SearchText {
                            x: search.headingWidth + (row.modelData.isText ? (search.looks.icon_inset ?? 9)
                                                                           : (search.looks.name_inset ?? 33))
                            width: parent.width - x - (search.looks.name_right ?? 10)
                            anchors.verticalCenter: parent.verticalCenter
                            text: row.modelData.name
                            color: row.isMarked ? search.markTextColor
                                : ThemeValues.color(search.menuLooks.text_color)
                        }
                        MouseArea {
                            anchors.fill: parent
                            hoverEnabled: true
                            onPositionChanged: search.mark(row.index)
                            onClicked: mouse => {
                                search.mark(row.index)
                                search.openMarked((mouse.modifiers & (Qt.ControlModifier | Qt.MetaModifier)) !== 0)
                            }
                        }
                    }
                }
            }
        }
    }
    }
}
