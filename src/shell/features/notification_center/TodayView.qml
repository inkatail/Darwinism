// The Notification Center's "today" variant: a panel that slides in over the
// desktop, with two pages, Today (TodayWidgets.qml) and Notifications. A press
// beside it or Escape closes it. Theme: [notifications.list], its colours for
// everything here, and [animation.notification_list]; a theme whose list
// pushes the desktop aside lends its time and curve, and this still slides.
//
// From Darwinism (github.com/Davit-2100/Darwinism, NotificationList.qml).

import QtQuick
import Quickshell
import Quickshell.Wayland
import qs
import "../../ThemeValues.js" as ThemeValues

PanelWindow {
    id: list

    required property var settings
    required property var banners
    required property var choices
    property var fullScreen: null
    // Given to every variant; this one lies over the dock.
    property real roomBelow: 0

    readonly property var theme: settings.theme
    readonly property var looks: (theme.notifications ?? ({})).list ?? ({})
    readonly property string themeDirectory: settings.theme_directory
    readonly property var motion: (theme.animation ?? ({})).notification_list ?? ({ kind: "none" })

    // Light text means a dark panel, whatever the theme is called.
    readonly property color textColor: ThemeValues.color(looks.text_color ?? "#ffffff")
    readonly property bool isDark: textColor.hslLightness > 0.5
    // [notifications] sidebar_style: "rounded" cards, or "square" for none.
    readonly property bool cards:
        (choices?.value("notifications", "sidebar_style") ?? "rounded") !== "square"
    readonly property color cardColor: isDark ? Qt.rgba(1, 1, 1, 0.08) : Qt.rgba(1, 1, 1, 0.78)
    readonly property color cardBorderColor: Qt.alpha(textColor, 0.1)
    readonly property real panelWidth: Math.max(looks.width ?? 320, 360)

    property string page: "today"
    readonly property var pages: [
        { id: "today", label: settings.config.notifications?.today_title ?? "Today" },
        { id: "notifications", label: settings.config.notifications?.list_title ?? "Notifications" }
    ]

    property bool open: false
    function toggle() {
        open = !open
    }
    // The Do Not Disturb row is always in view on the Today page.
    function openAtQuietRow() {
        page = "today"
        open = true
    }

    // Two fingers drag the panel out from the screen's edge, and back.
    property bool scrubbing: false
    property real scrubProgress: 0
    property real scrubPeak: 0
    property real scrubMin: 1
    property real shown: scrubbing ? scrubProgress : (open ? 1 : 0)
    Behavior on shown {
        enabled: !list.scrubbing
        NumberAnimation {
            duration: list.motion.kind === "none" ? 0 : (list.motion.duration_ms ?? 200)
            easing.type: ThemeValues.easing(list.motion.curve)
        }
    }
    readonly property bool showing: shown > 0 || scrubbing

    function fingerDeltaX(event) {
        const px = event.pixelDelta.x !== 0 ? event.pixelDelta.x : event.angleDelta.x * 0.5
        const py = event.pixelDelta.y !== 0 ? event.pixelDelta.y : event.angleDelta.y * 0.5
        return Math.abs(px) <= Math.abs(py) ? 0 : px
    }
    // Takes a wheel event; `outwards` is the sign of the motion that begins it.
    function scrub(event, outwards) {
        const dx = fingerDeltaX(event)
        if (dx === 0) {
            return
        }
        if (!scrubbing) {
            if (dx * outwards <= 0) {
                return
            }
            scrubProgress = scrubPeak = scrubMin = open ? 1 : 0
            scrubbing = true
        }
        scrubProgress = Math.max(0, Math.min(1, scrubProgress - dx / panelWidth))
        scrubPeak = Math.max(scrubPeak, scrubProgress)
        scrubMin = Math.min(scrubMin, scrubProgress)
        if (event.phase === Qt.ScrollEnd) {
            endScrub()
        } else {
            scrubQuiet.restart()
        }
        event.accepted = true
    }
    function endScrub() {
        scrubQuiet.stop()
        if (!scrubbing) {
            return
        }
        if (!open) {
            const reversed = (scrubPeak - scrubProgress) > 0.08
            open = !reversed && scrubProgress >= 0.25
        } else {
            const reversed = (scrubProgress - scrubMin) > 0.08
            open = reversed || scrubProgress > 0.75
        }
        scrubbing = false
    }
    Timer {
        id: scrubQuiet
        interval: 120
        onTriggered: list.endScrub()
    }

    PanelWindow {
        screen: list.screen
        visible: !list.open
        anchors {
            top: true
            bottom: true
            right: true
        }
        margins.top: list.theme.panel?.height ?? 0
        implicitWidth: 6
        exclusionMode: ExclusionMode.Ignore
        WlrLayershell.namespace: "darwinism-notifications-edge"
        WlrLayershell.layer: WlrLayer.Overlay
        color: "transparent"

        Rectangle {
            anchors.fill: parent
            color: "#01000000"
        }
        WheelHandler {
            onWheel: event => list.scrub(event, -1)
        }
    }

    visible: showing && keepShown.canShow
    KeepShown {
        id: keepShown
        target: list
    }

    // The whole screen below the menu bar, so that a press beside it closes it.
    anchors {
        top: true
        bottom: true
        left: true
        right: true
    }
    margins.top: theme.panel?.height ?? 0
    exclusionMode: ExclusionMode.Ignore
    WlrLayershell.namespace: "desktop-notifications"
    WlrLayershell.layer: fullScreen?.active ? WlrLayer.Overlay : WlrLayer.Top
    WlrLayershell.keyboardFocus: open ? WlrKeyboardFocus.Exclusive : WlrKeyboardFocus.None
    color: "transparent"
    mask: Region {
        item: list.open ? everything : slab
    }

    Item {
        id: everything
        anchors.fill: parent
        focus: true
        Keys.onEscapePressed: list.open = false
        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
            onPressed: list.open = false
        }
    }

    Item {
        id: slab
        x: parent.width - Math.round(list.shown * width)
        width: list.panelWidth
        height: parent.height

        WheelHandler {
            enabled: list.open
            grabPermissions: PointerHandler.CanTakeOverFromItems | PointerHandler.CanTakeOverFromAnything
            onWheel: event => list.scrub(event, 1)
        }

        // A press between the parts is not one beside the panel.
        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
        }

        Fill {
            anchors.fill: parent
            fill: list.looks.background ?? ({ color: "#303030" })
            themeDirectory: list.themeDirectory
        }

        Item {
            id: header
            width: parent.width
            height: 48

            Rectangle {
                anchors.centerIn: parent
                width: parent.width - 36
                height: 26
                radius: 6
                color: Qt.alpha(list.textColor, 0.1)
                border.color: Qt.alpha(list.textColor, 0.12)
                border.width: 1

                Row {
                    anchors.fill: parent
                    anchors.margins: 2

                    Repeater {
                        model: list.pages

                        Rectangle {
                            id: tab
                            required property var modelData
                            readonly property bool selected: list.page === modelData.id
                            width: parent.width / 2
                            height: parent.height
                            radius: 5
                            color: !selected ? "transparent"
                                : list.isDark ? Qt.rgba(1, 1, 1, 0.24) : Qt.rgba(1, 1, 1, 0.92)

                            Text {
                                anchors.centerIn: parent
                                text: tab.modelData.label
                                color: Qt.alpha(list.textColor, tab.selected ? 1 : 0.75)
                                font.family: list.theme.fonts.notification_list.family
                                font.pixelSize: 12
                                font.weight: tab.selected ? Font.Medium : Font.Normal
                            }
                            MouseArea {
                                anchors.fill: parent
                                onClicked: list.page = tab.modelData.id
                            }
                        }
                    }
                }
            }

            Rectangle {
                anchors.bottom: parent.bottom
                width: parent.width
                height: 1
                color: Qt.alpha(list.textColor, 0.11)
            }
        }

        Item {
            anchors { top: header.bottom; bottom: parent.bottom; left: parent.left; right: parent.right }

            TodayWidgets {
                anchors.fill: parent
                visible: list.page === "today"
                list: list
                banners: list.banners
                choices: list.choices
                isDark: list.isDark
            }
            NotificationEntries {
                anchors.fill: parent
                anchors.topMargin: 6
                visible: list.page === "notifications"
                settings: list.settings
                banners: list.banners
                choices: list.choices
                cards: list.cards
                cardColor: list.cardColor
                cardBorderColor: list.cardBorderColor
            }
        }
    }
}
