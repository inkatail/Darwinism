// The row of minimised windows and documents under one program's windows
// (src/shell/WindowOverviewDocuments.qml): more than fit stand in stacks at
// its ends.
//
//   qmltestrunner -input tests/tst_overview_documents.qml

import QtQuick
import QtTest
import "../src/shell"

Item {
    id: screen
    width: 800
    height: 200

    TestCase {
        id: test
        name: "OverviewDocuments"
        when: windowShown

        property var picked: null
        Component {
            id: rowOfDocuments
            WindowOverviewDocuments {
                width: 800
                height: 128
                looks: ({ scroll_ms: 0 })
                face: ({ family: "DejaVu Sans", size: 12 })
                labelColor: "#ffffff"
                labelShadowColor: "#000000"
                themeDirectory: ""
                onChosen: item => test.picked = item
            }
        }
        function rowOf(count) {
            picked = null
            return createTemporaryObject(rowOfDocuments, screen, {
                items: Array.from({ length: count }, (_, at) => ({ name: "Document " + at, picture: "" }))
            })
        }
        function cells(row) {
            return Array.from(row.children).filter(child => child.place !== undefined)
        }

        function test_fewStandInTheMiddle() {
            const row = rowOf(3)
            compare(cells(row).map(cell => cell.x), [208, 336, 464])
            verify(cells(row).every(cell => cell.turn === 0 && cell.opacity === 1))
            row.scrollBy(1)
            compare(row.first, 0)
        }

        function test_moreStandInStacks() {
            // Room for six, so five are shown; 80 are free at each side.
            const row = rowOf(12)
            compare(row.shownCount, 5)
            row.scrollBy(3)
            const all = cells(row)
            compare(all.filter(cell => !cell.stacked).map(cell => cell.x), [80, 208, 336, 464, 592])
            // To the left at 80 - 64 - 20 k, to the right at 592 + 64 + 20 k.
            compare(all.slice(0, 3).map(cell => cell.x), [-44, -24, -4])
            compare(all.slice(8).map(cell => cell.x), [676, 696, 716, 736])
            compare(all.map(cell => cell.opacity), [0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0])
            compare(all[2].turn, 0.79)
            compare(all[8].turn, -0.79)
            // The ones nearer the middle lie over the others.
            verify(all[2].z > all[1].z && all[8].z > all[9].z)
        }

        function test_scrollingStopsAtTheEnds() {
            const row = rowOf(12)
            row.scrollBy(5)
            compare(row.first, 5)
            row.scrollBy(5)
            compare(row.first, 7)
            row.scrollBy(-20)
            compare(row.first, 0)
        }

        function test_wheelMovesByOne() {
            const row = rowOf(12)
            mouseWheel(row, 400, 60, 0, -120)
            compare(row.first, 1)
            mouseWheel(row, 400, 60, 0, 120)
            compare(row.first, 0)
        }
    }
}
