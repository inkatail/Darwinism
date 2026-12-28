import QtQuick
import QtTest
import "wellstub" as Stub

// Mavericks.qml must load — with the selected tab's tab_well_* colours and
// without them (the older picture/gradient fallback) — now that its TabButton
// paints CoreUI's procedural ToolbarItemWell through the Darwinism.About
// import (RE_SPEC U2b). The import resolves to tests/wellshim, which stands
// in for the C++ type the darwinism-about binary registers.
TestCase {
    name: "AboutWellLoad"
    when: windowShown
    width: 600
    height: 400

    function loadMavericks(looks) {
        var component = Qt.createComponent("../src/apps/about/qml/Mavericks.qml")
        compare(component.status, Component.Ready, component.errorString())
        var hostComponent = Qt.createComponent("wellstub/HostStub.qml")
        compare(hostComponent.status, Component.Ready, hostComponent.errorString())
        var host = createTemporaryObject(hostComponent, this)
        if (looks !== undefined) {
            host.looks = looks
        }
        var item = createTemporaryObject(component, this, { "host": host })
        verify(item !== null)
        return item
    }

    function test_loads_with_well_keys() {
        var item = loadMavericks()
        compare(item.looks.tab_well_edge_mid, "#303030b0")
    }

    function test_loads_without_well_keys() {
        var item = loadMavericks({ "layout": "mavericks", "toolbar_height": 20 })
        compare(item.looks.tab_well_edge_mid, undefined)
    }
}
