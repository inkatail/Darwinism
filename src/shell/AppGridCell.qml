// One place in the application grid or in one of its folders: a program, or
// a folder shown as a plate with small pictures of what is in it. A cell
// says what happens to it; what that means is for the grid or folder to say.

import QtQuick
import QtQuick.Effects
import "ApplicationName.js" as ApplicationName
import "ThemeValues.js" as ThemeValues

Item {
    id: cell

    required property var host
    // { id, entry } or { id, name, entries }, from AppGridOrder.js.
    required property var item
    readonly property bool isFolder: item.entries !== undefined
    readonly property string label: isFolder ? item.name : ApplicationName.of(item.entry, host.choices)
    readonly property string iconSource: isFolder ? "" : host.iconFor(item.entry)
    // On the page being shown: its picture is waited for.
    property bool onShownPage: false
    property bool lifted: false
    // Something held over it goes into it when let go.
    property bool takesIn: false
    // [app_grid.drop_highlight]: then a picture shows it, in place of the plate.
    readonly property var highlight: takesIn ? host.looks.drop_highlight ?? null : null
    // [app_grid.dragged]: the grid draws what is held, and its place is empty.
    readonly property bool leavesPlace: lifted && host.looks.dragged !== undefined
    property real shadowOpacity: 1

    readonly property real iconSize: host.scaledIconSize
    readonly property real labelBaseline: host.scaledLabelBaseline
    property bool selected: false
    property bool nameless: false
    // How much of its colours and of its light the icon has lost, from 0 to 1.
    property real grey: 0
    property real darker: 0

    // [app_grid] pressed_shade: how dark the icon gets; without it, it pales.
    readonly property real pressedShade: host.looks.pressed_shade ?? 0

    // [app_grid] icon_shadow = { color, blur, offset }, or a picture under the
    // icon, { image, share, drop_share }; null for none.
    readonly property bool shadowIsPicture: host.looks.icon_shadow?.image !== undefined
    readonly property var shadow: shadowIsPicture ? null : host.looks.icon_shadow ?? null
    component IconShadow: MultiEffect {
        blurMax: 32
        shadowEnabled: true
        shadowColor: ThemeValues.color(cell.shadow?.color ?? "#00000000")
        shadowBlur: Math.min(1, (cell.shadow?.blur ?? 0) / blurMax)
        shadowVerticalOffset: Math.round((cell.shadow?.offset ?? 0) * Math.max(0.8, cell.host.gridScale))
        shadowHorizontalOffset: 0
    }

    signal chosen()
    signal menuWanted(real screenX, real screenY)
    signal draggedTo(real screenX, real screenY)
    signal dropped()
    signal dragGivenUp()

    width: host.scaledColumnPitch
    height: host.scaledRowPitch

    AppGridSelection {
        looks: cell.selected ? cell.host.looks.selection ?? null : null
        themeDirectory: cell.host.themeDirectory
        iconSize: cell.iconSize
        nameWidth: Math.min(nameText.implicitWidth, nameText.width)
    }

    AppGridIconShadow {
        shadow: cell.shadowIsPicture && !cell.lifted ? cell.host.looks.icon_shadow : null
        themeDirectory: cell.host.themeDirectory
        iconSize: cell.iconSize
        opacity: cell.shadowOpacity
    }

    Item {
        id: picture
        anchors.horizontalCenter: parent.horizontalCenter
        width: cell.iconSize
        height: cell.iconSize
        layer.enabled: cell.grey > 0 || cell.darker > 0
        layer.effect: MultiEffect {
            saturation: -cell.grey
            brightness: -cell.darker
        }

        AppGridDropHighlight {
            anchors.centerIn: parent
            looks: cell.highlight
            themeDirectory: cell.host.themeDirectory
            iconSize: cell.iconSize
        }

        // The plate: a folder's own, and what a program gets while another is
        // held over it to make a folder of the two.
        Fill {
            anchors.horizontalCenter: parent.horizontalCenter
            width: cell.iconSize
            height: cell.iconSize
            visible: (cell.isFolder || cell.takesIn) && cell.highlight === null
            scale: cell.takesIn ? 1.2 : 1
            Behavior on scale { NumberAnimation { duration: 120 } }
            layer.enabled: cell.shadow !== null && cell.isFolder
            layer.effect: IconShadow {}
            fill: Object.assign({ radius: cell.iconSize * 0.2 }, cell.host.looks.folder_icon ?? { color: "#ffffff40" })
            themeDirectory: cell.host.themeDirectory
            opacity: icon.opacity
        }
        Grid {
            anchors.horizontalCenter: parent.horizontalCenter
            y: (cell.iconSize - 3 * miniature - 2 * spacing) / 2
            visible: cell.isFolder
            columns: 3
            spacing: cell.iconSize * 0.055
            opacity: icon.opacity
            width: 3 * miniature + 2 * spacing
            readonly property real miniature: cell.iconSize * 0.235
            Repeater {
                model: cell.isFolder ? cell.item.entries.slice(0, 9) : []
                Image {
                    required property var modelData
                    width: parent.miniature
                    height: width
                    sourceSize: Qt.size(32, 32)
                    mipmap: true
                    asynchronous: icon.loadsAside(source)
                    source: cell.host.iconFor(modelData)
                }
            }
        }
        Image {
            id: icon
            anchors.horizontalCenter: parent.horizontalCenter
            width: cell.iconSize
            height: cell.iconSize
            sourceSize: Qt.size(width, height)
            // Off the main thread: there is one for every program.
            // (Not Quickshell's stand-ins; see FolderGridCell.)
            function loadsAside(address) {
                return !address.toString().startsWith("image://icon/")
            }
            asynchronous: loadsAside(source)
            source: cell.iconSource
            opacity: cell.leavesPlace ? 0 : cell.lifted ? 0.3 : (press.pressed && cell.pressedShade === 0 ? 0.6 : 1)
            layer.enabled: cell.shadow !== null
            layer.effect: IconShadow {}

            // Counted in host.iconsWaiting while on the page shown.
            readonly property bool waiting: cell.onShownPage && status === Image.Loading
            onWaitingChanged: cell.host.iconsWaiting += waiting ? 1 : -1
            Component.onCompleted: {
                if (waiting) {
                    cell.host.iconsWaiting += 1
                }
            }
            Component.onDestruction: {
                if (waiting) {
                    cell.host.iconsWaiting -= 1
                }
            }
        }
    }

    // Darkens the icon or the folder's plate while it is pressed.
    MultiEffect {
        visible: press.pressed && cell.pressedShade > 0
        source: picture
        anchors.fill: picture
        brightness: -1
        opacity: cell.pressedShade
    }

    DockBadge {
        count: cell.isFolder ? 0 : cell.host.badges?.badgeCountFor(cell.item.entry, cell.item.id) ?? 0
        iconSize: cell.iconSize
        looks: cell.host.theme.dock?.badge ?? ({})
        themeDirectory: cell.host.themeDirectory
        fontFamily: cell.host.theme.fonts.interface.family
        x: picture.x + picture.width - width + cell.iconSize * 0.04
        y: -cell.iconSize * 0.02
        opacity: icon.opacity
    }

    Text {
        id: nameText
        visible: !cell.nameless && !cell.leavesPlace && cell.highlight === null
        anchors.horizontalCenter: parent.horizontalCenter
        width: parent.width - 8
        horizontalAlignment: Text.AlignHCenter
        elide: Text.ElideRight
        // Placed by its baseline.
        y: cell.labelBaseline - baselineOffset
        text: cell.label
        color: ThemeValues.color(cell.host.looks.label_color ?? "#ffffff")
        font.family: cell.host.theme.fonts.app_grid_label.family
        font.pixelSize: Math.round(cell.host.theme.fonts.app_grid_label.size * cell.host.labelScale)
        font.bold: cell.host.theme.fonts.app_grid_label.bold ?? false
        style: cell.host.looks.label_shadow_color !== undefined ? Text.Raised : Text.Normal
        styleColor: ThemeValues.color(cell.host.looks.label_shadow_color ?? "#00000000")
    }

    MouseArea {
        id: press
        // The icon and its name, not the whole cell: between icons a press
        // means "close".
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        anchors.horizontalCenter: parent.horizontalCenter
        width: cell.iconSize + 24
        height: cell.labelBaseline + 6

        readonly property real dragStartDistance: 8
        property real pressedX: 0
        property real pressedY: 0
        property bool dragging: false
        // The press that ended a drag is not a click.
        property bool wasDragged: false

        onPressed: mouse => {
            pressedX = mouse.x
            pressedY = mouse.y
            wasDragged = false
            if (mouse.button === Qt.RightButton) {
                const point = mapToItem(null, mouse.x, mouse.y)
                cell.menuWanted(point.x, point.y)
            }
        }
        onPositionChanged: mouse => {
            if (!(pressedButtons & Qt.LeftButton)
                    || (!dragging && Math.hypot(mouse.x - pressedX, mouse.y - pressedY) < dragStartDistance)) {
                return
            }
            dragging = true
            wasDragged = true
            // The grid's window covers the screen, so a place in it is a
            // place on the screen.
            const point = mapToItem(null, mouse.x, mouse.y)
            cell.draggedTo(point.x, point.y)
        }
        onReleased: {
            if (dragging) {
                dragging = false
                cell.dropped()
            }
        }
        onCanceled: {
            if (dragging) {
                dragging = false
                cell.dragGivenUp()
            }
        }
        onClicked: mouse => {
            if (!wasDragged && mouse.button === Qt.LeftButton) {
                cell.chosen()
            }
        }
    }
}
