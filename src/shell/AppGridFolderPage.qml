// What is in an open folder of the application grid: its name, which a click
// lets you change, and its programs. The feature's variants draw what is
// behind it (features/app_grid_folders).

import QtQuick
import "ThemeValues.js" as ThemeValues

Item {
    id: page

    required property var host
    // The folder, { id, name, entries }; null for none.
    required property var folder
    property int titleSize: 20
    property bool titleCentered: false
    // Kept free above the programs for the name; 0 if it stands elsewhere.
    property real titleHeight: 48
    property bool showsTitle: true
    property bool titleBold: false
    // Its programs stand under the grid's own columns ([app_grid.filling]),
    // and its name above the first icon's edge.
    property bool inGrid: false
    readonly property real firstX: inGrid ? host.filled.x : (width - columns * host.scaledColumnPitch) / 2

    readonly property int columns: Math.max(1, Math.min(host.columns, Math.floor(width / host.scaledColumnPitch)))
    readonly property int rows: Math.ceil((folder?.entries.length ?? 0) / columns)
    // With more programs than fit into this, they scroll.
    property real mostHeight: Infinity
    readonly property real wantedHeight: Math.min(mostHeight, titleHeight + rows * host.scaledRowPitch)

    implicitHeight: wantedHeight

    property string draggedId: ""

    readonly property string folderId: folder?.id ?? ""
    onFolderIdChanged: programs.contentY = 0

    AppGridFolderTitle {
        visible: page.showsTitle
        host: page.host
        folder: page.folder
        size: page.titleSize
        bold: page.titleBold
        atFoot: page.inGrid
        centered: page.titleCentered
        x: page.titleCentered ? 0
            : page.firstX + (page.inGrid ? (page.host.scaledColumnPitch - page.host.scaledIconSize) / 2 + 4 : 24)
        width: page.titleCentered ? page.width : page.columns * page.host.scaledColumnPitch - 48
        height: page.titleHeight
    }

    Flickable {
        id: programs
        y: page.titleHeight
        readonly property real cellTop: page.inGrid ? page.host.filled.iconTop : 0
        width: page.width
        height: page.height - y
        contentHeight: page.rows * page.host.scaledRowPitch
        interactive: contentHeight > height
        // The wheel and a finger scroll; the mouse drags programs.
        acceptedButtons: Qt.NoButton
        boundsBehavior: Flickable.StopAtBounds
        clip: interactive

        Repeater {
            model: page.folder?.entries ?? []

            AppGridCell {
                id: cell
                required property var modelData
                required property int index
                host: page.host
                item: ({ id: modelData.id, entry: modelData })
                lifted: page.draggedId === item.id
                // As in the grid: a full row spans the page, a short one starts
                // at the left.
                x: page.firstX + (index % page.columns) * width
                y: programs.cellTop + Math.floor(index / page.columns) * height

                onChosen: page.host.start(modelData)
                onMenuWanted: (screenX, screenY) => page.host.openMenu(modelData, screenX, screenY)
                property point last
                onDraggedTo: (screenX, screenY) => {
                    page.draggedId = item.id
                    last = Qt.point(screenX, screenY)
                    page.host.holdProgram(modelData, iconSource, screenX, screenY)
                }
                onDragGivenUp: {
                    page.draggedId = ""
                    page.host.giveUpProgram()
                }
                onDropped: {
                    page.draggedId = ""
                    const overDock = page.host.overDock
                    page.host.letGoProgram()
                    if (!overDock) {
                        page.drop(item.id, page.mapFromItem(null, last.x, last.y))
                    }
                }
            }
        }
    }

    // Let go outside the folder, a program leaves it; inside, it changes its
    // place there.
    function drop(id, place) {
        if (holds(place)) {
            host.moveWithin(id, programAt(place, id))
        } else {
            host.takeOut(id)
        }
    }
    function holds(place) {
        return place.x >= 0 && place.y >= 0 && place.x <= width && place.y <= height
    }
    // The program that stands at `place` while `id` is left out; "" after the last.
    function programAt(place, id) {
        const column = Math.max(0, Math.min(columns - 1, Math.floor(
            (place.x - firstX) / host.scaledColumnPitch)))
        const row = Math.max(0, Math.floor((place.y - titleHeight + programs.contentY) / host.scaledRowPitch))
        const others = folder.entries.filter(entry => entry.id !== id)
        return others[row * columns + column]?.id ?? ""
    }
}
