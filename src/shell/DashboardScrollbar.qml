// A widget's scroll bar: a track and a thumb in three parts each, gone while
// everything fits.

import QtQuick

Item {
    id: bar

    required property Flickable view
    property string pictures: ""
    // [top, middle, bottom]
    property var track: []
    property var thumb: []
    property real trackEnd: 18
    property real thumbEnd: 9
    property color plain: "#80808080"

    readonly property real most: Math.max(0, view.contentHeight - view.height)
    readonly property real thumbHeight: Math.max(2 * thumbEnd + 2,
        height * Math.min(1, view.height / Math.max(1, view.contentHeight)))
    visible: most > 0.5
    width: 19

    component Three: Item {
        id: three
        property var names: []
        property real end: 9
        readonly property bool drawn: head.status === Image.Ready
        Image {
            id: head
            anchors.horizontalCenter: parent.horizontalCenter
            source: bar.pictures !== "" && three.names[0] ? bar.pictures + three.names[0] + ".png" : ""
        }
        Image {
            anchors.horizontalCenter: parent.horizontalCenter
            y: three.end
            height: Math.max(0, three.height - 2 * three.end)
            source: bar.pictures !== "" && three.names[1] ? bar.pictures + three.names[1] + ".png" : ""
        }
        Image {
            anchors.horizontalCenter: parent.horizontalCenter
            y: three.height - three.end
            source: bar.pictures !== "" && three.names[2] ? bar.pictures + three.names[2] + ".png" : ""
        }
    }

    Three {
        anchors.fill: parent
        names: bar.track
        end: bar.trackEnd
    }
    Three {
        id: knob
        width: parent.width
        height: bar.thumbHeight
        y: bar.most > 0 ? (bar.height - height) * Math.max(0, Math.min(1, bar.view.contentY / bar.most)) : 0
        names: bar.thumb
        end: bar.thumbEnd
        Rectangle {
            visible: !knob.drawn
            anchors.horizontalCenter: parent.horizontalCenter
            width: 7
            height: parent.height
            radius: 3.5
            color: bar.plain
        }
    }
    MouseArea {
        anchors.fill: parent
        property real held: 0
        preventStealing: true
        onPressed: mouse => {
            const inside = mouse.y >= knob.y && mouse.y <= knob.y + knob.height
            held = inside ? mouse.y - knob.y : knob.height / 2
            positionChanged(mouse)
        }
        onPositionChanged: mouse => {
            const room = bar.height - knob.height
            if (room > 0) {
                bar.view.contentY = Math.max(0, Math.min(1, (mouse.y - held) / room)) * bar.most
            }
        }
    }
}
