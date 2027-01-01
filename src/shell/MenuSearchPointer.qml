// The arrow that floats beside the entry a search of the menus found
// (MenuSearch.qml): it pops up, then goes round in a small circle.

import QtQuick
import QtQuick.Effects
import "ThemeValues.js" as ThemeValues

Item {
    id: pointer

    // [menu.search.pointer]
    required property var looks
    property string themeDirectory: ""

    width: looks.width
    height: looks.height

    // Shows it anew, for another entry.
    function popUp() {
        circling.stop()
        turn = 0
        popping.restart()
    }

    property real turn: 0
    Item {
        anchors.fill: parent
        transform: Translate {
            x: Math.sin(pointer.turn * 2 * Math.PI) * pointer.looks.circle_radius
            y: -Math.cos(pointer.turn * 2 * Math.PI) * pointer.looks.circle_radius
        }

        Image {
            anchors.fill: parent
            source: "file://" + pointer.themeDirectory + "/" + pointer.looks.image
            layer.enabled: pointer.looks.shadow !== undefined
            layer.effect: MultiEffect {
                shadowEnabled: true
                shadowColor: ThemeValues.color(pointer.looks.shadow.color)
                shadowVerticalOffset: pointer.looks.shadow.drop
                blurMax: 2 * pointer.looks.shadow.blur
                shadowBlur: 0.5
            }
        }
    }

    SequentialAnimation {
        id: popping
        NumberAnimation {
            target: pointer
            property: "scale"
            from: 1
            to: pointer.looks.pop_scale
            duration: pointer.looks.pop_ms / 2
        }
        NumberAnimation {
            target: pointer
            property: "scale"
            to: 1
            duration: pointer.looks.pop_ms / 2
        }
        ScriptAction {
            script: circling.restart()
        }
    }
    SequentialAnimation {
        id: circling
        PauseAnimation {
            duration: 130
        }
        NumberAnimation {
            target: pointer
            property: "turn"
            from: 0
            to: 1
            duration: pointer.looks.circle_ms
            loops: Animation.Infinite
        }
    }
    onVisibleChanged: {
        if (!visible) {
            popping.stop()
            circling.stop()
        }
    }
}
