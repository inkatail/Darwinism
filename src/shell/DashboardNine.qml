// A picture in nine parts: the corners keep their size, the rest stretches.

import QtQuick

Item {
    id: nine

    property string pictures: ""
    // The nine names, row by row; an empty one is left out.
    property var names: []
    // The widths of the left and right column, the heights of the top and
    // bottom row.
    property var sides: [16, 16]
    property var ends: [16, 16]
    // Whether the sides repeat their picture instead of stretching it.
    property bool tiled: false
    // What to draw without the pictures.
    property color plain: "#3a3a3d"
    property real plainRadius: 8
    readonly property bool drawn: cells.count > 0 && cells.itemAt(0)?.status === Image.Ready

    Rectangle {
        visible: !nine.drawn
        anchors.fill: parent
        radius: nine.plainRadius
        color: nine.plain
    }
    Repeater {
        id: cells
        model: 9
        Image {
            required property int index
            readonly property int column: index % 3
            readonly property int row: Math.floor(index / 3)
            x: [0, nine.sides[0], nine.width - nine.sides[1]][column]
            y: [0, nine.ends[0], nine.height - nine.ends[1]][row]
            width: Math.max(0, [nine.sides[0], nine.width - nine.sides[0] - nine.sides[1], nine.sides[1]][column])
            height: Math.max(0, [nine.ends[0], nine.height - nine.ends[0] - nine.ends[1], nine.ends[1]][row])
            fillMode: !nine.tiled ? Image.Stretch : column === 1 ? Image.TileHorizontally
                : row === 1 ? Image.TileVertically : Image.Stretch
            source: nine.pictures !== "" && nine.names[index]
                ? nine.pictures + encodeURIComponent(nine.names[index]) + ".png" : ""
        }
    }
}
