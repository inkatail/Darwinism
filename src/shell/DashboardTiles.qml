// Tile Game: a picture in fifteen pieces. A click sets them moving, a second
// one stops them; then a click moves the tiles between it and the gap.

import QtQuick
import "TilePuzzle.js" as TilePuzzle

DashboardWidget {
    id: root
    kind: "tiles"
    width: 172
    height: 172
    closeInset: [8, 7]

    // { picture }: one that was dropped on it.
    readonly property string pieces: dropped !== "" ? dropped : widgetConfig.picture ?? ""
    property string dropped: ""

    // board[place] is the tile there; 15 is the gap.
    property var board: TilePuzzle.solved()
    property bool mixing: false
    property bool played: false
    property int lastMoved: -1
    property int moveMs: 100
    onShownChanged: {
        if (!shown) {
            mixing = false
        }
    }

    function mixOnce() {
        const steps = TilePuzzle.neighbours(board.indexOf(15)).filter(place => board[place] !== lastMoved)
        const place = steps[Math.floor(Math.random() * steps.length)]
        lastMoved = board[place]
        board = TilePuzzle.pushed(board, place)
    }

    function click(place, slowly) {
        if (mixing) {
            mixing = false
            return
        }
        if (!played) {
            played = true
            if (!slowly) {
                moveMs = 100
                mixing = true
                return
            }
        }
        moveMs = slowly ? 1000 : 100
        board = TilePuzzle.pushed(board, place)
    }

    Timer {
        interval: 100
        running: root.mixing
        repeat: true
        triggeredOnStart: true
        onTriggered: root.mixOnce()
    }

    Image {
        id: ground
        anchors.fill: parent
        source: root.picture("default_white")
    }
    Rectangle {
        visible: ground.status !== Image.Ready
        anchors.fill: parent
        anchors.margins: 8
        radius: 6
        color: "#f4f4f4"
        border.color: "#b0b0b0"
    }

    Item {
        x: 14
        y: 11
        width: 144
        height: 144
        clip: true

        Repeater {
            model: 15
            Item {
                id: tile
                required property int index
                readonly property int place: root.board.indexOf(index)
                x: place % 4 * 36
                y: Math.floor(place / 4) * 36
                width: 36
                height: 36
                clip: true
                Behavior on x {
                    NumberAnimation { duration: root.moveMs; easing.type: Easing.InOutSine }
                }
                Behavior on y {
                    NumberAnimation { duration: root.moveMs; easing.type: Easing.InOutSine }
                }
                Image {
                    id: piece
                    x: -(tile.index % 4) * 36
                    y: -Math.floor(tile.index / 4) * 36
                    width: 144
                    height: 144
                    source: root.pieces !== "" ? root.pieces : root.picture("game")
                    onStatusChanged: {
                        if (status === Image.Ready && tile.index === 0 && root.dropped !== "" && !drops.containsDrag) {
                            root.change({ picture: root.dropped })
                            root.dropped = ""
                        } else if (status === Image.Error && root.dropped !== "") {
                            root.dropped = ""
                        }
                    }
                }
                Rectangle {
                    visible: piece.status !== Image.Ready
                    anchors.fill: parent
                    color: "#4a78b8"
                    Text {
                        anchors.centerIn: parent
                        text: tile.index + 1
                        color: "#ffffff"
                        font.pixelSize: 17
                        font.bold: true
                    }
                }
                Rectangle {
                    visible: lines.status !== Image.Ready
                    anchors.fill: parent
                    color: "transparent"
                    border.color: "#ffffff"
                    border.width: 0.5
                }
            }
        }
        Image {
            id: lines
            anchors.fill: parent
            source: root.picture("grid")
        }
        MouseArea {
            anchors.fill: parent
            onClicked: mouse => root.click(Math.floor(mouse.y / 36) * 4 + Math.floor(mouse.x / 36),
                                           (mouse.modifiers & Qt.ShiftModifier) !== 0)
        }
    }

    // A picture dropped on it takes the place of the game's; it shows while
    // it is held over it.
    DropArea {
        id: drops
        anchors.fill: parent
        onEntered: drag => {
            if (drag.hasUrls) {
                root.dropped = drag.urls[0].toString()
            } else {
                drag.accepted = false
            }
        }
        onExited: root.dropped = ""
        onDropped: drop => {
            if (drop.hasUrls) {
                root.change({ picture: drop.urls[0].toString() })
            }
            root.dropped = ""
        }
    }
}
