// The box around the selected icon and its name, in the application grid and
// among the Dashboard's widgets ([app_grid.selection]).

import QtQuick
import "AppGridPlaces.js" as AppGridPlaces

Loader {
    id: selection

    // null where nothing is selected.
    required property var looks
    required property string themeDirectory
    required property real iconSize
    required property real nameWidth

    active: looks !== null
    anchors.horizontalCenter: parent.horizontalCenter
    y: -(looks?.above ?? 0)
    sourceComponent: Fill {
        width: Math.round(Math.max(selection.iconSize, selection.nameWidth))
            + 2 * AppGridPlaces.selectionReach(selection.looks, selection.iconSize, selection.nameWidth)
        height: selection.iconSize + selection.looks.above + selection.looks.below
        fill: selection.looks.background
        themeDirectory: selection.themeDirectory
    }
}
