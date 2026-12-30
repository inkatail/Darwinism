// The turning wheel of spokes that says something is still going on. `looks`:
// { size, spokes, color, turn_ms }.

import QtQuick
import "ThemeValues.js" as ThemeValues

Item {
    id: sign

    property var looks: ({})
    readonly property int spokes: looks.spokes ?? 12
    // The spoke that is darkest now; the ones behind it fade out.
    property int leading: 0

    width: looks.size ?? 16
    height: width

    Timer {
        interval: Math.max(16, (sign.looks.turn_ms ?? 1000) / sign.spokes)
        running: sign.visible
        repeat: true
        onTriggered: sign.leading = (sign.leading + 1) % sign.spokes
    }

    Repeater {
        model: sign.spokes

        Item {
            id: spoke
            required property int index
            readonly property int behind: (sign.leading - index + sign.spokes) % sign.spokes
            anchors.fill: parent
            rotation: 360 / sign.spokes * index
            opacity: Math.max(0.2, 1 - behind / sign.spokes)

            Rectangle {
                anchors.horizontalCenter: parent.horizontalCenter
                width: Math.max(1, sign.width / 10)
                height: sign.width / 4
                radius: width / 2
                antialiasing: true
                color: ThemeValues.color(sign.looks.color ?? "#808080")
            }
        }
    }
}
