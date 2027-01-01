// The dock: application icons on a shelf at the bottom of the screen, or at its
// left or right side, with
// shadows, reflections, running lights and separators between groups, and a
// last group for minimised windows and the trash. Looks come from the theme's
// [dock] tables, contents and behaviour from the config's [dock] table.
// DockLayout.js counts along the dock and away from the screen's edge it stands
// on ("across"); across() and alongX/alongY turn that into QML's x and y.

import QtQuick
import QtCore
import Quickshell
import Quickshell.Wayland
import Quickshell.Io
import Shell.Native
import "ApplicationEntry.js" as ApplicationEntry
import "DockLayout.js" as DockLayout
import "SlabGeometry.js" as SlabGeometry
import "DroppedFiles.js" as DroppedFiles
import "NotificationPrograms.js" as NotificationPrograms
import "PanelWindows.js" as PanelWindows
import "StartProgram.js" as StartProgram
import "ThemeValues.js" as ThemeValues

PanelWindow {
    id: dock

    IconSource {
        id: themeIcons
        choices: dock.choices
    }

    required property var settings

    // The shell's root, which a tile can ask to `run(action)`.
    property var shell: null
    property var banners: null
    // While raised the dock is above everything, the application grid included.
    property bool raised: false
    // With window reflections the glass is a surface of its own in the
    // overlay layer, and the icons must stay above it there.
    //
    // Keep the dock on the overlay layer so it can reveal above fullscreen
    // windows on bottom-edge hover AND never calls set_layer() mid-switch
    // (reparenting between layers would pull it out of still-surfaces' holder
    // during desktop slides). exclusiveZone is unchanged so Wayfire's grid
    // never takes fullscreen windows out of full screen.
    readonly property bool inOverlay: true
    WlrLayershell.layer: WlrLayer.Overlay
    // Lets the compositor tell this surface from the shell's others.
    WlrLayershell.namespace: "darwinism-dock"

    readonly property bool fullscreenApplication: dockDesktops.currentHasFullscreen || ToplevelManager.toplevels.values.some(window =>
        window.fullscreen && window.activated && window.screens.some(screen => screen.name === dock.screen?.name))
    visible: keepShown.canShow
    KeepShown {
        id: keepShown
        target: dock
    }

    required property var choices
    property var confirmDialog: null
    property var sounds: null
    property var classic: null

    readonly property var bottomLooks: classic !== null && typeof classic.dockLooks === "function"
        ? classic.dockLooks(settings.theme.dock)
        : settings.theme.dock
    readonly property var looks: sideways ? DockLayout.sideLooks(bottomLooks) : bottomLooks
    readonly property var config: settings.config.dock

    // Where on the screen: "bottom", "left" or "right". A theme whose shelf is
    // a slab needs a shelf of its own for the sides ([dock.side]).
    readonly property bool fitsSides: bottomLooks.shelf.shape !== "slab" || bottomLooks.side?.shelf !== undefined
    readonly property string position: {
        const wanted = choices.value("dock", "position") ?? config.position ?? "bottom"
        return fitsSides && (wanted === "left" || wanted === "right") ? wanted : "bottom"
    }
    readonly property bool sideways: position !== "bottom"
    readonly property bool atRight: position === "right"
    // How much room there is along the dock.
    readonly property real length: sideways ? height : width
    readonly property string themeDirectory: settings.theme_directory
    readonly property var previewFrame: settings.theme.desktop?.icons?.preview_frame ?? null


    // Publish shelf geometry as its size, screen or visibility changes.
    readonly property bool windowReflections: !sideways && (choices.value("dock", "window_reflections") ?? false)
    readonly property string reflectedShelf: {
        if (!windowReflections)
            return ""
        return JSON.stringify({
            output: dock.screen?.name ?? "",
            x: Math.round(dock.shelfEdges.left),
            y: Math.round(dock.screen.height - dock.shelfHeight + dock.sunk * dock.hideDistance),
            width: dock.visible && dock.shelfIsSlab ? Math.round(dock.shelfEdges.right - dock.shelfEdges.left) : 0,
            height: dock.visible && dock.sunk < 1 ? Math.round(dock.shelfHeight) : 0,
            opacity: dock.choices.value("dock", "window_reflection_opacity") ?? 0.35,
            compression: dock.choices.value("dock", "window_reflection_compression") ?? 0.32,
            slant: dock.shelfIsSlab
                ? SlabGeometry.endSlant(dock.looks.shelf, dock.shelfEdges.right - dock.shelfEdges.left, dock.shelfHeight)
                : 0.6,
            // A whole number: the compositor reads it as one.
            face: Math.round((dock.looks.shelf.face_height ?? 3) + (dock.looks.shelf.line_height ?? 1))
        })
    }
    // Settle related bindings once per event-loop turn, including during continuous resizing.
    function sendReflectedShelf() {
        if (reflectionBridge.running) reflectionBridge.write(dock.reflectedShelf + "\n")
    }
    onReflectedShelfChanged: Qt.callLater(dock.sendReflectedShelf)
    Process {
        id: reflectionBridge
        command: ["darwinism-dock-geometry"]
        running: dock.windowReflections
        stdinEnabled: true
        onStarted: Qt.callLater(dock.sendReflectedShelf)
    }

    // --- What is in the dock ------------------------------------------------

    // The config's groups of desktop entry IDs, or the user's own once a program
    // has been kept or removed by hand. Running programs in no group join the first.
    // (An earlier version could save the placeholder of a drop; it is left out.)
    readonly property var keptGroups: (choices.value("dock", "groups") ?? []).map(
        group => group.filter(entry => entry !== "__pending_drop__"))

    // --- Dragging a tile ---------------------------------------------------------
    // Tiles can be dragged along the dock or out of it.

    // What is being dragged: { listedAs, iconSource, fromOutside }, or null.
    property var dragged: null
    // Where it would land, counted among all kept tiles along the dock.
    property int dragLanding: 0
    property bool draggedOut: false
    // Where it comes from draws it until it is over the dock.
    property bool sourceDrawsIcon: false
    readonly property bool drawnElsewhere: sourceDrawsIcon && draggedOut && (dragged?.fromOutside ?? false)
    property real dragScreenX: 0
    property real dragScreenY: 0

    // How far a tile must be pulled from the resting dock to leave it, in
    // thicknesses of the dock, and how long after the drag began it can.
    readonly property real removeDistance: config.remove_drag_distance ?? 1
    readonly property int removeAfterMs: config.remove_drag_ms ?? 0
    property double dragBegan: 0

    function entryText(entry) {
        return JSON.stringify(entry)
    }

    readonly property var shownGroups: {
        if (dragged === null) {
            return keptGroups
        }
        const wanted = entryText(dragged.listedAs)
        const groups = keptGroups.map(group => group.filter(entry => entryText(entry) !== wanted))
        if (draggedOut) {
            return groups
        }
        if (groups.length === 0) {
            groups.push([])
        }
        // A file goes among the files and folders, as on the original: into
        // the last group, which a dock of one group gets as a new one.
        if (dragged.dropped ?? false) {
            if (groups.length < 2) {
                groups.push([])
            }
            const before = groups.slice(0, -1).reduce((count, group) => count + group.length, 0)
            const last = groups[groups.length - 1]
            last.splice(Math.max(0, Math.min(dragLanding - before, last.length)), 0, dragged.listedAs)
            return groups
        }
        // At the seam between two groups the tile joins the earlier one.
        let left = dragLanding
        for (let number = 0; number < groups.length; number++) {
            const isLast = number === groups.length - 1
            if (left <= groups[number].length || isLast) {
                groups[number].splice(Math.min(left, groups[number].length), 0, dragged.listedAs)
                break
            }
            left -= groups[number].length
        }
        return groups
    }

    function dragTo(index, windowX, windowY) {
        if (dragged === null) {
            landing.stop()
            dragged = { listedAs: places[index].listedAs, iconSource: tiles.itemAt(index).iconSource,
                        fromOutside: false }
            dragBegan = Date.now()
        }
        followDrag(windowX, windowY)
    }

    // The application grid's own entry (darwinism-app-grid, written by the
    // session's configure-desktop) is kept as the dock's app grid tile, which
    // opens the grid in place: the desktop's own tile if its config has one,
    // the way to put it back once it was taken out.
    readonly property string appGridEntry: "darwinism-app-grid"
    function asShellTile(listedAs) {
        if (listedAs !== appGridEntry) {
            return listedAs
        }
        for (const group of config.groups ?? []) {
            for (const place of group) {
                if (typeof place === "object" && place.shell === "app_grid") {
                    return place
                }
            }
        }
        return { name: "App Grid", icon: "view-app-grid", shell: "app_grid" }
    }

    // Something dragged in from elsewhere, such as a program from the application grid.
    function dragFromOutside(listedAs, iconSource, screenX, screenY) {
        if (dragged === null) {
            dragged = { listedAs: asShellTile(listedAs), iconSource: iconSource, fromOutside: true }
        }
        followDrag(screenX - toScreenX(0), screenY - toScreenY(0))
    }

    // The dock's window spans the screen's width along its bottom edge, or its
    // height below the menu bar along a side.
    function toScreenX(windowX) {
        return atRight ? screen.width - width + windowX : windowX
    }
    function toScreenY(windowY) {
        return screen.height - height + windowY
    }
    // A point's place along the dock, and how far from the screen's edge it is.
    function along(windowX, windowY) {
        return sideways ? windowY : windowX
    }
    function awayFromEdge(windowX, windowY) {
        return position === "left" ? windowX : atRight ? width - windowX : height - windowY
    }

    function followDrag(windowX, windowY) {
        dragScreenX = toScreenX(windowX)
        dragScreenY = toScreenY(windowY)
        const pointer = along(windowX, windowY)

        draggedOut = awayFromEdge(windowX, windowY) > (1 + removeDistance) * restingHeight
            && (dragged.fromOutside || Date.now() - dragBegan >= removeAfterMs)

        // Count the other kept tiles whose middle is left of the pointer, as
        // they are shown: pushed apart by magnification. (Their resting
        // places put the gap, and the drop, tiles away from the pointer.)
        // The program that always runs keeps the first place if it has it.
        const wanted = entryText(dragged.listedAs)
        let before = 0
        for (let number = 0; number < places.length; number++) {
            const other = places[number]
            if (other.isSeparator || !other.kept || entryText(other.listedAs) === wanted) {
                continue
            }
            const resting = row.tiles[number]
            const shown = DockLayout.tileEdges(resting.left, resting.width, pushNow)
            if ((shown.left + shown.right) / 2 < pointer
                    || (before === 0 && tiles.itemAt(number).alwaysRunning)) {
                before += 1
            }
        }
        dragLanding = keptIndexAfterShown(before, wanted)
    }

    // Kept entries whose program is not installed have no tile, but stay in
    // keptGroups; the place after the `shownCount`-th shown tile, counted
    // there (without the dragged entry). Counting tiles alone put the drop a
    // tile to the left for every such entry before it.
    function keptIndexAfterShown(shownCount, wanted) {
        const shown = new Set(places.filter(place => place.kept && !place.isSeparator)
                                    .map(place => entryText(place.listedAs)))
        const kept = [].concat(...keptGroups).filter(entry => entryText(entry) !== wanted)
        if (shownCount === 0) {
            return 0
        }
        let seen = 0
        for (let index = 0; index < kept.length; index++) {
            if (shown.has(entryText(kept[index]))) {
                seen += 1
                if (seen === shownCount) {
                    return index + 1
                }
            }
        }
        return kept.length
    }

    function giveUpDrag() {
        dragged = null
        draggedOut = false
    }

    function endDrag() {
        if (dragged === null || dragged.listedAs === null || dragged.listedAs === undefined
                || dragged.listedAs === "__pending_drop__") {
            giveUpDrag()
            return
        }
        const landed = dragged
        const result = shownGroups
        const wasKept = keptGroups.some(group => group.some(
            entry => entryText(entry) === entryText(dragged.listedAs)))
        const out = draggedOut
        // Something from elsewhere let go away from the dock: nothing changes.
        if (out && dragged.fromOutside) {
            giveUpDrag()
            return
        }
        // Start the removal effect before the dragged icon goes, so that the
        // overlay's window is not taken away in between.
        if (out && wasKept) {
            dragOverlay.showRemoval(dragScreenX, dragScreenY)
            if (sounds !== null) {
                sounds.play("dock-item-remove")
            }
        }
        if (!out && !landed.fromOutside) {
            landing.begin(landed.listedAs, landed.iconSource)
        }
        dragged = null
        draggedOut = false
        // A tile that was there only because its program runs changes nothing.
        if (out && !wasKept) {
            return
        }
        choices.set("dock", "groups", result)
    }

    // A tile let go over the dock glides from there to its place.
    QtObject {
        id: landing
        property string entry: ""
        property string iconSource: ""
        property real fromX: 0
        property real fromY: 0
        // 0 where it was let go, 1 in its place.
        property real share: 1
        readonly property bool running: entry !== ""
        readonly property var tile: {
            if (!running) {
                return null
            }
            const place = dock.places.find(place => dock.entryText(place.listedAs ?? null) === entry)
            return place !== undefined ? dock.tileOf(place.key) : null
        }
        readonly property real x: tile === null ? fromX
            : fromX + (dock.toScreenX(tile.x + tile.width / 2) - fromX) * share
        readonly property real y: tile === null ? fromY
            : fromY + (dock.toScreenY(tile.y + tile.height / 2) - fromY) * share
        function begin(listedAs, icon) {
            fromX = dock.dragScreenX
            fromY = dock.dragScreenY
            iconSource = icon
            share = 0
            entry = dock.entryText(listedAs)
            glide.restart()
        }
        function stop() {
            glide.stop()
            entry = ""
        }
    }
    NumberAnimation {
        id: glide
        target: landing
        property: "share"
        from: 0
        to: 1
        duration: dock.looks.tile_slide_ms
        easing.type: Easing.InOutSine
        onFinished: landing.stop()
    }

    DockDrag {
        id: dragOverlay
        screen: dock.screen
        looks: dock.looks
        themeDirectory: dock.themeDirectory
        iconSource: dock.dragged?.iconSource ?? landing.iconSource
        showsIcon: (dock.dragged !== null && !dock.drawnElsewhere) || landing.running
        iconOpacity: {
            const held = dock.looks.dragged_opacity ?? 1
            return dock.dragged !== null ? held : held + (1 - held) * landing.share
        }
        iconSize: dock.tileSize - 2 * dock.tileMargin
        wouldRemove: dock.draggedOut && !(dock.dragged?.fromOutside ?? true)
        pointX: dock.dragged !== null ? dock.dragScreenX : landing.x
        pointY: dock.dragged !== null ? dock.dragScreenY : landing.y
    }

    // The installed programs, once their list has come to rest. When entries
    // change on disk they leave it and come back one by one, and each step
    // would make the row anew: the dock stood still, and the tiles of those
    // programs went and grew in again.
    property var installedEntries: []
    function readInstalledEntries() {
        installedEntries = [...DesktopEntries.applications.values]
    }
    Timer {
        id: entriesRest
        interval: 100
        onTriggered: dock.readInstalledEntries()
    }
    Connections {
        target: DesktopEntries.applications
        function onValuesChanged() {
            entriesRest.restart()
        }
    }

    readonly property var places: {
        // An entry taken off the disk is null until the list is read again.
        const installed = installedEntries.filter(entry => entry !== null)
        const entries = {
            applications: { values: installed },
            heuristicLookup: appId => DesktopEntries.heuristicLookup(appId)
        }

        // `kept` tells a place kept in the dock from one there only while its
        // program runs; `listedAs` is how the groups name it.
        const groups = []
        const listed = []
        for (const ids of shownGroups) {
            const group = []
            for (const id of ids) {
                if (id === null || id === undefined) {
                    continue
                }
                // A table instead of an ID is a custom tile of the config's making.
                if (typeof id !== "string") {
                    group.push({ isSeparator: false, entry: null, window: null, isTrash: false,
                                 custom: id, kept: true, listedAs: id })
                    continue
                }
                const entry = installed.find(candidate => candidate.id === id)
                if (entry !== undefined) {
                    group.push({ isSeparator: false, entry: entry, window: null, isTrash: false,
                                 kept: true, listedAs: id })
                    listed.push(entry)
                }
            }
            groups.push(group)
        }
        if (groups.length === 0) {
            groups.push([])
        }

        // A running program without a desktop entry still gets a tile, by its
        // windows' app ID; it cannot be kept, having nothing to start again.
        // A panel of a faceless process ([window] panel_app_ids) gets none, as
        // on OS X, where the classic About This Mac panel has no Dock icon.
        const listedAppIds = []
        for (const window of ToplevelManager.toplevels.values) {
            if (PanelWindows.isPanel(settings.config, window.appId)) {
                continue
            }
            const entry = ApplicationEntry.of(entries, window.appId)
            if (entry !== null && !listed.includes(entry)) {
                groups[0].push({ isSeparator: false, entry: entry, window: null, isTrash: false,
                                 kept: false, listedAs: entry.id })
                listed.push(entry)
            } else if (entry === null && window.appId !== "" && !listedAppIds.includes(window.appId)) {
                groups[0].push({ isSeparator: false, entry: null, window: null, isTrash: false,
                                 kept: false, appId: window.appId })
                listedAppIds.push(window.appId)
            }
        }
        for (const id of Object.keys(launchingEntries)) {
            const entry = installed.find(candidate => candidate.id === id)
            if (entry !== undefined && !listed.includes(entry)) {
                groups[0].push({ isSeparator: false, entry: entry, window: null, isTrash: false,
                                 kept: false, listedAs: entry.id })
                listed.push(entry)
            }
        }

        // last_group_at_end: the config's last group stands with the minimised
        // windows and the trash.
        const endGroup = (config.last_group_at_end ?? false) && groups.length > 1 ? groups.pop() : []

        const result = []
        for (const group of groups) {
            if (group.length === 0) {
                continue
            }
            if (result.length > 0) {
                result.push({ isSeparator: true, entry: null, window: null, isTrash: false })
            }
            for (const place of group) {
                result.push(place)
            }
        }

        const lastGroup = endGroup
        // When minimize_into_app_icon is off, minimised windows get their own
        // tile next to the trash (the original behaviour). When it is on (the
        // default, matching macOS Mavericks), they fold into the application's
        // existing icon instead, so no extra tile is added here.
        if (!minimizeIntoAppIcon) {
            for (const window of minimizedWindows) {
                lastGroup.push({
                    isSeparator: false,
                    entry: ApplicationEntry.of(entries, window.appId),
                    window: window,
                    isTrash: false
                })
            }
        }
        if (showsTrash) {
            lastGroup.push({ isSeparator: false, entry: null, window: null, isTrash: true })
        }
        if (lastGroup.length > 0 && result.length > 0) {
            result.push({ isSeparator: true, entry: null, window: null, isTrash: false })
        }
        // Each place gets a stable key, so that the model keeps a place's tile
        // when the row changes and only a really new place gets a new tile.
        const all = result.concat(lastGroup)
        let separatorCount = 0
        for (const place of all) {
            if (place.isSeparator) {
                place.key = "separator " + separatorCount
                separatorCount += 1
            } else if (place.isTrash) {
                place.key = "trash"
            } else if (place.window !== null) {
                place.key = "window " + place.window.appId + " " + place.window.title
                    + " " + sameNamedBefore(place.window)
            } else if ((place.custom ?? null) !== null) {
                place.key = "custom " + JSON.stringify(place.custom)
            } else if ((place.appId ?? "") !== "") {
                place.key = "program " + place.appId
            } else {
                place.key = "entry " + place.entry.id
            }
        }
        return all
    }

    readonly property int endGroupSize:
        (config.last_group_at_end ?? false) && keptGroups.length > 1
            ? keptGroups[keptGroups.length - 1].length : 0

    // Minimised windows in the order they were minimised, so that a new one
    // comes last, before the trash, where the minimise effect takes it. Those
    // already minimised when the shell starts keep the window list's order.
    readonly property var minimizedWindows: {
        const now = ToplevelManager.toplevels.values.filter(
            window => window.minimized && !hiddenWindows.includes(window))
        return minimizeOrder.filter(window => now.includes(window))
            .concat(now.filter(window => !minimizeOrder.includes(window)))
    }
    // The order so far. Changed in place, so that it does not compute the row
    // again: the windows' own changes already do.
    readonly property var minimizeOrder: []
    function keepMinimizeOrder() {
        minimizeOrder.splice(0, minimizeOrder.length, ...minimizedWindows)
    }
    onMinimizedWindowsChanged: keepMinimizeOrder()
    Component.onCompleted: {
        readInstalledEntries()
        keepMinimizeOrder()
        StartProgram.onStarted(launchListener)
    }

    LauncherBadges {
        id: launcherBadges
    }

    // The menus of programs that are not running, by desktop entry:
    // [{ label, command }] each, as the commands in [dock.closed_menus]
    // print them. Asked again when the user changes a setting.
    property var closedMenus: ({})
    Instantiator {
        model: Object.keys(dock.config.closed_menus ?? {})
        Process {
            id: closedMenu
            required property string modelData
            command: dock.config.closed_menus[modelData]
            running: true
            stdout: StdioCollector {
                onStreamFinished: {
                    try {
                        dock.closedMenus = Object.assign({}, dock.closedMenus, { [closedMenu.modelData]: JSON.parse(text) })
                    } catch (problem) {
                        console.warn(`dock: ${closedMenu.command.join(" ")} printed no menu: ${problem}`)
                    }
                }
            }
            readonly property var hidden: dock.choices.value("settings", "hidden_panes")
            onHiddenChanged: running = true
        }
    }

    // The number on a program's icon (DockBadge): the one it sent, or how many
    // of its notifications wait. [dock] badges turns them off.
    function badgeCountFor(entry, appId) {
        launcherBadges.revision
        if (!(choices.value("dock", "badges") ?? true)) {
            return 0
        }
        const entryId = entry?.id ?? ""
        if (banners !== null && !banners.wishesOf(NotificationPrograms.plainId(entryId !== "" ? entryId : appId)).badge) {
            return 0
        }
        const launcher = launcherBadges.countFor(entryId, appId)
        if (launcher >= 0) {
            return launcher
        }
        if (banners === null) {
            return 0
        }
        const norm = s => (s ?? "").toLowerCase().replace(/\.desktop$/, "")
        const targetId = norm(entryId)
        const targetApp = norm(appId)
        const targetName = norm(entry?.name)
        let count = 0
        for (const n of banners.kept) {
            const d = norm(n.desktopEntry)
            const a = norm(n.appName)
            if ((targetId !== "" && (d === targetId || a === targetId))
                || (targetApp !== "" && (d === targetApp || a === targetApp))
                || (targetName !== "" && (d === targetName || a === targetName))) {
                count++
            }
        }
        return count
    }

    // --- Hidden programs -----------------------------------------------------------
    // Wayland knows no hidden programs, so hiding one minimises its windows;
    // the dock remembers them, gives them no tiles of their own, and brings
    // them all back at once.

    property var hiddenWindows: []
    // Those still minimised; one brought back some other way is not hidden.
    function forgetShown() {
        const still = hiddenWindows.filter(window =>
            window !== null && ToplevelManager.toplevels.values.includes(window) && window.minimized)
        if (still.length !== hiddenWindows.length) {
            hiddenWindows = still
        }
    }
    readonly property int hiddenStillMinimized: hiddenWindows.filter(window => window?.minimized ?? false).length
    onHiddenStillMinimizedChanged: {
        if (!hideSettles.running) {
            Qt.callLater(dock.forgetShown)
        }
    }
    // The compositor needs a moment to minimise them.
    Timer {
        id: hideSettles
        interval: 1000
        onTriggered: dock.forgetShown()
    }

    function sameProgram(one, other) {
        const entry = ApplicationEntry.of(DesktopEntries, one.appId)
        return one.appId === other.appId
            || (entry !== null && entry === ApplicationEntry.of(DesktopEntries, other.appId))
    }

    function hideWindows(windows) {
        const inView = windows.filter(window => !window.minimized && !PanelWindows.isPanel(settings.config, window.appId))
        if (inView.length === 0) {
            return
        }
        hideSettles.restart()
        hiddenWindows = hiddenWindows.concat(inView)
        // They go into their program's icon: told before they are minimised.
        tellWindowPlaces()
        for (const window of inView) {
            window.minimized = true
        }
    }
    function hidePrograms(tile, which) {
        const all = ToplevelManager.toplevels.values
        if (which === "self") {
            hideWindows(tile.windows)
        } else if (which === "others") {
            hideWindows(all.filter(window => !tile.windows.includes(window)))
        } else if (lastFront !== null && all.includes(lastFront)) {
            hideWindows(all.filter(window => sameProgram(window, lastFront)))
        }
    }
    function showProgram(tile) {
        for (const window of tile.windows.filter(window => hiddenWindows.includes(window))) {
            bringBack(window)
        }
    }
    // The window in front, kept while the dock's press takes the focus from it.
    property var lastFront: ToplevelManager.activeToplevel
    Connections {
        target: ToplevelManager
        function onActiveToplevelChanged() {
            if (ToplevelManager.activeToplevel !== null) {
                dock.lastFront = ToplevelManager.activeToplevel
            }
        }
    }

    // The modifier keys held as the last press on a tile began.
    property int pressModifiers: 0
    HeldKeys {
        id: pressKeys
        onTold: modifiers => {
            dock.pressModifiers = modifiers
            dock.keysKnown()
        }
    }
    // What waits for the answer: a quick click can come before it.
    property bool askingKeys: false
    property var waitingForKeys: null
    function askKeys() {
        pressModifiers = 0
        waitingForKeys = null
        askingKeys = true
        noAnswer.restart()
        pressKeys.tell()
    }
    function whenKeysKnown(action) {
        if (askingKeys) {
            waitingForKeys = action
        } else {
            action()
        }
    }
    function keysKnown() {
        noAnswer.stop()
        askingKeys = false
        const action = waitingForKeys
        waitingForKeys = null
        action?.()
    }
    Timer {
        id: noAnswer
        interval: 100
        onTriggered: dock.keysKnown()
    }

    // --- Files of what is in the dock, and programs opened at login --------------------

    // The file a place stands for, or "": a program's desktop entry, a
    // folder, a kept file.
    function fileOf(place) {
        if (place.entry !== null && place.window === null) {
            return folders.programDesktopFile(place.entry.id)
        }
        const custom = place.custom
        if (custom?.folder !== undefined) {
            return folders.expandedPath(custom.folder)
        }
        const last = custom?.command?.[custom.command.length - 1] ?? ""
        return last.startsWith("/") ? last : ""
    }
    function reveal(place) {
        const file = fileOf(place)
        if (file !== "" && config.reveal_command !== undefined) {
            Quickshell.execDetached(config.reveal_command.concat([file]))
        }
    }

    FileView {
        id: loginEntry
        blockLoading: true
        printErrors: false
    }
    // Whether the program's autostart entry, the first found, is switched on.
    function opensAtLogin(id) {
        const own = Quickshell.env("XDG_CONFIG_HOME") || Quickshell.env("HOME") + "/.config"
        const system = (Quickshell.env("XDG_CONFIG_DIRS") || "/etc/xdg").split(":")
        for (const folder of [own].concat(system)) {
            const path = folder + "/autostart/" + id + ".desktop"
            if (fileKinds.momentOf(path, "modified") > 0) {
                if (loginEntry.path === path) {
                    loginEntry.reload()
                } else {
                    loginEntry.path = path
                }
                return !/^Hidden\s*=\s*true\s*$/m.test(loginEntry.text())
            }
        }
        return false
    }
    function menuState(place) {
        const front = ToplevelManager.toplevels.values.filter(window => !window.minimized)
        const file = fileOf(place)
        return {
            opensAtLogin: place.entry !== null && file !== "" && config.login_command !== undefined
                ? opensAtLogin(place.entry.id) : undefined,
            canReveal: file !== "" && config.reveal_command !== undefined,
            canHide: !tiles.itemAt(places.indexOf(place)).alwaysRunning
                || front.some(window => !tiles.itemAt(places.indexOf(place)).windows.includes(window)),
            offersRelaunch: pressModifiers !== 0,
            closedMenu: closedMenus[place.entry?.id ?? ""],
            // The oldest first, so that the newest is nearest the dock.
            recents: place.window === null && !tiles.itemAt(places.indexOf(place)).alwaysRunning
                ? recentsOf(place).reverse() : [],
            hung: isHung(tiles.itemAt(places.indexOf(place))),
            desktops: dockDesktops.count,
            desktop: dockDesktops.current,
            firstDesktop: (choices.value("desktops", "dashboard") ?? settings.config.desktops?.dashboard ?? true) ? 1 : 0,
            displays: displayDesktops.instances.map(each => ({ name: each.screenName, desktop: each.current })),
            assigned: assignmentOf(tiles.itemAt(places.indexOf(place))),
        }
    }

    RunningApps {
        id: runningApps
    }

    // Programs that do not respond are looked for while the pointer is over
    // the dock. A menu that is open when one is found shows it at once.
    ProgramRules {
        id: programRules
        watching: pointer.hovered || dock.menuIndex >= 0
        assigned: dock.choices.value("dock", "assigned") ?? ({})
        onHungChanged: {
            if (dock.menuIndex >= 0) {
                dock.refreshMenu()
            }
        }
    }
    function isHung(tile) {
        return (tile?.windows ?? []).some(window => programRules.hung.includes(window.appId))
    }
    // What the program's windows call it; before it has any, what its desktop
    // entry says they will.
    function windowNamesOf(tile) {
        if (tile.windows.length > 0) {
            return [...new Set(tile.windows.map(window => window.appId))]
        }
        return [tile.entry?.startupClass || tile.entry?.id].filter(name => name)
    }
    function assignmentOf(tile) {
        const name = windowNamesOf(tile).find(name => programRules.assigned[name] !== undefined)
        return name === undefined ? undefined : programRules.assigned[name]
    }

    // The documents a program has used, newest first.
    RecentItems {
        id: recentItems
    }
    function recentsOf(place) {
        const command = place.entry?.command?.[0] ?? ""
        return recentItems.documentsOf([place.entry?.id ?? "", place.entry?.name ?? "",
                                        command.slice(command.lastIndexOf("/") + 1), place.appId ?? ""])
    }
    // The window overview with the program's windows and what it had open lately.
    function showWindowsAndRecents(place, tile) {
        const documents = tile.alwaysRunning || place.entry === null ? [] : recentsOf(place)
        shell?.showWindowsOf(tile.windows.map(window => window.appId), documents.map(document => ({
            name: document.name,
            icon: menus.icons === null ? "" : menus.icons.forFolderEntry(document),
            command: (config.open_with_command ?? []).concat(
                [folders.programDesktopFile(place.entry.id), document.path])
        })))
    }
    // Every window of the program, now and later; undefined gives them free.
    function assign(tile, desktop) {
        const assigned = Object.assign({}, choices.value("dock", "assigned") ?? ({}))
        for (const name of windowNamesOf(tile)) {
            if (desktop === undefined) {
                delete assigned[name]
            } else {
                assigned[name] = desktop
            }
        }
        choices.set("dock", "assigned", assigned)
    }
    // Started again once the old one is gone.
    Timer {
        id: relaunch
        property var entry: null
        interval: 500
        onTriggered: StartProgram.start(Quickshell, entry, null)
    }
    // Ends a program at once, without asking its windows.
    function forceQuit(tile) {
        const ids = tile.windows.map(window => window.appId)
        for (const app of runningApps.apps) {
            if (ids.includes(app.appId)) {
                runningApps.forceQuit(app.pids)
            }
        }
    }

    // --- Minimised windows' pictures ---------------------------------------------
    // With dock.minimized.shows = "picture", a minimised window's tile shows a
    // small picture of the window, with its icon in the corner.

    readonly property var minimizedLooks: looks.minimized ?? ({})
    readonly property bool showsWindowPictures: (minimizedLooks.shows ?? "icon") === "picture"

    WindowPictures {
        id: windowPictures
        folder: Quickshell.env("XDG_RUNTIME_DIR") + "/darwinism/window-pictures"
        // Large enough for the largest icon in device pixels.
        side: Math.round(dock.largestIconSize * (dock.screen?.devicePixelRatio ?? 1))
        badgeShare: dock.minimizedLooks.badge_share ?? 0
        // Taken once the minimise effect is over.
        delayMs: dock.settings.theme.animation?.minimize?.duration_ms ?? 0
    }

    // Tells apart windows with the same application and title.
    function sameNamedBefore(window) {
        const sameNamed = ToplevelManager.toplevels.values.filter(
            other => other.appId === window.appId && other.title === window.title)
        return Math.max(0, sameNamed.indexOf(window))
    }

    function windowPicture(window, entry) {
        // Read so that bindings follow the pictures.
        windowPictures.revision
        return windowPictures.tileFor(window.appId, window.title, sameNamedBefore(window),
                                      themeIcons.nameFor(entry))
    }
    // Brings a minimised window back. The native module switches to its
    // desktop first if needed and restores it when the slide is over.
    // Its desktop slides in, unless it is to come to the one shown.
    function bringBack(window, here) {
        const slideMs = ((settings.theme.animation ?? ({})).desktop_switch ?? ({})).duration_ms ?? 0
        // false: the compositor does not know the window.
        const taken = windowPictures.bringBack(window.appId, window.title, sameNamedBefore(window), slideMs, here ?? false)
        if (!taken) {
            window.minimized = false
            window.activate()
        }
    }

    function windowPictureComing(window) {
        windowPictures.revision
        return windowPictures.isComing(window.appId, window.title, sameNamedBefore(window))
    }

    // The theme's own picture for an icon name (dock.icons), else the icon
    // theme's, else the icon named `fallback` if one is given.
    function iconPicture(name, fallback) {
        const own = (looks.icons ?? ({}))[name]
        if (own !== undefined) {
            return "file://" + themeDirectory + "/" + own
        }
        return themeIcons.path(name, fallback)
    }

    // --- Things dropped onto the dock ----------------------------------------------
    // Dropped folders and files are kept in the dock's last group, beside the trash.

    FileKind {
        id: fileKinds
    }

    // The folders the dock's own menu (on the divider) offers to add: the
    // folder of all programs, then the home folder and its usual folders,
    // where the user's folder settings (user-dirs) put them and named as
    // they are there. Each with whether the dock already keeps it.
    readonly property var addableFolders: {
        const kept = [].concat(...keptGroups)
        const choices = [{ label: words.programs_folder ?? "Programs",
                           place: { name: words.programs_folder ?? "Programs", icon: "folder-applications",
                                    programs: true, view: "grid" } }]
        const home = Quickshell.env("HOME")
        const usual = [
            [StandardPaths.HomeLocation, "user-home"],
            [StandardPaths.DesktopLocation, "user-desktop"],
            [StandardPaths.DocumentsLocation, "folder-documents"],
            [StandardPaths.DownloadLocation, "folder-download"],
            [StandardPaths.PicturesLocation, "folder-pictures"],
            [StandardPaths.MusicLocation, "folder-music"],
        ]
        for (const [location, icon] of usual) {
            const path = decodeURIComponent(StandardPaths.writableLocation(location).toString().replace("file://", ""))
            // Left out: a folder that is not there, and one the user-dirs
            // leave at the home folder (not one of its own).
            if (path === "" || !fileKinds.isFolder(path)
                || (location !== StandardPaths.HomeLocation && path === home)) {
                continue
            }
            const place = droppedEntry(path)
            place.icon = icon
            if (location === StandardPaths.HomeLocation) {
                place.name = words.home_folder ?? "Home"
                place.folder = "~"
            }
            choices.push({ label: place.name, place: place })
        }
        for (const choice of choices) {
            choice.kept = kept.some(entry => typeof entry === "object"
                && (choice.place.programs ? folders.isProgramFolder(entry)
                                          : entry.folder !== undefined && entry.folder === choice.place.folder))
        }
        return choices
    }

    // Puts a folder among the folders, beside the trash: into the last group,
    // which a dock of one group gets as a new one.
    function addFolder(place) {
        const groups = keptGroups.map(group => group.slice())
        if (groups.length < 2) {
            groups.push([])
        }
        groups[groups.length - 1].push(place)
        choices.set("dock", "groups", groups)
    }

    function droppedEntry(path) {
        const trimmed = path.endsWith("/") ? path.slice(0, -1) : path
        const name = trimmed.substring(trimmed.lastIndexOf("/") + 1)
        // Home paths are written with "~", as the config writes them.
        const home = Quickshell.env("HOME")
        const written = trimmed.startsWith(home + "/") ? "~" + trimmed.substring(home.length) : trimmed

        // A directory of desktop entries becomes the folder of all programs,
        // as the original's Applications folder does when dragged in.
        if (folders.isProgramDirectory(trimmed)) {
            return { name: words.programs_folder ?? "Programs", icon: "folder-applications",
                     programs: true, view: "grid" }
        }
        if (fileKinds.isFolder(trimmed)) {
            return { name: name, icon: "folder", folder: written,
                     view: config.new_folder_view ?? "grid", order: "name" }
        }
        const icons = fileKinds.iconsFor(trimmed)
        const icon = themeIcons.find(icons.icon) !== "" ? icons.icon : icons.genericIcon
        return { name: name, icon: icon,
                 command: (config.open_command ?? ["gio", "open"]).concat([trimmed]) }
    }

    // Empties the trash with [dock] trash_empty, asking first unless the user
    // turned that off (dock.confirm_empty_trash).
    function emptyTrash(withoutAsking) {
        if (config.trash_empty === undefined || trashIsEmpty) {
            return
        }
        const asksFirst = choices.value("dock", "confirm_empty_trash") ?? true
        if (confirmDialog !== null && asksFirst && !(withoutAsking ?? false)) {
            confirmDialog.run(config.trash_empty)
        } else {
            Quickshell.execDetached(config.trash_empty.command)
        }
    }

    // The same for overwriting what is in it first (trash_empty_securely).
    function emptyTrashSecurely() {
        if (config.trash_empty_securely === undefined || trashIsEmpty) {
            return
        }
        if (confirmDialog !== null) {
            confirmDialog.run(config.trash_empty_securely)
        }
    }

    // Keeps files and folders in the last group, skipping those already there.
    // Other programs ask for this through shell.qml ("dock").
    function keepPaths(paths) {
        const groups = keptGroups.map(group => group.slice())
        if (groups.length < 2) {
            groups.push([])
        }
        const lastGroup = groups[groups.length - 1]

        let added = false
        for (const path of paths) {
            const entry = droppedEntry(path)
            if (!lastGroup.some(kept => entryText(kept) === entryText(entry))) {
                lastGroup.push(entry)
                added = true
            }
        }
        if (added) {
            choices.set("dock", "groups", groups)
        }
    }

    // One path another program asks to keep: a program's desktop entry among
    // the programs, anything else beside the trash.
    function keepPath(path) {
        const id = path.endsWith(".desktop") ? path.slice(path.lastIndexOf("/") + 1, -".desktop".length) : ""
        if (id !== "" && folders.programDesktopFile(id) === path) {
            if (!keeps(id)) {
                setKept(id, true)
            }
        } else if (path.startsWith("/")) {
            keepPaths([path])
        }
    }

    // Files held over the trash: its name shows, as under the pointer.
    property bool dropOverTrash: false

    DropArea {
        anchors.fill: parent
        // No `keys`: with them a drag from another program is never let in.

        // While files are held over the dock, part the tiles if dropped onto the
        // dock body (outside the trash). Never call DroppedFiles.paths() here:
        // reading drag data on every move over Wayland can freeze the source app.
        function follow(drag, onEnter) {
            if (!DroppedFiles.canDrop(drag)) {
                if (onEnter) {
                    drag.accepted = false
                }
                return
            }
            const pointer = dock.along(drag.x, drag.y)
            dock.dropOverTrash = dock.overTrash(pointer)
            dock.dropIndex = dock.takerAt(pointer)
            springs.hold(dock.springingAt(pointer), drag.x, drag.y)
            if (dock.dropIndex >= 0) {
                if (dock.dragged?.dropped ?? false) {
                    dock.giveUpDrag()
                }
                return
            }
            if (dock.dragged === null) {
                dock.dragged = { listedAs: "__pending_drop__", iconSource: "", fromOutside: true,
                                 dropped: true }
            }
            if (dock.dragged.dropped ?? false) {
                dock.followDrag(drag.x, drag.y)
            }
        }

        onEntered: drag => follow(drag, true)
        onPositionChanged: drag => follow(drag, false)
        onExited: {
            dock.dropOverTrash = false
            dock.dropIndex = -1
            springs.stop()
            if (dock.dragged?.dropped ?? false) {
                dock.giveUpDrag()
            }
        }
        onDropped: drop => {
            dock.dropOverTrash = false
            springs.stop()
            const pointer = dock.along(drop.x, drop.y)
            const taker = dock.takerAt(pointer)
            dock.dropIndex = -1
            const paths = DroppedFiles.paths(drop)
            if (paths.length === 0) {
                if (dock.dragged?.dropped ?? false) {
                    dock.giveUpDrag()
                }
                drop.accepted = false
                return
            }
            // Onto the trash, files go there; onto a filesystem stack, move into it;
            // anywhere else they are kept in the dock.
            const targetFolder = dock.folderAt(pointer)
            if (dock.overTrash(pointer)) {
                dock.trashDropped(paths)
                drop.accept(Qt.MoveAction)
            } else if (taker >= 0 && targetFolder === null) {
                // Onto a program: opened with it, as on the original.
                Quickshell.execDetached((dock.config.open_with_command ?? []).concat(
                    [folders.programDesktopFile(dock.places[taker].entry.id)], paths))
                drop.accept(Qt.CopyAction)
            } else if (targetFolder !== null) {
                if (dock.dragged?.dropped ?? false) {
                    dock.giveUpDrag()
                }
                dock.moveIntoFolder(targetFolder.path, paths)
                drop.accept(Qt.MoveAction)
            } else if ((dock.dragged?.dropped ?? false) && !dock.draggedOut && paths.length === 1) {
                // A new object: changing a member of the old one tells no binding.
                dock.dragged = Object.assign({}, dock.dragged, { listedAs: dock.droppedEntry(paths[0]) })
                dock.endDrag()
                drop.accept(Qt.LinkAction)
            } else {
                // Let go above the gap: kept at the end, as before.
                if (dock.dragged?.dropped ?? false) {
                    dock.giveUpDrag()
                }
                dock.keepPaths(paths)
                drop.accept(Qt.LinkAction)
            }
        }
    }

    // The place under a drag that takes what is dropped on it itself: the
    // trash, a folder, or a program files can be opened with. -1 for none.
    property int dropIndex: -1
    function holdsPoint(tile, pointer) {
        const start = sideways ? tile.y : tile.x
        return pointer >= start && pointer <= start + tile.width
    }
    function takerAt(pointer) {
        return places.findIndex((place, index) => {
            const opens = place.entry !== null && place.window === null && config.open_with_command !== undefined
            const holds = place.custom?.folder !== undefined && !folders.isProgramFolder(place.custom)
            const tile = place.isTrash || opens || holds ? tileAt(index) : null
            if (tile === null) {
                return false
            }
            return holdsPoint(tile, pointer)
        })
    }

    // --- Tiles that spring open ----------------------------------------------------
    // Files held still over a tile open it, so that they can go on into what
    // shows: [dock] spring_ms, 0 for never. The tile blinks first.

    // The place under held files that can spring, -1 for none.
    function springingAt(pointer) {
        return places.findIndex((place, index) => {
            if (place.isSeparator) {
                return false
            }
            const tile = tileAt(index)
            const opens = place.isTrash || place.window !== null || (tile?.running ?? false)
                || (place.custom?.folder !== undefined && !folders.isProgramFolder(place.custom))
            return opens && holdsPoint(tile, pointer)
        })
    }
    function spring(index) {
        const place = places[index]
        const tile = tileAt(index)
        if (place === undefined || tile === null) {
            return
        }
        if (place.custom?.folder !== undefined) {
            folders.openWhole(place.custom)
        } else if (tile.running && shell !== null) {
            showWindowsAndRecents(place, tile)
        } else {
            tile.activate()
        }
    }
    QtObject {
        id: springs
        property int index: -1
        property real heldX: 0
        property real heldY: 0
        readonly property int delay: dock.config.spring_ms ?? 0
        // Moving more than this starts the wait again.
        readonly property int stillWithin: 5
        // Selected and not in turns, before it opens.
        property int blinksLeft: 0
        readonly property bool dark: blinksLeft % 2 === 1

        function hold(place, x, y) {
            if (place !== index) {
                stop()
                index = place
            } else if (Math.hypot(x - heldX, y - heldY) <= stillWithin) {
                return
            }
            heldX = x
            heldY = y
            if (index >= 0 && delay > 0 && blinksLeft === 0) {
                springWait.restart()
            }
        }
        function stop() {
            springWait.stop()
            springBlink.stop()
            blinksLeft = 0
            index = -1
        }
    }
    Timer {
        id: springWait
        interval: springs.delay
        onTriggered: {
            springs.blinksLeft = 4
            springBlink.restart()
        }
    }
    Timer {
        id: springBlink
        interval: 84
        repeat: true
        onTriggered: {
            springs.blinksLeft -= 1
            if (springs.blinksLeft === 0) {
                stop()
                dock.spring(springs.index)
            }
        }
    }

    function overTrash(pointer) {
        const index = places.findIndex(place => place.isTrash)
        const tile = index >= 0 ? tileAt(index) : null
        if (tile === null) {
            return false
        }
        return holdsPoint(tile, pointer)
    }

    function folderAt(pointer) {
        for (let i = 0; i < places.length; i++) {
            const custom = places[i].custom
            if (custom?.folder === undefined || folders.isProgramFolder(custom)) {
                continue
            }
            const tile = tileAt(i)
            if (tile === null) {
                continue
            }
            if (holdsPoint(tile, pointer)) {
                return { index: i, path: folders.expandedPath(custom.folder) }
            }
        }
        return null
    }

    function moveIntoFolder(targetDir, paths) {
        const clean = paths.filter(p => p !== targetDir)
        if (targetDir === "" || clean.length === 0) {
            return
        }
        const cmd = config.desktop_icons?.move_in_command
            ?? settings.config.desktop_icons?.move_in_command
            ?? ["darwinism-file-action", "move-into"]
        Quickshell.execDetached(cmd.concat([targetDir]).concat(clean))
    }

    // Moves dropped files to the trash with [dock] trash_drop_command, which
    // gets the paths appended; does nothing without it.
    function trashDropped(paths) {
        const command = config.trash_drop_command ?? []
        if (command.length > 0 && paths.length > 0) {
            sounds?.play("dock-item-trash")
            Quickshell.execDetached(command.concat(paths))
        }
    }

    // --- The trash ----------------------------------------------------------------
    readonly property bool showsTrash: config.trash ?? false
    // [dock] minimize_into_app_icon: minimised windows disappear into their
    // application's icon instead of becoming their own tile next to the trash.
    // Off by default, as on macOS ("Minimize windows into application icon").
    readonly property bool minimizeIntoAppIcon:
        choices?.value("dock", "minimize_into_app_icon") ?? (config.minimize_into_app_icon ?? false)

    readonly property string trashFolder:
        (Quickshell.env("XDG_DATA_HOME") || (Quickshell.env("HOME") + "/.local/share")) + "/Trash/files"
    FolderWatch {
        id: trashContents
        path: dock.trashFolder
    }
    readonly property bool trashIsEmpty: trashContents.empty
    onTrashIsEmptyChanged: {
        if (trashIsEmpty && settled && sounds !== null) {
            sounds.play("trash-empty")
        }
    }

    readonly property string trashPicture: {
        const looks = dock.looks.trash ?? {}
        const image = trashIsEmpty ? looks.empty_image : looks.full_image
        if (image !== undefined) {
            return "file://" + themeDirectory + "/" + image
        }
        return themeIcons.path(trashIsEmpty ? (looks.empty_icon ?? "user-trash")
                                                : (looks.full_icon ?? "user-trash-full"))
    }

    readonly property var placeWidths: places.map(
        place => place.isSeparator ? looks.separator.width : 1)
    readonly property real rowUnits: placeWidths.reduce((sum, width) => sum + width, 0)

    // --- Telling the compositor where windows minimise to ----------------------
    // The minimise effect needs each window's target rectangle on the dock: its
    // tile's icon, or for a window not minimised, where its new tile would appear.

    // The row with one more minimised window: its widths and the new tile's
    // index. A separator comes with it if the last group does not exist yet.
    readonly property var rowWithOneMore: {
        const widths = placeWidths.slice()
        const lastGroupExists = minimizedWindows.length > 0 && !minimizeIntoAppIcon || showsTrash || endGroupSize > 0
        const insertAt = showsTrash ? widths.length - 1 : widths.length
        if (!lastGroupExists && widths.length > 0) {
            widths.push(looks.separator.width)
            widths.push(1)
            return { widths: widths, newTile: widths.length - 1 }
        }
        widths.splice(insertAt, 0, 1)
        return { widths: widths, newTile: insertAt }
    }

    function iconRectangle(restingTile) {
        const start = Math.floor(restingTile.left + 0.5) + tileMargin
        const size = Math.floor(restingTile.width + 0.5) - 2 * tileMargin
        return sideways ? Qt.rect(across(base, size), start, size, size)
                        : Qt.rect(start, across(base, size), size, size)
    }

    function tellWindowPlaces() {
        const units = rowWithOneMore.widths.reduce((sum, width) => sum + width, 0)
        const futureTileSize = DockLayout.fittingTileSize(looks, wantedTileSize, units, length)
        const futureRow = DockLayout.row(looks, rowWithOneMore.widths, futureTileSize, length)
        const futureTile = futureRow.tiles[rowWithOneMore.newTile]

        for (const window of ToplevelManager.toplevels.values) {
            let tile = undefined
            if (minimizeIntoAppIcon || hiddenWindows.includes(window)) {
                // The compositor reads the minimize hint the moment the Genie
                // animation fires — before QML reacts to window.minimized
                // changing. So the hint must be pre-set to the app's icon for
                // every window, not only after it is already minimised.
                const appEntry = ApplicationEntry.of(DesktopEntries, window.appId)
                const appIndex = places.findIndex(place =>
                    !place.isSeparator && !place.isTrash && place.window === null &&
                    ((appEntry !== null && place.entry === appEntry) ||
                     (appEntry === null && window.appId !== "" && (place.appId ?? "") === window.appId)))
                if (appIndex >= 0) {
                    tile = row.tiles[appIndex]
                }
            }
            if (tile === undefined) {
                const index = places.findIndex(place => place.window === window)
                tile = index >= 0 ? row.tiles[index] : futureTile
            }
            if (tile === undefined) {
                continue
            }
            // Before the dock has its width a tile can be narrower than its margins.
            // A negative rectangle is a protocol error and the compositor disconnects
            // the shell, so it is skipped; the row changes again once the width is known.
            const rectangle = iconRectangle(tile)
            if (rectangle.width <= 0 || rectangle.height <= 0) {
                continue
            }
            window.setRectangle(dock, rectangle)
        }
    }

    readonly property int windowCount: ToplevelManager.toplevels.values.length
    // Later, not at once, for two reasons:
    // - At once, rowWithOneMore can still be the old row's: QML may tell `row`
    //   of a change before it tells rowWithOneMore. A window minimised or
    //   brought back then gave the others a place half a tile off, and the
    //   minimise effect missed the new tile.
    // - When a window closes, Quickshell (0.3.2) lets go of its handle first,
    //   then says so and clears the active window, and only then takes it off
    //   its list. A row changed meanwhile would hand the closing window a
    //   rectangle, and that crashes the shell.
    // Later, everything has settled. callLater also folds many changes into one call.
    onRowChanged: Qt.callLater(dock.tellWindowPlaces)
    onWindowCountChanged: Qt.callLater(dock.tellWindowPlaces)
    onMinimizeIntoAppIconChanged: Qt.callLater(dock.tellWindowPlaces)

    // --- Sizes ------------------------------------------------------------------

    readonly property int tileMargin: looks.tile_margin

    // The icon size: the user's (from dragging a separator), else the config's
    // or theme's. draggedIconSize is the size during such a drag, 0 otherwise.
    property real draggedIconSize: 0
    readonly property var sizeWishes: {
        const chosen = draggedIconSize > 0 ? draggedIconSize : choices.value("dock", "icon_size")
        return chosen !== undefined ? { icon_size: chosen } : {}
    }
    readonly property real smallestIconSize: looks.smallest_icon_size ?? 16
    readonly property real largestIconSize: looks.largest_icon_size

    function resizeTo(iconSize) {
        if (draggedIconSize === 0) {
            heldRestingHeight = restingHeight
        }
        draggedIconSize = Math.max(smallestIconSize, Math.min(largestIconSize, Math.round(iconSize)))
    }
    function endResize() {
        if (draggedIconSize > 0) {
            choices.set("dock", "icon_size", draggedIconSize)
            draggedIconSize = 0
        }
    }

    readonly property real wantedTileSize:
        DockLayout.iconSize(looks, sizeWishes, screen.height) + 2 * tileMargin
    readonly property real tileSize:
        DockLayout.fittingTileSize(looks, wantedTileSize, rowUnits, length)

    // Space between the screen's edge and the line the tiles stand on.
    readonly property int base: DockLayout.sized(looks.base, tileSize)
    readonly property int shelfHeight:
        Math.trunc(base + looks.shelf.height_above_base[0] * tileSize + looks.shelf.height_above_base[1])
    readonly property bool shelfIsSlab: looks.shelf.shape === "slab"
    readonly property bool shelfIsSide: sideways && looks.shelf.shape === "side"

    // --- Magnification ----------------------------------------------------------

    readonly property bool magnificationWanted: choices.value("dock", "magnification") ?? false
    // Control and Shift held over the dock turn it the other way while they are.
    readonly property bool magnifies: magnificationWanted !== magnificationTurned && largestTileSize > tileSize
    property bool magnificationTurned: false
    HeldKeys {
        id: magnificationKeys
        onTold: modifiers => {
            const both = Qt.ControlModifier | Qt.ShiftModifier
            const others = Qt.MetaModifier | Qt.AltModifier
            dock.magnificationTurned = pointer.hovered && (modifiers & both) === both && (modifiers & others) === 0
        }
    }
    Timer {
        interval: 100
        repeat: true
        running: pointer.hovered
        onTriggered: magnificationKeys.tell()
        onRunningChanged: dock.magnificationTurned = false
    }
    readonly property real largestTileSize:
        (choices.value("dock", "largest_icon_size") ?? looks.largest_icon_size) + 2 * tileMargin

    // 0 to 1. Ramps over a + b * ln(1 + change / 2) ms, with [a, b] the theme's
    // magnification_ramp_ms and change the pointed tile's size change in px.
    property real magnificationRamp: 0
    readonly property real magnificationTarget:
        (magnifies && draggedIconSize === 0 && (pointer.hovered || menuHoldsPointer)) ? 1 : 0
    onMagnificationTargetChanged: {
        const sizeNow = tileSize + (largestTileSize - tileSize) * magnificationRamp
        const sizeThen = tileSize + (largestTileSize - tileSize) * magnificationTarget
        const timing = looks.magnification_ramp_ms
        rampAnimation.duration = Math.floor(timing[0] + timing[1] * Math.log(1 + 0.5 * Math.abs(sizeThen - sizeNow)))
        rampAnimation.to = magnificationTarget
        rampAnimation.restart()
    }
    NumberAnimation {
        id: rampAnimation
        target: dock
        property: "magnificationRamp"
        easing.type: Easing.InOutSine
    }

    // --- The row ------------------------------------------------------------------
    // `row` is where tiles rest; what is shown slides there when the row
    // changes, and magnification pushes tiles apart around the pointer.

    readonly property var row: DockLayout.row(looks, placeWidths, tileSize, length)

    readonly property var pushNow: DockLayout.pushNow(
        looks, tileSize, row.start, row.end,
        pointerAlongDock, (largestTileSize - tileSize) * magnificationRamp)

    // Nothing slides while the dock is first being put together.
    property bool settled: false
    Timer {
        interval: 1000
        running: true
        onTriggered: dock.settled = true
    }

    // ...nor while resized by hand: sizes and places change together at every
    // step, and sliding places would lag behind the sizes.
    readonly property bool slides: settled && draggedIconSize === 0

    component Slide: NumberAnimation {
        duration: dock.looks.tile_slide_ms
        easing.type: Easing.InOutSine
    }

    property real shownRowStart: row.start
    property real shownRowEnd: row.end
    Behavior on shownRowStart {
        enabled: dock.slides
        Slide {}
    }
    Behavior on shownRowEnd {
        enabled: dock.slides
        Slide {}
    }

    readonly property var shelfEdges:
        DockLayout.shelfEdges(looks, tileSize, shownRowStart, shownRowEnd, pushNow)

    // The model holds the places' keys, not the places: it matches entries by
    // identity, and every row change makes all places anew, which would hand
    // tiles the wrong contents. A tile looks its place up by key (placeOf).
    ScriptModel {
        id: placeModel
        values: dock.places.map(place => place.key)
    }
    readonly property var placesByKey: {
        const byKey = {}
        for (const place of places) {
            byKey[place.key] = place
        }
        return byKey
    }
    readonly property var noPlace: ({ isSeparator: true, entry: null, window: null, isTrash: false })
    function placeOf(key) {
        return placesByKey[key] ?? noPlace
    }

    // The tile at a place, for the other layers. Through tilesRevision they ask
    // again whenever a tile comes or goes: a layer's item may be made first.
    property int tilesRevision: 0
    function tileAt(index) {
        tilesRevision
        return tiles.itemAt(index)
    }
    // The same by key, which a layer's item keeps when the row is reordered.
    // By index it would ask while the tiles are still in their old order, as
    // the layers hear of the move first, and would keep the wrong tile.
    function tileOf(key) {
        tilesRevision
        for (let number = 0; number < tiles.count; number++) {
            const tile = tiles.itemAt(number)
            if (tile !== null && tile.modelData === key) {
                return tile
            }
        }
        return null
    }

    // --- The window ---------------------------------------------------------------

    anchors {
        left: dock.position !== "right"
        right: dock.position !== "left"
        top: dock.sideways
        bottom: true
    }

    // Always as high as the tallest tile at the top of its bounce, so resizing
    // by hand never resizes the window: that made the drag uneven, as shell and
    // compositor briefly disagree about the window's top. The window is clear
    // and only the mask takes the pointer, so the spare height costs nothing.
    readonly property real tallestTile: largestIconSize + 2 * tileMargin
    readonly property real bounceRoom: Math.max(DockLayout.sized(looks.launch_bounce.height, tallestTile),
        looks.attention_bounce !== undefined ? DockLayout.sized(looks.attention_bounce.height, tallestTile) : 0) + 1
    readonly property real labelRoom: looks.label !== undefined
        ? looks.label.gap + looks.label.pointer_height + looks.label.height : 0
    // The base line rises a little with tile size; the largest tile's is taken.
    readonly property real roomBase: DockLayout.sized(looks.base, tallestTile)
    readonly property real thickness: roomBase + tallestTile + bounceRoom + labelRoom + looks.headroom
    implicitHeight: thickness
    // At a side the names stand beside the tiles.
    implicitWidth: thickness + (sideways ? (looks.label?.max_text_width > 0 ? looks.label.max_text_width : 600) : 0)

    // Windows keep clear of the resting dock only, and during a resize by
    // hand they keep the height from its start.
    readonly property real restingHeight: base + tileSize + looks.headroom
    // Travel far enough to clear shelfHeight (which can exceed restingHeight
    // by 1-2px due to borders/padding) and any subpixel rounding so zero pixels
    // peek above the screen edge when sunk.
    readonly property real hideDistance: Math.ceil(Math.max(restingHeight, shelfHeight)) + 2
    property real heldRestingHeight: 0
    exclusiveZone: hidesItself ? 0 : (draggedIconSize > 0 ? heldRestingHeight : restingHeight)

    // --- Hiding ----------------------------------------------------------------------
    property bool switchingScreen: false
    property bool wasFullscreen: false
    // While something that has no dock covers its screen, it is only brought out
    // at the screen's edge.
    property bool concealed: false
    property bool fullscreenTransitioning: false
    onFullscreenApplicationChanged: {
        wasFullscreen = !fullscreenApplication
        if (dockDesktops.swipeActive || dock.holdingSwipeTarget) {
            return
        }
        // keptInView has not re-evaluated yet inside this handler in Qt 6, so
        // mark the transition so onKeptInViewChanged acts immediately instead
        // of starting comingOrGoing (hide_delay_ms).
        fullscreenTransitioning = true
        Qt.callLater(() => {
            dock.fullscreenTransitioning = false
            if (!dockDesktops.swipeActive && !dock.holdingSwipeTarget) {
                comingOrGoing.stop()
                dock.inView = dock.keptInView
            }
        })
    }
    // With [dock] autohide or a fullscreen window, the dock sinks below the
    // screen's edge until the pointer reaches it; waits and motion are the
    // theme's [animation.dock_hide].

    readonly property bool hidesItself: choices.value("dock", "autohide") ?? false
    readonly property var hideMotion: (settings.theme.animation ?? ({})).dock_hide ?? ({})
    // How long the dock's slide takes: `step_ms` for each step of the
    // logarithm of its way, as on the original, or a fixed duration_ms.
    readonly property int hideDuration: hideMotion.step_ms !== undefined
        ? hideMotion.step_ms * Math.floor(Math.log(0.5 * restingHeight + 1) + 1)
        : (hideMotion.duration_ms ?? 220)
    // Over a game, or with [desktops] full_screen_edges off, the pointer does
    // not bring it out.
    readonly property FullScreen fullScreen: FullScreen {
        screen: dock.screen
        settings: dock.settings
        choices: dock.choices
    }
    // What keeps the dock in view: the pointer, a menu or folder, a drag, a
    // resize, or the shell raising it.
    readonly property bool keptInView: !switchingScreen && ((!hidesItself && !fullscreenApplication && !concealed)
        || ((!fullScreen.active || fullScreen.edgesReveal)
            && (pointerInside || atScreenEdge.hovered || edgeMouse.containsMouse))
        || menuIndex >= 0 || folderIndex >= 0 || dragged !== null || draggedIconSize > 0 || raised && !concealed)
    property bool inView: true
    onKeptInViewChanged: {
        if (dockDesktops.swipeActive || dock.holdingSwipeTarget) {
            return
        }
        if (switchingScreen || wasFullscreen || fullscreenTransitioning) {
            wasFullscreen = false
            fullscreenTransitioning = false
            comingOrGoing.stop()
            dock.inView = dock.keptInView
            return
        }
        comingOrGoing.interval = keptInView ? (hideMotion.show_delay_ms ?? 0) : (hideMotion.hide_delay_ms ?? 0)
        comingOrGoing.restart()
    }
    Timer {
        id: comingOrGoing
        onTriggered: dock.inView = dock.keptInView
    }
    Desktops {
        id: dockDesktops
        screenName: dock.screen?.name ?? ""
    }
    // What each screen shows, for Assign To when there are several.
    Variants {
        id: displayDesktops
        model: Quickshell.screens.length > 1 ? Quickshell.screens : []
        Desktops {
            required property var modelData
            screenName: modelData.name
        }
    }

    // 0 in view, 1 out of sight. Driven imperatively (never via a toggled
    // Behavior binding) so it always starts from the exact current position
    // and can never jump or pop up/down at the end of a swipe.
    property real sunk: 0
    property bool holdingSwipeTarget: false
    property real swipeStartSunk: -1
    property double swipeStartMs: 0
    Timer {
        id: postSwipeHold
        interval: 600
        onTriggered: {
            dock.holdingSwipeTarget = false
            comingOrGoing.stop()
            dock.inView = dock.keptInView
            dock.animateSunkTo(dock.inView ? 0.0 : 1.0, false)
        }
    }
    NumberAnimation {
        id: sunkAnim
        target: dock
        property: "sunk"
        easing.type: Easing.OutCubic
    }
    function animateSunkTo(target, fromSwipe) {
        if (Math.abs(dock.sunk - target) < 0.002) {
            sunkAnim.stop()
            dock.sunk = target
            return
        }
        sunkAnim.stop()
        sunkAnim.from = dock.sunk
        sunkAnim.to = target
        sunkAnim.duration = fromSwipe
            ? Math.max(dock.hideDuration, 260)
            : ((dock.fullscreenApplication || dock.wasFullscreen)
                ? Math.max(dock.hideDuration, 380)
                : dock.hideDuration)
        sunkAnim.easing.type = (fromSwipe || dock.fullscreenApplication || dock.wasFullscreen)
            ? Easing.OutCubic
            : ThemeValues.easing(dock.hideMotion.curve ?? "ease-in-out")
        sunkAnim.start()
    }
    onInViewChanged: {
        if (dockDesktops.swipeActive || dock.holdingSwipeTarget)
            return
        dock.animateSunkTo(inView ? 0.0 : 1.0, false)
    }
    Connections {
        target: dockDesktops
        function onSwipeChanged() {
            if (dockDesktops.swipeActive) {
                if (dock.swipeStartSunk < 0) {
                    dock.swipeStartSunk = dockDesktops.swipeDockSunk >= 0.5 ? 1.0 : 0.0
                    dock.swipeStartMs = Date.now()
                }
                sunkAnim.stop()
                postSwipeHold.stop()
                comingOrGoing.stop()
                dock.holdingSwipeTarget = false
                dock.sunk = dockDesktops.swipeDockSunk
            } else if (dockDesktops.swipeDockSunk >= 0.0) {
                const elapsed = Date.now() - dock.swipeStartMs
                const start = dock.swipeStartSunk >= 0 ? dock.swipeStartSunk : (dock.sunk >= 0.5 ? 1.0 : 0.0)
                const delta = dockDesktops.swipeDockSunk - start
                // Quick flick (< 220ms with noticeable travel) follows swipe direction
                // instead of snapping back when travel < 35%.
                let target
                if (elapsed < 220 && Math.abs(delta) > 0.06) {
                    target = delta > 0 ? 1.0 : 0.0
                } else {
                    target = dockDesktops.swipeDockSunk >= 0.35 ? 1.0 : 0.0
                }
                dock.swipeStartSunk = -1
                dock.holdingSwipeTarget = true
                dock.inView = (target < 0.5)
                dock.animateSunkTo(target, true)
                postSwipeHold.restart()
            }
        }
        function onChanged() {
            // As soon as the compositor reports the new workspace's real
            // fullscreen state, reconcile only if our current target differs
            // from it (comparing against dock.sunk would restart an animation
            // that is already heading to realTarget mid-flight).
            if (!dockDesktops.swipeActive && dock.holdingSwipeTarget) {
                const realTarget = dockDesktops.currentHasFullscreen ? 1.0 : 0.0
                const currentTarget = dock.inView ? 0.0 : 1.0
                if (Math.abs(currentTarget - realTarget) > 0.05) {
                    postSwipeHold.stop()
                    dock.holdingSwipeTarget = false
                    comingOrGoing.stop()
                    dock.inView = (realTarget < 0.5)
                    dock.animateSunkTo(realTarget, true)
                }
            }
        }
    }
    // The contents move down, not the window: moving the window by a negative
    // margin goes through the compositor at every step and comes out jerky.
    Binding {
        target: dock.contentItem
        property: "y"
        value: dock.sideways ? 0 : dock.sunk * dock.hideDistance
    }
    Binding {
        target: dock.contentItem
        property: "x"
        value: dock.sideways ? (dock.atRight ? 1 : -1) * dock.sunk * dock.hideDistance : 0
    }

    Item {
        id: screenEdge
        readonly property real rows: 4
        readonly property real sunkBy: dock.sunk * dock.hideDistance
        width: dock.sideways ? rows : parent.width
        height: dock.sideways ? parent.height : rows
        x: dock.atRight ? parent.width - sunkBy - rows : dock.sideways ? sunkBy : 0
        y: dock.sideways ? 0 : parent.height - sunkBy - rows

        Rectangle {
            anchors.fill: parent
            color: "#01000000"
        }

        HoverHandler {
            id: atScreenEdge
        }
        MouseArea {
            id: edgeMouse
            anchors.fill: parent
            hoverEnabled: true
            acceptedButtons: Qt.NoButton
        }
    }

    // The window spans the screen's width but is clear; only the shelf and icons
    // take the pointer, so whatever is behind the room above stays in reach.
    color: "transparent"
    // A sunk dock takes the pointer only on the screen's last rows. Once it
    // starts rising, combine pointerArea with screenEdge so triggering from a
    // bottom corner stays alive and moving up onto an icon never slips off.
    Region {
        id: edgeMask
        item: screenEdge
    }
    Region {
        id: activeMask
        item: pointerArea
        Region {
            item: screenEdge
            intersection: Intersection.Combine
        }
    }
    mask: (!dock.inView && dock.sunk >= 0.99) ? edgeMask : activeMask

    // The pointer in window coordinates, not the watching item's: that item
    // moves with the shelf's end as icons grow.
    readonly property bool pointerInside: pointer.hovered
    // Along the dock, as all places in the row.
    readonly property real pointerX: along(pointer.point.scenePosition.x, pointer.point.scenePosition.y)

    // What a tile opens is got ready only once the pointer rests on it, not
    // as the pointer passes over it: getting the application grid or a
    // folder's window ready holds up the dock's frames, which showed as
    // magnification stuttering past Launchpad and folders.
    Timer {
        id: pointerRests
        interval: 100
        onTriggered: {
            if (dock.labelledTile?.hovered ?? false) {
                dock.labelledTile.getReady()
            }
        }
    }
    onPointerXChanged: pointerRests.restart()

    // While a menu is open the pointer's place is held (heldPointer, -1 for none),
    // so an enlarged icon does not shrink away from under its menu.
    property real heldPointer: -1
    readonly property bool menuHoldsPointer: (menuIndex >= 0 || folderIndex >= 0) && heldPointer >= 0
    readonly property real pointerAlongDock: menuHoldsPointer ? heldPointer : pointerX

    // Where something `size` thick, `distance` from the screen's edge, has its
    // x (a dock at the side) or its y.
    function across(distance, size) {
        return position === "left" ? distance : (sideways ? width : height) - distance - size
    }
    readonly property real shelfLength: shelfEdges.right - shelfEdges.left

    Item {
        id: pointerArea
        readonly property real depth: dock.restingHeight + (dock.largestTileSize - dock.tileSize) * dock.magnificationRamp
        x: dock.sideways ? dock.across(0, depth) : dock.shelfEdges.left
        y: dock.sideways ? dock.shelfEdges.left : dock.across(0, depth)
        width: dock.sideways ? depth : dock.shelfLength
        height: dock.sideways ? dock.shelfLength : depth
        // Above the tiles so it always hears the pointer; presses still reach them.
        z: 1

        HoverHandler {
            id: pointer
        }

        // Follows and ends a tile's drag. The tile cannot: a non-running program's
        // tile pulled out of the dock loses its place and is destroyed while the
        // button is still held. This only watches; the press still goes to the tile.
        PointHandler {
            id: dragEnd
            acceptedButtons: Qt.LeftButton
            onPointChanged: {
                if (active && dock.dragged !== null && !dock.dragged.fromOutside) {
                    dock.followDrag(point.scenePosition.x, point.scenePosition.y)
                }
            }
            onActiveChanged: {
                if (!active) {
                    dock.endDrag()
                }
            }
        }
    }

    // --- Layers, from the lowest to the highest -----------------------------------

    Repeater {
        model: dock.windowReflections ? null : placeModel
        DockIconEffect {
            drawnWidth: dock.largestIconSize
            required property int index
            required property string modelData
            readonly property var place: dock.placeOf(modelData)
            readonly property var tile: dock.tileOf(modelData)

            visible: !place.isSeparator && dock.looks.icon_shadow !== undefined
            iconSource: tile?.iconSource ?? ""
            stackEntries: tile?.shownStackEntries ?? []
            icons: themeIcons
            previewFrame: dock.previewFrame
            tint: dock.looks.icon_shadow?.color ?? "#00000000"
            opacity: tile?.shownShare ?? 1
            blurRadius: dock.looks.icon_shadow?.blur ?? 0

            x: tile?.iconX ?? 0
            width: tile?.iconSize ?? 0
            y: dock.sideways ? (tile?.iconY ?? 0) - (dock.looks.icon_shadow?.raise ?? 0)
                : dock.across(dock.base + (tile?.lift ?? 0) + (dock.looks.icon_shadow?.raise ?? 0), height)
        }
    }

    readonly property real shelfOpacity: Math.max(0.15, Math.min(1, dock.choices.value("blur", "dock_opacity")
        ?? dock.settings.theme.blur?.dock_opacity ?? 1))

    Loader {
        id: shelf
        visible: !dock.windowReflections
        // The shelf's finish is independent of the menu bar's translucency.
        opacity: dock.shelfIsSlab || dock.shelfIsSide ? 1 : dock.shelfOpacity
        x: dock.sideways ? dock.across(0, dock.shelfHeight) : dock.shelfEdges.left
        y: dock.sideways ? dock.shelfEdges.left : dock.across(0, dock.shelfHeight)
        width: dock.sideways ? dock.shelfHeight : dock.shelfLength
        height: dock.sideways ? dock.shelfLength : dock.shelfHeight
        sourceComponent: dock.shelfIsSide ? sideShelf : dock.shelfIsSlab ? slabShelf : boxShelf
    }

    // The glass has its own surface so native reflections can be painted
    // above it while the original icon, shadow and icon-reflection layers stay above both.
    PanelWindow {
        id: glassWindow
        screen: dock.screen
        anchors { left: true; right: true; bottom: true }
        implicitHeight: dock.looks.icon_shadow !== undefined ? dock.height : dock.shelfHeight
        exclusionMode: ExclusionMode.Ignore
        WlrLayershell.namespace: "darwinism-dock-shelf"
        WlrLayershell.layer: WlrLayer.Overlay
        color: "transparent"
        mask: Region {}
        // Hidden while a fullscreen window fills the screen and the dock is sunk.
        visible: dock.visible && dock.windowReflections && dock.inOverlay && (!dock.fullscreenApplication || dock.sunk < 1) && glassKeepShown.canShow
        KeepShown { id: glassKeepShown; target: glassWindow }
        Binding {
            target: glassWindow.contentItem
            property: "y"
            value: dock.sunk * dock.hideDistance
        }
        Repeater {
            model: placeModel
            DockIconEffect {
                drawnWidth: dock.largestIconSize
                required property int index
                required property string modelData
                readonly property var place: dock.placeOf(modelData)
                readonly property var tile: dock.tileOf(modelData)

                visible: !place.isSeparator && dock.looks.icon_shadow !== undefined
                iconSource: tile?.iconSource ?? ""
                stackEntries: tile?.shownStackEntries ?? []
                icons: themeIcons
                previewFrame: dock.previewFrame
                tint: dock.looks.icon_shadow?.color ?? "#00000000"
                opacity: tile?.shownShare ?? 1
                blurRadius: dock.looks.icon_shadow?.blur ?? 0

                x: tile?.iconX ?? 0
                width: tile?.iconSize ?? 0
                y: dock.across(dock.base + (tile?.lift ?? 0) + (dock.looks.icon_shadow?.raise ?? 0), height)
            }
        }

        Loader {
            x: dock.shelfEdges.left
            width: dock.shelfEdges.right - dock.shelfEdges.left
            height: dock.shelfHeight
            y: glassWindow.height - height
            opacity: shelf.opacity
            sourceComponent: dock.shelfIsSlab ? slabShelf : boxShelf
        }
    }

    Component {
        id: slabShelf
        SlabShelf {
            surfaceOpacity: dock.shelfOpacity
            themeDirectory: dock.themeDirectory
            looks: Object.assign({}, dock.looks.shelf, {
                back_outline: dock.choices.value("dock", "rear_outline") ?? dock.looks.shelf.back_outline ?? true
            })
        }
    }

    Component {
        id: sideShelf
        SideShelf {
            looks: dock.looks.shelf
            atRight: dock.atRight
            surfaceOpacity: dock.shelfOpacity
        }
    }

    Component {
        id: boxShelf
        Item {
            id: box
            // The side on the screen's edge.
            readonly property bool flatBottom: dock.looks.shelf.flat_bottom ?? false
            readonly property real cutOff: flatBottom ? -(dock.looks.shelf.background?.radius ?? 0) : 0
            clip: flatBottom
            Fill {
                anchors.fill: parent
                anchors.bottomMargin: dock.sideways ? 0 : box.cutOff
                anchors.leftMargin: dock.position === "left" ? box.cutOff : 0
                anchors.rightMargin: dock.atRight ? box.cutOff : 0
                fill: dock.looks.shelf.background ?? ({})
                themeDirectory: dock.themeDirectory
            }
        }
    }

    Repeater {
        model: placeModel
        Item {
            id: separator
            required property int index
            required property string modelData
            readonly property var place: dock.placeOf(modelData)
            readonly property var tile: dock.tileOf(modelData)
            readonly property var looks: dock.looks.separator

            visible: place.isSeparator
            // A separator is the dock's handle: dragging it resizes the icons; a
            // secondary press opens the dock's menu.
            MouseArea {
                anchors.fill: parent
                acceptedButtons: Qt.LeftButton | Qt.RightButton
                // The pointer shows it can be dragged up and down, as over
                // the Dock's divider on a Mac.
                hoverEnabled: true
                cursorShape: dock.sideways ? Qt.SizeHorCursor : Qt.SizeVerCursor

                property real heightAtPress: 0
                property real iconSizeAtPress: 0
                function heightAboveBottom(mouse) {
                    const point = mapToItem(null, mouse.x, mouse.y)
                    return dock.awayFromEdge(point.x, point.y)
                }

                onPressed: mouse => {
                    if (mouse.button === Qt.LeftButton) {
                        heightAtPress = heightAboveBottom(mouse)
                        iconSizeAtPress = dock.tileSize - 2 * dock.tileMargin
                    }
                }
                onPositionChanged: mouse => {
                    if (pressedButtons & Qt.LeftButton) {
                        dock.resizeTo(iconSizeAtPress + heightAboveBottom(mouse) - heightAtPress)
                    }
                }
                onReleased: dock.endResize()
                onCanceled: dock.endResize()
                onClicked: mouse => {
                    if (mouse.button === Qt.RightButton) {
                        dock.openMenu(separator.index)
                    }
                }
            }
            // Its extent across the dock and along it, and its middle there.
            readonly property real reach: dock.shelfHeight - looks.bottom - looks.top_gap
            readonly property real span: tile?.span ?? 0
            readonly property real middle: Math.floor((dock.sideways ? tile?.y ?? 0 : tile?.x ?? 0) + span / 2 + 0.5)
            width: dock.sideways ? reach : span
            height: dock.sideways ? span : reach
            x: dock.sideways ? dock.across(looks.bottom, reach) : middle - span / 2
            y: dock.sideways ? middle - span / 2 : dock.across(looks.bottom, reach)

            Image {
                anchors.fill: parent
                visible: separator.looks.image !== undefined
                source: visible ? "file://" + dock.themeDirectory + "/" + separator.looks.image : ""
                // At a side it is a line cut to the shelf's width.
                fillMode: dock.sideways ? Image.Pad : Image.PreserveAspectFit
                clip: dock.sideways
                horizontalAlignment: Image.AlignHCenter
                verticalAlignment: Image.AlignVCenter
            }

            Rectangle {
                anchors.centerIn: parent
                visible: separator.looks.color !== undefined
                width: dock.sideways ? parent.width : separator.looks.line_width ?? 1
                height: dock.sideways ? separator.looks.line_width ?? 1 : parent.height
                color: ThemeValues.color(separator.looks.color)
            }
        }
    }

    // Reflections in the shelf, cut off before its front face.
    Item {
        id: reflections
        readonly property var looks: dock.looks.reflection
        visible: looks !== undefined && !dock.sideways
        clip: true
        x: 0
        width: parent.width
        height: dock.shelfHeight - (looks?.clip_bottom ?? 0)
        y: dock.across(looks?.clip_bottom ?? 0, height)

        Repeater {
            model: reflections.visible ? placeModel : null
            DockIconEffect {
                drawnWidth: dock.largestIconSize
                required property int index
                required property string modelData
                readonly property var place: dock.placeOf(modelData)
                readonly property var tile: dock.tileOf(modelData)

                visible: !place.isSeparator
                iconSource: tile?.iconSource ?? ""
                stackEntries: tile?.shownStackEntries ?? []
                icons: themeIcons
                previewFrame: dock.previewFrame
                upsideDown: true
                blurRadius: reflections.looks.blur * width
                contrast: reflections.looks.contrast
                brightness: reflections.looks.brightness
                opacity: reflections.looks.opacity * (tile?.shownShare ?? 1)

                x: tile?.iconX ?? 0
                width: tile?.iconSize ?? 0
                // Its top edge starts a little above the icon's lower edge,
                // hidden behind the icon, and it moves down as the icon rises.
                readonly property real topAboveScreenEdge:
                    dock.base + reflections.looks.overlap - (tile?.lift ?? 0)
                y: reflections.height + reflections.looks.clip_bottom - topAboveScreenEdge
            }
        }
    }

    Repeater {
        model: dock.looks.floor_shadow !== undefined && !dock.sideways ? placeModel : null
        DockIconEffect {
            drawnWidth: dock.largestIconSize
            required property int index
            required property string modelData
            readonly property var place: dock.placeOf(modelData)
            readonly property var tile: dock.tileOf(modelData)
            readonly property real iconSize: tile?.iconSize ?? 0

            visible: !place.isSeparator
            iconSource: tile?.iconSource ?? ""
            stackEntries: tile?.shownStackEntries ?? []
            icons: themeIcons
            previewFrame: dock.previewFrame
            tint: dock.looks.floor_shadow?.color
            opacity: tile?.shownShare ?? 1
            blurRadius: (dock.looks.floor_shadow?.blur ?? 0) * iconSize

            x: tile?.iconX ?? 0
            width: iconSize
            // The documented value where a theme leaves it out.
            heightShare: dock.looks.floor_shadow?.height ?? 0.5
            // Centred a quarter of the icon's height above its lower edge.
            y: dock.across(dock.base + iconSize / 4 - height / 2, height)
        }
    }

    // Lights under running programs; a theme may give a smaller one for small tiles.
    Repeater {
        model: placeModel
        Fill {
            required property int index
            required property string modelData
            readonly property var place: dock.placeOf(modelData)
            readonly property var tile: dock.tileOf(modelData)
            readonly property var looks: dock.looks.indicator
            readonly property bool small: looks.small_fill !== undefined
                                          && dock.tileSize < looks.small_below_tile_size

            visible: !place.isSeparator && ((tile?.running ?? false) || (tile?.alwaysRunning ?? false))
            fill: small ? looks.small_fill : looks.fill
            themeDirectory: dock.themeDirectory
            // `width` is along the dock, `height` across it.
            readonly property real reach: small ? looks.small_width : looks.width
            readonly property real middle: dock.sideways ? (tile?.y ?? 0) + (tile?.height ?? 0) / 2
                                                         : (tile?.x ?? 0) + (tile?.width ?? 0) / 2
            readonly property real depth: Math.trunc(looks.center_height - looks.height / 2)
            width: dock.sideways ? looks.height : reach
            height: dock.sideways ? reach : looks.height

            x: dock.sideways ? dock.across(depth, width) : Math.trunc(middle - reach / 2)
            y: dock.sideways ? Math.trunc(middle - reach / 2) : dock.across(depth, height)
        }
    }

    Repeater {
        id: tiles
        model: placeModel
        onItemAdded: dock.tilesRevision += 1
        onItemRemoved: dock.tilesRevision += 1

        DockTile {
            required property int index
            required property string modelData
            readonly property var place: dock.placeOf(modelData)
            readonly property var resting: dock.row.tiles[index]
            property real restLeft: resting?.left ?? 0
            // Slides only once placed, so a new tile does not slide in from the edge.
            property bool placed: false
            Component.onCompleted: Qt.callLater(() => placed = true)
            Behavior on restLeft {
                enabled: dock.slides && placed
                Slide {}
            }
            readonly property var edges:
                DockLayout.tileEdges(restLeft, resting?.width ?? 0, dock.pushNow)

            entry: place.entry
            appId: place.appId ?? ""
            badgeCount: (place.window === null && custom === null)
                ? dock.badgeCountFor(place.entry, place.appId ?? "") : 0
            menuAddress: {
                launcherBadges.revision
                return place.window === null && custom === null
                    ? launcherBadges.menuFor(place.entry?.id ?? "", place.appId ?? "") : ({})
            }
            foreignIconFill: dock.looks.foreign_icon_fill ?? 0.9
            choices: dock.choices
            minimizedWindow: place.window
            custom: place.custom ?? null
            dockFolders: folders
            previewFrame: dock.previewFrame
            readonly property bool showsOpenFolder:
                index === dock.folderIndex && dock.looks.folder?.open_image !== undefined
            folderOpen: showsOpenFolder
            // A minimised window's tile is empty while its picture is being made.
            pictureComing: place.window !== null && dock.showsWindowPictures
                && dock.windowPictureComing(place.window)
            picture: {
                if (place.window !== null && dock.showsWindowPictures) {
                    return dock.windowPicture(place.window, place.entry)
                }
                if (place.isTrash) {
                    return dock.trashPicture
                }
                if (showsOpenFolder) {
                    return "file://" + dock.themeDirectory + "/" + dock.looks.folder.open_image
                }
                if (custom === null) {
                    return ""
                }
                // Not every icon theme has "folder-applications".
                return dock.iconPicture(custom.icon ?? "", folders.isProgramFolder(custom) ? "folder" : undefined)
            }
            opensFolder: custom?.folder !== undefined || folders.isProgramFolder(custom)
            onFolderWanted: dock.showFolder(index)
            onMinimizedWindowWanted: window => dock.bringBack(window)
            onMinimizedWindowWantedHere: window => dock.bringBack(window, true)
            // Read once at the largest size while icons change size by the
            // frame (magnified, or resized by hand) and scaled from that:
            // read anew at each size, they kept the shell busy decoding
            // pictures through the whole of a resize.
            drawnIconSize: (dock.magnifies && (dock.magnificationRamp > 0 || dock.magnificationTarget > 0))
                           || dock.draggedIconSize > 0
                ? dock.largestIconSize : 0
            restingIconSize: dock.tileSize - 2 * dock.tileMargin
            maxIconSize: dock.magnifies ? dock.largestIconSize : 0
            name: {
                if (place.isTrash) return dock.config.trash_label ?? ""
                // Its own name now, not the one it had when it was put in the Dock.
                if (custom?.shell === "app_grid") return dock.settings.config.app_grid?.name ?? custom.name
                if (custom !== null) return custom.name ?? ""
                const names = dock.settings.theme.apps?.names ?? ({})
                const id = place.entry?.id ?? ""
                if (id !== "" && names[id] !== undefined) return names[id]
                return ""
            }
            command: place.isTrash ? (dock.config.trash_command ?? []) : (custom?.command ?? [])
            shellAction: custom?.shell ?? ""
            onShellActionWanted: action => dock.shell?.run(action)
            onMenuWanted: dock.whenKeysKnown(() => dock.openMenu(index))
            // Not a program in front already; nor the tile of a minimised
            // window, which shows that window, not the program.
            wantsAttention: minimizedWindow === null && !windows.some(window => window.activated)
                            && windows.some(window => attention.asks(window.appId, attention.revision))
            badgeLooks: dock.looks.badge ?? ({})
            badgeFont: dock.settings.theme.fonts.interface.family
            themeDirectory: dock.themeDirectory
            externallyLaunching: place.entry !== null && dock.launchingEntries[place.entry.id] !== undefined
            onMenuDragged: (windowX, windowY) => placeMenu.markAt(dock.toScreenX(windowX), dock.toScreenY(windowY))
            onMenuReleased: (windowX, windowY) => placeMenu.chooseAt(dock.toScreenX(windowX), dock.toScreenY(windowY))
            onMenuGivenUp: dock.closeMenu()
            draggable: place.listedAs !== undefined && !alwaysRunning
            lifted: place.listedAs !== undefined
                    && (dock.dragged !== null ? dock.entryText(place.listedAs) === dock.entryText(dock.dragged.listedAs)
                                              : landing.running && dock.entryText(place.listedAs) === landing.entry)
            onDragMoved: (windowX, windowY) => dock.dragTo(index, windowX, windowY)
            margin: dock.tileMargin
            bounce: dock.looks.launch_bounce
            attentionBounce: dock.looks.attention_bounce
            heldModifiers: dock.pressModifiers
            onPressBegan: dock.askKeys()
            onClickWanted: dock.whenKeysKnown(() => click())
            hiddenAway: windows.length > 0 && windows.some(window => dock.hiddenWindows.includes(window))
            onHideWanted: which => dock.hidePrograms(this, which)
            onShowWanted: dock.showProgram(this)
            onRevealWanted: dock.reveal(place)
            onFolderOpenWanted: folders.openWhole(place.custom)
            onMinimizedSiblingsWanted: {
                for (const window of dock.minimizedWindows.filter(other => dock.sameProgram(other, minimizedWindow))) {
                    dock.bringBack(window)
                }
            }
            dropSelected: (dock.dropIndex === index) !== (springs.dark && springs.index === index)
            pressedDarken: dock.looks.pressed_darken
            // A tile that joins a dock already on screen grows into place.
            appearDuration: dock.settled ? dock.looks.tile_appear_ms : 0
            smallestAppearScale: dock.looks.tile_appear_scale ?? 1

            // Not while a menu is open: its place needs no label.
            pointerOver: (dock.dropOverTrash && place.isTrash)
                         || (dock.menuIndex < 0 && dock.folderIndex < 0 && dock.dragged === null
                             && dock.pointerInside
                             && dock.pointerX >= edges.left && dock.pointerX < edges.right)

            // The last tile pointed at keeps the label while it fades out.
            onHoveredChanged: {
                if (hovered) {
                    dock.labelledTile = this
                }
            }

            // Once the pointer rests on it (pointerRests), a tile that runs a
            // shell action lets the shell get ready for it, and a folder
            // shown as a grid or fan gets its window made.
            function getReady() {
                if (shellAction !== "") {
                    dock.shell?.prepare(shellAction)
                }
                if (opensFolder && folders.viewOf(custom) !== "list") {
                    folderOverlay.warmUp()
                }
            }

            sideways: dock.sideways
            // Its length along the dock; a tile is square, a separator is not.
            readonly property real span: edges.right - edges.left
            width: span
            height: span
            x: dock.sideways ? dock.across(dock.base + lift, width) : edges.left
            y: dock.sideways ? edges.left : dock.across(dock.base + lift, height)
        }
    }

    // Programs launched anywhere in the shell (Launchpad, Spotlight, folders,
    // menu bar) bounce on the dock until their first window opens.
    property var launchingEntries: ({})
    function markLaunching(entry) {
        if (!entry || !entry.id) {
            return
        }
        for (const window of ToplevelManager.toplevels.values) {
            if (ApplicationEntry.of(DesktopEntries, window.appId) === entry) {
                return
            }
        }
        const next = Object.assign({}, launchingEntries)
        next[entry.id] = Date.now() + (looks.launch_bounce?.longest_ms ?? 10000)
        launchingEntries = next
    }
    function pruneLaunching() {
        const ids = Object.keys(launchingEntries)
        if (ids.length === 0) {
            return
        }
        const now = Date.now()
        const runningIds = {}
        for (const window of ToplevelManager.toplevels.values) {
            const entry = ApplicationEntry.of(DesktopEntries, window.appId)
            if (entry !== null) {
                runningIds[entry.id] = true
            }
        }
        let changed = false
        const next = {}
        for (const id of ids) {
            if (runningIds[id] || launchingEntries[id] <= now) {
                changed = true
            } else {
                next[id] = launchingEntries[id]
            }
        }
        if (changed) {
            launchingEntries = next
        }
    }
    Timer {
        interval: 500
        repeat: true
        running: Object.keys(dock.launchingEntries).length > 0
        onTriggered: dock.pruneLaunching()
    }
    readonly property var launchListener: function (entry) { dock.markLaunching(entry) }
    Component.onDestruction: StartProgram.offStarted(launchListener)

    // Programs whose windows ask for the user's attention bounce (DockTile),
    // until the user turns to them.
    WindowAttention {
        id: attention
    }
    Connections {
        target: ToplevelManager
        function onActiveToplevelChanged() {
            const appId = ToplevelManager.activeToplevel?.appId ?? ""
            if (appId !== "") {
                attention.answered(appId)
            }
        }
    }
    Connections {
        target: ToplevelManager.toplevels
        function onValuesChanged() {
            dock.pruneLaunching()
        }
    }

    // --- The menu of a place ------------------------------------------------------
    // A secondary press opens a menu above the place. Wording is the config's
    // (dock.words), looks the theme's (dock.menu over the ordinary menu).

    property int menuIndex: -1
    property var menuItems: []

    readonly property var words: config.words ?? ({})
    readonly property var menuLooks: Object.assign({}, settings.theme.menu, looks.menu ?? ({}))

    DockMenus {
        id: menus
        config: dock.config
        icons: themeIcons
        windowIcon: dock.menuLooks.window_icon === undefined ? ""
            : "file://" + dock.themeDirectory + "/" + dock.menuLooks.window_icon
        words: dock.words
        dockFolders: folders
        magnificationWanted: dock.magnificationWanted
        minimizeIntoAppIcon: dock.minimizeIntoAppIcon
        trashIsEmpty: dock.trashIsEmpty
        position: dock.position
        fitsSides: dock.fitsSides
        addableFolders: dock.addableFolders
        hidingWanted: dock.hidesItself
        minimizeEffect: {
            const themes = dock.settings.theme.animation?.minimize?.kind ?? "none"
            return themes === "none" ? "none" : (dock.choices.value("window", "minimize_effect") ?? themes)
        }
        resizedByUser: (dock.choices.changed.dock ?? ({})).icon_size !== undefined
    }

    function openMenu(index) {
        // For Force Quit, which needs the programs' process IDs of now.
        runningApps.refresh()
        showMenu(index, menus.forPlace(places[index], tiles.itemAt(index), menuState(places[index])))
    }

    function showMenu(index, items) {
        menuItems = items
        heldPointer = pointerInside ? pointerX : -1
        menuIndex = index
    }

    // The open menu made again, for what has changed since.
    function refreshMenu() {
        const place = places[menuIndex]
        if (tiles.itemAt(menuIndex) !== null && place !== undefined && place.window === null
                && (place.custom ?? null) === null && !place.isTrash) {
            menuItems = menus.forPlace(place, tiles.itemAt(menuIndex), menuState(place))
        }
    }

    function closeMenu() {
        menuIndex = -1
    }

    function groupsWith(id) {
        const groups = keptGroups.map(group => group.slice())
        if (groups.length === 0) {
            groups.push([])
        }
        groups[0].push(id)
        return groups
    }
    // For the application grid's menu: whether a program is kept in the dock,
    // and keeping or letting it go.
    function keeps(id) {
        if (id === appGridEntry) {
            return keptGroups.some(group => group.some(kept => kept?.shell === "app_grid"))
        }
        return keptGroups.some(group => group.some(kept => entryText(kept) === entryText(id)))
    }
    function setKept(id, kept) {
        if (id === appGridEntry && !kept) {
            choices.set("dock", "groups", keptGroups.map(group => group.filter(place => place?.shell !== "app_grid")))
            return
        }
        choices.set("dock", "groups", kept ? groupsWith(asShellTile(id)) : groupsWithout(id))
    }

    function groupsWithout(listedAs) {
        const wanted = JSON.stringify(listedAs)
        return keptGroups.map(group => group.filter(id => JSON.stringify(id) !== wanted))
    }

    function groupsReplacing(listedAs, replacement) {
        const wanted = JSON.stringify(listedAs)
        return keptGroups.map(group => group.map(id => JSON.stringify(id) === wanted ? replacement : id))
    }

    function menuChosen(id) {
        const place = places[menuIndex]
        const tile = tiles.itemAt(menuIndex)
        const heldKeys = placeMenu.modifiers
        closeMenu()

        if (id < 0) {
            return
        }
        if (id >= menus.fileBaseId) {
            folders.openEntry(place.custom, listedFiles[id - menus.fileBaseId].path)
        } else if (id >= menus.recentBaseId) {
            const document = (menuItems.find(item => item.id === id) ?? ({})).path
            if (document !== undefined) {
                Quickshell.execDetached((config.open_with_command ?? []).concat(
                    [folders.programDesktopFile(place.entry.id), document]))
            }
        } else if (id === menus.openFolderId) {
            folders.openWhole(place.custom)
        } else if (id >= menus.programBaseId) {
            const number = id - menus.programBaseId
            if (!tile.running && !tile.alwaysRunning) {
                Quickshell.execDetached(closedMenus[place.entry.id][number].command)
                return
            }
            const item = tile.programMenu[number]
            // The menu may have changed since it opened.
            if (item === undefined) {
                return
            }
            tile.chooseFromProgram(item.id)
            if (item.raises && tile.windows.length > 0) {
                const window = tile.windows.find(window => !window.minimized) ?? tile.windows[0]
                if (window.minimized) {
                    dock.bringBack(window)
                } else {
                    window.activate()
                }
            }
        } else if (id >= menus.displayBaseId) {
            const changed = Object.assign({}, place.custom, { display: folders.displays[id - menus.displayBaseId] })
            choices.set("dock", "groups", groupsReplacing(place.listedAs, changed))
        } else if (id >= menus.addFolderBaseId) {
            addFolder(addableFolders[id - menus.addFolderBaseId].place)
        } else if (id >= menus.actionBaseId) {
            tile.runAction(tile.entry.actions[id - menus.actionBaseId])
        } else if (id >= menus.viewBaseId) {
            const changed = Object.assign({}, place.custom, { view: folders.views[id - menus.viewBaseId] })
            choices.set("dock", "groups", groupsReplacing(place.listedAs, changed))
        } else if (id >= menus.orderBaseId) {
            const changed = Object.assign({}, place.custom, { order: folders.orders[id - menus.orderBaseId] })
            choices.set("dock", "groups", groupsReplacing(place.listedAs, changed))
        } else if (id === menus.keepId) {
            choices.set("dock", "groups",
                        place.kept ? groupsWithout(place.listedAs) : groupsWith(place.listedAs))
        } else if (id === menus.removeId) {
            choices.set("dock", "groups", groupsWithout(place.listedAs))
            if (sounds !== null) {
                sounds.play("dock-item-remove")
            }
        } else if (id === menus.openId) {
            tile.activate()
        } else if (id === menus.quitId) {
            // Asks each window to close; the program may still ask about unsaved work.
            for (const window of tile.windows) {
                window.close()
            }
        } else if (id === menus.emptyTrashId) {
            // With Option it does not ask, as on the original.
            emptyTrash((heldKeys & Qt.AltModifier) !== 0)
        } else if (id === menus.secureEmptyId) {
            emptyTrashSecurely()
        } else if (id === menus.loginId) {
            Quickshell.execDetached(config.login_command.concat(
                [opensAtLogin(place.entry.id) ? "off" : "on", fileOf(place)]))
        } else if (id === menus.revealId) {
            reveal(place)
        } else if (id === menus.showAllId || id === menus.showRecentsId) {
            showWindowsAndRecents(place, tile)
        } else if (id === menus.hideId) {
            hidePrograms(tile, "self")
        } else if (id === menus.hideOthersId) {
            hidePrograms(tile, "others")
        } else if (id === menus.showId) {
            showProgram(tile)
        } else if (id === menus.forceQuitId) {
            forceQuit(tile)
        } else if (id === menus.relaunchId) {
            forceQuit(tile)
            relaunch.entry = tile.entry
            relaunch.restart()
        } else if (id === menus.assignEverywhereId) {
            assign(tile, -1)
        } else if (id === menus.assignHereId) {
            assign(tile, dockDesktops.current)
        } else if (id >= menus.assignDisplayBaseId && id < menus.assignDisplayBaseId + displayDesktops.instances.length) {
            const display = displayDesktops.instances[id - menus.assignDisplayBaseId]
            assign(tile, { output: display.screenName, desktop: display.current })
        } else if (id === menus.assignNoneId) {
            assign(tile, undefined)
        } else if (id === menus.hidingId) {
            choices.set("dock", "autohide", !hidesItself)
        } else if (id === menus.genieId || id === menus.scaleId) {
            choices.set("window", "minimize_effect", id === menus.genieId ? "genie" : "scale")
        } else if (id === menus.positionLeftId || id === menus.positionBottomId || id === menus.positionRightId) {
            choices.set("dock", "position", id === menus.positionLeftId ? "left"
                : id === menus.positionRightId ? "right" : "bottom")
        } else if (id === menus.magnificationId) {
            choices.set("dock", "magnification", !magnificationWanted)
        } else if (id === menus.minimizeIntoIconId) {
            choices.set("dock", "minimize_into_app_icon", !minimizeIntoAppIcon)
        } else if (id === menus.originalSizeId) {
            // Left out of the user's file, the size is the desktop's again.
            choices.set("dock", "icon_size", undefined)
        } else if (id === menus.settingsId) {
            Quickshell.execDetached(config.settings_command)
        } else if (id >= menus.windowBaseId) {
            const window = tile.windows[id - menus.windowBaseId]
            if (window !== undefined) {
                if (window.minimized) {
                    dock.bringBack(window)
                } else {
                    window.activate()
                }
            }
        }
    }

    MenuOverlay {
        id: placeMenu
        screen: dock.screen
        settings: dock.settings
        looks: dock.menuLooks
        open: dock.menuIndex >= 0
        items: dock.menuItems

        // Above its place, centred, its pointer ending just above the icon.
        // Its tile is looked up on every opening (tiles are made anew when
        // the dock's places change), and measured while the menu is open; as
        // it fades out after closing, it stays where it was, though the tile
        // may be gone by then (taken out of the dock, say).
        readonly property var openTile: dock.menuIndex >= 0 ? tiles.itemAt(dock.menuIndex) : null
        property real placeMiddle: 0
        property real placeHeight: dock.tileSize
        function measurePlace() {
            if (openTile === null) {
                return
            }
            placeMiddle = dock.sideways ? dock.toScreenY(openTile.y + openTile.height / 2)
                                        : openTile.x + openTile.width / 2
            placeHeight = (dock.places[dock.menuIndex]?.isSeparator ?? false) ? dock.tileSize : openTile.width
        }
        onOpenTileChanged: measurePlace()
        Connections {
            target: placeMenu.openTile
            function onXChanged() { placeMenu.measurePlace() }
            function onYChanged() { placeMenu.measurePlace() }
            function onWidthChanged() { placeMenu.measurePlace() }
        }
        readonly property real iconTopAboveBottom: dock.base + placeHeight - dock.tileMargin
        readonly property real pointerLength: dock.menuLooks.pointer?.height ?? 0

        pointerSide: dock.position
        pointerScreenX: dock.sideways ? -1 : Math.round(placeMiddle)
        pointerScreenY: dock.sideways ? Math.round(placeMiddle) : -1
        readonly property real nearEdge: iconTopAboveBottom + (dock.menuLooks.tile_gap ?? 4) + pointerLength
        readonly property real bottomEdge: screen.height - nearEdge
        readonly property real highest: (dock.settings.theme.panel?.height ?? 0) + (dock.menuLooks.top_margin ?? 0)
        menuX: dock.position === "left" ? nearEdge
             : dock.atRight ? screen.width - nearEdge - menuWidth
             : Math.round(placeMiddle - menuWidth / 2)
        menuY: dock.sideways ? Math.round(Math.max(highest, Math.min(screen.height - 4 - menuHeight,
                                                                     placeMiddle - menuHeight / 2)))
                             : bottomEdge - menuHeight
        // A long menu, such as a folder's list, scrolls below the panel and
        // opens at its end, next to the dock.
        mostMenuHeight: (dock.sideways ? screen.height - 4 : bottomEdge) - highest
        startsAtEnd: !dock.sideways

        onChosen: id => dock.menuChosen(id)
        onDismissed: dock.closeMenu()
    }

    // --- Folders in the dock ------------------------------------------------------
    // A folder place shows its entries on a press (DockFolders.qml says what
    // they are), as a fan or grid in FolderOverlay or as a list menu; its own
    // menu changes view and order.

    DockFolders {
        id: folders
        config: dock.config
        words: dock.words
        icons: themeIcons
        shell: dock.shell
    }

    // The place whose fan or grid is open, -1 for none.
    property int folderIndex: -1

    // The files a folder's list menu offers, by their place (DockMenus.folderList).
    property var listedFiles: []

    // The view the open folder is shown in, settled as it opens.
    property string openView: "grid"

    function showFolder(index) {
        const folder = places[index].custom
        folders.listedFolder = folder
        // A fan only rises from a dock at the bottom.
        const wanted = folders.openViewOf(folder, folders.listedEntries.length,
            screen.height - restingHeight)
        const view = sideways && wanted === "fan" ? "grid" : wanted
        openView = view
        if (view === "grid" || view === "fan") {
            heldPointer = pointerInside ? pointerX : -1
            folderIndex = index
            return
        }

        const list = menus.folderList(folder, folders.listedEntries, themeIcons)
        listedFiles = list.files
        showMenu(index, list.items)
    }

    function closeFolder() {
        folderIndex = -1
    }

    FolderOverlay {
        id: folderOverlay
        screen: dock.screen
        settings: dock.settings
        plainBoxLooks: dock.menuLooks
        open: dock.folderIndex >= 0
        slowly: (dock.pressModifiers & Qt.ShiftModifier) !== 0
        view: dock.openView
        title: folders.listedFolder?.name ?? ""
        entries: folders.listedEntries
        openLabel: folders.openWholeLabel(folders.listedFolder)
        moreLabel: dock.words.more_in_file_manager ?? "%1 more"
        sharedIcons: themeIcons
        resolveDragPath: file => folders.dragPathOf(folders.listedFolder, file)
        folderPath: (folders.listedFolder !== null && !folders.isProgramFolder(folders.listedFolder)
                     && (folders.listedFolder?.folder ?? "") !== "")
            ? folders.expandedPath(folders.listedFolder.folder) : ""
        onFilesDropped: (targetDir, paths) => dock.moveIntoFolder(targetDir, paths)

        readonly property var tile: dock.folderIndex >= 0 ? tiles.itemAt(dock.folderIndex) : null
        // (The last place is kept while they go away.)
        property real lastAnchorX: 0
        property real lastAnchorY: 0
        onTileChanged: {
            if (tile !== null) {
                const reach = dock.base + tile.width - dock.tileMargin
                lastAnchorX = dock.position === "left" ? reach : dock.atRight ? screen.width - reach
                    : Math.round(tile.x + tile.width / 2)
                lastAnchorY = dock.sideways ? Math.round(dock.toScreenY(tile.y + tile.height / 2))
                    : screen.height - reach
            }
        }
        dockSide: dock.position
        anchorX: lastAnchorX
        anchorY: lastAnchorY
        tileSize: dock.tileSize
        stageHeight: dock.screen.height - dock.restingHeight
        dockThickness: dock.restingHeight

        // Once its window is let go, the folder's entries are too, so that a
        // folder that changes often (Downloads) is not read again and laid
        // out unseen at every change. Not while a folder's list menu shows.
        onVisibleChanged: {
            if (!visible && dock.menuIndex < 0) {
                folders.listedFolder = null
            }
        }

        onFileChosen: path => {
            dock.closeFolder()
            folders.openEntry(folders.listedFolder, path)
        }
        onFolderChosen: {
            dock.closeFolder()
            folders.openWhole(folders.listedFolder)
        }
        onDismissed: dock.closeFolder()
    }

    // The name of the tile under the pointer.
    property var labelledTile: null

    DockLabel {
        visible: dock.looks.label !== undefined && opacity > 0
        looks: dock.looks.label ?? ({})
        dockPosition: dock.position
        font: dock.settings.theme.fonts.dock_label ?? ({})
        text: dock.labelledTile?.labelText ?? ""
        fadeDuration: dock.hidesItself ? dock.hideDuration : (dock.looks.label?.fade_out_ms ?? 0)
        // Not during a resize, when tiles pass under the pointer unpointed.
        wanted: (dock.labelledTile?.hovered ?? false) && dock.draggedIconSize === 0

        readonly property var tile: dock.labelledTile
        readonly property real gap: dock.looks.label?.gap ?? 0
        x: !tile ? 0 : dock.position === "left" ? tile.x + tile.width + gap
            : dock.atRight ? tile.x - gap - width
            : Math.round(tile.x + tile.width / 2 - width / 2)
        y: !tile ? 0 : dock.sideways ? Math.round(tile.y + tile.height / 2 - height / 2) : tile.y - gap - height
    }
}
