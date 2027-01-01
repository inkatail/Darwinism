// Status item: opens, closes and empties the computer's disc drives. Its menu
// names each drive, or the disc in it. Shown without a drive too, as 10.9.5
// does with a keyboard that has no Eject key. Settings: [status.eject].

import QtQuick
import Quickshell
import Quickshell.Io
import ".."

StatusItem {
    id: item

    readonly property var words: (panel.settings.config.status ?? ({})).eject ?? ({})
    // [{ device, name, external, state, volume, can_open, can_close }]
    property var drives: []

    iconName: "media-eject"

    Process {
        id: list
        running: true
        command: ["darwinism-disc-drives", "list"]
        stdout: StdioCollector {
            onStreamFinished: {
                try {
                    item.drives = JSON.parse(text)
                } catch (problem) {
                    console.warn("status item eject: darwinism-disc-drives list gave no list:", problem)
                }
            }
        }
    }
    // Discs and drives come and go meanwhile.
    onOpening: list.running = true

    readonly property int driveBaseId: 1

    function entry(id, label, more) {
        return Object.assign({ id: id, label: label, enabled: true, separator: false,
                               checkable: false, checked: false, shortcut: [], children: [] }, more ?? {})
    }
    // What a press does to the drive: "open", "close", "eject", or "" for nothing.
    function actionFor(drive) {
        if (drive.state === "disc") {
            return "eject"
        }
        if (drive.state === "open") {
            return drive.can_close ? "close" : (withOption ? "eject" : "")
        }
        return drive.state === "empty" && drive.can_open ? "open" : ""
    }
    function labelFor(drive) {
        const name = drive.state === "disc" && drive.volume !== "" ? "\"" + drive.volume + "\"" : drive.name
        const action = drive.state === "busy" ? "eject" : actionFor(drive)
        switch (action) {
        case "eject": return (words.eject_label ?? "Eject %1").replace("%1", () => name)
        case "open": return (words.open_label ?? "Open %1").replace("%1", () => name)
        case "close": return (words.close_label ?? "Close %1").replace("%1", () => name)
        default: return name
        }
    }
    menuItems: {
        if (drives.length === 0) {
            return [entry(0, words.none_label ?? "No Drives", { enabled: false })]
        }
        const rows = external => drives.map((drive, index) => ({ drive: drive, index: index }))
            .filter(row => row.drive.external === external)
            .map(row => entry(driveBaseId + row.index, labelFor(row.drive),
                              { enabled: actionFor(row.drive) !== "" }))
        const inside = rows(false)
        const outside = rows(true)
        const line = inside.length > 0 && outside.length > 0
            ? [entry(0, "", { separator: true, enabled: false })] : []
        return inside.concat(line, outside)
    }
    onChosen: id => {
        const drive = drives[id - driveBaseId]
        if (drive !== undefined && actionFor(drive) !== "") {
            Quickshell.execDetached(["darwinism-disc-drives", actionFor(drive), drive.device])
        }
    }
}
