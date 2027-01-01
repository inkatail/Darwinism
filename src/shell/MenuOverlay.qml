// The full-screen, transparent window open menus live in; a press outside
// the menu closes it. One rectangle (`passX` and so on, the panel) is left
// out, so the panel's titles can still switch menus while one is open.
//
// A menu opens at once and goes away as [animation.menu_close] says: a
// chosen item blinks, then the menu fades. Whoever sets `open` keeps the
// menu's place until it has faded (`visible` turns false then); the items
// it shows stay as they were when it closed, whatever the choice changes.
// While it fades, the pointer and keys already reach what is underneath.
//
// A `popover` (a component; PanelTitle.qml) is shown instead of the items:
// made in the same box, kept while the same one is shown, and gone
// with the menu the same way.

import QtQuick
import Quickshell
import Quickshell.Wayland
import "ThemeValues.js" as ThemeValues

PanelWindow {
    id: overlay

    required property var settings

    property bool open: false

    property var items: []
    // What the box shows: the items, held still once the menu closes.
    property var shownItems: []
    onItemsChanged: {
        if (open) {
            shownItems = items
        }
    }
    property Component popover: null
    // A MenuSearch.qml for the menu to have at its top, or null. What is
    // marked in its results is pointed out in its own menu, which opens as
    // well, where `placeOfTitle` (a function of a title) says.
    property var search: null
    property var placeOfTitle: title => 0
    signal resultChosen(var result)

    property real menuX: 0
    property real menuY: 0
    // Whether the menu hangs from something along its whole top edge.
    property bool squareTop: false
    // `looks` overrides the theme's [menu]; `pointerScreenX` places a pointer
    // on the bottom edge, in screen coordinates (negative: none).
    property var looks: settings.theme.menu
    property real pointerScreenX: -1
    // The edge it is on: "bottom", or "left" or "right" at pointerScreenY.
    property string pointerSide: "bottom"
    property real pointerScreenY: -1
    // The most height the menu may take (0: no limit; a longer one scrolls),
    // and whether a menu that scrolls opens at its end.
    property real mostMenuHeight: 0
    property bool startsAtEnd: false

    property real passX: 0
    property real passY: 0
    property real passWidth: 0
    property real passHeight: 0

    readonly property real menuHeight: popover !== null ? popoverBox.height : box.height
    readonly property real menuWidth: popover !== null ? popoverBox.width : box.width

    signal chosen(int id)
    signal blinkFinished()
    signal submenuWanted(int id)
    signal slid(int id, real value)
    // A slider's knob was let go.
    signal slideEnded(int id)
    signal dismissed()
    // Arrow keys past the menu's ends ask for its neighbour (-1 or 1).
    signal neighbourWanted(int direction)

    // --- Going away ---------------------------------------------------------------

    // { kind: "fade" | "none", duration_ms, curve, blink_ms }
    readonly property var closeMotion: (settings.theme.animation ?? ({})).menu_close ?? ({})
    readonly property bool fades: closeMotion.kind !== "none"
    readonly property int fadeDurationMs: (closeMotion.duration_ms ?? 0) > 0 ? closeMotion.duration_ms : 200
    readonly property int blinkMs: (closeMotion.blink_ms ?? 0) > 0 ? closeMotion.blink_ms : 70

    // The modifier keys held while the menu is open, which change items with
    // `alternates` (MenuBox.qml). Keys held before it opened are seen once
    // the pointer moves.
    property int modifiers: 0
    function modifierOf(key) {
        return key === Qt.Key_Alt ? Qt.AltModifier
             : (key === Qt.Key_Meta || key === Qt.Key_Super_L || key === Qt.Key_Super_R) ? Qt.MetaModifier : 0
    }

    // The highlight comes back for this long after the blink, before the fade.
    readonly property int blinkBackMs: closeMotion.blink_back_ms ?? 0

    // Set between a choice and the menu's closing, so the closing blinks.
    property bool justChosen: false
    // The menu whose chosen item is blinking.
    property var blinkingMenu: null
    property bool backAfterBlink: false

    WlrLayershell.namespace: "desktop-menu"
    visible: (open || goingAway.running) && keepShown.canShow
    KeepShown {
        id: keepShown
        target: overlay
    }

    onOpenChanged: {
        goingAway.stop()
        if (open) {
            shownItems = items
            modifiers = 0
            shown.opacity = 1
            takeKeys()
        } else if (fades) {
            if (justChosen && blinkMs > 0) {
                blinkingMenu = box.innermost()
                blinkingMenu.blinking = true
            }
            goingAway.start()
        } else if (justChosen) {
            blinkFinished()
        }
        justChosen = false
    }

    // The search field has the keyboard while there is one; what it does not
    // use comes back here.
    onSearchChanged: takeKeys()
    function takeKeys() {
        if (!open) {
            return
        }
        const field = box.searchBar?.field ?? null
        if (field !== null) {
            field.forceActiveFocus()
            field.selectAll()
        } else {
            keys.forceActiveFocus()
        }
    }

    // --- A press that drags into the menu ------------------------------------------
    //
    // A press on what opened the menu (a panel title, a dock icon held down)
    // keeps the pointer until it is released, so its owner passes the drag
    // on, as points in this window: the item under the pointer is marked,
    // and on release chosen, as on a Mac. Not once the menu has closed.

    function markAt(x, y) {
        if (!open) {
            return
        }
        const hit = box.rowAt(x - box.x, y - box.y)
        if (hit !== null && hit.index >= 0 && hit.menu.canBeMarked(hit.index)) {
            hit.menu.markRow(hit.index)
            return
        }
        // Off the items: nothing is marked, as nothing would be chosen.
        const menu = hit?.menu ?? box.innermost()
        menu.hoveredIndex = -1
        menu.waitingIndex = -1
    }

    // Whether there was an item to choose.
    function chooseAt(x, y) {
        if (!open) {
            return false
        }
        const hit = box.rowAt(x - box.x, y - box.y)
        if (hit === null || hit.index < 0 || !hit.menu.canBeMarked(hit.index)) {
            return false
        }
        hit.menu.markRow(hit.index)
        hit.menu.chooseMarked()
        return true
    }

    SequentialAnimation {
        id: goingAway
        // Without a blinking menu the pause is skipped.
        PauseAnimation {
            duration: overlay.blinkingMenu !== null ? overlay.blinkMs : 0
        }
        ScriptAction {
            script: {
                overlay.backAfterBlink = overlay.blinkingMenu !== null
                overlay.stopBlinking()
            }
        }
        PauseAnimation {
            duration: overlay.backAfterBlink ? overlay.blinkBackMs : 0
        }
        NumberAnimation {
            target: shown
            property: "opacity"
            to: 0
            duration: overlay.fadeDurationMs
            easing.type: ThemeValues.easing(overlay.closeMotion.curve ?? "ease-out")
        }
        // Stopped early, by opening again or by going away, it must not
        // leave a blink behind.
        onStopped: overlay.stopBlinking()
    }

    function stopBlinking() {
        if (blinkingMenu !== null) {
            blinkingMenu.blinking = false
            blinkingMenu = null
            blinkFinished()
        }
    }

    anchors {
        left: true
        right: true
        top: true
        bottom: true
    }
    // Cover panels too, so that window positions are screen positions.
    exclusionMode: ExclusionMode.Ignore
    WlrLayershell.layer: WlrLayer.Overlay
    WlrLayershell.keyboardFocus: open ? WlrKeyboardFocus.Exclusive : WlrKeyboardFocus.None
    color: "transparent"

    // Nothing while the menu fades, so a press goes straight through.
    mask: Region {
        item: overlay.open ? everything : null

        Region {
            x: overlay.passX
            y: overlay.passY
            width: overlay.passWidth
            height: overlay.passHeight
            intersection: Intersection.Subtract
        }
    }

    MouseArea {
        id: everything
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
        onPressed: overlay.dismissed()
    }

    Item {
        id: keys
        focus: true
        Keys.onReleased: event => released(event)
        Keys.onPressed: event => pressed(event)

        // A key pressed in the search field. What it types or moves in the
        // text there is left to it.
        function pressedInSearch(event) {
            const search = overlay.search
            const searching = search.searching
            if (searching && event.key === Qt.Key_Down) {
                event.accepted = search.moveMark(1)
            } else if (searching && event.key === Qt.Key_Up) {
                event.accepted = search.moveMark(-1)
            } else if (searching && (event.key === Qt.Key_Return || event.key === Qt.Key_Enter)) {
                if (search.markedResult !== null) {
                    overlay.resultChosen(search.markedResult)
                }
                event.accepted = true
            } else if (event.key === Qt.Key_Escape || overlay.modifierOf(event.key) !== 0
                       || (search.text === "" && [Qt.Key_Down, Qt.Key_Up, Qt.Key_Left, Qt.Key_Right, Qt.Key_Home,
                                                  Qt.Key_End, Qt.Key_PageUp, Qt.Key_PageDown, Qt.Key_Return,
                                                  Qt.Key_Enter].includes(event.key))) {
                pressed(event)
            }
        }

        function released(event) {
            overlay.modifiers &= ~overlay.modifierOf(event.key)
        }
        function pressed(event) {
            if (overlay.modifierOf(event.key) !== 0) {
                overlay.modifiers |= overlay.modifierOf(event.key)
                event.accepted = true
                return
            }
            const menu = box.innermost()
            if (menu.slideByKey(event.key, (event.modifiers & (Qt.ControlModifier | Qt.MetaModifier)) !== 0)) {
                event.accepted = true
                return
            }
            if (event.key === Qt.Key_Escape) {
                overlay.dismissed()
            } else if (event.key === Qt.Key_Down) {
                menu.moveMark(1)
            } else if (event.key === Qt.Key_Up) {
                menu.moveMark(-1)
            } else if (event.key === Qt.Key_Home) {
                menu.markEnd(-1)
            } else if (event.key === Qt.Key_End) {
                menu.markEnd(1)
            } else if (event.key === Qt.Key_PageUp) {
                menu.markPage(-1)
            } else if (event.key === Qt.Key_PageDown) {
                menu.markPage(1)
            } else if (event.key === Qt.Key_Right) {
                if (!menu.openMarkedSubmenu()) {
                    overlay.neighbourWanted(1)
                }
            } else if (event.key === Qt.Key_Left) {
                if (!menu.closeAsSubmenu()) {
                    overlay.neighbourWanted(-1)
                }
            } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter
                       || event.key === Qt.Key_Space) {
                menu.chooseMarked()
            } else if (event.text !== "" && event.text.trim() !== "" && (event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier)) === 0) {
                // Letters typed in quick succession mark the next matching item.
                keys.typed += event.text
                typedSoFar.restart()
                menu.markByName(keys.typed)
            } else {
                return
            }
            event.accepted = true
        }

        property string typed: ""
        Timer {
            id: typedSoFar
            interval: 1000
            onTriggered: keys.typed = ""
        }
    }
    // What fades: the menu, or a popover in its box.
    Item {
        id: shown
        anchors.fill: parent

        MenuBox {
            id: box
            visible: overlay.popover === null
            layer.enabled: goingAway.running
            settings: overlay.settings
            looks: overlay.looks
            pointerX: overlay.pointerScreenX >= 0 ? overlay.pointerScreenX - x : -1
            pointerSide: overlay.pointerSide
            pointerY: overlay.pointerScreenY >= 0 ? overlay.pointerScreenY - y : -1
            items: overlay.shownItems
            search: overlay.search
            onResultChosen: result => overlay.resultChosen(result)
            onSearchBarChanged: overlay.takeKeys()
            x: Math.max(0, Math.min(overlay.menuX, overlay.width - width))
            y: overlay.menuY
            still: !overlay.open
            modifiers: overlay.modifiers
            onModifiersSeen: held => { overlay.modifiers = held }
            squareTopLeft: overlay.squareTop
            squareTopRight: overlay.squareTop
            mostHeight: overlay.mostMenuHeight
            startsAtEnd: overlay.startsAtEnd
            onChosen: id => {
                overlay.justChosen = true
                overlay.chosen(id)
                // Not closed by the choice after all (a checkable item, say).
                overlay.justChosen = false
            }
            onSubmenuWanted: id => overlay.submenuWanted(id)
            onSlid: (id, value) => overlay.slid(id, value)
            onSlideEnded: id => overlay.slideEnded(id)
        }

        Connections {
            target: box.searchBar
            function onKeyPressed(event) { keys.pressedInSearch(event) }
            function onKeyReleased(event) { keys.released(event) }
        }

        // The menu with the marked result, and the arrow beside it.
        MenuBox {
            id: pointedBox
            readonly property var result: overlay.search?.markedResult ?? null
            visible: result !== null
            settings: overlay.settings
            looks: overlay.looks
            still: true
            squareTopLeft: overlay.squareTop
            squareTopRight: overlay.squareTop
            mostHeight: overlay.mostMenuHeight
            items: result?.title.menuItems ?? []
            x: result === null ? 0 : Math.max(0, Math.min(overlay.placeOfTitle(result.title), overlay.width - width))
            y: overlay.squareTop ? overlay.menuY : overlay.menuY + box.height - height
            onResultChanged: Qt.callLater(pointOut)
            function pointOut() {
                if (result === null) {
                    return
                }
                showPath(result.path)
                const row = innermost().markedRowIn(shown)
                if (row !== null && searchPointer.item !== null) {
                    searchPointer.x = row.x + row.width - searchPointer.item.looks.overlap
                    searchPointer.y = Math.ceil(row.y + (row.height - searchPointer.item.height) / 2)
                    searchPointer.item.popUp()
                }
            }
        }
        Loader {
            id: searchPointer
            visible: pointedBox.visible
            active: overlay.search?.looks.pointer !== undefined
            sourceComponent: MenuSearchPointer {
                looks: overlay.search.looks.pointer
                themeDirectory: overlay.settings.theme_directory
            }
        }

        Item {
            id: popoverBox
            visible: overlay.popover !== null
            layer.enabled: goingAway.running
            width: popoverContents.item?.implicitWidth ?? 0
            height: popoverContents.item?.implicitHeight ?? 0
            x: Math.max(0, Math.min(overlay.menuX, overlay.width - width))
            y: overlay.menuY

            BoxFrame {
                looks: overlay.looks
                themeDirectory: overlay.settings.theme_directory
                squareTopLeft: overlay.squareTop
                squareTopRight: overlay.squareTop
            }
            // A press on the box, outside what the popover takes, must not close it.
            MouseArea {
                anchors.fill: parent
                acceptedButtons: Qt.AllButtons
            }
            Loader {
                id: popoverContents
                sourceComponent: overlay.popover
            }
        }
    }
}
