// The Dashboard space's own backdrop, from the theme's [dashboard]: an
// elliptical glow between two colours, and a picture repeated over it.

import QtQuick

Item {
    id: backdrop

    property var looks: ({})
    property string themeDirectory: ""

    Fill {
        anchors.fill: parent
        fill: ({ gradient: backdrop.looks.background ?? ["#303030", "#303030"],
                 radial: { from: backdrop.looks.background_from ?? [0.5, 0.5],
                           to: backdrop.looks.background_to ?? [1, 1] } })
    }

    Image {
        anchors.fill: parent
        source: backdrop.looks.grid ? "file://" + backdrop.themeDirectory + "/" + backdrop.looks.grid : ""
        fillMode: Image.Tile
        horizontalAlignment: Image.AlignLeft
        verticalAlignment: Image.AlignTop
    }
}
