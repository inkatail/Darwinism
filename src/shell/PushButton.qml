// A push button for the shell's own dialogs. Its looks come from a theme
// table shaped like [dialog]: fills for plain, pressed, disabled and
// default states, plus a few sizes.

import QtQuick
import "ThemeValues.js" as ThemeValues

Item {
    id: button

    required property var looks
    required property var fonts
    required property string themeDirectory
    property var labelFont: fonts.interface

    property string text: ""
    // The button that the Return key presses; themes usually colour it.
    property bool isDefault: false

    signal clicked()

    // A button with a menu: `held` after a press of this long (0: at once;
    // negative: the button has none). While its menu shows (`showsMenu`,
    // its owner's to set) it stays pressed, and a pointer not let go yet is
    // passed on to the menu, in the button's coordinates.
    property int menuDelayMs: -1
    property bool showsMenu: false
    signal held()
    signal draggedInMenu(real x, real y)
    signal releasedInMenu(real x, real y)
    // The picture of a small arrow at its end, or "", and whether its room is
    // kept while it is not shown.
    property string arrow: ""
    property bool keepsArrowRoom: arrow !== ""

    // A dialog makes all its buttons as wide as the widest wantedWidth.
    readonly property real wantedWidth:
        Math.max(looks.button_min_width ?? 0, Math.ceil(label.implicitWidth)
                 + 2 * (keepsArrowRoom ? looks.arrow_room ?? 18 : looks.button_padding ?? 12))
    height: looks.button_height ?? 24

    readonly property bool pressed: showsMenu || (area.pressed && area.containsMouse)

    Fill {
        anchors.fill: parent
        themeDirectory: button.themeDirectory
        fill: {
            let wanted = (button.isDefault ? "button_default" : "button") + (button.pressed ? "_pressed" : "")
            if (!button.enabled) {
                wanted = "button_disabled"
            }
            // A theme may leave out every look but the plain one.
            return button.looks[wanted] ?? button.looks.button ?? ({})
        }
    }

    // The default button's second look, faded in and out over the first.
    Loader {
        anchors.fill: parent
        active: button.isDefault && button.enabled && !button.pressed && button.looks.button_default_pulse !== undefined
        sourceComponent: Fill {
            themeDirectory: button.themeDirectory
            fill: button.looks.button_default_pulse
            SequentialAnimation on opacity {
                loops: Animation.Infinite
                NumberAnimation { from: 0; to: 1; duration: (button.looks.button_pulse_ms ?? 1000) / 2; easing.type: Easing.InOutSine }
                NumberAnimation { from: 1; to: 0; duration: (button.looks.button_pulse_ms ?? 1000) / 2; easing.type: Easing.InOutSine }
            }
        }
    }

    Text {
        id: label
        text: button.text
        color: {
            if (!button.enabled) {
                return ThemeValues.color(button.looks.button_disabled_text_color ?? button.looks.text_color)
            }
            return ThemeValues.color(button.isDefault ? (button.looks.button_default_text_color ?? button.looks.text_color)
                                                      : button.looks.text_color)
        }
        font.family: button.labelFont.family
        font.pixelSize: button.labelFont.size
        font.bold: button.labelFont.bold ?? false
        font.hintingPreference: Font.PreferNoHinting
        renderType: Text.NativeRendering
        anchors.horizontalCenter: parent.horizontalCenter
        // The theme may fix the baseline row; otherwise the label is centred.
        y: button.looks.button_text_baseline_row !== undefined
            ? button.looks.button_text_baseline_row - baselineOffset
            : (parent.height - height) / 2
    }

    Image {
        visible: button.arrow !== ""
        source: button.arrow === "" ? "" : "file://" + button.themeDirectory + "/" + button.arrow
        x: parent.width - width - (button.looks.arrow_right ?? 6)
        y: button.looks.arrow_top ?? Math.round((parent.height - height) / 2)
    }

    Timer {
        id: holding
        interval: Math.max(0, button.menuDelayMs)
        running: area.pressed && button.menuDelayMs > 0
        onTriggered: button.held()
    }
    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        preventStealing: button.showsMenu
        // A press that opened the menu is not the button's any more.
        property bool opened: false
        onPressed: {
            opened = button.menuDelayMs === 0
            if (opened) {
                button.held()
            }
        }
        onPositionChanged: event => {
            if (pressed && button.showsMenu) {
                opened = true
                button.draggedInMenu(event.x, event.y)
            }
        }
        onReleased: event => {
            if (button.showsMenu) {
                opened = true
                button.releasedInMenu(event.x, event.y)
            }
        }
        onClicked: {
            if (!opened) {
                button.clicked()
            }
        }
    }
}
