// The desktop's shadow on the notification list it uncovers
// ([notifications.list] edge_shadow): a strip just past the screen's edge,
// which the compositor moves along with the desktop (features/notification_center/List.qml,
// underDesktop).

import QtQuick
import Quickshell
import Quickshell.Wayland
import "ThemeValues.js" as ThemeValues

PanelWindow {
    id: edge

    required property var list
    readonly property var colors: list.looks.edge_shadow ?? []

    screen: list.screen
    visible: list.pushes && colors.length > 0 && keepShown.canShow
    KeepShown {
        id: keepShown
        target: edge
    }
    anchors {
        top: true
        bottom: true
        right: true
    }
    margins.right: -edge.implicitWidth
    implicitWidth: Math.max(1, colors.length)
    exclusionMode: ExclusionMode.Ignore
    WlrLayershell.namespace: list.edgeNamespace
    WlrLayershell.layer: WlrLayer.Bottom
    WlrLayershell.keyboardFocus: WlrKeyboardFocus.None
    mask: Region {}
    color: "transparent"

    Row {
        visible: edge.list.underDesktop
        Repeater {
            model: edge.colors
            Rectangle {
                required property string modelData
                width: 1
                height: edge.height
                color: ThemeValues.color(modelData)
            }
        }
    }
}
