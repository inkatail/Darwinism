// The box behind a menu, or anything that looks like one: a rounded fill
// with an optional shadow, rim and pointer. It fills its parent. The looks
// are shaped like the theme's [menu] table (docs/themes/, "Menus").

import QtQuick
import QtQuick.Effects
import QtQuick.Shapes
import "ThemeValues.js" as ThemeValues

Item {
    id: frame

    required property var looks
    // Where a picture of the background is looked up.
    property string themeDirectory: ""
    readonly property var backgroundFill: ThemeValues.asFill(looks.background)

    // Corners that stay square because the box hangs from something there.
    property bool squareTopLeft: false
    property bool squareTopRight: false

    // The pointer tip's distance from the box's left edge; negative for no
    // pointer.
    property real pointerX: -1
    // The edge with the pointer: "bottom", or "left" or "right", where its
    // tip's place is pointerY, from the box's top edge.
    property string pointerSide: "bottom"
    property real pointerY: -1
    readonly property bool hasPointer: (pointerSide === "bottom" ? pointerX : pointerY) >= 0 && looks.pointer !== undefined
    component AtPointer: Item {
        x: frame.pointerSide === "bottom" ? frame.pointerX : frame.pointerSide === "left" ? 0 : frame.width
        y: frame.pointerSide === "bottom" ? frame.height : frame.pointerY
        transformOrigin: Item.TopLeft
        rotation: frame.pointerSide === "bottom" ? 0 : frame.pointerSide === "left" ? 90 : -90
    }

    anchors.fill: parent

    RectangularShadow {
        visible: frame.looks.shadow !== undefined
        anchors.fill: parent
        radius: frame.looks.corner_radius
        color: ThemeValues.color(frame.looks.shadow?.color)
        blur: frame.looks.shadow?.blur ?? 0
        offset: Qt.vector2d(frame.looks.shadow?.offset[0] ?? 0, frame.looks.shadow?.offset[1] ?? 0)
        cached: false
    }

    // The rim: one colour or a list, each line one pixel further out.
    readonly property var rimColors: {
        if (looks.rim === undefined) {
            return []
        }
        return Array.isArray(looks.rim) ? looks.rim : [looks.rim]
    }
    Repeater {
        model: frame.rimColors
        Rectangle {
            required property int index
            required property string modelData
            readonly property int distance: index + 1

            anchors.fill: parent
            anchors.margins: -distance
            color: "transparent"
            border.width: 1
            border.color: ThemeValues.color(modelData)
            topLeftRadius: frame.squareTopLeft ? 0 : frame.looks.corner_radius + distance
            topRightRadius: frame.squareTopRight ? 0 : frame.looks.corner_radius + distance
            bottomLeftRadius: frame.looks.corner_radius + distance
            bottomRightRadius: frame.looks.corner_radius + distance
        }
    }

    Fill {
        anchors.fill: parent
        fill: frame.backgroundFill
        themeDirectory: frame.themeDirectory
        corners: [
            frame.squareTopLeft ? 0 : frame.looks.corner_radius,
            frame.squareTopRight ? 0 : frame.looks.corner_radius,
            frame.looks.corner_radius,
            frame.looks.corner_radius
        ]
    }

    // Drawn over the rim, which so ends where the pointer begins.
    AtPointer {
        id: pointer
        visible: frame.hasPointer
        readonly property real halfWidth: (frame.looks.pointer?.width ?? 0) / 2
        readonly property real length: frame.looks.pointer?.height ?? 0
        Shape {
            preferredRendererType: Shape.CurveRenderer

            ShapePath {
                fillColor: ThemeValues.color(frame.looks.pointer?.color ?? frame.backgroundFill.color)
                strokeColor: "transparent"
                startX: -pointer.halfWidth
                startY: 0
                PathLine { x: pointer.halfWidth; y: 0 }
                PathLine { x: 0; y: pointer.length }
                PathLine { x: -pointer.halfWidth; y: 0 }
            }
        }
    }
    // The rim's lines down the pointer's sides. One Shape per line, since a
    // Shape's paths cannot be made by a Repeater.
    Repeater {
        model: frame.hasPointer ? frame.rimColors : []
        AtPointer {
            id: rimLine
            required property int index
            required property string modelData
            Shape {
                // Half a pixel more puts the one-pixel line on whole pixels.
                y: rimLine.index + 0.5
                preferredRendererType: Shape.CurveRenderer

                ShapePath {
                    fillColor: "transparent"
                    strokeColor: ThemeValues.color(rimLine.modelData)
                    strokeWidth: 1
                    capStyle: ShapePath.FlatCap
                    startX: -pointer.halfWidth
                    startY: 0
                    PathLine { x: 0; y: pointer.length }
                    PathLine { x: pointer.halfWidth; y: 0 }
                }
            }
        }
    }
}
