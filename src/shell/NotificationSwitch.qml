// The Do Not Disturb switch of the notification list: two words side by side
// that slide behind a rounded opening, and a knob that slides with them. It
// can be pressed or dragged. Theme: [notifications.list.quiet].

import QtQuick
import QtQuick.Effects

Item {
    id: control

    required property var looks
    required property string themeDirectory
    property bool on: false
    signal toggled(bool on)

    function picture(key) {
        return looks[key] !== undefined ? "file://" + themeDirectory + "/" + looks[key] : ""
    }

    width: looks.switch_width ?? 64
    height: looks.switch_height ?? 21

    // From 0 (off) to 1 (on); under the pointer while the knob is dragged.
    property real place: drag.active ? dragged : (on ? 1 : 0)
    property real dragged: 0
    Behavior on place {
        enabled: !drag.active
        NumberAnimation { duration: control.looks.slide_ms ?? 250; easing.type: Easing.InOutQuad }
    }
    readonly property real knobReach: 3
    readonly property real knobTravel: width + 2 * knobReach - knob.width

    Item {
        id: words
        anchors.fill: parent
        clip: true
        visible: false
        layer.enabled: true
        Image {
            x: (1 - control.place) * (control.width - width - control.knobReach)
            width: control.looks.words_width ?? 102
            height: parent.height
            source: control.picture("words_image")
        }
    }
    // The opening's two pictures are round ends that stretch from the middle.
    component Opening: BorderImage {
        anchors.fill: parent
        border { left: 11; right: 11; top: 0; bottom: 0 }
    }
    Opening {
        id: shape
        source: control.picture("shape_image")
        visible: false
        layer.enabled: true
    }
    MultiEffect {
        anchors.fill: parent
        source: words
        maskEnabled: true
        maskSource: shape
        // The mask's own soft edge, not a hard one.
        maskThresholdMin: 0.5
        maskSpreadAtMin: 1.0
    }
    Opening {
        source: control.picture("shade_image")
    }
    Image {
        id: knob
        x: -control.knobReach + control.place * control.knobTravel
        source: control.picture(tap.pressed || drag.active ? "knob_pressed_image" : "knob_image")
    }

    TapHandler {
        id: tap
        onTapped: control.toggled(!control.on)
    }
    DragHandler {
        id: drag
        target: null
        yAxis.enabled: false
        property real start: 0
        onActiveChanged: {
            if (active) {
                start = control.on ? 1 : 0
                control.dragged = start
            } else if ((control.dragged > 0.5) !== control.on) {
                control.toggled(!control.on)
            }
        }
        onTranslationChanged: {
            if (active) {
                control.dragged = Math.max(0, Math.min(1, start + translation.x / control.knobTravel))
            }
        }
    }
}
