// Which desktop entry a window's name means (src/shell/EntryNames.js).
//
//   qmltestrunner -input tests/tst_entry_names.qml

import QtTest
import "../src/shell/EntryNames.js" as EntryNames

TestCase {
    name: "EntryNames"

    readonly property var entries: [
        { id: "freedownloadmanager", startupClass: "fdm", name: "Free Download Manager", command: ["/usr/bin/fdm"] },
        { id: "org.example.Viewer", startupClass: "", name: "Pictures", command: ["example-viewer", "--new"] },
        { id: "script", startupClass: "", name: "Script", command: ["python3", "/opt/script.py"] },
        { id: "one", startupClass: "", name: "One", command: ["both"] },
        { id: "two", startupClass: "", name: "Two", command: ["both"] }
    ]

    function test_names_data() {
        return [
            { tag: "Free Download Manager", id: "freedownloadmanager" },
            { tag: "free-download-manager", id: "freedownloadmanager" },
            { tag: "fdm", id: "freedownloadmanager" },
            { tag: "org.freedownloadmanager.fdm", id: "freedownloadmanager" },
            { tag: "viewer", id: "org.example.Viewer" },
            { tag: "example-viewer", id: "org.example.Viewer" },
            { tag: "python3", id: undefined },
            { tag: "both", id: undefined },
            { tag: "download", id: undefined },
            { tag: " - ", id: undefined }
        ]
    }
    function test_names(data) {
        compare(EntryNames.match(entries, data.tag)?.id, data.id)
    }
}
