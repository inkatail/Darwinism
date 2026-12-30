// The Dashboard space's own backdrop, from the theme's [dashboard]: an
// elliptical glow between two colours, and a picture repeated over it.

import QtQuick
import "ThemeValues.js" as ThemeValues

Item {
    id: backdrop

    property var looks: ({})
    property string themeDirectory: ""

    Canvas {
        id: glow
        anchors.fill: parent
        readonly property var colors: backdrop.looks.background ?? ["#303030", "#303030"]
        // The glow's middle and its far corner, in parts of the screen.
        readonly property var from: backdrop.looks.background_from ?? [0.5, 0.5]
        readonly property var to: backdrop.looks.background_to ?? [1, 1]
        onColorsChanged: requestPaint()
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            if (width <= 0 || height <= 0) {
                return
            }
            const middleX = from[0] * width
            const middleY = from[1] * height
            const reachX = Math.max(1, Math.abs(to[0] - from[0]) * width)
            const reachY = Math.max(1, Math.abs(to[1] - from[1]) * height)
            const gradient = ctx.createRadialGradient(0, 0, 0, 0, 0, reachX)
            gradient.addColorStop(0, String(ThemeValues.color(colors[0])))
            gradient.addColorStop(1, String(ThemeValues.color(colors[1])))
            ctx.translate(middleX, middleY)
            ctx.scale(1, reachY / reachX)
            ctx.fillStyle = gradient
            ctx.fillRect(-middleX, -middleY * reachX / reachY, width, height * reachX / reachY)
        }
    }

    Image {
        anchors.fill: parent
        source: backdrop.looks.grid ? "file://" + backdrop.themeDirectory + "/" + backdrop.looks.grid : ""
        fillMode: Image.Tile
        horizontalAlignment: Image.AlignLeft
        verticalAlignment: Image.AlignTop
    }
}
