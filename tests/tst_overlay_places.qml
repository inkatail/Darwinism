// Where the application grid's icons (src/shell/AppGridPlaces.js) and one
// program's windows in the overview (src/shell/WindowOverviewLayout.js) stand.
//
//   qmltestrunner -input tests/tst_overlay_places.qml

import QtQuick
import QtTest
import "../src/shell/AppGridPlaces.js" as AppGridPlaces
import "../src/shell/ThemeValues.js" as ThemeValues
import "../src/shell/WindowOverviewLayout.js" as Layout

TestCase {
    name: "OverlayPlaces"

    readonly property var filling: ({
        top_space: 30, top_share: 0.15, least_top_margin: 35, bottom_share: 0.25, row_allowance: 40,
        name_height: 26, name_foot_share: 0.125, most_name_foot: 20, icon_room: 24, icon_step: 8,
        icon_sizes: [20, 128]
    })

    function test_gridFillsTheScreen_data() {
        return [
            { tag: "no dock", dock: 0, pitchY: 133, icon: 80 },
            { tag: "dock", dock: 73, pitchY: 122, icon: 72 }
        ]
    }
    function test_gridFillsTheScreen(data) {
        const places = AppGridPlaces.filling(filling, 1280, 800, { left: 0, right: 0, bottom: data.dock }, 7, 5)
        compare(places.pitchX, 170)
        compare(places.pitchY, data.pitchY)
        compare(places.icon, data.icon)
        // The last row ends above the dock.
        verify(places.y + 5 * places.pitchY <= 800 - data.dock)
        // An open folder's drawer ends there.
        verify(places.foot >= places.y + 5 * places.pitchY)
        verify(places.foot < 800 - data.dock)
    }

    function test_selectionReachesBesideTheIcon() {
        const selection = { side_reach: [15, 7] }
        compare(AppGridPlaces.selectionReach(selection, 80, 60), 15)
        compare(AppGridPlaces.selectionReach(selection, 80, 120), 7)
    }

    function test_curvesByNumbersAndByName() {
        compare(ThemeValues.bezier([0.1, 0.2, 0.3, 0.4]), [0.1, 0.2, 0.3, 0.4, 1, 1])
        compare(ThemeValues.bezier("ease-in"), [0.42, 0, 1, 1, 1, 1])
        compare(ThemeValues.bezier(undefined), [0.42, 0, 0.58, 1, 1, 1])
    }

    function test_arrowsStayOnThePage_data() {
        return [
            { tag: "first", from: -1, way: "right", to: 0 },
            { tag: "last", from: -1, way: "left", to: 9 },
            { tag: "down", from: 1, way: "down", to: 8 },
            { tag: "no row below", from: 4, way: "down", to: 4 },
            { tag: "at the end", from: 9, way: "right", to: 9 }
        ]
    }
    function test_arrowsStayOnThePage(data) {
        compare(AppGridPlaces.stepped(data.from, data.way, 7, 10), data.to)
    }

    readonly property var cells: ({ inset_share: 0.055, cell_padding: 8, name_height: 23, name_gap: 12 })
    function windowsOf(count) {
        return Array.from({ length: count }, (_, at) =>
            ({ id: at + 1, x: 100 * at, y: 50 * at, width: 900, height: 600 }))
    }

    function test_grid_data() {
        return [
            { tag: "1", columns: 1, rows: 1 },
            { tag: "2", columns: 2, rows: 1 },
            { tag: "3", columns: 2, rows: 2 },
            { tag: "4", columns: 2, rows: 2 },
            { tag: "9", columns: 3, rows: 3 }
        ]
    }
    function test_grid(data) {
        const grid = Layout.gridFor(windowsOf(Number(data.tag)), Qt.rect(0, 0, 1280, 800), 31)
        compare(grid.columns, data.columns)
        compare(grid.rows, data.rows)
    }

    function test_cellsKeepWindowsApart() {
        const windows = windowsOf(5)
        const stage = Qt.rect(0, 0, 1280, 720)
        const places = Layout.placeInCells(windows, stage, Qt.size(1280, 800), cells).places
        for (const window of windows) {
            const place = places[window.id]
            verify(place.x >= place.cellX && place.x + place.width <= place.cellX + place.cellWidth)
            verify(place.y >= 0 && place.nameY + cells.name_height <= 720)
            // The name lies over the picture's foot by no more than the gap allows.
            compare(place.nameY - (place.y + place.height), cells.name_gap - cells.cell_padding)
            fuzzyCompare(place.width / place.height, 1.5, 0.001)
        }
        compare(Object.keys(places).length, 5)
    }

    function test_noWindowIsEnlarged() {
        const places = Layout.placeInCells([{ id: 7, x: 0, y: 0, width: 200, height: 100 }],
            Qt.rect(0, 0, 1280, 720), Qt.size(1280, 800), cells).places
        compare(places[7].width, 200)
        compare(places[7].height, 100)
    }
}
