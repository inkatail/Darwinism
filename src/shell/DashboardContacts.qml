// Contacts: finds a card by name, in the vCard files other programs keep in
// ~/.local/share/contacts and ~/.contacts.

import QtQuick
import Quickshell.Io
import "ThemeValues.js" as ThemeValues
import "VCards.js" as VCards

DashboardWidget {
    id: root
    kind: "contacts"
    width: 288
    closeInset: [8, 5]

    // { height }: how far it unrolls.
    property var cards: []
    property var found: []
    property int marked: 0
    // The card shown, by its place in `cards`; -1 for the list of names.
    property int open: -1
    readonly property var card: open >= 0 ? cards[open] ?? null : null
    readonly property bool unrolled: card !== null || found.length > 0
    readonly property int unrolledHeight: Math.max(145, dragged > 0 ? dragged : widgetConfig.height ?? 400)
    property int dragged: 0
    height: unrolled ? unrolledHeight : 88
    Behavior on height {
        enabled: root.dragged === 0
        NumberAnimation { duration: 400; easing.type: Easing.InOutSine }
    }

    function takeKeys() {
        field.input.forceActiveFocus()
    }
    function search(typed) {
        open = -1
        marked = 0
        found = VCards.matching(cards, typed)
        if (found.length === 1) {
            show(found[0])
        }
    }
    function show(card) {
        open = cards.indexOf(card)
        details.contentY = 0
    }
    function clear() {
        field.text = ""
        open = -1
        found = []
    }

    Process {
        id: reader
        command: ["sh", "-c", "find -L \"${XDG_DATA_HOME:-$HOME/.local/share}/contacts\" \"$HOME/.contacts\" "
            + "-type f -iname '*.vcf' -size -4096k -exec cat {} \\; -exec echo \\; 2>/dev/null"]
        stdout: StdioCollector {
            onStreamFinished: root.cards = VCards.read(text)
        }
    }
    onShownChanged: {
        if (shown) {
            reader.running = true
        }
    }
    Component.onCompleted: reader.running = true

    component Words: DashboardText {
        font.family: "Helvetica"
        font.pixelSize: 12
        font.bold: true
        color: ThemeValues.color("#000000d8")
        style: Text.Raised
        styleColor: ThemeValues.color("#ffffff7e")
    }

    Image {
        id: topPicture
        source: root.picture("Top")
    }
    Image {
        y: 27
        width: 288
        height: root.height - 59
        source: root.picture("Middle")
    }
    Image {
        y: root.height - 32
        source: root.picture(root.unrolled ? "Bottom_Dark" : "Bottom_Light")
    }
    Rectangle {
        visible: topPicture.status !== Image.Ready
        anchors.fill: parent
        anchors.margins: 7
        radius: 6
        color: "#e4e5e8"
    }

    Item {
        x: 20
        y: 15
        width: 48
        height: 49
        clip: true
        Image {
            id: face
            anchors.fill: parent
            fillMode: Image.PreserveAspectCrop
            source: root.card === null ? root.picture("PersonSquare")
                : root.card.photo !== "" ? root.card.photo
                : root.picture(root.card.isCompany ? "CompanySquare" : "PersonSquare")
        }
        Image {
            visible: root.card !== null && root.card.photo !== ""
            source: root.picture("PictureBevel")
        }
        Rectangle {
            visible: face.status !== Image.Ready
            anchors.fill: parent
            color: "#f4f4f4"
            border.color: "#b0b0b0"
        }
    }
    DashboardField {
        id: field
        x: 74
        y: 13
        width: 194
        height: 24
        rounded: true
        placeholder: "Name"
        fontFamily: root.fontFamily
        fontSize: 13
        onEdited: root.search(text)
        onDismissed: root.clear()
        onAccepted: {
            if (root.card === null && root.found.length > 0) {
                root.show(root.found[root.marked])
            }
        }
        input.Keys.onUpPressed: root.marked = Math.max(0, root.marked - 1)
        input.Keys.onDownPressed: root.marked = Math.min(root.found.length - 1, root.marked + 1)
    }
    Words {
        x: 75
        y: 47
        width: 190
        elide: Text.ElideRight
        text: root.card !== null ? root.card.name
            : field.text !== "" && root.found.length === 0 ? "No Matching Cards" : ""
    }
    Words {
        visible: text !== "" && text !== root.card?.name
        x: 75
        y: 61
        width: 190
        elide: Text.ElideRight
        text: root.card?.company ?? ""
        color: ThemeValues.color("#00000095")
    }

    ListView {
        id: names
        visible: root.card === null && root.height > 120
        x: 64
        y: 77
        width: 186
        height: root.height - 77 - 34
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        model: visible ? root.found : []
        currentIndex: root.marked
        delegate: Item {
            id: row
            required property var modelData
            required property int index
            readonly property bool chosen: index === root.marked
            width: 186
            height: 18
            Rectangle {
                visible: row.chosen && cap.status !== Image.Ready
                anchors.fill: parent
                radius: 9
                color: "#9fb4d8"
            }
            Image {
                id: cap
                visible: row.chosen
                source: root.picture("NameSelectorLeft")
            }
            Image {
                visible: row.chosen
                x: 9
                width: 168
                height: 18
                source: root.picture("NameSelectorMiddle")
            }
            Image {
                visible: row.chosen
                x: 177
                source: root.picture("NameSelectorRight")
            }
            Words {
                x: 12
                width: 165
                anchors.verticalCenter: parent.verticalCenter
                elide: Text.ElideRight
                text: row.modelData.name
            }
            MouseArea {
                anchors.fill: parent
                hoverEnabled: true
                onEntered: root.marked = row.index
                onClicked: root.show(row.modelData)
            }
        }
    }
    Flickable {
        id: details
        visible: root.card !== null && root.height > 120
        x: 20
        y: 77
        width: 248
        height: root.height - 77 - 34
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        contentHeight: lines.height
        Column {
            id: lines
            width: 236
            spacing: 6
            Repeater {
                model: root.card?.lines ?? []
                Item {
                    id: line
                    required property var modelData
                    width: 236
                    height: Math.max(16, value.height)
                    Words {
                        width: 66
                        horizontalAlignment: Text.AlignRight
                        elide: Text.ElideRight
                        text: line.modelData.label
                        color: ThemeValues.color("#00000079")
                    }
                    Words {
                        id: value
                        x: 84
                        width: 152
                        wrapMode: Text.Wrap
                        textFormat: Text.PlainText
                        text: line.modelData.value
                        font.underline: link.containsMouse && line.modelData.link !== ""
                        MouseArea {
                            id: link
                            anchors.fill: parent
                            hoverEnabled: true
                            enabled: line.modelData.link !== ""
                            onClicked: Qt.openUrlExternally(line.modelData.link)
                        }
                    }
                }
            }
        }
    }
    DashboardScrollbar {
        id: bar
        visible: root.unrolled && root.height > 120 && bar.most > 0.5
        x: 259
        y: 77
        width: 12
        height: root.height - 77 - 36
        view: root.card !== null ? details : names
        thumbEnd: 6
    }

    Item {
        visible: root.unrolled && root.height > 120
        y: root.height - 32
        width: 288
        height: 32
        Repeater {
            model: root.card !== null ? [["Previous", 95, -1], ["Next", 185, 1]] : []
            Item {
                id: arrow
                required property var modelData
                x: modelData[1]
                y: 5
                width: 9
                height: 12
                Image {
                    id: arrowPicture
                    source: root.picture(arrow.modelData[0] + (arrowPress.pressed ? " Pressed" : ""))
                }
                Words {
                    visible: arrowPicture.status !== Image.Ready
                    anchors.centerIn: parent
                    text: arrow.modelData[2] < 0 ? "◂" : "▸"
                }
                MouseArea {
                    id: arrowPress
                    anchors.fill: parent
                    anchors.margins: -4
                    onClicked: {
                        root.open = (root.open + arrow.modelData[2] + root.cards.length) % root.cards.length
                        details.contentY = 0
                    }
                }
            }
        }
        DashboardText {
            x: 15
            y: 4
            width: 253
            horizontalAlignment: Text.AlignHCenter
            text: root.card !== null ? (root.open + 1) + " of " + root.cards.length : root.found.length + " found"
            color: ThemeValues.color("#ffffffc3")
            style: Text.Raised
            styleColor: ThemeValues.color("#0000003a")
            font.family: "Helvetica"
            font.pixelSize: 11
            font.bold: true
        }
        // The lower edge is pulled to make it larger.
        MouseArea {
            x: 10
            y: 18
            width: 268
            height: 8
            preventStealing: true
            cursorShape: Qt.SizeVerCursor
            onPressed: root.dragged = root.height
            onPositionChanged: mouse => root.dragged = Math.max(145, mapToItem(root, 0, mouse.y).y + 10)
            onReleased: {
                root.change({ height: root.dragged })
                Qt.callLater(() => root.dragged = 0)
            }
        }
    }
}
