// The shelf of a dock at the screen's left or right (dock.side.shelf.shape =
// "side"): flat glass standing on the screen's edge, its two free corners
// round, with a light line inside its outline and a brighter one at its top.

import QtQuick
import "DockLayout.js" as DockLayout
import "ThemeValues.js" as ThemeValues

Canvas {
    id: shelf

    required property var looks
    property bool atRight: false
    property real surfaceOpacity: 1

    onLooksChanged: requestPaint()
    onAtRightChanged: requestPaint()
    onSurfaceOpacityChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()

    // Around the shelf, `inset` inside its bounds, from the screen's edge to
    // the round corners and back; open at the edge.
    function outline(context, inset, top) {
        const end = width - 1 - inset
        const radius = Math.max(0, Math.min(DockLayout.sized(looks.corner_radius ?? [0, 0], width),
                                            (height - 2) / 2) - inset)
        const bottom = height - 1 - inset
        context.beginPath()
        context.moveTo(0, top)
        context.arcTo(end, top, end, top + radius, radius)
        context.arcTo(end, bottom, end - radius, bottom, radius)
        context.lineTo(0, bottom)
    }

    onPaint: {
        const context = getContext("2d")
        context.reset()
        if (width < 4 || height < 4) {
            return
        }
        if (atRight) {
            context.translate(width, 0)
            context.scale(-1, 1)
        }
        context.globalAlpha = surfaceOpacity
        outline(context, 0, 1)
        context.closePath()
        context.fillStyle = ThemeValues.color(looks.surface)
        context.fill()
        context.globalAlpha = 1
        context.lineWidth = 1
        if (looks.highlight !== undefined) {
            const thickness = looks.highlight_width ?? 1
            context.save()
            outline(context, 0, 1)
            context.closePath()
            context.clip()
            context.fillStyle = ThemeValues.color(looks.highlight)
            context.fillRect(0, 1, width - DockLayout.sized(looks.corner_radius ?? [0, 0], width) / 2, thickness)
            context.restore()
        }
        if (looks.inner_line !== undefined) {
            outline(context, 0.5, 1.5)
            context.strokeStyle = ThemeValues.color(looks.inner_line)
            context.stroke()
        }
        if (looks.outline !== undefined) {
            outline(context, -0.5, 0.5)
            context.strokeStyle = ThemeValues.color(looks.outline)
            context.stroke()
        }
    }
}
