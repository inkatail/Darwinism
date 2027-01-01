// The strip with a search field at the top of a menu (MenuSearch.qml).

import QtQuick
import "ThemeValues.js" as ThemeValues

Item {
    id: bar

    required property var search
    required property var font
    property string themeDirectory: ""
    property real topLeftRadius: 0
    property real topRightRadius: 0

    readonly property var looks: search.looks
    // Keys go to the field first, as long as the menu is open.
    readonly property alias field: field
    // The keys that are not the field's: what the handler takes is accepted.
    signal keyPressed(var event)
    signal keyReleased(var event)

    height: looks.bar_height

    Fill {
        anchors.fill: parent
        fill: bar.looks.bar
        themeDirectory: bar.themeDirectory
        corners: [bar.topLeftRadius, bar.topRightRadius, 0, 0]
    }
    Rectangle {
        anchors.bottom: parent.bottom
        width: parent.width
        height: 1
        color: ThemeValues.color(bar.looks.bar_line_color)
    }
    // A press beside the field must not close the menu.
    MouseArea {
        anchors.fill: parent
    }

    Repeater {
        // The label's shadow, then the label.
        model: bar.looks.label_shadow_color === undefined ? [false] : [true, false]
        Text {
            required property bool modelData
            x: bar.looks.label_left
            y: bar.looks.label_baseline - baselineOffset + (modelData ? 1 : 0)
            text: bar.search.words.label ?? "Search"
            color: ThemeValues.color(modelData ? bar.looks.label_shadow_color : bar.looks.label_color)
            font.family: bar.font.family
            font.pixelSize: bar.looks.label_size
            font.bold: true
            renderType: Text.NativeRendering
            font.hintingPreference: Font.PreferNoHinting
        }
    }

    Fill {
        // x, y, width, height; it widens with the menu.
        readonly property var place: bar.looks.field
        x: place[0]
        y: place[1]
        width: bar.width - x - (bar.looks.width - place[0] - place[2])
        height: place[3]
        fill: bar.looks.field_edge

        Fill {
            anchors.fill: parent
            anchors.margins: 1
            fill: bar.looks.field_fill
        }

        TextInput {
            id: field
            readonly property var insets: bar.looks.field_text_insets
            x: insets[0]
            width: parent.width - insets[0] - insets[1]
            anchors.verticalCenter: parent.verticalCenter
            clip: true
            text: bar.search.text
            onTextEdited: bar.search.text = text
            color: ThemeValues.color(bar.looks.text_color)
            selectionColor: ThemeValues.color(bar.looks.selection_color)
            selectedTextColor: color
            selectByMouse: true
            font.family: bar.font.family
            font.pixelSize: bar.looks.field_text_size
            renderType: TextInput.NativeRendering
            font.hintingPreference: Font.PreferNoHinting

            Keys.priority: Keys.BeforeItem
            Keys.onPressed: event => {
                event.accepted = false
                bar.keyPressed(event)
            }
            Keys.onReleased: event => {
                event.accepted = false
                bar.keyReleased(event)
            }
        }
        // Typing replaces a binding of the field's text, so the search's own
        // changes are passed on.
        Connections {
            target: bar.search
            function onTextChanged() {
                if (field.text !== bar.search.text) {
                    field.text = bar.search.text
                }
            }
        }
    }
}
