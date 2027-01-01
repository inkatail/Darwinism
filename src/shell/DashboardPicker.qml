// The Dashboard's widgets to choose from: a page like the application grid,
// over the Dashboard's own backdrop. Its measures are the theme's [app_grid].

import QtQuick
import "AppGridPlaces.js" as AppGridPlaces
import "ThemeValues.js" as ThemeValues

Item {
    id: picker

    required property var settings
    // [{ type, name, icon }]
    property var widgets: []
    property string filter: ""
    // Where "More Widgets…" leads; without it there is no such button.
    property string moreAddress: ""
    signal chosen(string type, bool slowly)
    signal dismissed()

    readonly property var looks: settings.theme.app_grid ?? ({})
    readonly property var searchLooks: looks.search ?? ({})
    readonly property var labelFont: (settings.theme.fonts ?? ({})).app_grid_label ?? ({})
    readonly property var shown: widgets.filter(widget => widget.name.toLowerCase().includes(filter.toLowerCase()))
        .sort((one, other) => one.name.localeCompare(other.name))

    // As in AppGrid.qml, without a dock.
    readonly property int columns: looks.columns ?? 7
    readonly property int rows: looks.rows ?? 5
    readonly property var filled: looks.filling !== undefined && width > 0 && height > 0
        ? AppGridPlaces.filling(looks.filling, width, height, { left: 0, right: 0, bottom: 0 }, columns, rows) : null
    readonly property real gridInset: (searchLooks.top ?? 24) + (searchLooks.height ?? 28) + 26
    readonly property real below: (looks.page_dots?.center_above_bottom ?? 40) + 28
    readonly property real scaling: Math.max(0.6, Math.min(1.55,
        (width * 0.92) / (columns * (looks.column_pitch ?? 160)),
        Math.max(200, height - gridInset - below) / (rows * (looks.row_pitch ?? 120))))
    readonly property real pitchX: filled?.pitchX ?? Math.round((looks.column_pitch ?? 160) * scaling)
    readonly property real pitchY: filled?.pitchY ?? Math.round((looks.row_pitch ?? 120) * scaling)
    readonly property real iconSize: filled?.icon ?? Math.round((looks.icon_size ?? 64) * scaling)
    readonly property real labelBaseline: filled !== null ? filled.icon + looks.filling.name_baseline
                                                          : Math.round((looks.label_baseline ?? 114) * scaling)
    readonly property real gridTop: filled !== null ? filled.y + filled.iconTop
        : Math.round(gridInset + Math.max(0, (height - gridInset - below - rows * pitchY) * 0.35))
    readonly property real gridLeft: (filled !== null ? filled.x
        : Math.round(width / 2 - columns / 2 * pitchX + (looks.columns_shift ?? 0) * scaling))
        + AppGridPlaces.shiftOfShortRow(shown.length, columns, pitchX, filled !== null && filter !== "")
    readonly property var selectionLooks: looks.selection ?? null
    property int selected: -1
    onFilterChanged: selected = selectionLooks !== null && filter !== "" && shown.length > 0 ? 0 : -1

    function takeKeys() {
        filter = ""
        field.text = ""
        field.forceActiveFocus()
    }

    MouseArea {
        anchors.fill: parent
        onClicked: picker.dismissed()
    }

    Item {
        anchors.horizontalCenter: parent.horizontalCenter
        y: picker.searchLooks.top ?? 24
        width: picker.searchLooks.width ?? 240
        height: picker.searchLooks.height ?? 28

        Fill {
            anchors.fill: parent
            fill: picker.searchLooks.background ?? ({ color: "#ffffff30", radius: 6 })
            themeDirectory: picker.settings.theme_directory
        }
        Image {
            visible: picker.searchLooks.clear_button !== undefined && field.text !== ""
            x: parent.width - width - (picker.searchLooks.clear_button?.right ?? 6)
            anchors.verticalCenter: parent.verticalCenter
            z: 1
            opacity: picker.searchLooks.clear_button?.opacity ?? 1
            source: picker.searchLooks.clear_button !== undefined
                ? "file://" + picker.settings.theme_directory + "/" + picker.searchLooks.clear_button.image : ""
            MouseArea {
                anchors.fill: parent
                onClicked: field.text = ""
            }
        }
        Image {
            x: (picker.searchLooks.icon_inset ?? [8, 5])[0]
            y: (picker.searchLooks.icon_inset ?? [8, 5])[1]
            source: picker.searchLooks.icon ? "file://" + picker.settings.theme_directory + "/" + picker.searchLooks.icon : ""
        }
        TextInput {
            id: field
            anchors.fill: parent
            anchors.leftMargin: picker.searchLooks.text_left ?? 28
            anchors.rightMargin: 10
            verticalAlignment: TextInput.AlignVCenter
            color: ThemeValues.color(picker.searchLooks.text_color ?? "#ffffff")
            font.family: picker.labelFont.family ?? ""
            font.pixelSize: picker.searchLooks.text_size ?? picker.labelFont.size ?? 13
            renderType: Text.NativeRendering
            clip: true
            cursorDelegate: Item {}
            onTextChanged: picker.filter = text
            Keys.onEscapePressed: text !== "" ? text = "" : picker.dismissed()
            onAccepted: {
                const widget = picker.shown[picker.selected] ?? (picker.selectionLooks === null ? picker.shown[0] : undefined)
                if (widget !== undefined) {
                    picker.chosen(widget.type, false)
                }
            }
            Keys.onPressed: event => {
                const direction = ({ [Qt.Key_Left]: "left", [Qt.Key_Right]: "right",
                                     [Qt.Key_Up]: "up", [Qt.Key_Down]: "down" })[event.key]
                if (picker.selectionLooks !== null && direction !== undefined) {
                    picker.selected = AppGridPlaces.stepped(picker.selected, direction, picker.columns,
                                                            picker.shown.length)
                    event.accepted = true
                }
            }
        }
    }

    AppGridNothingFound {
        visible: picker.filter !== "" && picker.shown.length === 0
        looks: picker.looks
        fonts: picker.settings.theme.fonts
        text: picker.settings.config.app_grid?.no_results_label ?? "No Results"
        x: Math.round((picker.width - width) / 2)
        y: Math.round((picker.filled !== null ? picker.filled.y + picker.rows * picker.filled.pitchY / 2
                                              : picker.height / 2) - height / 2)
    }

    Repeater {
        model: picker.shown

        Item {
            id: cell
            required property var modelData
            required property int index
            x: picker.gridLeft + index % picker.columns * picker.pitchX
            y: picker.gridTop + Math.floor(index / picker.columns) * picker.pitchY
            width: picker.pitchX
            height: picker.pitchY

            AppGridSelection {
                looks: cell.index === picker.selected ? picker.selectionLooks : null
                themeDirectory: picker.settings.theme_directory
                iconSize: picker.iconSize
                nameWidth: nameText.implicitWidth
            }
            AppGridIconShadow {
                shadow: picker.looks.icon_shadow?.image !== undefined ? picker.looks.icon_shadow : null
                themeDirectory: picker.settings.theme_directory
                iconSize: picker.iconSize
            }
            Image {
                id: icon
                anchors.horizontalCenter: parent.horizontalCenter
                width: picker.iconSize
                height: picker.iconSize
                sourceSize: Qt.size(256, 256)
                mipmap: true
                source: cell.modelData.icon
                opacity: press.pressed ? 0.6 : 1
            }
            // Without the theme's picture: a plain tile with the first letter.
            Rectangle {
                visible: icon.status !== Image.Ready
                anchors.fill: icon
                radius: width * 0.18
                color: ThemeValues.color("#ffffff30")
                Text {
                    anchors.centerIn: parent
                    text: cell.modelData.name.charAt(0)
                    color: "#ffffff"
                    font.pixelSize: parent.height * 0.5
                }
            }
            DashboardText {
                id: nameText
                anchors.horizontalCenter: parent.horizontalCenter
                y: picker.labelBaseline - baselineOffset
                text: cell.modelData.name
                color: ThemeValues.color(picker.looks.label_color ?? "#ffffff")
                style: Text.Raised
                styleColor: ThemeValues.color(picker.looks.label_shadow_color ?? "#000000a0")
                font.family: picker.labelFont.family ?? ""
                font.pixelSize: picker.labelFont.size ?? 13
                font.bold: picker.labelFont.bold ?? false
            }
            MouseArea {
                id: press
                anchors.fill: icon
                onClicked: mouse => picker.chosen(cell.modelData.type, (mouse.modifiers & Qt.ShiftModifier) !== 0)
            }
        }
    }

    Rectangle {
        visible: picker.moreAddress !== ""
        x: 100
        y: parent.height - 10 - height
        width: moreText.implicitWidth + 32
        height: 32
        radius: 16
        color: ThemeValues.color(more.pressed ? "#000000cc" : "#00000080")
        border.color: more.pressed ? "#808080" : "#ffffff"
        border.width: 2.5
        DashboardText {
            id: moreText
            anchors.centerIn: parent
            text: "More Widgets…"
            color: more.pressed ? "#808080" : "#ffffff"
            style: Text.Raised
            styleColor: ThemeValues.color("#000000a0")
            font.family: picker.settings.theme.fonts?.dashboard?.family ?? ""
            font.pixelSize: 14
            font.bold: true
        }
        MouseArea {
            id: more
            anchors.fill: parent
            onClicked: Qt.openUrlExternally(picker.moreAddress)
        }
    }
}
