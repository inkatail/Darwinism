// The name bubble shown above a dock tile while the pointer is on it. It
// appears at once and fades out. Looks: [dock.label] and [fonts].dock_label.

import QtQuick
import QtQuick.Effects
import "ThemeValues.js" as ThemeValues

Item {
    id: label

    // The theme's [dock.label] table and [fonts].dock_label.
    required property var looks
    required property var font

    property string text: ""
    property bool wanted: false
    // How long it fades, in ms.
    property int fadeDuration: looks.fade_out_ms ?? 0

    // The dock's position, "bottom", "left" or "right": the pointer's tip is
    // towards the tile.
    property string dockPosition: "bottom"
    readonly property bool sideways: dockPosition !== "bottom"

    width: bubble.width + (sideways ? looks.pointer_height : 0)
    height: bubble.height + (sideways ? 0 : looks.pointer_height)

    opacity: wanted && text !== "" ? 1 : 0
    Behavior on opacity {
        enabled: !label.wanted
        NumberAnimation {
            duration: label.fadeDuration
            easing.type: ThemeValues.easing(label.looks.fade_out_curve ?? "linear")
        }
    }
    visible: opacity > 0

    Rectangle {
        id: bubble
        x: label.dockPosition === "left" ? label.looks.pointer_height : 0
        width: name.width + 2 * label.looks.padding
        height: label.looks.height
        radius: label.looks.corner_radius ?? (height / 2)
        color: ThemeValues.color(label.looks.background)

        Text {
            id: name
            anchors.horizontalCenter: parent.horizontalCenter
            // On the theme's baseline, from the bubble's top; else centred.
            y: label.looks.text_baseline !== undefined ? label.looks.text_baseline - baselineOffset
                                                       : (parent.height - height) / 2
            text: label.text
            // A long name is cut in its middle.
            width: label.looks.max_text_width > 0 ? Math.min(implicitWidth, label.looks.max_text_width)
                                                  : implicitWidth
            elide: label.looks.max_text_width > 0 ? Text.ElideMiddle : Text.ElideNone
            readonly property var shadow: label.looks.text_shadow
            layer.enabled: shadow !== undefined
            layer.effect: MultiEffect {
                autoPaddingEnabled: true
                shadowEnabled: true
                shadowColor: ThemeValues.color(name.shadow.color)
                shadowVerticalOffset: name.shadow.offset_y ?? 0
                blurMax: 16
                shadowBlur: (name.shadow.blur ?? 0) / 16
            }
            color: ThemeValues.color(label.looks.text_color)
            font.family: label.font.family
            font.pixelSize: label.font.size
            font.bold: label.font.bold ?? false
            // Native, unhinted rendering like 10.9.5's Dock: Qt's default
            // distance-field rendering bloats bold glyphs at this size.
            renderType: Text.NativeRendering
            font.hintingPreference: Font.PreferNoHinting
        }
    }

    // The bubble's pointer.
    Canvas {
        id: pointer
        readonly property string towards: label.dockPosition
        onTowardsChanged: requestPaint()

        x: !label.sideways ? (bubble.width - width) / 2 : towards === "left" ? 0 : bubble.width
        y: label.sideways ? (bubble.height - height) / 2 : bubble.height
        width: label.sideways ? label.looks.pointer_height : label.looks.pointer_width
        height: label.sideways ? label.looks.pointer_width : label.looks.pointer_height

        onPaint: {
            const context = getContext("2d")
            context.reset()
            context.beginPath()
            if (towards === "left") {
                context.moveTo(width, 0)
                context.lineTo(width, height)
                context.lineTo(0, height / 2)
            } else if (towards === "right") {
                context.moveTo(0, 0)
                context.lineTo(0, height)
                context.lineTo(width, height / 2)
            } else {
                context.moveTo(0, 0)
                context.lineTo(width, 0)
                context.lineTo(width / 2, height)
            }
            context.closePath()
            context.fillStyle = ThemeValues.color(label.looks.background)
            context.fill()
        }
    }
}
