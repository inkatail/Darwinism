// A folder of the application grid as a drawer: the rows part under it, and
// a band opens between them with a notch that points at the folder. Theme:
// [app_grid.folder_drawer], with pictures or drawn from two colours.

import QtQuick
import QtQuick.Shapes
import qs
import "../../ThemeValues.js" as ThemeValues

Item {
    id: drawer

    required property var grid

    readonly property real lift: shown * Math.max(0, naturalTop + band.wantedHeight - lowestEdge)
    readonly property real gap: shown * band.wantedHeight
    readonly property real fade: 1 - (1 - (looks.others_opacity ?? 0.45)) * shown

    readonly property var looks: grid.looks.folder_drawer ?? ({})
    // A picture repeated over the band instead of the theme's own look
    // (LinenDrawer.qml); without the file, the band is as ever.
    property string tile: ""
    readonly property bool tiled: tile !== "" && tileProbe.status === Image.Ready
    readonly property var pictures: tiled ? null : looks.pictures ?? null
    readonly property real notch: pictures?.notch ?? 14
    function picture(key) {
        const name = pictures?.[key]
        return name !== undefined ? "file://" + grid.themeDirectory + "/" + name : ""
    }
    Image {
        id: tileProbe
        visible: false
        source: drawer.tile
    }

    // What was open stays drawn until the drawer is shut.
    property var folder: null
    property real folderX: 0
    property real naturalTop: 0
    property real shown: grid.openFolder !== null ? 1 : 0
    Behavior on shown {
        NumberAnimation {
            duration: drawer.looks.duration_ms ?? 260
            easing.type: ThemeValues.easing(drawer.looks.curve ?? "ease-in-out")
        }
    }
    Connections {
        target: drawer.grid
        function onOpenFolderChanged() { drawer.take() }
    }
    Component.onCompleted: take()
    function take() {
        const open = grid.openFolder
        if (open !== null) {
            folder = open
            folderX = grid.openFolderPlace.x
            naturalTop = grid.openFolderPlace.y + grid.scaledRowPitch - notch
        }
    }

    // The dots and, on a short screen, the dock stay free.
    readonly property real lowestEdge: height - grid.dotsReserve

    anchors.fill: parent
    visible: shown > 0

    MouseArea {
        anchors.fill: parent
        enabled: drawer.grid.openFolder !== null
        onClicked: drawer.grid.closeFolder()
        onWheel: wheel => wheel.accepted = true
    }

    Item {
        id: band
        // Rows below the band's foot that its lower edge's picture takes.
        readonly property real foot: drawer.pictures?.foot ?? 0
        readonly property real wantedHeight: page.wantedHeight + drawer.notch + 20
        y: Math.round(drawer.naturalTop - drawer.lift)
        width: parent.width
        height: Math.round((wantedHeight + foot) * drawer.shown)
        clip: true

        MouseArea {
            anchors.fill: parent
        }

        // From the theme's pictures: the band, its upper edge around the
        // notch, its lower edge.
        Loader {
            active: drawer.pictures !== null
            anchors.fill: parent
            sourceComponent: Item {
                id: drawn
                readonly property real arrowX:
                    Math.max(24, Math.min(width - arrow.width - 24, Math.round(drawer.folderX - arrow.width / 2)))
                Rectangle {
                    anchors.fill: bandPicture
                    color: ThemeValues.color(drawer.looks.color ?? "#00000048")
                }
                Image {
                    id: bandPicture
                    y: drawer.notch
                    width: parent.width
                    height: Math.max(0, parent.height - drawer.notch - band.foot)
                    source: drawer.picture("band")
                }
                Image {
                    width: drawn.arrowX
                    source: drawer.picture("upper_edge")
                }
                Image {
                    id: arrow
                    x: drawn.arrowX
                    source: drawer.picture("arrow")
                }
                Image {
                    x: arrow.x + arrow.width
                    width: Math.max(0, parent.width - x)
                    source: drawer.picture("upper_edge")
                }
                Image {
                    anchors.bottom: parent.bottom
                    width: parent.width
                    source: drawer.picture("lower_edge")
                }
            }
        }

        Shape {
            id: shape
            visible: drawer.pictures === null
            width: band.width
            height: band.height
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                fillColor: drawer.tiled ? "#4d5662" : ThemeValues.color(drawer.looks.color ?? "#15181dcc")
                strokeColor: ThemeValues.color(drawer.looks.edge_color ?? "#ffffff40")
                strokeWidth: 1
                startX: -2
                startY: drawer.notch
                PathLine { x: drawer.folderX - drawer.notch; y: drawer.notch }
                PathLine { x: drawer.folderX; y: 1 }
                PathLine { x: drawer.folderX + drawer.notch; y: drawer.notch }
                PathLine { x: shape.width + 2; y: drawer.notch }
                PathLine { x: shape.width + 2; y: shape.height - 1 }
                PathLine { x: -2; y: shape.height - 1 }
                PathLine { x: -2; y: drawer.notch }
            }
        }
        Image {
            visible: drawer.tiled
            y: drawer.notch + 1
            width: parent.width
            height: Math.max(0, parent.height - y - 1)
            source: drawer.tile
            fillMode: Image.Tile
            Rectangle {
                anchors.fill: parent
                color: "#28000000"
            }
        }
        // It lies deeper than the icons around it.
        Rectangle {
            visible: drawer.pictures === null
            y: drawer.notch + 1
            width: parent.width
            height: 14
            gradient: Gradient {
                GradientStop { position: 0; color: "#70000000" }
                GradientStop { position: 1; color: "#00000000" }
            }
        }
        Rectangle {
            visible: drawer.pictures === null
            y: parent.height - height - 1
            width: parent.width
            height: 10
            gradient: Gradient {
                GradientStop { position: 0; color: "#00000000" }
                GradientStop { position: 1; color: "#50000000" }
            }
        }

        AppGridFolderPage {
            id: page
            y: drawer.notch + 6
            width: parent.width
            height: wantedHeight
            host: drawer.grid
            folder: drawer.folder
            titleSize: Math.round((drawer.looks.title_size ?? 20) * Math.max(0.85, Math.min(1.2, drawer.grid.gridScale)))
            titleHeight: Math.round(46 * drawer.grid.gridScale)
            // The folder's own row stays in view above it.
            mostHeight: drawer.lowestEdge - drawer.grid.scaledRowPitch - drawer.notch - 20
        }
    }
}
