// A text field on a widget: a square one, as on the backs, or a search field.

import QtQuick
import "ThemeValues.js" as ThemeValues

FocusScope {
    id: field

    property alias text: edit.text
    property alias input: edit
    property bool rounded: false
    // Without its own ground, on a picture that has one.
    property bool bare: false
    property string placeholder: ""
    property string fontFamily: ""
    property int fontSize: 11
    property bool bold: false
    property color textColor: "#000000"
    signal accepted()
    signal edited()
    signal dismissed()

    width: 160
    height: 19

    function selectAll() {
        edit.forceActiveFocus()
        edit.selectAll()
    }

    Rectangle {
        visible: !field.bare
        anchors.fill: parent
        radius: field.rounded ? height / 2 : 0
        color: "#ffffff"
        border.color: "#808080"
    }
    Canvas {
        id: lens
        visible: field.rounded
        x: 7
        anchors.verticalCenter: parent.verticalCenter
        width: 13
        height: 13
        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            ctx.strokeStyle = "#5a5a5a"
            ctx.lineWidth = 1.8
            ctx.beginPath()
            ctx.arc(5, 5, 3.8, 0, 2 * Math.PI)
            ctx.moveTo(8, 8)
            ctx.lineTo(12, 12)
            ctx.stroke()
        }
    }
    TextInput {
        id: edit
        anchors.fill: parent
        anchors.leftMargin: field.rounded ? 23 : 4
        anchors.rightMargin: field.rounded ? 20 : 4
        verticalAlignment: TextInput.AlignVCenter
        focus: true
        clip: true
        color: field.textColor
        font.family: field.fontFamily
        font.pixelSize: field.fontSize
        font.bold: field.bold
        renderType: TextInput.NativeRendering
        selectByMouse: true
        onAccepted: field.accepted()
        onTextEdited: field.edited()
        Keys.onEscapePressed: field.dismissed()
    }
    DashboardText {
        visible: edit.text === "" && field.placeholder !== ""
        anchors.fill: edit
        verticalAlignment: Text.AlignVCenter
        text: field.placeholder
        color: "#a0a0a0"
        font: edit.font
        elide: Text.ElideRight
    }
    // A search field's round x.
    Rectangle {
        visible: field.rounded && edit.text !== ""
        anchors.right: parent.right
        anchors.rightMargin: 5
        anchors.verticalCenter: parent.verticalCenter
        width: 13
        height: 13
        radius: 6.5
        color: ThemeValues.color(clear.pressed ? "#606060" : "#9a9a9a")
        Text {
            anchors.centerIn: parent
            text: "×"
            color: "#ffffff"
            font.pixelSize: 12
            font.bold: true
        }
        MouseArea {
            id: clear
            anchors.fill: parent
            onClicked: field.dismissed()
        }
    }
}
