// The button at the menu bar's outer end while it hangs over a full-screen
// window. It takes the window out of full screen. The theme's
// [panel.leave_full_screen]; a theme without it has no such button.

import QtQuick

Item {
    id: button

    required property var bar
    // The window (a Toplevel).
    required property var application
    readonly property var looks: bar.looks.leave_full_screen

    width: looks.width

    Image {
        x: button.looks.picture_left
        y: button.looks.picture_top
        source: "file://" + button.bar.themeDirectory + "/"
            + (area.pressed && area.containsMouse ? button.looks.pressed_picture
               : area.containsMouse ? button.looks.hover_picture : button.looks.picture)
    }

    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        onClicked: button.application.fullscreen = false
    }
}
