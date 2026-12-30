// The Dashboard's round plus and minus: drawn, as on the original, in a
// 36-wide square.

import QtQuick
import "ThemeValues.js" as ThemeValues

Item {
    id: button

    property bool plus: false
    // 0 to 1: how far the plus has turned into a cross.
    property real turned: 0
    signal clicked()

    width: 36
    height: 36

    Canvas {
        id: ring
        anchors.fill: parent
        readonly property bool held: press.pressed && press.containsMouse
        onHeldChanged: requestPaint()
        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            const stroke = held ? Qt.rgba(0.5, 0.5, 0.5, 0.8) : Qt.rgba(1, 1, 1, 0.8)
            ctx.beginPath()
            ctx.arc(18, 18, 16, 0, 2 * Math.PI)
            ctx.fillStyle = Qt.rgba(0, 0, 0, held ? 0.8 : 0.5)
            ctx.fill()
            ctx.strokeStyle = stroke
            ctx.lineWidth = 2.5
            ctx.stroke()
        }
    }
    Canvas {
        anchors.fill: parent
        rotation: button.turned * 135
        readonly property bool held: ring.held
        onHeldChanged: requestPaint()
        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            ctx.strokeStyle = held ? Qt.rgba(0.5, 0.5, 0.5, 0.8) : Qt.rgba(1, 1, 1, 0.8)
            ctx.lineWidth = 3
            ctx.lineCap = "round"
            ctx.beginPath()
            ctx.moveTo(8, 18)
            ctx.lineTo(28, 18)
            if (button.plus) {
                ctx.moveTo(18, 8)
                ctx.lineTo(18, 28)
            }
            ctx.stroke()
        }
    }
    MouseArea {
        id: press
        anchors.fill: parent
        onClicked: button.clicked()
    }
}
