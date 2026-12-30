// A film's trailer, with the controls under it. On its own, since it alone
// needs Qt Multimedia.

import QtQuick
import QtMultimedia

Item {
    id: trailer

    property url address
    property string pictures: ""
    // The picture's height at a width of 480, once it is known.
    readonly property real pictureHeight: video.implicitWidth > 0 ? Math.round(480 * video.implicitHeight / video.implicitWidth) : 0
    signal closed()

    function picture(name) {
        return pictures !== "" ? pictures + "_video_cntl/" + name + ".png" : ""
    }

    // The film's particulars lie under it.
    Rectangle {
        x: 3
        width: 480
        height: parent.height - 4
        color: "#101010"
        MouseArea {
            anchors.fill: parent
        }
    }
    Rectangle {
        x: 3
        y: 2
        width: 480
        height: parent.height - 34
        color: "#000000"
        Video {
            id: video
            anchors.fill: parent
            source: trailer.address
            autoPlay: true
        }
    }
    component Control: Item {
        id: control
        property string stem: ""
        property string sign: ""
        signal pressed()
        y: trailer.height - 30
        width: 61
        height: 21
        Image {
            id: face
            source: trailer.picture(control.stem + (press.pressed ? "_on" : ""))
        }
        Text {
            visible: face.status !== Image.Ready
            anchors.centerIn: parent
            text: control.sign
            color: "#e0e0e0"
        }
        MouseArea {
            id: press
            anchors.fill: parent
            onClicked: control.pressed()
        }
    }
    Control {
        x: 3
        stem: "back"
        sign: "Back"
        onPressed: trailer.closed()
    }
    Control {
        x: 67
        stem: video.playbackState === MediaPlayer.PlayingState ? "pause" : "play"
        sign: "▶"
        onPressed: video.playbackState === MediaPlayer.PlayingState ? video.pause() : video.play()
    }
    Item {
        x: 131
        y: trailer.height - 30
        width: 352
        height: 18
        Image {
            source: trailer.picture("track")
        }
        Rectangle {
            y: 7
            width: knob.x + 8
            height: 3
            color: "#40ffffff"
        }
        Image {
            id: knob
            x: video.duration > 0 ? video.position / video.duration * 335 : 0
            source: trailer.picture("__trackthumb")
        }
        MouseArea {
            anchors.fill: parent
            onPressed: mouse => positionChanged(mouse)
            onPositionChanged: mouse => video.seek(Math.max(0, Math.min(1, (mouse.x - 8) / 335)) * video.duration)
        }
    }
}
