// An elliptical glow: from its middle to where a far corner would be, both in
// parts of the area it fills. Outside it the last colour goes on.

import QtQuick
import "ThemeValues.js" as ThemeValues

Canvas {
    id: glow

    // A fill with `gradient` and `radial = { from, to }`.
    required property var fill
    onFillChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    onPaint: {
        const ctx = getContext("2d")
        ctx.reset()
        if (width <= 0 || height <= 0) {
            return
        }
        const [fromX, fromY] = fill.radial.from
        const [toX, toY] = fill.radial.to
        const middleX = fromX * width
        const middleY = fromY * height
        const reachX = Math.max(1, Math.abs(toX - fromX) * width)
        const reachY = Math.max(1, Math.abs(toY - fromY) * height)
        const gradient = ctx.createRadialGradient(0, 0, 0, 0, 0, reachX)
        const positions = ThemeValues.gradientPositions(fill)
        fill.gradient.forEach((color, index) =>
            gradient.addColorStop(positions[index], String(ThemeValues.color(color))))
        ctx.translate(middleX, middleY)
        ctx.scale(1, reachY / reachX)
        ctx.fillStyle = gradient
        ctx.fillRect(-middleX, -middleY * reachX / reachY, width, height * reachX / reachY)
    }
}
