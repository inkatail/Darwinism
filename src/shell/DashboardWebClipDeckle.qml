// The scalloped edge of a Web Clip: rows of paper scallops that run from the
// corners to the middle of each side, with the round corners over them.

import QtQuick

Item {
    id: root

    // The pictures' address up to their names; empty: nothing is drawn.
    property string pictures: ""

    component Scallops: Image {
        required property bool upright
        required property bool fromEnd
        required property string name
        fillMode: upright ? Image.TileVertically : Image.TileHorizontally
        horizontalAlignment: fromEnd && !upright ? Image.AlignRight : Image.AlignLeft
        verticalAlignment: fromEnd && upright ? Image.AlignBottom : Image.AlignTop
        source: root.pictures !== "" ? root.pictures + name + ".png" : ""
    }
    component Corner: Image {
        required property string name
        source: root.pictures !== "" ? root.pictures + name + ".png" : ""
    }

    readonly property real halfWidth: Math.floor(width / 2)
    readonly property real halfHeight: Math.floor(height / 2)

    Repeater {
        model: [false, true]
        Item {
            id: end
            required property bool modelData
            Scallops {
                name: "toprowtile"
                upright: false
                fromEnd: end.modelData
                x: fromEnd ? root.halfWidth : 34
                y: 7
                width: fromEnd ? root.width - 33 - x : root.halfWidth - x
            }
            Scallops {
                name: "bottomrowtile"
                upright: false
                fromEnd: end.modelData
                x: fromEnd ? root.halfWidth : 34
                y: root.height - 41
                width: fromEnd ? root.width - 33 - x : root.halfWidth - x
            }
            Scallops {
                name: "leftedgetile"
                upright: true
                fromEnd: end.modelData
                y: fromEnd ? root.halfHeight : 21
                height: fromEnd ? root.height - 33 - y : root.halfHeight - y
            }
            Scallops {
                name: "rightedgetile"
                upright: true
                fromEnd: end.modelData
                x: root.width - 30
                y: fromEnd ? root.halfHeight : 21
                height: fromEnd ? root.height - 33 - y : root.halfHeight - y
            }
        }
    }
    Corner {
        name: "bottomleftcorner"
        y: root.height - 42
    }
    Corner {
        name: "bottomrightcorner"
        x: root.width - 36
        y: root.height - 43
    }
    Corner {
        name: "upperleftcorner"
        x: 2
        y: 5
    }
    Corner {
        name: "upperrightcorner"
        x: root.width - 34
        y: 5
    }
}
