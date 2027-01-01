// The installed programs as the dock reads them (src/shell/SettledList.qml).
//
//   qmltestrunner -input tests/tst_settled_list.qml

import QtQuick
import QtTest
import "../src/shell"

TestCase {
    name: "SettledList"

    QtObject {
        id: programs
        property var values: ["textedit", "itunes", "terminal"]
    }
    SettledList {
        id: settled
        source: programs
        rest_ms: 50
    }
    SignalSpy {
        id: changes
        target: settled
        signalName: "listChanged"
    }

    function init() {
        programs.values = ["textedit", "itunes", "terminal"]
        wait(100)
        changes.clear()
    }

    function test_entriesThatComeBackWereNeverGone() {
        // As a desktop file that is replaced leaves the list and returns.
        for (const now of [["textedit", "terminal"], ["terminal"], ["terminal", "itunes"],
                           ["terminal", "itunes", "textedit"]]) {
            programs.values = now
            compare(settled.list, ["textedit", "itunes", "terminal"])
        }
        tryCompare(changes, "count", 1)
        compare(settled.list, ["terminal", "itunes", "textedit"])
        wait(100)
        compare(changes.count, 1)
    }

    function test_aRemovedEntryGoes() {
        programs.values = ["terminal"]
        tryCompare(changes, "count", 1)
        compare(settled.list, ["terminal"])
    }
}
