// What a search of the menus found (MenuSearch.qml), in place of the Help
// menu's own entries: what it is on the left, its name on the right.

import QtQuick
import "ThemeValues.js" as ThemeValues

Item {
    id: list

    required property var search
    required property var font
    // The [menu] table, for a marked row.
    required property var menuLooks
    property string themeDirectory: ""
    property bool still: false

    signal chosen(var result)

    readonly property var looks: search.looks
    readonly property real kindWidth: Math.round(width * looks.kind_share)

    height: rows.height

    // The names' side is a little darker, past a line.
    Rectangle {
        x: list.kindWidth
        width: parent.width - x
        height: parent.height + (list.looks.foot ?? 0)
        color: ThemeValues.color(list.looks.names_tint)
    }
    Rectangle {
        x: list.kindWidth - 1
        width: 1
        height: parent.height + (list.looks.foot ?? 0)
        color: ThemeValues.color(list.looks.line_color)
    }

    component ResultText: Text {
        height: list.looks.row_height
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
        textFormat: Text.PlainText
        font.family: list.font.family
        renderType: Text.NativeRendering
        font.hintingPreference: Font.PreferNoHinting
    }

    Column {
        id: rows
        width: parent.width

        Repeater {
            model: list.search.results.length > 0 ? list.search.results : [null]

            Item {
                id: row
                required property int index
                required property var modelData
                readonly property bool isMarked: modelData !== null && list.search.marked === index

                width: rows.width
                height: index === 0 ? list.looks.first_row_height : list.looks.row_height

                Item {
                    anchors.bottom: parent.bottom
                    width: parent.width
                    height: list.looks.row_height

                    ResultText {
                        visible: row.index === 0 && row.modelData !== null
                        x: 7
                        width: list.kindWidth - 14
                        horizontalAlignment: Text.AlignRight
                        text: list.search.words.entries ?? "Menu Items"
                        color: ThemeValues.color(list.looks.kind_color)
                        font.pixelSize: list.looks.kind_size
                    }
                    Fill {
                        visible: row.isMarked
                        x: list.kindWidth
                        width: parent.width - x
                        height: parent.height
                        fill: list.menuLooks.highlight
                        themeDirectory: list.themeDirectory
                    }
                    Image {
                        id: icon
                        visible: row.modelData !== null && list.looks.entry_icon !== undefined
                        x: list.kindWidth + 7
                        width: 16
                        height: 16
                        anchors.verticalCenter: parent.verticalCenter
                        source: visible ? "file://" + list.themeDirectory + "/" + list.looks.entry_icon : ""
                    }
                    ResultText {
                        x: list.kindWidth + (icon.visible ? 24 : 0) + 7
                        width: parent.width - x - 7
                        text: row.modelData?.label ?? list.search.words.nothing_found ?? "No Results Found"
                        color: ThemeValues.color(row.isMarked ? list.menuLooks.highlight_text_color
                                                              : list.menuLooks.text_color)
                        font.pixelSize: list.looks.name_size
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    enabled: !list.still && row.modelData !== null
                    hoverEnabled: true
                    onPositionChanged: list.search.marked = row.index
                    onClicked: list.chosen(row.modelData)
                }
            }
        }
    }
}
