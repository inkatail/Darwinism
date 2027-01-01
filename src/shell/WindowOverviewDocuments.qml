// The row at the foot of the window overview of one program: its minimised
// windows and what it had open lately, each in a square with its name in a
// plate under it, and a double line over the row. Of more than fit, the
// next ones stand turned at each end; a click on those, or scrolling,
// brings them in.
// Theme: [window_overview.programs_only].

pragma ComponentBehavior: Bound
import QtQuick
import "ThemeValues.js" as ThemeValues

Item {
    id: row

    // [{ name, picture, window }] or [{ name, icon, command }].
    required property var items
    required property var looks
    required property var face
    required property var labelColor
    required property var labelShadowColor
    required property string themeDirectory
    signal chosen(var item)

    // As the original: one square less than there is room for.
    readonly property int mostShown: Math.max(1, Math.floor(width / Math.max(1, height)) - 1)
    readonly property int shownCount: Math.min(items.length, mostShown)
    readonly property real leftmost: Math.floor((width - shownCount * height) / 2)
    property int first: 0
    onItemsChanged: first = 0
    function scrollBy(step) {
        first = Math.max(0, Math.min(items.length - shownCount, first + step))
    }

    // How many stand at each end, the last of them invisible; how far apart,
    // and how they are turned (radians) for an eye at a distance.
    readonly property int atEnds: looks.stacked_count ?? 3
    readonly property real endStep: looks.stacked_step ?? 20
    readonly property real endAngle: looks.stacked_angle ?? 0.79
    readonly property real eyeDistance: looks.stacked_eye_distance ?? 420

    component Line: Rectangle {
        id: line
        property color tint: "transparent"
        width: row.width
        height: 1
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0; color: Qt.alpha(line.tint, 0) }
            GradientStop { position: 0.5; color: line.tint }
            GradientStop { position: 1; color: Qt.alpha(line.tint, 0) }
        }
    }
    Line {
        y: -4
        tint: ThemeValues.color((row.looks.line_colors ?? [])[0] ?? "#00000033")
    }
    Line {
        y: -3
        tint: ThemeValues.color((row.looks.line_colors ?? [])[1] ?? "#ffffff33")
    }

    WheelHandler {
        onWheel: event => {
            row.scrollBy(event.angleDelta.y + event.angleDelta.x > 0 ? -1 : 1)
        }
    }

    Repeater {
        model: row.items

        Item {
            id: cell
            required property var modelData
            required property int index
            width: row.height
            height: row.height

            // Its place among those shown; how far past their end, if it is
            // (to the left less than 0).
            readonly property int place: index - row.first
            readonly property int past: place < 0 ? place : Math.max(0, place - row.shownCount + 1)
            readonly property bool stacked: past !== 0
            x: !stacked ? row.leftmost + place * row.height
                : past < 0 ? Math.floor(row.leftmost - row.height / 2) + past * row.endStep
                : Math.floor(row.leftmost + (row.shownCount - 0.5) * row.height) + past * row.endStep
            z: -Math.abs(past)
            opacity: Math.abs(past) < row.atEnds ? 1 : 0
            visible: opacity > 0
            property real turn: stacked ? (past < 0 ? 1 : -1) * row.endAngle : 0
            Behavior on x { NumberAnimation { duration: row.looks.scroll_ms ?? 250; easing.type: Easing.InOutSine } }
            Behavior on opacity { NumberAnimation { duration: row.looks.scroll_ms ?? 250 } }
            Behavior on turn { NumberAnimation { duration: row.looks.scroll_ms ?? 250; easing.type: Easing.InOutSine } }
            transform: Matrix4x4 {
                matrix: {
                    if (cell.turn === 0) {
                        return Qt.matrix4x4()
                    }
                    const half = cell.width / 2
                    const c = Math.cos(cell.turn)
                    const s = Math.sin(cell.turn)
                    // A point to the right of the middle goes back (turned to
                    // the right) by s of its distance; the eye makes it smaller.
                    const seen = Qt.matrix4x4(c, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, s / row.eyeDistance, 0, 0, 1)
                    const to = Qt.matrix4x4(1, 0, 0, half, 0, 1, 0, half, 0, 0, 1, 0, 0, 0, 0, 1)
                    const from = Qt.matrix4x4(1, 0, 0, -half, 0, 1, 0, -half, 0, 0, 1, 0, 0, 0, 0, 1)
                    return to.times(seen).times(from)
                }
            }

            readonly property real side: row.looks.cell_padding ?? 8
            readonly property real nameHeight: row.looks.name_height ?? 23
            readonly property real room: Math.max(1, height - 2 * side - 2 * nameHeight)

            Fill {
                anchors.fill: picture
                anchors.margins: -(row.looks.document_selection_reach ?? 6)
                visible: pointer.containsMouse && !cell.stacked && row.looks.document_selection !== undefined
                fill: row.looks.document_selection ?? ({ color: "#00000000" })
                themeDirectory: row.themeDirectory
            }
            Image {
                id: picture
                readonly property bool isIcon: cell.modelData.icon !== undefined
                readonly property real shape: isIcon || implicitHeight <= 0 ? 1 : implicitWidth / implicitHeight
                width: Math.min(cell.room, cell.room * shape)
                height: Math.min(cell.room, cell.room / shape)
                x: Math.floor(cell.width / 2 - width / 2)
                y: cell.height - cell.nameHeight - (row.looks.document_foot ?? 20) - height
                sourceSize: isIcon ? Qt.size(cell.room * Screen.devicePixelRatio, cell.room * Screen.devicePixelRatio)
                                   : undefined
                source: cell.modelData.icon ?? cell.modelData.picture ?? ""
                smooth: true
                mipmap: true
            }
            WindowNamePlate {
                visible: !cell.stacked
                y: cell.height - 12 - height
                anchors.horizontalCenter: parent.horizontalCenter
                height: cell.nameHeight
                mostWidth: cell.width - 2 * cell.side - 8
                text: cell.modelData.name
                looks: row.looks
                face: row.face
                color: row.labelColor
                shadowColor: row.labelShadowColor
                themeDirectory: row.themeDirectory
            }
            MouseArea {
                id: pointer
                anchors.fill: picture
                hoverEnabled: true
                onClicked: cell.stacked ? row.scrollBy(Math.sign(cell.past) * row.shownCount) : row.chosen(cell.modelData)
            }
        }
    }
}
