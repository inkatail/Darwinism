// A window's or document's name on a dark plate, as wide as it needs.
// Without `plated` only the name, without its shadow.

import QtQuick
import "ThemeValues.js" as ThemeValues

Item {
    id: plate

    required property string text
    required property real mostWidth
    // `name_plate` is the fill, `name_padding` the space beside the name.
    required property var looks
    required property var face
    required property var color
    required property var shadowColor
    required property string themeDirectory
    property bool plated: true

    readonly property real padding: looks.name_padding ?? 8
    visible: text !== ""
    height: looks.name_height ?? 23
    width: Math.min(mostWidth, Math.ceil(front.implicitWidth) + 2 * padding)

    Fill {
        visible: plate.plated
        anchors.fill: parent
        fill: plate.looks.name_plate ?? ({ color: "#00000073", radius: 11 })
        themeDirectory: plate.themeDirectory
    }
    component Name: Text {
        x: plate.padding
        width: plate.width - 2 * plate.padding
        height: plate.height
        verticalAlignment: Text.AlignVCenter
        horizontalAlignment: Text.AlignHCenter
        elide: Text.ElideMiddle
        text: plate.text
        font.family: plate.face.family
        font.pixelSize: plate.face.size
        font.bold: plate.face.bold ?? true
        font.hintingPreference: Font.PreferNoHinting
        renderType: Text.NativeRendering
    }
    Name {
        visible: plate.plated
        y: 1
        color: ThemeValues.color(plate.shadowColor)
    }
    Name {
        id: front
        color: ThemeValues.color(plate.color)
    }
}
