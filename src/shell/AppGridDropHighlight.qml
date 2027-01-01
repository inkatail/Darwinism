// What a program or folder of the application grid shows while another program
// is held over it: a picture under its icon, which blinks before the folder
// opens. Theme: [app_grid.drop_highlight].

import QtQuick

Image {
    id: highlight

    required property var looks
    required property string themeDirectory
    required property real iconSize

    visible: looks !== null
    width: iconSize * (1 + 2 * (looks?.overhang ?? 0))
    height: width
    scale: looks?.scale ?? 1
    source: looks !== null ? "file://" + themeDirectory + "/" + looks.image : ""

    SequentialAnimation {
        running: highlight.visible
        onStopped: highlight.opacity = 1

        PauseAnimation { duration: highlight.looks?.blink_after_ms ?? 0 }
        SequentialAnimation {
            loops: highlight.looks?.blinks ?? 2
            NumberAnimation {
                target: highlight
                property: "opacity"
                from: 1
                to: highlight.looks?.blink_opacity ?? 0.4
                duration: highlight.looks?.blink_ms ?? 110
            }
            NumberAnimation {
                target: highlight
                property: "opacity"
                to: 1
                duration: highlight.looks?.blink_ms ?? 110
            }
        }
    }
}
