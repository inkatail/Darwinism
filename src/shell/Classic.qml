// The Dock's shelf of flat glass, as Mac OS X 10.6 had it, over any theme's
// (the feature dock_shelf, [dock] flat_shelf). Also takes a login on a desktop
// of the old "classic-" names to the one it stood for.

import QtQuick
import Quickshell
import Quickshell.Io

Scope {
    id: root

    required property var userChoices
    required property var settings

    readonly property string configHome: Quickshell.env("XDG_CONFIG_HOME") || (Quickshell.env("HOME") + "/.config")
    readonly property string dataHome: Quickshell.env("XDG_DATA_HOME") || (Quickshell.env("HOME") + "/.local/share")
    readonly property bool flatShelf: userChoices.value("dock", "flat_shelf") === true

    function merged(a, b) {
        if (b === undefined || b === null)
            return a
        if (typeof a !== "object" || a === null || Array.isArray(a) || typeof b !== "object" || Array.isArray(b))
            return b
        const out = Object.assign({}, a)
        for (const key in b)
            out[key] = merged(a[key], b[key])
        return out
    }

    function dockLooks(themeLooks) {
        if (!flatShelf || !themeLooks)
            return themeLooks
        // Drawn, so that it needs no pictures; the lights and the divider
        // stay the theme's.
        let over = {
            shelf: {
                slant: 0.57, face_height: 2, line_height: 1,
                surface: ["#ffffff30", "#ffffff8c"], face: ["#ffffffd1", "#ffffffd1"], line: "#0000004d",
                surface_image: "", front_image: ""
            }
        }
        if ((themeLooks.shelf?.shape ?? "") !== "slab") {
            over = merged({
                headroom: 6, base: [0.2, 3], end_padding: [0.475, 0], row_shift: 2, end_trim: 4,
                shelf: {
                    shape: "slab", height_above_base: [0.5, 3], back_corner_radius: 3,
                    front_corner_heights: [32, 128], front_corner_sizes: [4, 12], clear_above: 1, clear_beside: 1,
                    outline: "#0000001f", outline_width: 1, background: { color: "#00000000", radius: 0 }
                }
            }, over)
        }
        return merged(themeLooks, over)
    }

    FileView {
        id: desktopFile
        path: root.configHome + "/darwinism/desktop"
        blockLoading: true
        printErrors: false
        watchChanges: true
        onFileChanged: reload()
    }

    readonly property string current: String(desktopFile.text() || "").trim()
    readonly property string base: current.replace(/^classic-/, "").replace(/-(nc-sldock|nc|sldock)$/, "")
    readonly property string wanted: current.startsWith("classic-") ? base : ""

    onWantedChanged: settle.restart()
    onCurrentChanged: settle.restart()
    Timer {
        id: settle
        interval: 1500
        onTriggered: {
            if (root.wanted === "" || root.wanted === root.current || switcher.running)
                return
            switcher.command = ["sh", "-c",
                '{ [ -f "$1" ] || [ -f "$3" ]; } && exec darwinism-switch "$2"', "sh",
                root.dataHome + "/darwinism/config/" + root.wanted + ".toml", root.wanted,
                "/usr/share/darwinism/config/" + root.wanted + ".toml"]
            switcher.running = true
        }
    }
    Process {
        id: switcher
    }
    Component.onCompleted: settle.restart()
}
