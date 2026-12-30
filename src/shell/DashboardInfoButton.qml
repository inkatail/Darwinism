// The "i" that turns a widget over. It fades in while the pointer is on the
// widget, and gets a round ground under the pointer.

import QtQuick
import "ThemeValues.js" as ThemeValues

Item {
    id: button

    property string pictures: ""
    // "white" or "black"
    property string tone: "white"
    property bool widgetHovered: false
    signal clicked()

    width: 13
    height: 13
    opacity: widgetHovered || press.containsMouse ? 1 : 0
    Behavior on opacity {
        NumberAnimation { duration: 500 }
    }

    Image {
        anchors.fill: parent
        visible: press.containsMouse
        source: button.pictures !== "" ? button.pictures + button.tone + "_rollie.png" : ""
    }
    Image {
        id: letter
        anchors.fill: parent
        source: button.pictures !== "" ? button.pictures + button.tone + "_i.png" : ""
    }
    Text {
        visible: letter.status !== Image.Ready
        anchors.centerIn: parent
        text: "i"
        color: ThemeValues.color(button.tone === "white" ? "#ffffffcc" : "#00000099")
        font.pixelSize: 11
        font.italic: true
        font.bold: true
    }
    MouseArea {
        id: press
        anchors.fill: parent
        anchors.margins: -3
        hoverEnabled: true
        onClicked: button.clicked()
    }
}
