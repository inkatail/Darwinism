import QtQuick

// The host Main.qml passes to Mavericks.qml, stubbed so the QML test can
// load the Mavericks layout without the darwinism-about binary. Carries the
// tab_well_* colours so the selected tab's ToolbarWellItem bindings run.
QtObject {
    property var looks: ({
        "layout": "mavericks",
        "toolbar_height": 20,
        "picture_size": [248, 248],
        "tab_well_edge_end": "#00000000",
        "tab_well_edge_mid": "#303030b0",
        "tab_well_edge_mid_inactive": "#30303058",
        "tab_well_inner_end": "#00000000",
        "tab_well_inner_mid": "#30303060",
        "tab_well_inner_mid_inactive": "#30303030",
        "tab_well_middle_end": "#50505000",
        "tab_well_middle_mid": "#60606060",
        "tab_well_middle_mid_inactive": "#60606030"
    })
    property var wishes: ({})
    property bool active: true
    property int activeTab: 0
    property var mavericksTabNames: ["Overview", "Displays", "Storage", "Memory", "Service", "Support"]
    property string themeDirectory: "/nonexistent-theme"
    property real wantedWidth: 586
    property real wantedHeight: 310
    property var memoryInfo: ({})
    property var storageInfo: ({})
    property bool storageScanning: false

    function typeFor(name) { return { "family": "Sans", "size": 13 } }
    function factFor(name) { return "" }
    function filled(line) { return line }
    function runCommand(cmd) {}
}
