// The window overview: the desktop shrinks onto a stage over a backdrop and
// every window is laid out in view, grouped by program with its icon and
// name. A press on a window activates it; Escape, the key again or a press
// beside the windows closes. `toggle()` is the action "window_overview".
// Theme: [window_overview], [animation.window_overview]; with `drawn_by`
// a theme leaves the overview to the compositor.
//
// The windows are still pictures the compositor takes when the overview
// opens (the shell cannot see other programs' windows); each moves from
// its place on screen to its place in the overview (WindowOverviewLayout.js).
// A strip along the top shows every desktop, to switch to, add or remove;
// the count is [desktops] count among the user's choices.

import QtQuick
import QtQuick.Effects
import Quickshell
import Quickshell.Wayland
import Shell.Native
import "ApplicationEntry.js" as ApplicationEntry
import "ApplicationName.js" as ApplicationName
import "ThemeValues.js" as ThemeValues
import "WindowOverviewLayout.js" as Layout
import "WindowTitle.js" as WindowTitle

PanelWindow {
    id: overview

    IconSource {
        id: themeIcons
        choices: overview.userChoices
    }

    required property var settings
    // What the desktop shows behind its windows.
    property var desktopFill: settings.theme.desktop.background
    // For reading and changing the number of desktops.
    required property var userChoices
    // The dock's `restingHeight`, `sideways` and `atRight`; null without one.
    property var dock: null
    // The Dashboard's `lastPicture`; null without one.
    property var dashboard: null

    readonly property var theme: settings.theme
    readonly property var looks: theme.window_overview ?? ({})
    readonly property var motion: (theme.animation ?? ({})).window_overview ?? ({})
    readonly property var words: settings.config.window_overview ?? ({})
    readonly property string themeDirectory: settings.theme_directory
    readonly property bool showGroupIcons: userChoices.value("window_overview", "show_group_icons") ?? true
    readonly property bool dashboardEnabled: userChoices.value("desktops", "dashboard") ?? (settings.config.desktops?.dashboard ?? true)
    // A dragged window shrinks as it nears the strip, not at once.
    readonly property bool shrinksOnTheWay: looks.drag_shrinks_on_the_way ?? false
    readonly property int configuredDesktops: Math.max(1, userChoices.value("desktops", "count") ?? settings.config.desktops?.count ?? 1)
    readonly property int configuredSpaces: configuredDesktops + (dashboardEnabled ? 1 : 0)
    readonly property int firstMovableSpace: dashboardEnabled ? 1 : 0
    property var fullscreenSpaceIndices: []
    function isFullscreenSpace(index) {
        return overview.fullscreenSpaceIndices.includes(index)
    }
    readonly property int normalDesktopCount: {
        let count = 0
        for (let i = firstMovableSpace; i < desktopCount; i++) {
            if (!fullscreenSpaceIndices.includes(i)) {
                count += 1
            }
        }
        return Math.max(1, count)
    }
    function spaceLabel(index) {
        if (overview.dashboardEnabled && index === 0) {
            return "Dashboard"
        }
        if (overview.isFullscreenSpace(index)) {
            const wins = windowsOn(index)
            if (wins.length > 0) {
                const entry = ApplicationEntry.of(DesktopEntries, wins[0].appId)
                return ApplicationName.of(entry, overview.userChoices) || wins[0].title || "Full Screen"
            }
            return "Full Screen"
        }
        let n = 0
        for (let i = overview.firstMovableSpace; i <= index; i++) {
            if (!overview.isFullscreenSpace(i)) {
                n += 1
            }
        }
        return overview.normalDesktopCount === 1
            ? (overview.words.desktop_name ?? "Desktop")
            : (overview.words.desktop_numbered_name ?? "Desktop %1").replace("%1", Math.max(1, n))
    }

    // --- Opening and closing ----------------------------------------------------

    // Open, or on its way there; `shown` follows from 0 to 1 and back.
    // During a 1:1 trackpad swipe, `scrubbing` drives `shown` directly without
    // animation; on release `settleAnim` smoothly finishes to 0 or 1.
    property bool open: false
    property bool scrubbing: false
    property bool catchingUp: false
    property real scrubProgress: 0
    property bool pendingScrub: false
    property bool pendingScrubEnded: false
    property bool pendingCommit: false
    property bool waitingWarmup: false
    property real shown: 0
    NumberAnimation {
        id: catchupAnim
        target: overview
        property: "shown"
        duration: 90
        easing.type: Easing.OutCubic
        onFinished: {
            if (overview.catchingUp) {
                overview.catchingUp = false
                if (overview.scrubbing) {
                    overview.shown = overview.scrubProgress
                }
            }
        }
    }
    NumberAnimation {
        id: settleAnim
        target: overview
        property: "shown"
        duration: overview.motion.duration_ms ?? 250
        easing.type: ThemeValues.easing(overview.motion.curve ?? "ease-in-out")
    }
    function startPreparedSettle() {
        if (!waitingWarmup) {
            return
        }
        waitingWarmup = false
        warmupTimer.stop()
        settleAnim.start()
    }
    Timer {
        id: warmupTimer
        interval: 16
        repeat: false
        onTriggered: overview.startPreparedSettle()
    }
    function settleTo(targetValue, fromGesture) {
        catchupAnim.stop()
        catchingUp = false
        waitingWarmup = false
        warmupTimer.stop()
        settleAnim.stop()
        const distance = Math.abs(shown - targetValue)
        if (distance < 0.001) {
            shown = targetValue
            return
        }
        settleAnim.easing.type = fromGesture
            ? Easing.OutCubic
            : ThemeValues.easing(overview.motion.curve ?? "ease-in-out")
        const baseDuration = fromGesture ? 190 : (overview.motion.duration_ms ?? 250)
        if (shown === 0 && targetValue > 0) {
            shown = 0.001
            settleAnim.from = 0.001
            settleAnim.to = targetValue
            settleAnim.duration = Math.max(120, Math.round(baseDuration * (targetValue - 0.001)))
            waitingWarmup = true
            warmupTimer.restart()
            return
        }
        settleAnim.from = shown
        settleAnim.to = targetValue
        settleAnim.duration = Math.max(120, Math.round(baseDuration * distance))
        settleAnim.start()
    }
    function finishGesture(commit) {
        if (open !== commit) {
            open = commit
        }
        scrubbing = false
        settleTo(commit ? 1 : 0, true)
    }
    onOpenChanged: {
        overviewGesture.setOpen(open)
        if (!open) {
            chooseWayOut()
            pendingScrub = false
            pendingScrubEnded = false
            draggedSpace = -1
            draggedSpaceSlot = -1
        }
        if (!scrubbing) {
            settleTo(open ? 1 : 0, false)
        }
    }
    // While true, the dock is kept in front of it.
    readonly property bool showing: open || scrubbing || shown > 0
    onShowingChanged: {
        if (!showing) {
            onlyAppIds = null
            documents = []
            allWindows = []
            zoomedSpace = -1
            originalSpace = -1
            chosenSpace = -1
        }
    }

    // --- Going to and from another space -------------------------------------------
    //
    // A space other than the one on the stage grows out of its picture in the strip
    // when it is chosen. One without a desktop (the dashboard, a full-screen window)
    // shrinks into its picture when the overview opens from it, and the first desktop
    // takes the stage.

    readonly property bool spacesZoom: (looks.strip?.spaces_zoom ?? false) && !programsOnly
    // -1 for none: the one between its picture and the full screen, the one the
    // overview was opened from when it is not on the stage, and the one to go to.
    property int zoomedSpace: -1
    property int originalSpace: -1
    property int chosenSpace: -1
    readonly property int markedSpace: chosenSpace >= 0 ? chosenSpace : originalSpace >= 0 ? originalSpace : currentDesktop
    // How far the stage and the strip are in place: they stand still while a space moves.
    readonly property real settled: zoomedSpace >= 0 ? 1 : shown

    // On the way to a space where the dock is out of sight.
    readonly property bool leavingDock: !open && zoomedSpace >= 0 && !hasDesktop(zoomedSpace)

    function hasDesktop(index) {
        return index >= firstMovableSpace && !isFullscreenSpace(index)
    }
    // Puts the first desktop on the stage in place of a space without one.
    function leaveStageToDesktop() {
        originalSpace = -1
        if (!spacesZoom || hasDesktop(currentDesktop)) {
            return
        }
        for (let index = firstMovableSpace; index < desktopCount; index++) {
            if (hasDesktop(index)) {
                originalSpace = currentDesktop
                followDesktop(index)
                return
            }
        }
    }
    function chooseWayOut() {
        if (!spacesZoom) {
            return
        }
        const target = markedSpace
        zoomedSpace = target !== currentDesktop ? target : -1
        desktops.showAtOnce(target)
    }

    OverviewGesture {
        id: overviewGesture
        onGestureStarted: {
            settleAnim.stop()
            if (overview.pendingScrub) {
                overview.pendingScrubEnded = false
                return
            }
            if (!overview.open && overview.allWindows.length === 0) {
                if (pictures.takeOverview === undefined) {
                    return
                }
                overview.pendingScrub = true
                overview.pendingScrubEnded = false
                overview.scrubProgress = 0
                desktops.refresh()
                pictures.takeOverview(overview.pictureSide)
            } else {
                overview.scrubbing = true
                overview.scrubProgress = overview.shown
            }
        }
        onGestureUpdated: progress => {
            overview.scrubProgress = progress
            if (overview.scrubbing && !overview.catchingUp) {
                overview.shown = progress
            }
        }
        onGestureEnded: commit => {
            if (overview.pendingScrub) {
                overview.pendingScrub = false
                overview.pendingScrubEnded = true
                overview.pendingCommit = commit
                return
            }
            overview.finishGesture(commit)
        }
    }

    // The app IDs whose windows alone are shown, from every desktop; null
    // for all windows. Lasts until the overview has closed.
    property var onlyAppIds: null
    // What those programs had open lately, in a row under the windows:
    // [{ name, icon, command }].
    property var documents: []
    function showOnly(appIds, recentDocuments) {
        if (scrubbing || (open && !programsOnly)) {
            return
        }
        if (open && String(onlyAppIds) === String(appIds)) {
            open = false
            return
        }
        onlyAppIds = appIds
        documents = recentDocuments ?? []
        if (open) {
            pictures.takeOverview(pictureSide, "", programsOnly)
        } else {
            toggle()
        }
    }
    // How a theme shows one program's windows apart from the others: on the
    // darkened desktop, side by side. Without it, as all windows are shown.
    readonly property var programLooks: looks.programs_only ?? ({})
    readonly property bool programsOnly: onlyAppIds !== null && looks.programs_only !== undefined
    readonly property var minimizedWindows: programsOnly ? allWindows.filter(window => window.minimized) : []
    // The part of the screen for the windows and the row of documents. It
    // reaches a little under the dock's upper edge.
    readonly property rect programStage: besideDock(programLooks.dock_overlap ?? 0)
    // The screen without the dock, except for `overlap` of it.
    function besideDock(overlap) {
        const room = Math.max(0, Math.round((dock?.restingHeight ?? 0) - overlap))
        if (dock?.sideways ?? false) {
            return Qt.rect(dock.atRight ? 0 : room, 0, stageWidth - room, stageHeight)
        }
        return Qt.rect(0, 0, stageWidth, stageHeight - room)
    }
    readonly property real programRowHeight: {
        if (!programsOnly || documents.length + minimizedWindows.length === 0) {
            return 0
        }
        const [least, most] = programLooks.documents_height ?? [128, 200]
        return Math.max(least, Math.min(most, Math.trunc(stageHeight * (programLooks.documents_share ?? 0.15))))
    }
    function toggle() {
        pendingScrub = false
        pendingScrubEnded = false
        if (scrubbing) {
            finishGesture(!open)
            return
        }
        if (open) {
            open = false
        } else {
            // Opens once the pictures have arrived (onOverviewTaken).
            if (pictures.takeOverview === undefined) {
                console.warn("window overview: the shell's native module is older than this file;",
                             "rebuild it and start the desktop again")
                return
            }
            // The settings window may have changed the count, unannounced.
            desktops.refresh()
            pictures.takeOverview(pictureSide, "", programsOnly)
        }
    }

    // All windows as the compositor listed them, most recently used last (on
    // top). Positions are relative to the shown desktop's corner, so a window
    // on the next desktop is a screen's width further right.
    property var allWindows: []

    // The desktop shown, the count and the screen width as they were when the
    // windows were listed, from the same answer so they cannot disagree.
    property int currentDesktop: 0
    property int desktopCount: 1
    property real screenWidth: 0

    function desktopOf(window) {
        return window.desktop ?? currentDesktop
    }

    function windowsOn(desktop) {
        return allWindows.filter(window => desktopOf(window) === desktop)
    }

    readonly property real stageWidth: width > 0 ? width : (screen?.width ?? 0)
    readonly property real stageHeight: height > 0 ? height : (screen?.height ?? 0)
    readonly property var windows: programsOnly ? allWindows.filter(window => !window.minimized)
        : onlyAppIds !== null ? allWindows : windowsOn(overview.currentDesktop)
    // Where a window is on its own desktop.
    function xOnOwnDesktop(window) {
        return window.x - (desktopOf(window) - currentDesktop) * screenWidth
    }
    readonly property var placement: programsOnly
        ? Layout.placeInCells(windows.map(window => Object.assign({}, window, { x: xOnOwnDesktop(window) })),
            Qt.rect(programStage.x, programStage.y, programStage.width, programStage.height - programRowHeight),
            Qt.size(stageWidth, stageHeight), programLooks)
        : Layout.place(windows, windowsArea,
        looks.most_window_scale ?? 0.85, looks.group_gap ?? 50,
        Qt.rect(0, 0, overview.stageWidth, overview.stageHeight))

    // Pictures are taken at this screen's size (the window has no size yet
    // when they are requested), capped so high-DPI screens don't snapshot and
    // copy multi-megapixel textures for small overview tiles.
    readonly property int pictureSide: Math.min(1280, Math.round(
        Math.max(screen?.width ?? 0, screen?.height ?? 0)
        * (looks.most_window_scale ?? 0.85) * (screen?.devicePixelRatio ?? 1)))

    // Without the program's name at its end.
    function titleOf(window) {
        const entry = ApplicationEntry.of(DesktopEntries, window.appId)
        return WindowTitle.of(window.title, [ApplicationName.of(entry, userChoices, window.appId), entry?.name, window.appId])
    }

    // Falls back to the generic program icon.
    function iconFor(entry) {
        return themeIcons.forEntry(entry, "application-x-executable")
    }

    WindowPictures {
        id: pictures
        folder: Quickshell.env("XDG_RUNTIME_DIR") + "/darwinism/window-pictures"
        screenName: overview.screen?.name ?? ""
    }
    Connections {
        target: pictures
        function onOverviewTaken(taken, shown) {
            if (overview.pendingScrubEnded && !overview.pendingCommit && !overview.open) {
                overview.pendingScrubEnded = false
                overview.pendingScrub = false
                return
            }
            overview.currentDesktop = shown?.current ?? desktops.current
            overview.desktopCount = shown?.count ?? desktops.count
            overview.fullscreenSpaceIndices = desktops.fullscreenSpaces.map(v => Number(v))
            overview.screenWidth = shown?.screenWidth ?? desktops.screenWidth
            overview.allWindows = overview.onlyAppIds === null ? taken
                : taken.filter(window => overview.onlyAppIds.includes(window.appId))
            overview.hoveredId = -1
            overview.leaveStageToDesktop()
            if (!overview.open) {
                overview.zoomedSpace = overview.originalSpace
            }
            if (overview.pendingScrub) {
                overview.pendingScrub = false
                overview.scrubbing = true
                if (overview.scrubProgress > 0.03) {
                    overview.catchingUp = true
                    catchupAnim.from = overview.shown
                    catchupAnim.to = overview.scrubProgress
                    catchupAnim.restart()
                } else {
                    overview.catchingUp = false
                    overview.shown = overview.scrubProgress
                }
            } else if (overview.pendingScrubEnded) {
                overview.pendingScrubEnded = false
                overview.finishGesture(overview.pendingCommit)
            } else {
                overview.open = true
            }
        }
    }

    // The compositor may switch desktops while the overview is open (swipe or
    // key); follow it, or the old desktop's windows stay on the stage.
    Connections {
        target: desktops
        function onChanged() {
            overview.fullscreenSpaceIndices = desktops.fullscreenSpaces.map(v => Number(v))
            const under = overview.originalSpace >= 0 ? overview.originalSpace : overview.currentDesktop
            if (overview.open && desktops.current !== under) {
                overview.originalSpace = -1
                overview.followDesktop(desktops.current)
                overview.leaveStageToDesktop()
            }
        }
    }

    // Switches the overview's desktop without asking for the windows again,
    // by shifting the origin all positions are relative to.
    function followDesktop(newDesktop) {
        const desktopsPassed = newDesktop - currentDesktop
        const shift_px = desktopsPassed * screenWidth
        allWindows = allWindows.map(window => Object.assign({}, window, {x: window.x - shift_px}))
        currentDesktop = newDesktop
        hoveredId = -1
    }

    // --- The desktops -----------------------------------------------------------

    Desktops {
        id: desktops
        screenName: overview.screen?.name ?? ""
        // Its windows have been moved away, so the last one is now empty.
        onGapClosed: overview.setDesktopCount(Math.max(1, overview.configuredDesktops - 1))
    }

    readonly property int mostDesktops: userChoices.value("desktops", "most") ?? 16

    // The compositor follows the setting shortly and unannounced, so the
    // pictures are taken again after a delay.
    function setDesktopCount(count) {
        userChoices.set("desktops", "count", count)
        afterCountChange.restart()
    }
    Timer {
        id: afterCountChange
        // Long enough for the session to rewrite the compositor's settings and the
        // compositor to reload them. Also used after moving a window.
        interval: 600
        onTriggered: {
            desktops.refresh()
            if (overview.open) {
                pictures.takeOverview(overview.pictureSide, "", overview.programsOnly)
            }
        }
    }

    function addDesktop() {
        if (overview.configuredDesktops < mostDesktops) {
            setDesktopCount(overview.configuredDesktops + 1)
        }
    }

    function removeDesktop(index) {
        if (!overview.isFullscreenSpace(index) && index >= overview.firstMovableSpace && overview.normalDesktopCount > 1) {
            desktops.closeGap(index, overview.firstMovableSpace)
        }
    }

    function moveSpace(from, to) {
        if (from === to || from < overview.firstMovableSpace || to < overview.firstMovableSpace ||
            from >= overview.desktopCount || to >= overview.desktopCount) {
            return
        }
        function mapIndex(i) {
            if (i === from) return to
            if (from < to && i > from && i <= to) return i - 1
            if (from > to && i >= to && i < from) return i + 1
            return i
        }
        const oldCurrent = overview.currentDesktop
        const newCurrent = mapIndex(oldCurrent)
        overview.allWindows = overview.allWindows.map(w => {
            const oldD = overview.desktopOf(w)
            const newD = mapIndex(oldD)
            const shift = ((newD - newCurrent) - (oldD - oldCurrent)) * overview.screenWidth
            return Object.assign({}, w, { desktop: newD, x: w.x + shift })
        })
        overview.fullscreenSpaceIndices = overview.fullscreenSpaceIndices.map(i => mapIndex(i))
        overview.currentDesktop = newCurrent
        desktops.moveSpace(from, to)
        afterCountChange.restart()
    }

    function goToDesktop(index) {
        if (spacesZoom) {
            chosenSpace = index
        } else {
            desktops.show(index)
        }
        open = false
    }

    // --- Taking a window to another desktop -------------------------------------
    //
    // Dragging a window's picture onto a desktop in the strip moves it there.

    // -1 for none.
    property int draggedId: -1
    property point dragOffset: Qt.point(0, 0)
    property point dragCursor: Qt.point(0, 0)
    property point dragAnchor: Qt.point(0, 0)
    property real dragStartY: 0
    property int dragTarget: -1
    property bool dragInStrip: false
    property int draggedSpace: -1
    property real draggedSpaceX: 0
    property int draggedSpaceSlot: -1

    function stripPictureX(index) {
        return (stageWidth - stripPictureWidth) / 2 + (index - (overview.desktopCount - 1) / 2) * stripPitch
    }

    // -1 for none.
    function desktopPictureAt(x, y) {
        const top = stripLooks.top ?? 22
        if (looks.strip === undefined || y < top || y > top + stripPictureHeight) {
            return -1
        }
        for (let index = overview.firstMovableSpace; index < overview.desktopCount; index++) {
            if (overview.isFullscreenSpace(index)) {
                continue
            }
            const left = stripPictureX(index)
            if (x >= left && x <= left + stripPictureWidth) {
                return index
            }
        }
        return -1
    }

    // Keeps the window's position relative to its desktop.
    function sendToDesktop(window, desktop) {
        const desktopsAway = desktop - desktopOf(window)
        if (desktopsAway === 0) {
            return
        }
        // The compositor counts from the desktop it shows.
        const stageAside = originalSpace >= 0 ? currentDesktop - originalSpace : 0
        desktops.placeWindow(window.id, window.x + (desktopsAway + stageAside) * overview.screenWidth, window.y,
                             window.width, window.height)
        afterCountChange.restart()
    }

    function choose(id) {
        chosenSpace = spacesZoom ? currentDesktop : -1
        pictures.focusWindow(id)
        open = false
    }

    // --- The window -------------------------------------------------------------

    visible: showing && keepShown.canShow
    KeepShown {
        id: keepShown
        target: overview
    }
    anchors {
        left: true
        right: true
        top: true
        bottom: true
    }
    exclusionMode: ExclusionMode.Ignore
    // Above windows (including fullscreen) and below overlays such as menus.
    WlrLayershell.layer: WlrLayer.Overlay
    // By this name the compositor puts it below the dock there.
    WlrLayershell.namespace: "darwinism-window-overview"
    WlrLayershell.keyboardFocus: open ? WlrKeyboardFocus.Exclusive : WlrKeyboardFocus.None
    color: "transparent"

    Item {
        anchors.fill: parent
        focus: true
        Keys.onEscapePressed: overview.open = false
    }

    // --- Backdrop and stage -----------------------------------------------------

    // The shrunk desktop, placed by shares of the screen size; or, with
    // stage_inset_share, in what the strip and the dock leave free.
    readonly property bool stageFits: looks.stage_inset_share !== undefined && !programsOnly
    readonly property rect stageRoom: {
        const free = besideDock(looks.stage_dock_overlap ?? 0)
        const above = stageHeight * baseStripScale + (looks.stage_strip_room ?? 0)
        return Qt.rect(free.x, free.y + above, free.width, Math.max(1, free.height - above))
    }
    readonly property real stageScale: programsOnly ? 1
        : stageFits ? stageRoom.height / Math.max(1, stageHeight) * (1 - 2 * looks.stage_inset_share)
        : (looks.stage_scale ?? 0.7)
    readonly property rect stage: stageFits ? Qt.rect(
        stageRoom.x + (stageRoom.width - stageWidth * stageScale) / 2,
        Math.floor(stageRoom.y + (stageRoom.height - stageHeight * stageScale) / 2),
        stageWidth * stageScale, stageHeight * stageScale) : Qt.rect(
        (stageWidth - stageWidth * stageScale) / 2,
        programsOnly ? 0 : stageHeight * (looks.stage_top_share ?? ((1 - stageScale) / 2)),
        stageWidth * stageScale, stageHeight * stageScale)

    // Where the windows may lie: between the desktop strip and the dock.
    readonly property rect windowsArea: {
        const side = looks.windows_side_margin ?? 30
        const [fromTop, fromFoot] = looks.windows_stage_insets ?? [0, 0]
        const top = stageFits ? stage.y + fromTop : stageHeight * (looks.windows_top_share ?? 0.2)
        const lowest = stageFits ? stage.y + stage.height - fromFoot
            : stageHeight * (looks.windows_bottom_share ?? 0.78)
        const bottom = documents.length > 0 ? documentRow.y - 24 : lowest
        return Qt.rect(side, top, stageWidth - 2 * side, bottom - top)
    }

    // Interpolates between the on-screen value and the overview value.
    function between(onScreen, inOverview) {
        return onScreen + (inOverview - onScreen) * settled
    }

    MouseArea {
        anchors.fill: parent
        onClicked: overview.open = false
    }

    Fill {
        anchors.fill: parent
        fill: overview.looks.backdrop ?? ({ color: "#303034" })
        themeDirectory: overview.themeDirectory
        // Opaque from the start, hiding the real windows; the full-screen stage
        // covers it at first.
    }

    Item {
        id: stageItem
        x: overview.between(0, overview.stage.x)
        y: overview.between(0, overview.stage.y)
        width: overview.stageWidth
        height: overview.stageHeight
        transformOrigin: Item.TopLeft
        scale: overview.stageWidth > 0 ? overview.between(1, overview.stageScale) : 1

        RectangularShadow {
            visible: overview.stageScale < 1 && overview.looks.stage_shadow !== undefined
            anchors.fill: parent
            color: ThemeValues.color(overview.looks.stage_shadow?.color ?? "#00000000")
            blur: (overview.looks.stage_shadow?.blur ?? 0) / overview.stageScale
            opacity: overview.settled
        }
        Fill {
            id: desktopFill
            anchors.fill: parent
            fill: overview.desktopFill
            themeDirectory: overview.themeDirectory
        }
        ShaderEffectSource {
            id: blurredStageSource
            visible: false
            sourceItem: desktopFill
            textureSize: Qt.size(Math.max(1, Math.round(overview.stageWidth / 2)),
                                 Math.max(1, Math.round(overview.stageHeight / 2)))
            smooth: true
            live: false
            function refresh() {
                if ((overview.looks.stage_blur ?? 0) > 0 && overview.stageWidth > 0 && overview.stageHeight > 0) {
                    scheduleUpdate()
                }
            }
            Component.onCompleted: refresh()
            Connections {
                target: desktopFill
                function onFillChanged() { blurredStageSource.refresh() }
                function onReadyChanged() { if (desktopFill.ready) blurredStageSource.refresh() }
                function onWidthChanged() { blurredStageSource.refresh() }
                function onHeightChanged() { blurredStageSource.refresh() }
            }
        }
        MultiEffect {
            readonly property real baseOffset: overview.theme.blur?.offset ?? 1.7
            readonly property real chosenOffset: overview.userChoices.value("blur", "offset") ?? baseOffset
            readonly property real blurScale: baseOffset > 0 ? chosenOffset / baseOffset : 1.0
            visible: (overview.looks.stage_blur ?? 0) > 0
            anchors.fill: parent
            source: blurredStageSource
            blurEnabled: visible
            blurMax: 64
            blur: Math.min(1, (3 * (overview.looks.stage_blur ?? 0) * blurScale) / 64)
            layer.enabled: visible
            layer.textureSize: Qt.size(Math.max(1, Math.round(overview.stageWidth / 2)),
                                       Math.max(1, Math.round(overview.stageHeight / 2)))
            opacity: overview.settled
        }
        Rectangle {
            visible: overview.programsOnly
            anchors.fill: parent
            color: ThemeValues.color(overview.programLooks.veil ?? "#00000080")
            opacity: overview.settled
        }
        Rectangle {
            visible: overview.looks.stage_veil !== undefined && overview.looks.stage_veil_edge === undefined
            anchors.fill: parent
            color: ThemeValues.color(overview.looks.stage_veil ?? "#00000000")
            opacity: overview.settled
        }
        // The same, from the middle to stage_veil_edge at the stage's sides.
        Canvas {
            visible: overview.looks.stage_veil !== undefined && overview.looks.stage_veil_edge !== undefined
            anchors.fill: parent
            opacity: overview.settled
            readonly property var colors: [overview.looks.stage_veil, overview.looks.stage_veil_edge]
            onColorsChanged: requestPaint()
            onWidthChanged: requestPaint()
            onHeightChanged: requestPaint()
            onVisibleChanged: if (visible) requestPaint()
            onPaint: {
                const context = getContext("2d")
                context.reset()
                const veil = context.createRadialGradient(width / 2, height / 2, 0, width / 2, height / 2, width / 2)
                colors.forEach((color, at) => veil.addColorStop(at, ThemeValues.color(color ?? "#00000000")))
                context.fillStyle = veil
                context.fillRect(0, 0, width, height)
            }
        }
    }

    // --- The strip of desktops --------------------------------------------------

    readonly property var stripLooks: looks.strip ?? ({})
    readonly property real baseStripScale: stripLooks.picture_scale ?? 0.1
    readonly property real baseStripGap: stripLooks.picture_gap ?? 40
    readonly property real maxStripRowWidth: Math.max(200, stageWidth - 80)
    readonly property real naturalStripRowWidth:
        overview.desktopCount * (stageWidth * baseStripScale) + Math.max(0, overview.desktopCount - 1) * baseStripGap
    readonly property real stripFit:
        naturalStripRowWidth > maxStripRowWidth ? maxStripRowWidth / naturalStripRowWidth : 1.0
    readonly property real stripPictureWidth: stageWidth * baseStripScale * stripFit
    readonly property real stripPictureHeight: stageHeight * baseStripScale * stripFit
    readonly property real stripPitch: stripPictureWidth + baseStripGap * stripFit
    readonly property bool stripCollapses: stripLooks.collapse_on_idle ?? false
    readonly property real stripCollapsedHeight: stripLooks.collapsed_height ?? 34
    readonly property real stripExpandedHeight: (stripLooks.top ?? 22) + stripPictureHeight + (stripLooks.bottom_padding ?? 38)
    readonly property bool stripWanted: !stripCollapses || (open && (stripHover.hovered || dragInStrip || draggedSpace !== -1))
    property real stripExpand: stripWanted ? 1 : 0
    Behavior on stripExpand {
        enabled: overview.stripCollapses
        NumberAnimation {
            duration: 200
            easing.type: Easing.OutCubic
        }
    }
    readonly property real stripBackdropHeight: stripCollapses
        ? (stripCollapsedHeight + stripExpand * (stripExpandedHeight - stripCollapsedHeight))
        : stripExpandedHeight

    // `mipmap`: shrunk to a tenth, it would otherwise shimmer.
    // `live: false`: wallpaper only needs re-capturing on change or open, not per animation frame.
    component SmallDesktop: ShaderEffectSource {
        id: smallDesktopSource
        sourceItem: desktopFill
        mipmap: true
        smooth: true
        live: false
        Component.onCompleted: scheduleUpdate()
        Connections {
            target: desktopFill
            function onFillChanged() { smallDesktopSource.scheduleUpdate() }
            function onReadyChanged() { if (desktopFill.ready) smallDesktopSource.scheduleUpdate() }
            function onWidthChanged() { smallDesktopSource.scheduleUpdate() }
            function onHeightChanged() { smallDesktopSource.scheduleUpdate() }
        }
        Connections {
            target: overview
            function onOpenChanged() { if (overview.open) smallDesktopSource.scheduleUpdate() }
        }
    }

    // A space with what is on it, at any size.
    component SpacePicture: Item {
        id: spacePicture
        required property int space

        SmallDesktop {
            anchors.fill: parent
        }
        Rectangle {
            visible: overview.dashboardEnabled && spacePicture.space === 0
            anchors.fill: parent
            color: ThemeValues.color("#18181ccc")
            DashboardBackdrop {
                visible: overview.settings.theme.dashboard !== undefined
                // As large as it is, so that its texture shrinks with it.
                width: overview.stageWidth
                height: overview.stageHeight
                transformOrigin: Item.TopLeft
                scale: overview.stageWidth > 0 ? parent.width / overview.stageWidth : 1
                layer.enabled: true
                layer.mipmap: true
                layer.smooth: true
                looks: overview.settings.theme.dashboard ?? ({})
                themeDirectory: overview.themeDirectory
            }

            // Its widgets as it was last seen.
            Image {
                anchors.fill: parent
                source: overview.dashboard?.lastPicture ?? ""
                cache: false
                smooth: true
                mipmap: true
            }
            // Miniature widget silhouettes so Dashboard is recognizable in the strip
            Row {
                visible: overview.stripLooks.dashboard_as_seen !== true
                anchors.centerIn: parent
                spacing: Math.max(2, parent.width * 0.04)
                Rectangle {
                    width: Math.max(6, spacePicture.width * 0.16)
                    height: width
                    radius: width / 2
                    color: ThemeValues.color("#ffffff2e")
                }
                Rectangle {
                    width: Math.max(8, spacePicture.width * 0.22)
                    height: Math.max(6, spacePicture.height * 0.22)
                    radius: 2
                    color: ThemeValues.color("#275b9c99")
                }
                Rectangle {
                    width: Math.max(6, spacePicture.width * 0.16)
                    height: Math.max(6, spacePicture.height * 0.24)
                    radius: 2
                    color: ThemeValues.color("#fef08a88")
                }
            }
        }
        Item {
            visible: !(overview.dashboardEnabled && spacePicture.space === 0)
            anchors.fill: parent
            clip: true

            Repeater {
                model: overview.windowsOn(spacePicture.space)

                Image {
                    required property var modelData
                    readonly property real scaleDown: overview.stageWidth > 0 ? spacePicture.width / overview.stageWidth : 0
                    // Positions are relative to the shown desktop; here, to its own.
                    x: (modelData.x - (spacePicture.space - overview.currentDesktop) * overview.screenWidth) * scaleDown
                    y: modelData.y * scaleDown
                    width: modelData.width * scaleDown
                    height: modelData.height * scaleDown
                    source: modelData.picture
                    cache: true
                    smooth: true
                    mipmap: true
                }
            }
        }
    }

    Item {
        id: strip
        visible: overview.looks.strip !== undefined && !overview.programsOnly
        opacity: overview.settled
        width: parent.width
        height: overview.stripBackdropHeight
        y: (overview.settled - 1) * (overview.stripLooks.slide ?? 30)
        clip: overview.stripCollapses

        HoverHandler {
            id: stripHover
        }

        Fill {
            visible: overview.stripLooks.background !== undefined
            width: parent.width
            height: overview.stripBackdropHeight
            fill: overview.stripLooks.background ?? ({ color: "#00000000" })
            themeDirectory: overview.themeDirectory
        }
        Rectangle {
            visible: overview.stripLooks.separator !== undefined
            y: overview.stripBackdropHeight - 1
            width: parent.width
            height: 1
            color: ThemeValues.color(overview.stripLooks.separator ?? "#00000000")
        }

        // Compact collapsed Spaces bar shown on Mojave/post-Yosemite until hovered.
        Item {
            visible: overview.stripCollapses && overview.stripExpand < 1
            opacity: Math.max(0, 1 - overview.stripExpand * 1.4)
            width: parent.width
            height: overview.stripCollapsedHeight

            Row {
                anchors.centerIn: parent
                spacing: 20

                Repeater {
                    model: overview.desktopCount

                    Item {
                        required property int index
                        readonly property bool current: index === overview.currentDesktop
                        width: collapsedLabel.width + 18
                        height: overview.stripCollapsedHeight - 8

                        Rectangle {
                            anchors.fill: parent
                            radius: 5
                            color: current
                                ? ThemeValues.color("#ffffff2e")
                                : (collapsedMouse.containsMouse ? ThemeValues.color("#ffffff18") : "transparent")
                        }
                        OverviewLabel {
                            id: collapsedLabel
                            anchors.centerIn: parent
                            text: overview.spaceLabel(index)
                        }
                        MouseArea {
                            id: collapsedMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            onClicked: overview.goToDesktop(parent.index)
                        }
                    }
                }
            }

            MouseArea {
                visible: overview.configuredDesktops < overview.mostDesktops
                anchors.right: parent.right
                anchors.rightMargin: 14
                anchors.verticalCenter: parent.verticalCenter
                width: 24
                height: 24
                onClicked: overview.addDesktop()

                Text {
                    anchors.centerIn: parent
                    text: "+"
                    color: ThemeValues.color("#ffffffcc")
                    font.pixelSize: 18
                    font.bold: true
                }
            }
        }

        Repeater {
            model: overview.desktopCount

            Item {
                id: desktopItem
                required property int index

                readonly property int displaySlot: {
                    if (overview.draggedSpace === -1 || desktopItem.index < overview.firstMovableSpace) {
                        return desktopItem.index
                    }
                    if (desktopItem.index === overview.draggedSpace) {
                        return overview.draggedSpaceSlot
                    }
                    if (overview.draggedSpace < overview.draggedSpaceSlot &&
                        desktopItem.index > overview.draggedSpace && desktopItem.index <= overview.draggedSpaceSlot) {
                        return desktopItem.index - 1
                    }
                    if (overview.draggedSpace > overview.draggedSpaceSlot &&
                        desktopItem.index >= overview.draggedSpaceSlot && desktopItem.index < overview.draggedSpace) {
                        return desktopItem.index + 1
                    }
                    return desktopItem.index
                }

                visible: !overview.stripCollapses || overview.stripExpand > 0
                opacity: overview.stripCollapses ? overview.stripExpand : 1
                z: overview.draggedSpace === desktopItem.index ? 10 : 0
                width: overview.stripPictureWidth
                height: overview.stripPictureHeight
                x: overview.draggedSpace === desktopItem.index
                    ? overview.draggedSpaceX
                    : overview.stripPictureX(desktopItem.displaySlot)
                y: overview.stripLooks.top ?? 22
                Behavior on x {
                    enabled: overview.draggedSpace !== -1 && overview.draggedSpace !== desktopItem.index
                    NumberAnimation {
                        duration: 180
                        easing.type: Easing.OutCubic
                    }
                }

                RectangularShadow {
                    readonly property var looks: overview.stripLooks.picture_shadow ?? ({})
                    visible: overview.stripLooks.picture_shadow !== undefined
                    z: -1
                    anchors.fill: parent
                    color: ThemeValues.color(looks.color ?? "#00000000")
                    blur: looks.blur ?? 0
                    offset: Qt.vector2d(0, looks.drop ?? 0)
                }
                SpacePicture {
                    anchors.fill: parent
                    space: desktopItem.index
                }
                Rectangle {
                    readonly property real lineWidth: overview.stripLooks.mark_width ?? 2
                    visible: desktopItem.index === overview.markedSpace || desktopItem.index === overview.dragTarget
                    anchors.fill: parent
                    anchors.margins: -lineWidth
                    color: "transparent"
                    border.width: lineWidth
                    border.color: ThemeValues.color(overview.stripLooks.mark_color ?? "#ffffff")
                }
                OverviewLabel {
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: parent.height + (overview.stripLooks.name_gap ?? 12)
                    face: overview.theme.fonts.window_overview_desktop ?? overview.labelFace
                    blurredShadow: overview.stripLooks.name_shadow ?? null
                    text: overview.spaceLabel(desktopItem.index)
                }

                // On a full-screen window's desktop, its program's icon.
                GroupIcon {
                    visible: overview.stripLooks.program_icon_size !== undefined
                        && overview.isFullscreenSpace(desktopItem.index) && source.toString() !== ""
                    size: overview.stripLooks.program_icon_size ?? 0
                    x: (parent.width - width) / 2
                    y: parent.height - height / 2 - (overview.stripLooks.program_icon_rise ?? 0)
                    source: {
                        const window = overview.windowsOn(desktopItem.index)[0]
                        return window === undefined ? ""
                            : overview.iconFor(ApplicationEntry.of(DesktopEntries, window.appId))
                    }
                }

                MouseArea {
                    id: desktopArea
                    anchors.fill: parent
                    hoverEnabled: true
                    property real pressedStripX: 0
                    property real itemStartX: 0
                    property bool wasDragged: false

                    readonly property bool canReorder:
                        desktopItem.index >= overview.firstMovableSpace
                        && (overview.desktopCount - overview.firstMovableSpace) > 1

                    onPressed: mouse => {
                        pressedStripX = mapToItem(strip, mouse.x, mouse.y).x
                        itemStartX = desktopItem.x
                        wasDragged = false
                    }
                    onPositionChanged: mouse => {
                        if (!pressed || !canReorder) {
                            return
                        }
                        const nowStripX = mapToItem(strip, mouse.x, mouse.y).x
                        const dx = nowStripX - pressedStripX
                        if (!wasDragged && Math.abs(dx) < 8) {
                            return
                        }
                        wasDragged = true
                        const minX = overview.stripPictureX(overview.firstMovableSpace)
                        const maxX = overview.stripPictureX(overview.desktopCount - 1)
                        const newX = Math.max(minX, Math.min(maxX, itemStartX + dx))
                        overview.draggedSpace = desktopItem.index
                        overview.draggedSpaceX = newX
                        const rawSlot = Math.round((newX - overview.stripPictureX(0)) / overview.stripPitch)
                        overview.draggedSpaceSlot = Math.max(overview.firstMovableSpace,
                            Math.min(overview.desktopCount - 1, rawSlot))
                    }
                    onReleased: {
                        if (wasDragged) {
                            const to = overview.draggedSpaceSlot
                            overview.draggedSpace = -1
                            overview.draggedSpaceSlot = -1
                            if (to >= overview.firstMovableSpace && to !== desktopItem.index) {
                                overview.moveSpace(desktopItem.index, to)
                            }
                        } else {
                            overview.goToDesktop(desktopItem.index)
                        }
                        wasDragged = false
                    }
                    onCanceled: {
                        overview.draggedSpace = -1
                        overview.draggedSpaceSlot = -1
                        wasDragged = false
                    }
                }

                // The remove button, on the picture's corner after the pointer rests a
                // while. The only desktop cannot be removed.
                readonly property var closeButton: overview.stripLooks.close_button ?? ({})
                property bool rested: false
                HoverHandler {
                    id: pointerOver
                    // The button overhangs the corner; the pointer there is still "on".
                    margin: (desktopItem.closeButton.size ?? 0) / 2
                    onHoveredChanged: {
                        desktopItem.rested = false
                        if (hovered) {
                            restingOnPicture.restart()
                        } else {
                            restingOnPicture.stop()
                        }
                    }
                }
                Timer {
                    id: restingOnPicture
                    interval: overview.stripLooks.close_delay_ms ?? 300
                    onTriggered: desktopItem.rested = true
                }
                readonly property bool canCloseSpace:
                    !overview.isFullscreenSpace(desktopItem.index)
                    && desktopItem.index >= overview.firstMovableSpace
                    && overview.normalDesktopCount > 1
                // Without the theme's picture, a plain round button.
                CloseCircle {
                    visible: overview.stripLooks.close_button === undefined && desktopItem.canCloseSpace && desktopItem.rested && overview.draggedSpace === -1
                    x: -width / 2
                    y: -height / 2
                    onClicked: overview.removeDesktop(desktopItem.index)
                }
                Image {
                    visible: overview.stripLooks.close_button !== undefined && desktopItem.canCloseSpace && desktopItem.rested && overview.draggedSpace === -1
                    source: overview.stripLooks.close_button !== undefined
                        ? "file://" + overview.themeDirectory + "/"
                            + (closeArea.pressed ? (desktopItem.closeButton.pressed ?? desktopItem.closeButton.image)
                                                 : desktopItem.closeButton.image)
                        : ""
                    width: desktopItem.closeButton.size ?? 0
                    height: desktopItem.closeButton.size ?? 0
                    x: -width / 2
                    y: -height / 2

                    MouseArea {
                        id: closeArea
                        anchors.fill: parent
                        onClicked: overview.removeDesktop(desktopItem.index)
                    }
                }
            }
        }

        // The add tile: a desktop picture with a plus that slides halfway out of
        // the far top corner when the pointer comes near.
        Item {
            id: addTile
            readonly property var tile: overview.stripLooks.add_tile ?? ({})
            readonly property bool wanted: nearCorner.containsMouse && overview.configuredDesktops < overview.mostDesktops
            // 0 hidden, 1 fully out.
            property real out: wanted ? 1 : 0
            Behavior on out {
                NumberAnimation {
                    duration: addTile.tile.slide_ms ?? 150
                }
            }

            visible: (!overview.stripCollapses || overview.stripExpand > 0) && out > 0
            opacity: overview.stripCollapses ? overview.stripExpand : 1
            width: overview.stripPictureWidth
            height: overview.stripPictureHeight
            x: strip.width - out * width * (tile.shown_share ?? 0.5)
            y: overview.stripLooks.top ?? 22

            SmallDesktop {
                anchors.fill: parent
                opacity: addTile.tile.opacity ?? 0.6
            }
            // Without the theme's picture, a plain plus.
            Text {
                visible: addTile.tile.image === undefined
                text: "+"
                color: "white"
                font.pixelSize: 28
                font.bold: true
                style: Text.Raised
                styleColor: "#80000000"
                x: (parent.width * (addTile.tile.shown_share ?? 0.5) - width) / 2
                anchors.verticalCenter: parent.verticalCenter
            }
            Image {
                source: addTile.tile.image !== undefined ? "file://" + overview.themeDirectory + "/" + addTile.tile.image : ""
                width: (addTile.tile.image_size ?? [24, 24])[0]
                height: (addTile.tile.image_size ?? [24, 24])[1]
                x: (parent.width * (addTile.tile.shown_share ?? 0.5) - width) / 2
                anchors.verticalCenter: parent.verticalCenter
            }
        }
        MouseArea {
            id: nearCorner
            width: overview.stripPictureWidth
            height: strip.height + (overview.stripLooks.name_gap ?? 12)
            x: strip.width - width
            hoverEnabled: true
            onClicked: overview.addDesktop()
        }
    }

    // Bold light text, with an optional dark shadow one row lower.
    readonly property var labelFace: theme.fonts.window_overview_label ?? theme.fonts.interface
    // An icon, over the theme's soft shadow picture if it has one: at its own
    // size, centred a little below the icon.
    component GroupIcon: Item {
        id: groupPicture
        property real size: 32
        property url source
        width: size
        height: size
        Image {
            readonly property var shadow: overview.looks.group_icon_shadow ?? ({})
            visible: overview.looks.group_icon_shadow?.image !== undefined
            source: visible ? "file://" + overview.themeDirectory + "/" + shadow.image : ""
            width: shadow.size ?? 0
            height: shadow.size ?? 0
            x: (parent.width - width) / 2
            y: (parent.height - height) / 2 + (shadow.drop ?? 0)
        }
        Image {
            anchors.fill: parent
            sourceSize: Qt.size(width * Screen.devicePixelRatio, height * Screen.devicePixelRatio)
            source: groupPicture.source
        }
    }
    component OverviewLabel: Item {
        id: label
        property string text: ""
        // Longer text is cut in its middle; 0 for no limit.
        property real mostWidth: 0
        property var face: overview.labelFace
        // { color, blur, drop } instead of the plain shadow; null for that.
        property var blurredShadow: null
        width: mostWidth > 0 ? Math.min(mostWidth, front.implicitWidth) : front.implicitWidth
        height: front.implicitHeight

        Text {
            visible: overview.looks.label_shadow_color !== undefined && label.blurredShadow === null
            y: 1
            width: parent.width
            elide: Text.ElideMiddle
            text: label.text
            color: ThemeValues.color(overview.looks.label_shadow_color ?? "#00000000")
            font: front.font
        }
        Text {
            id: front
            width: parent.width
            elide: Text.ElideMiddle
            text: label.text
            color: ThemeValues.color(overview.looks.label_color ?? "#ffffff")
            font.family: label.face.family
            font.pixelSize: label.face.size
            font.bold: label.face.bold ?? true
            layer.enabled: label.blurredShadow !== null
            layer.effect: MultiEffect {
                shadowEnabled: true
                shadowColor: ThemeValues.color(label.blurredShadow?.color ?? "#000000")
                shadowVerticalOffset: label.blurredShadow?.drop ?? 0
                blurMax: 8
                shadowBlur: Math.min(1, 2 * (label.blurredShadow?.blur ?? 0) / blurMax)
            }
        }
    }

    // --- The windows ------------------------------------------------------------

    // -1 for none.
    property int hoveredId: -1
    // The window that was in front; the last one is the most recently used.
    readonly property int frontId: windows.length > 0 ? windows[windows.length - 1].id : -1

    Repeater {
        model: overview.windows

        Item {
            id: windowItem
            required property var modelData
            readonly property var place: overview.placement.places[modelData.id]
                ?? ({ x: modelData.x, y: modelData.y, width: modelData.width, height: modelData.height })

            readonly property bool dragged: overview.draggedId === windowItem.modelData.id
            readonly property bool hovered: overview.hoveredId === windowItem.modelData.id
            readonly property string windowTitle: modelData.title
                || (ApplicationName.of(ApplicationEntry.of(DesktopEntries, modelData.appId), overview.userChoices)
                    ?? modelData.appId)
            readonly property real startScale: place.width > 0 ? modelData.width / place.width : 1
            readonly property real stripScale: overview.baseStripScale * overview.stripFit
            // Exact size this window has inside a Space preview thumbnail in the strip.
            readonly property real thumbScale: place.width > 0
                ? Math.max(0.05, Math.min(1.0, (modelData.width * stripScale) / place.width))
                : stripScale
            readonly property real grabScale: Math.min(1.0, Math.max(thumbScale, 0.92))
            readonly property real dragProgress: {
                if (!dragged) {
                    return 0
                }
                const targetY = (overview.stripLooks.top ?? 22) + overview.stripPictureHeight / 2
                const startY = Math.max(targetY + 1, overview.dragStartY)
                return Math.max(0, Math.min(1, (startY - overview.dragCursor.y) / (startY - targetY)))
            }
            readonly property real targetScale: dragged
                ? (overview.shrinksOnTheWay ? (grabScale + (thumbScale - grabScale) * dragProgress) : thumbScale)
                : overview.between(startScale, 1)
            property real shownDragScale: 1
            NumberAnimation {
                id: dragScaleAnim
                target: windowItem
                property: "shownDragScale"
                easing.type: Easing.OutCubic
            }
            onDraggedChanged: {
                dragScaleAnim.stop()
                if (dragged) {
                    shownDragScale = 1
                    dragScaleAnim.from = 1
                    dragScaleAnim.to = overview.shrinksOnTheWay ? grabScale : thumbScale
                    dragScaleAnim.duration = overview.shrinksOnTheWay ? 75 : 220
                    dragScaleAnim.start()
                }
            }
            onTargetScaleChanged: {
                if (dragged && overview.shrinksOnTheWay) {
                    dragScaleAnim.stop()
                    dragScaleAnim.from = shownDragScale
                    dragScaleAnim.to = grabScale + (thumbScale - grabScale) * dragProgress
                    dragScaleAnim.duration = 75
                    dragScaleAnim.start()
                }
            }
            x: dragged
                ? overview.dragCursor.x - overview.dragAnchor.x * shownDragScale
                : overview.between(overview.programsOnly ? overview.xOnOwnDesktop(modelData) : modelData.x, place.x)
            y: dragged
                ? overview.dragCursor.y - overview.dragAnchor.y * shownDragScale
                : overview.between(modelData.y, place.y)
            width: place.width
            height: place.height
            transformOrigin: Item.TopLeft
            scale: dragged ? shownDragScale : targetScale
            z: dragged ? 10 : (hovered ? 1 : 0)
            // One from another desktop comes into view where it is there.
            opacity: overview.programsOnly && overview.desktopOf(modelData) !== overview.currentDesktop
                ? overview.settled : 1

            // The shadow it has on the desktop, as much smaller as itself.
            RectangularShadow {
                readonly property var looks: overview.theme.window?.shadow ?? ({})
                readonly property string state: windowItem.modelData.id === overview.frontId ? "" : "_inactive"
                readonly property real share: windowItem.modelData.width > 0
                    ? windowItem.width / windowItem.modelData.width : 1
                visible: overview.looks.window_shadows === true && !(windowItem.modelData.fullscreen ?? false)
                anchors.fill: parent
                color: ThemeValues.color(looks["color" + state] ?? looks.color ?? "#00000000")
                blur: (looks["blur_radius" + state] ?? looks.blur_radius ?? 0) * share
                offset: {
                    const [x, y] = looks["offset" + state] ?? looks.offset ?? [0, 0]
                    return Qt.vector2d(x * share, y * share)
                }
            }
            Fill {
                readonly property real reach: overview.looks.selection_reach ?? 4
                visible: overview.hoveredId === windowItem.modelData.id && overview.open && overview.shown === 1
                    && overview.looks.selection !== undefined
                anchors.fill: parent
                anchors.margins: -reach
                fill: overview.looks.selection ?? ({ color: "#00000000" })
                themeDirectory: overview.themeDirectory
                opacity: overview.looks.selection_opacity ?? 1
            }
            Image {
                anchors.fill: parent
                source: windowItem.modelData.picture
                cache: true
                smooth: true
                mipmap: true
            }
            MouseArea {
                anchors.fill: parent
                hoverEnabled: true
                onEntered: overview.hoveredId = windowItem.modelData.id
                onExited: {
                    if (overview.hoveredId === windowItem.modelData.id) {
                        overview.hoveredId = -1
                    }
                }
                // Scale-drag starts on the first pixel moved (post-Yosemite behavior);
                // a tiny release outside the strip still activates the window.
                readonly property real dragStart: 1
                readonly property real clickSlop: 4
                // In screen coordinates, since the item itself moves with the drag.
                property point pressedAt: Qt.point(0, 0)
                property point pressedLocal: Qt.point(0, 0)
                property bool wasDragged: false
                property real maxMoved: 0

                onPressed: mouse => {
                    pressedAt = mapToItem(null, mouse.x, mouse.y)
                    pressedLocal = Qt.point(mouse.x, mouse.y)
                    wasDragged = false
                    maxMoved = 0
                }
                onPositionChanged: mouse => {
                    if (!pressed || overview.programsOnly) {
                        return
                    }
                    const now = mapToItem(null, mouse.x, mouse.y)
                    const moved = Qt.point(now.x - pressedAt.x, now.y - pressedAt.y)
                    const dist = Math.hypot(moved.x, moved.y)
                    if (dist > maxMoved) {
                        maxMoved = dist
                    }
                    if (!wasDragged && dist < dragStart) {
                        return
                    }
                    if (!wasDragged) {
                        overview.dragStartY = pressedAt.y
                        overview.dragAnchor = pressedLocal
                    }
                    wasDragged = true
                    overview.draggedId = windowItem.modelData.id
                    overview.dragCursor = now
                    overview.dragOffset = moved
                    overview.dragInStrip = now.y <= overview.stripExpandedHeight + 120 || moved.y < -12
                    overview.dragTarget = overview.desktopPictureAt(now.x, now.y)
                }
                onReleased: {
                    const shouldChoose = !wasDragged || (overview.dragTarget === -1 && maxMoved < clickSlop)
                    if (wasDragged && overview.dragTarget !== -1) {
                        overview.sendToDesktop(windowItem.modelData, overview.dragTarget)
                    }
                    overview.draggedId = -1
                    overview.dragOffset = Qt.point(0, 0)
                    overview.dragCursor = Qt.point(0, 0)
                    overview.dragAnchor = Qt.point(0, 0)
                    overview.dragStartY = 0
                    overview.dragInStrip = false
                    overview.dragTarget = -1
                    if (shouldChoose) {
                        overview.choose(windowItem.modelData.id)
                    }
                }
                onClicked: {}
            }
            // Under the pointer, a button on the corner closes the window
            // without going to it first.
            CloseCircle {
                visible: (overview.looks.close_button ?? true)
                    && overview.hoveredId === windowItem.modelData.id && overview.open && !windowItem.dragged
                // Inside the picture, so that the pointer on it is still on the window.
                x: 6
                y: 6
                onClicked: {
                    desktops.closeWindow(windowItem.modelData.id)
                    overview.hoveredId = -1
                }
            }
            Item {
                readonly property var labelLooks: overview.looks.hover_label ?? ({})
                readonly property real sidePadding: labelLooks.padding ?? 10
                visible: !overview.showGroupIcons && windowItem.hovered && overview.open
                    && !windowItem.dragged && overview.shown === 1 && windowItem.windowTitle !== ""
                enabled: false
                anchors.centerIn: parent
                width: Math.min(Math.max(40, parent.width - 20), hoverTitle.implicitWidth + 2 * sidePadding)
                height: labelLooks.height ?? (hoverTitle.implicitHeight + 8)

                Fill {
                    anchors.fill: parent
                    fill: parent.labelLooks.background ?? ({
                        color: "#dcdce0d6",
                        radius: 5,
                        border: { color: "#00000026", width: 1 }
                    })
                    themeDirectory: overview.themeDirectory
                }
                Text {
                    id: hoverTitle
                    readonly property var face: overview.theme.fonts.window_overview_label ?? overview.theme.fonts.interface
                    anchors.centerIn: parent
                    width: Math.min(implicitWidth, parent.width - 2 * parent.sidePadding)
                    elide: Text.ElideMiddle
                    text: windowItem.windowTitle
                    color: ThemeValues.color(parent.labelLooks.text_color ?? "#1d1d1f")
                    font.family: face.family
                    font.pixelSize: face.size
                    font.bold: face.bold ?? false
                }
            }
        }
    }

    // --- One program's windows: their names, and its documents ---------------------

    Repeater {
        model: overview.programsOnly ? overview.windows : []

        WindowNamePlate {
            id: windowName
            required property var modelData
            readonly property var place: overview.placement.places[modelData.id] ?? null
            readonly property bool roomForIt: place !== null && place.cellWidth >= (overview.programLooks.least_named_width ?? 110)
            visible: text !== "" && roomForIt
            opacity: overview.settled
            x: place === null ? 0 : place.cellX + Math.floor((place.cellWidth - width) / 2)
            y: place?.nameY ?? 0
            mostWidth: (place?.cellWidth ?? 0) - 2 * (overview.programLooks.cell_padding ?? 8) - 8
            text: overview.titleOf(modelData)
            looks: overview.programLooks
            face: overview.theme.fonts.window_overview_name ?? overview.labelFace
            color: overview.looks.label_color ?? "#ffffff"
            shadowColor: overview.programLooks.name_shadow_color ?? "#000000"
            themeDirectory: overview.themeDirectory
            plated: overview.hoveredId !== modelData.id
        }
    }
    Loader {
        active: overview.programRowHeight > 0
        opacity: overview.settled
        x: overview.programStage.x
        y: overview.programStage.y + overview.programStage.height
            - (overview.programLooks.documents_foot ?? 25) - overview.programRowHeight
        width: overview.programStage.width
        height: overview.programRowHeight
        sourceComponent: WindowOverviewDocuments {
            items: overview.minimizedWindows.map(window => ({ name: overview.titleOf(window), picture: window.picture, window: window.id }))
                .concat(overview.documents)
            looks: overview.programLooks
            face: overview.theme.fonts.window_overview_name ?? overview.labelFace
            labelColor: overview.looks.label_color ?? "#ffffff"
            labelShadowColor: overview.programLooks.name_shadow_color ?? "#000000"
            themeDirectory: overview.themeDirectory
            onChosen: item => {
                if (item.window !== undefined) {
                    overview.choose(item.window)
                } else {
                    Quickshell.execDetached(item.command)
                    overview.open = false
                }
            }
        }
    }

    // A round close button drawn without the theme: dark, with a light cross.
    component CloseCircle: Rectangle {
        id: circle
        signal clicked()
        width: 24
        height: 24
        radius: width / 2
        color: circleArea.pressed ? "#303030" : "#505050"
        border.color: "#e0e0e0"
        border.width: 2
        Text {
            anchors.centerIn: parent
            anchors.verticalCenterOffset: -1
            text: "×"
            color: "white"
            font.pixelSize: 18
            font.bold: true
        }
        // No hover of its own, so the window under it keeps the pointer's hover.
        MouseArea {
            id: circleArea
            anchors.fill: parent
            onClicked: circle.clicked()
        }
    }

    // --- Documents to choose from -------------------------------------------------

    Row {
        id: documentRow
        readonly property var row: overview.looks.documents ?? ({})
        readonly property real rowHeight: row.height ?? 128
        readonly property real itemWidth: Math.min(rowHeight * 1.25,
            overview.windowsArea.width / Math.max(1, overview.documents.length))

        visible: overview.documents.length > 0 && !overview.programsOnly
        opacity: overview.settled
        anchors.horizontalCenter: parent.horizontalCenter
        y: overview.stageHeight * (overview.looks.windows_bottom_share ?? 0.78) - rowHeight - (row.bottom_margin ?? 25)

        Repeater {
            model: overview.documents

            Item {
                id: documentItem
                required property var modelData
                width: documentRow.itemWidth
                height: documentRow.rowHeight

                Image {
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: Math.min(parent.width, parent.height - documentName.height)
                    height: width
                    sourceSize: Qt.size(width * Screen.devicePixelRatio, height * Screen.devicePixelRatio)
                    fillMode: Image.PreserveAspectFit
                    source: documentItem.modelData.icon
                }
                OverviewLabel {
                    id: documentName
                    anchors.bottom: parent.bottom
                    anchors.horizontalCenter: parent.horizontalCenter
                    mostWidth: documentItem.width - 8
                    text: documentItem.modelData.name
                }
                MouseArea {
                    anchors.fill: parent
                    onClicked: {
                        Quickshell.execDetached(documentItem.modelData.command)
                        overview.open = false
                    }
                }
            }
        }
    }
    Rectangle {
        visible: documentRow.visible
        opacity: overview.settled
        x: overview.windowsArea.x
        y: documentRow.y - 12
        width: overview.windowsArea.width
        height: 1
        color: ThemeValues.color(documentRow.row.line_color ?? "#40ffffff")
    }

    // --- Each program's icon and name, under its windows ------------------------

    // [window_overview], with what `wide_screen` changes from its width on.
    readonly property var groupLooks: looks.wide_screen !== undefined && stageWidth >= (looks.wide_screen.from ?? 0)
        ? Object.assign({}, looks, looks.wide_screen) : looks

    Repeater {
        model: overview.placement.groups

        Item {
            id: groupItem
            required property var modelData
            readonly property var entry: ApplicationEntry.of(DesktopEntries, modelData.appId)
            readonly property real iconSize: overview.groupLooks.group_icon_size ?? 32

            visible: overview.showGroupIcons
            // In front of the windows, also of the one under the pointer.
            z: 2
            opacity: overview.settled
            x: modelData.x
            y: modelData.y
            width: modelData.width
            height: modelData.height

            GroupIcon {
                id: groupIcon
                anchors.horizontalCenter: parent.horizontalCenter
                size: groupItem.iconSize
                y: parent.height - height / 2 - (overview.groupLooks.group_icon_rise ?? 5)
                source: overview.iconFor(groupItem.entry)
            }
            OverviewLabel {
                anchors.horizontalCenter: parent.horizontalCenter
                y: groupIcon.y + groupIcon.height + (overview.groupLooks.group_name_gap ?? 4)
                face: Object.assign({}, overview.labelFace, { size: overview.groupLooks.group_name_size ?? overview.labelFace.size })
                text: ApplicationName.of(groupItem.entry, overview.userChoices) ?? groupItem.modelData.appId
            }
        }
    }

    // --- The space on its way ------------------------------------------------------

    SpacePicture {
        readonly property real grown: 1 - overview.shown
        visible: overview.zoomedSpace >= 0 && overview.shown < 1
        // In front of the program icons.
        z: 20
        space: Math.max(0, overview.zoomedSpace)
        x: overview.stripPictureX(space) * (1 - grown)
        y: (overview.stripLooks.top ?? 22) * (1 - grown)
        width: overview.stripPictureWidth + (overview.stageWidth - overview.stripPictureWidth) * grown
        height: overview.stripPictureHeight + (overview.stageHeight - overview.stripPictureHeight) * grown
    }
}
