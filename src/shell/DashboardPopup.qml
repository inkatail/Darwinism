// A small pop-up menu on the back of a widget.

import QtQuick
import "ThemeValues.js" as ThemeValues

Item {
    id: popup

    // [{ text, value }]
    property var entries: []
    property var value
    property string fontFamily: ""
    property bool open: false
    // Without its own face, on a picture that has one; its words are then
    // drawn by the widget.
    property bool bare: false
    signal chosen(var value)

    height: 18
    z: open ? 100 : 0

    readonly property int currentIndex: entries.findIndex(entry => entry.value === value)

    Rectangle {
        visible: !popup.bare
        anchors.fill: parent
        radius: 4
        border.color: "#8a8a8a"
        gradient: Gradient {
            GradientStop { position: 0; color: press.pressed ? "#d0d0d0" : "#ffffff" }
            GradientStop { position: 1; color: press.pressed ? "#b8b8b8" : "#dedede" }
        }
        DashboardText {
            anchors.left: parent.left
            anchors.right: arrows.left
            anchors.leftMargin: 7
            anchors.verticalCenter: parent.verticalCenter
            text: popup.entries[popup.currentIndex]?.text ?? String(popup.value ?? "")
            color: "#000000"
            font.family: popup.fontFamily
            font.pixelSize: 11
            elide: Text.ElideRight
        }
        Canvas {
            id: arrows
            anchors.right: parent.right
            anchors.rightMargin: 5
            anchors.verticalCenter: parent.verticalCenter
            width: 7
            height: 10
            onPaint: {
                const ctx = getContext("2d")
                ctx.reset()
                ctx.fillStyle = "#303030"
                ctx.beginPath()
                ctx.moveTo(0, 4); ctx.lineTo(3.5, 0); ctx.lineTo(7, 4)
                ctx.moveTo(0, 6); ctx.lineTo(3.5, 10); ctx.lineTo(7, 6)
                ctx.fill()
            }
        }
    }
    MouseArea {
        id: press
        anchors.fill: parent
        onClicked: {
            popup.open = !popup.open
            if (popup.open) {
                list.positionViewAtIndex(Math.max(0, popup.currentIndex), ListView.Center)
            }
        }
    }

    Rectangle {
        visible: popup.open
        y: parent.height + 1
        width: Math.max(parent.width, 90)
        height: Math.min(180, popup.entries.length * 17 + 8)
        radius: 5
        color: ThemeValues.color("#fffffff5")
        border.color: ThemeValues.color("#00000060")

        ListView {
            id: list
            anchors.fill: parent
            anchors.topMargin: 4
            anchors.bottomMargin: 4
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            model: popup.open ? popup.entries : []
            delegate: Rectangle {
                id: row
                required property var modelData
                width: ListView.view.width
                height: 17
                color: rowMouse.containsMouse ? "#3875d7" : "transparent"
                DashboardText {
                    x: 8
                    width: parent.width - 12
                    anchors.verticalCenter: parent.verticalCenter
                    text: row.modelData.text
                    color: rowMouse.containsMouse ? "#ffffff" : "#000000"
                    font.family: popup.fontFamily
                    font.pixelSize: 11
                    font.bold: row.modelData.value === popup.value
                    elide: Text.ElideRight
                }
                MouseArea {
                    id: rowMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    onClicked: {
                        popup.open = false
                        popup.chosen(row.modelData.value)
                    }
                }
            }
        }
    }
}
