// A small analog clock for the menu bar: the theme's face with an hour and a
// minute hand drawn on it. Without a picture the face is a plain ring.
// Looks: [panel.clock_face], docs/themes/panel.md.

import QtQuick
import QtQuick.Effects
import QtQuick.Shapes

Item {
    id: face

    required property var looks
    required property string themeDirectory
    required property date date
    required property color color

    readonly property real side: looks.size ?? 22
    // The hands' middle lies this far right of and below the face's.
    readonly property var shift: looks.center_shift ?? [0, 0]

    width: side
    height: side

    Image {
        id: picture
        visible: face.looks.image !== undefined
        anchors.centerIn: parent
        source: visible ? "file://" + face.themeDirectory + "/" + face.looks.image : ""
        layer.enabled: visible
        layer.effect: MultiEffect {
            brightness: 1.0
            colorization: 1.0
            colorizationColor: face.color
        }
    }
    Rectangle {
        visible: !picture.visible
        anchors.centerIn: parent
        width: face.looks.ring_size ?? 15
        height: width
        radius: width / 2
        color: "transparent"
        border.color: face.color
        border.width: 1.5
    }

    component Hand: Shape {
        id: hand
        required property real length
        required property real thickness
        required property real turn
        anchors.fill: parent
        layer.enabled: true
        layer.samples: 4
        ShapePath {
            fillColor: "transparent"
            strokeColor: face.color
            strokeWidth: hand.thickness
            capStyle: ShapePath.FlatCap
            startX: face.side / 2 + face.shift[0]
            startY: face.side / 2 + face.shift[1]
            PathLine {
                x: face.side / 2 + face.shift[0] + hand.length * Math.sin(hand.turn)
                y: face.side / 2 + face.shift[1] - hand.length * Math.cos(hand.turn)
            }
        }
    }
    Hand {
        length: face.looks.hour_hand?.[0] ?? 4
        thickness: face.looks.hour_hand?.[1] ?? 1
        turn: 2 * Math.PI * ((face.date.getHours() % 12) + face.date.getMinutes() / 60) / 12
    }
    Hand {
        length: face.looks.minute_hand?.[0] ?? 5.5
        thickness: face.looks.minute_hand?.[1] ?? 0.75
        turn: 2 * Math.PI * face.date.getMinutes() / 60
    }
}
