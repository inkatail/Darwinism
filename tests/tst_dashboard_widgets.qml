// What the Dashboard's widgets work out for themselves
// (docs/re/RE_SPEC_Dashboard.md).
//
//   qmltestrunner -input tests/tst_dashboard_widgets.qml

import QtQuick
import QtTest
import "../src/shell/FlightMap.js" as FlightMap
import "../src/shell/TilePuzzle.js" as TilePuzzle
import "../src/shell/UnitTables.js" as UnitTables
import "../src/shell/VCards.js" as VCards

TestCase {
    name: "DashboardWidgets"

    function unit(category, name) {
        return UnitTables.categories.find(one => one.name === category).units.find(one => one[0] === name)
    }

    function test_tiles_move_in_their_row_and_column() {
        const start = TilePuzzle.solved()
        verify(TilePuzzle.isSolved(start))
        compare(TilePuzzle.pushed(start, 0), start)
        const row = TilePuzzle.pushed(start, 12)
        compare(row.slice(12), [15, 12, 13, 14])
        verify(!TilePuzzle.isSolved(row))
        compare(TilePuzzle.pushed(row, 15), start)
        const column = TilePuzzle.pushed(start, 3)
        compare([column[3], column[7], column[11], column[15]], [15, 3, 7, 11])
        compare(TilePuzzle.neighbours(0), [1, 4])
        compare(TilePuzzle.neighbours(3), [2, 7])
        compare(TilePuzzle.neighbours(5), [4, 6, 1, 9])
    }

    function test_units() {
        compare(UnitTables.written(UnitTables.convert(100, unit("Temperature", "Celsius"), unit("Temperature", "Fahrenheit")), 5, "."), "212")
        compare(UnitTables.written(UnitTables.convert(-40, unit("Temperature", "Fahrenheit"), unit("Temperature", "Celsius")), 5, "."), "-40")
        compare(UnitTables.written(UnitTables.convert(1, unit("Length", "Mile"), unit("Length", "Kilometer")), 8, ","), "1,609344")
        compare(UnitTables.written(UnitTables.convert(1, unit("Weight", "Pound (US)"), unit("Weight", "Ounce (US)")), 8, "."), "16")
        compare(UnitTables.read("1,5", ","), 1.5)
        verify(isNaN(UnitTables.read("a mile", ".")))
        for (const category of UnitTables.categories) {
            verify(category.units.length === 0 || (category.units[category.from] && category.units[category.to]), category.name)
        }
    }

    function test_the_flight_map() {
        const zero = FlightMap.place(0, 0)
        fuzzyCompare(zero.x, 533.5, 0.01)
        fuzzyCompare(zero.y, 522.25, 0.01)
        // Over the Pacific, not round by Europe.
        const tokyo = FlightMap.place(139.8, 35.5)
        const seattle = FlightMap.place(-122.3, 47.4, tokyo)
        verify(seattle.x > tokyo.x && seattle.x - tokyo.x < FlightMap.mapWidth / 2)
        const view = FlightMap.frame(tokyo, seattle)
        for (const end of [tokyo, seattle]) {
            const seen = FlightMap.onView(end, view)
            verify(seen.x > 0 && seen.x < FlightMap.viewWidth && seen.y > 0 && seen.y < FlightMap.viewHeight)
        }
        fuzzyCompare(FlightMap.distance({ latitude: 52.17, longitude: 20.97 }, { latitude: 51.47, longitude: -0.45 }), 1468, 10)
    }

    function test_contact_cards() {
        const cards = VCards.read("BEGIN:VCARD\r\nVERSION:3.0\r\nN:Smith\\, Jr.;Zoe;;;\r\nFN:Zoe Smith\r\n"
            + "TEL;TYPE=CELL:+1 555\r\n  0100\r\nADR;TYPE=HOME:;;1 Main St;Town;;12345;Land\r\nEND:VCARD\r\n"
            + "BEGIN:VCARD\nVERSION:3.0\nORG:Acme;Sales\nitem1.EMAIL;TYPE=WORK:a@example.com\nEND:VCARD\n")
        compare(cards.length, 2)
        compare(cards[0].name, "Acme, Sales")
        verify(cards[0].isCompany)
        compare(cards[0].lines[0].label, "work")
        compare(cards[1].name, "Zoe Smith")
        compare(cards[1].lines[0].value, "+1 555 0100")
        compare(cards[1].lines[1].value, "1 Main St\nTown\n12345\nLand")
        compare(VCards.matching(cards, "smi z").length, 1)
        compare(VCards.matching(cards, "").length, 0)
        compare(VCards.parts("a\\;b;c", ";"), ["a;b", "c"])
    }
}
