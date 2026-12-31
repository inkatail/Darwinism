// The Notification Center's "list": a panel at the screen's side, grouped by
// program, holding those whose banners went unanswered. `toggle()` opens and
// closes it; Banners.qml keeps the notifications, and NotificationColumn.qml
// or NotificationEntries.qml draws them. Theme:
// [notifications.list], [animation.notification_list]; wording: the
// config's [notifications].
//
// It comes in one of two ways. With "slide", the list slides in over the
// desktop. With "push", it lies still at the screen's edge and the desktop
// slides off it, as on OS X 10.9: the compositor moves the desktop's picture,
// icons and windows aside (src/compositor/desktop-aside), and here the list
// is uncovered in step, while the menu bar and dock stay where they are.

import QtQuick
import Quickshell
import Quickshell.Wayland
import Shell.Native
import qs
import "../../ThemeValues.js" as ThemeValues

PanelWindow {
    id: list

    required property var settings
    required property var banners
    property var choices: null
    property var fullScreen: null
    // Points at the foot that the dock covers.
    property real roomBelow: 0

    // What another variant may change (ListWithLauncher.qml): the list's looks,
    // and something of its own above the notifications.
    property var ownLooks: ({})
    property Component above: null

    readonly property var theme: settings.theme
    readonly property var looks: Object.assign({}, (theme.notifications ?? ({})).list ?? ({}), ownLooks)
    readonly property var words: settings.config.notifications ?? ({})
    readonly property string themeDirectory: settings.theme_directory
    readonly property var motion: (theme.animation ?? ({})).notification_list ?? ({ kind: "none" })
    readonly property var sections: entries.sections

    // [notifications.list] layout = "sections": OS X 10.9's list
    // (NotificationColumn.qml).
    readonly property bool inSections: looks.layout === "sections" && above === null

    property bool open: false
    function toggle() {
        open = !open
    }
    // Set for the next opening: the Do Not Disturb row starts in view.
    property bool showsQuietRow: false
    function openAtQuietRow() {
        open = false
        showsQuietRow = true
        open = true
    }

    readonly property bool pushes: motion.kind === "push"
    DesktopAside {
        id: desktopAside
        // A press on the desktop beside the list brings it home.
        onPressed: screenName => {
            if (screenName === list.screen.name) {
                list.open = false
            }
        }
    }
    // The list lies under the desktop, whose slide alone uncovers it, as on
    // OS X, where the Dock moves every window in one update of the screen.
    // Without the compositor's plugin the list uncovers itself in step.
    readonly property bool underDesktop: pushes && desktopAside.underDesktop
    readonly property string edgeNamespace: "desktop-notifications-edge"
    function placeUnder() {
        desktopAside.keepUnder(pushes ? ["desktop-notifications"] : [], pushes ? [edgeNamespace] : [])
    }
    onPushesChanged: placeUnder()
    Component.onCompleted: {
        if (pushes) {
            placeUnder()
        }
    }
    onOpenChanged: {
        if (pushes) {
            desktopAside.move(screen.name, open ? -width : 0,
                              motion.duration_ms ?? 200, motion.curve ?? "ease-in-out")
        }
    }

    property real shown: open ? 1 : 0
    Behavior on shown {
        NumberAnimation {
            duration: list.motion.kind === "none" ? 0 : (list.motion.duration_ms ?? 200)
            easing.type: ThemeValues.easing(list.motion.curve)
        }
    }
    readonly property bool showing: shown > 0
    onShowingChanged: entries.tuckAway()
    // Another variant takes this one's place: the desktop comes home first.
    Component.onDestruction: {
        if (pushes) {
            if (open) {
                desktopAside.move(screen.name, 0, 0, "linear")
            }
            desktopAside.keepUnder([], [])
        }
    }
    // Pushed aside, the desktop uncovers the list from the first frame of its
    // slide, so the list's window is kept made, drawing nothing and letting
    // the pointer through while the list is shut: made as the slide began,
    // its first frame came a tenth of a second late, and the desktop
    // uncovered the bare screen until then.
    visible: (showing || pushes) && keepShown.canShow
    KeepShown {
        id: keepShown
        target: list
    }
    mask: Region {
        item: shownPart
    }

    // Ignores reserved room (or it would end above the dock); shell.qml keeps
    // the dock in front of it while it shows.
    anchors {
        top: true
        bottom: true
        right: true
    }
    margins.top: theme.panel?.height ?? 0
    implicitWidth: looks.width ?? 300
    exclusionMode: ExclusionMode.Ignore
    WlrLayershell.namespace: "desktop-notifications"
    // Under the desktop it stays where it is: a full-screen window slides aside
    // like any other.
    WlrLayershell.layer: fullScreen?.active && !underDesktop ? WlrLayer.Overlay : WlrLayer.Top
    WlrLayershell.keyboardFocus: open && inSections ? WlrKeyboardFocus.Exclusive : WlrKeyboardFocus.None
    color: "transparent"

    NotificationEdge {
        list: list
    }

    // A press beside the list closes it.
    PanelWindow {
        screen: list.screen
        visible: list.open
        anchors {
            top: true
            bottom: true
            left: true
            right: true
        }
        margins.top: list.theme.panel?.height ?? 0
        margins.right: list.width
        exclusionMode: ExclusionMode.Ignore
        WlrLayershell.namespace: "darwinism-notifications-outside"
        WlrLayershell.layer: WlrLayer.Overlay
        color: "transparent"

        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
            onPressed: list.open = false
        }
    }

    // The part of the list in view, from its inner edge to the screen's.
    // Sliding, the whole list moves with it; pushed aside, the desktop's
    // edge uncovers a list that stays put.
    Item {
        id: shownPart
        // Whole points, as the desktop moves, so no seam opens between them.
        readonly property int covered: list.underDesktop ? 0 : Math.round((1 - list.shown) * list.width)
        x: parent.width - list.width + covered
        width: list.width - covered
        height: parent.height
        clip: list.pushes

        Item {
            id: slab
            x: list.pushes ? -(list.width - shownPart.width) : 0
            width: list.width
            height: parent.height

            Fill {
                anchors.fill: parent
                fill: list.looks.background ?? ({ color: "#303030" })
                themeDirectory: list.themeDirectory
            }

            Loader {
                id: sectionsLoader
                anchors.fill: parent
                active: list.inSections
                focus: list.inSections
                sourceComponent: NotificationColumn {
                    focus: true
                    Keys.onPressed: event => takeKey(event)
                    owner: list
                    roomBelow: list.roomBelow
                }
            }
            NotificationEntries {
                id: entries
                anchors.fill: parent
                visible: !list.inSections
                settings: list.settings
                banners: list.banners
                choices: list.choices
                looks: list.looks
                above: list.above
                quietSwitch: list.above === null
            }
        }

        // An optional shadow along the inner edge, colours listed from the
        // edge inwards: the desktop's own, when it slides aside.
        Row {
            Repeater {
                model: list.underDesktop ? [] : (list.looks.edge_shadow ?? [])
                Rectangle {
                    required property string modelData
                    width: 1
                    height: shownPart.height
                    color: ThemeValues.color(modelData)
                }
            }
        }
    }
}
