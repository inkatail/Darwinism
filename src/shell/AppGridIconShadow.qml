// The theme's shadow picture under an icon of the application grid:
// [app_grid] icon_shadow = { image, share, drop_share }, its size and how far
// its middle lies below the icon's, in parts of the icon's size.

import QtQuick

Image {
    // null for none.
    required property var shadow
    required property string themeDirectory
    required property real iconSize

    visible: shadow !== null
    width: Math.floor(iconSize * (shadow?.share ?? 1))
    height: width
    anchors.horizontalCenter: parent.horizontalCenter
    y: Math.round(iconSize * (0.5 + (shadow?.drop_share ?? 0)) - height / 2)
    source: shadow !== null ? "file://" + themeDirectory + "/" + shadow.image : ""
}
