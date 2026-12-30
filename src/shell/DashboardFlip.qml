// A widget's two sides; `flipped` turns it over.

import QtQuick

Item {
    id: flip

    property bool flipped: false
    property int duration: 700
    default property alias front: frontSide.data
    property alias back: backSide.data

    property real angle: flipped ? 180 : 0
    Behavior on angle {
        NumberAnimation {
            duration: flip.duration
            easing.type: Easing.InOutSine
        }
    }
    transform: Rotation {
        origin.x: flip.width / 2
        origin.y: flip.height / 2
        axis { x: 0; y: 1; z: 0 }
        angle: flip.angle < 90 ? flip.angle : flip.angle - 180
    }

    Item {
        id: frontSide
        anchors.fill: parent
        visible: flip.angle < 90
    }
    Item {
        id: backSide
        anchors.fill: parent
        visible: flip.angle >= 90
    }
}
