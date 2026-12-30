// Web Clip: a part of a web page, live, in one of six frames. An empty one
// asks for the address; the part is then chosen by moving the page and
// pulling the corner.

import QtQuick
import QtQuick.Effects
import Quickshell.Widgets
import "ThemeValues.js" as ThemeValues

DashboardWidget {
    id: root
    kind: "webclip"
    closeInset: [15, 15]

    // { address, x, y, width, height, frame }
    readonly property string address: widgetConfig.address ?? ""
    readonly property string frame: widgetConfig.frame ?? "glass"
    property bool choosing: false
    property int dragWidth: 0
    property int dragHeight: 0
    readonly property int clipWidth: dragWidth > 0 ? dragWidth : widgetConfig.width ?? 344
    readonly property int clipHeight: dragHeight > 0 ? dragHeight : widgetConfig.height ?? 232

    // By frame: the page's distance from the left, top, right and bottom.
    readonly property var frames: ({
        glass: { name: "Glass", inset: [11, 6, 12, 16] },
        black: { name: "Black Edge", inset: [18, 12, 18, 22] },
        vintage: { name: "Vintage Corners", inset: [30, 30, 30, 30] },
        deckled: { name: "Deckled Edge", inset: [27, 18, 27, 36] },
        pegboard: { name: "Pegboard", inset: [20, 14, 25, 26] },
        torn: { name: "Torn Edge", inset: [0, 0, 0, 0] }
    })
    // The pictures a frame of three columns is made of, over the page:
    // [name, x, y, width, height].
    function threeColumns(prefix, across, side, top, bottom) {
        const w = width
        const h = height
        // A clip smaller than two corners has them narrower.
        const c = Math.min(across, Math.floor(w / 2))
        const row = (name, y, wide, tall) => [[prefix + name + "_left", 0, y, wide, tall],
            [prefix + name + "_mid", wide, y, w - 2 * wide, tall], [prefix + name + "_right", w - wide, y, wide, tall]]
        return row("mid", top, side, h - top - bottom).concat(row("top", 0, c, top), row("bottom", h - bottom, c, bottom))
    }
    readonly property var pieces: {
        const w = width
        const h = height
        switch (frame) {
        case "glass":
            return threeColumns("", 58, 58, 30, 19)
        case "black":
            return threeColumns("blackedge_", 183, 58, 123, 30)
        case "vintage":
            return [["topleft", 0, 0, 50, 50], ["topstretch", 49, 10, w - 98, 29], ["topright", w - 50, 0, 50, 50],
                    ["leftstretch", 10, 48, 28, h - 91], ["rightstretch", w - 38, 48, 28, h - 91],
                    ["bottomleft", 0, h - 45, 49, 45], ["bottomstretch", 45, h - 38, w - 90, 30],
                    ["bottomright", w - 50, h - 45, 50, 45]].map(piece => ["vintagecorners_" + piece[0]].concat(piece.slice(1)))
        case "pegboard":
            return [["topleft", 0, 0, 17, 12], ["topright", w - 17, 0, 17, 12], ["topstretch", 17, 0, w - 34, 8],
                    ["bottomleft", 0, h - 22, 17, 22], ["leftstretch", 0, 12, 11, h - 34],
                    ["bottomright", w - 17, h - 22, 17, 22], ["rightstretch", w - 12, 12, 12, h - 34],
                    ["bottomstretch", 17, h - 15, w - 34, 15]].map(piece => ["pegboard_" + piece[0] + "metal"].concat(piece.slice(1)))
        }
        return []
    }
    readonly property var look: frames[frame] ?? frames.glass
    readonly property var inset: look.inset

    width: flipped ? 366 : clipWidth + inset[0] + inset[2]
    height: flipped ? 255 : clipHeight + inset[1] + inset[3]

    function takeKeys() {
        if (address === "" && !flipped) {
            field.input.forceActiveFocus()
        }
    }
    function open(typed) {
        const wanted = typed.trim()
        if (wanted === "" || /\s/.test(wanted)) {
            return
        }
        const address = /^https?:\/\//i.test(wanted) ? wanted : "https://" + wanted
        change({ address: address, x: 0, y: 0 })
        choosing = true
    }

    component Words: DashboardText {
        font.family: root.fontFamily
        font.pixelSize: 10
        font.bold: true
    }

    DashboardFlip {
        anchors.fill: parent
        flipped: root.flipped
        duration: root.flipMs

        Item {
            id: hole
            x: root.inset[0]
            y: root.inset[1]
            width: root.clipWidth
            height: root.clipHeight
            layer.enabled: root.frame === "torn" && tornEdge.status === Image.Ready
            layer.effect: MultiEffect {
                maskEnabled: true
                maskSource: tornMask
                maskThresholdMin: 0.5
                maskSpreadAtMin: 1
            }

            Rectangle {
                anchors.fill: parent
                gradient: Gradient {
                    GradientStop { position: 0; color: "#9a9a9a" }
                    GradientStop { position: 1; color: "#d8d8d8" }
                }
            }
            Loader {
                id: page
                anchors.fill: parent
                active: root.address !== "" && root.shown
                sourceComponent: DashboardWebPage {
                    address: root.address
                    scrollX: root.widgetConfig.x ?? 0
                    scrollY: root.widgetConfig.y ?? 0
                    choosing: root.choosing
                    onMoved: (x, y) => root.change({ x: x, y: y })
                }
            }
            Words {
                visible: text !== ""
                anchors.centerIn: parent
                width: parent.width - 40
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                text: page.item?.failed ?? ""
                color: "#202020"
                font.pixelSize: 13
            }
            Column {
                visible: root.address === ""
                anchors.centerIn: parent
                spacing: 10
                Words {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: "Address of the web page:"
                    color: "#303030"
                    font.pixelSize: 13
                }
                DashboardField {
                    id: field
                    width: 260
                    height: 21
                    fontFamily: root.fontFamily
                    fontSize: 12
                    placeholder: "www.example.com"
                    onAccepted: root.open(text)
                    onDismissed: text = ""
                }
            }
            // While choosing: how to, and the end of it.
            Rectangle {
                visible: root.choosing
                width: parent.width
                height: 28
                color: "#5b3a8a"
                Words {
                    x: 10
                    width: parent.width - 80
                    anchors.verticalCenter: parent.verticalCenter
                    elide: Text.ElideRight
                    text: "Move the page and pull the corner"
                    font.pixelSize: 12
                }
                DashboardDoneButton {
                    x: parent.width - width - 6
                    anchors.verticalCenter: parent.verticalCenter
                    pictures: root.shared
                    fontFamily: root.fontFamily
                    onClicked: root.choosing = false
                }
            }
        }
        Item {
            id: tornMask
            width: root.clipWidth
            height: root.clipHeight
            visible: false
            layer.enabled: true
            clip: true
            // The corner keeps its size; a larger clip goes on tearing from it.
            Rectangle {
                width: Math.max(0, parent.width - 28)
                height: Math.max(0, parent.height - 27)
            }
            Image {
                id: tornEdge
                x: parent.width - width
                y: parent.height - height
                source: root.frame === "torn" ? root.picture("frames/torn_corner") : ""
            }
            Image {
                visible: height > 0
                x: parent.width - width
                height: Math.max(0, tornEdge.y)
                fillMode: Image.TileVertically
                verticalAlignment: Image.AlignTop
                source: root.frame === "torn" ? root.picture("frames/torn_top") : ""
            }
            Image {
                visible: width > 0
                y: parent.height - height
                width: Math.max(0, tornEdge.x)
                fillMode: Image.TileHorizontally
                horizontalAlignment: Image.AlignLeft
                source: root.frame === "torn" ? root.picture("frames/torn_bottom") : ""
            }
        }

        // The board: a band of its three rows of holes around the page.
        ClippingRectangle {
            visible: root.frame === "pegboard"
            x: 8
            y: 2
            width: root.width - 20
            height: root.height - 14
            radius: 7
            color: "transparent"
            Repeater {
                model: root.frame !== "pegboard" ? []
                    : [[0, 0, root.width - 20, 12], [0, root.height - 26 - 2, root.width - 20, 14],
                       [0, 0, 12, root.height - 14], [root.width - 33, 0, 13, root.height - 14]]
                Image {
                    required property var modelData
                    x: modelData[0]
                    y: modelData[1]
                    width: modelData[2]
                    height: modelData[3]
                    fillMode: Image.Tile
                    horizontalAlignment: Image.AlignLeft
                    verticalAlignment: Image.AlignTop
                    source: root.picture("frames/pegboard")
                }
            }
        }
        DashboardWebClipDeckle {
            visible: root.frame === "deckled"
            anchors.fill: parent
            pictures: root.frame === "deckled" && root.pictures !== "" ? root.pictures + "frames/scalloped_" : ""
        }
        Repeater {
            model: root.pieces
            Image {
                required property var modelData
                x: modelData[1]
                y: modelData[2]
                width: Math.max(0, modelData[3])
                height: Math.max(0, modelData[4])
                source: root.picture("frames/" + modelData[0])
            }
        }
        // Light falls on the board's upper part.
        DashboardNine {
            visible: drawn && root.frame === "pegboard"
            x: 11
            y: 6
            width: root.width - 22
            height: 107
            pictures: root.frame === "pegboard" && root.pictures !== "" ? root.pictures + "frames/" : ""
            names: ["pegboard_leftshine", "pegboard_stretchshine", "pegboard_rightshine", "", "", "", "", "", ""]
            sides: [77, 77]
            ends: [107, 0]
        }
        Rectangle {
            visible: root.pictures === ""
            x: root.inset[0] - 3
            y: root.inset[1] - 3
            width: root.clipWidth + 6
            height: root.clipHeight + 6
            color: "transparent"
            border.color: "#f0f0f0"
            border.width: 3
        }

        MouseArea {
            visible: root.choosing || root.address === ""
            x: root.width - root.inset[2] - 14
            y: root.height - root.inset[3] - 14
            width: 16
            height: 16
            preventStealing: true
            cursorShape: Qt.SizeFDiagCursor
            Image {
                source: root.picture("frames/resize")
            }
            onPressed: {
                root.dragWidth = root.clipWidth
                root.dragHeight = root.clipHeight
            }
            onPositionChanged: mouse => {
                const at = mapToItem(hole, mouse.x, mouse.y)
                root.dragWidth = Math.max(120, Math.min(1024, at.x + 7))
                root.dragHeight = Math.max(80, at.y + 7)
            }
            onReleased: {
                root.change({ width: root.dragWidth, height: root.dragHeight })
                root.dragWidth = 0
                root.dragHeight = 0
            }
        }
        DashboardInfoButton {
            x: root.width - root.inset[2] - 20
            y: root.height - root.inset[3] - 20
            visible: !root.choosing && root.address !== ""
            pictures: root.shared
            tone: "black"
            widgetHovered: root.hovered
            onClicked: root.flipped = true
        }

        back: [
            Image {
                id: backPicture
                source: root.picture("backside")
            },
            Rectangle {
                visible: backPicture.status !== Image.Ready
                anchors.fill: parent
                anchors.margins: 7
                radius: 4
                color: ThemeValues.color("#4d4d50")
            },
            Words {
                x: 22
                y: 16
                text: "Theme: " + root.look.name
            },
            Grid {
                x: 24
                y: 36
                columns: 3
                columnSpacing: 10
                rowSpacing: 8
                Repeater {
                    model: [["glass", "glassicon"], ["black", "blackicon"], ["vintage", "vintageicon"],
                            ["deckled", "deckledicon"], ["pegboard", "pegboardicon"], ["torn", "frames/tornedge"]]
                    Item {
                        id: choice
                        required property var modelData
                        width: 97
                        height: 70
                        Image {
                            visible: root.frame === choice.modelData[0]
                            source: root.picture("selection")
                        }
                        Image {
                            id: choicePicture
                            anchors.centerIn: parent
                            source: root.picture(choice.modelData[1])
                        }
                        Words {
                            visible: choicePicture.status !== Image.Ready
                            anchors.centerIn: parent
                            text: root.frames[choice.modelData[0]].name
                            font.underline: root.frame === choice.modelData[0]
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: root.change({ frame: choice.modelData[0] })
                            onDoubleClicked: root.flipped = false
                        }
                    }
                }
            },
            DashboardDoneButton {
                id: done
                x: 346 - width
                y: 215
                pictures: root.shared
                fontFamily: root.fontFamily
                onClicked: root.flipped = false
            },
            DashboardDoneButton {
                x: done.x - width - 8
                y: 215
                text: "Edit"
                pictures: root.shared
                fontFamily: root.fontFamily
                onClicked: {
                    root.flipped = false
                    root.choosing = true
                }
            }
        ]
    }
}
