// The "Done" button on the back of a widget.

import QtQuick
import "ThemeValues.js" as ThemeValues

Item {
    id: button

    property string pictures: ""
    property string fontFamily: ""
    property string text: "Done"
    signal clicked()

    readonly property string pressedPart: press.pressed ? "clicked" : ""
    readonly property bool drawn: leftPart.status === Image.Ready

    width: Math.max(50, label.implicitWidth + 26)
    height: 23

    Rectangle {
        visible: !button.drawn
        anchors.fill: parent
        radius: height / 2
        color: ThemeValues.color(press.pressed ? "#ffffff60" : "#ffffff30")
        border.color: ThemeValues.color("#ffffff80")
    }
    Image {
        id: leftPart
        height: parent.height
        source: button.pictures !== "" ? button.pictures + "glassbuttonleft" + button.pressedPart + ".png" : ""
    }
    Image {
        anchors.left: leftPart.right
        anchors.right: rightPart.left
        height: parent.height
        source: button.pictures !== "" ? button.pictures + "glassbuttonmiddle" + button.pressedPart + ".png" : ""
    }
    Image {
        id: rightPart
        anchors.right: parent.right
        height: parent.height
        source: button.pictures !== "" ? button.pictures + "glassbuttonright" + button.pressedPart + ".png" : ""
    }
    DashboardText {
        id: label
        anchors.centerIn: parent
        text: button.text
        font.family: button.fontFamily
        font.pixelSize: 12
        font.bold: true
    }
    MouseArea {
        id: press
        anchors.fill: parent
        onClicked: button.clicked()
    }
}
