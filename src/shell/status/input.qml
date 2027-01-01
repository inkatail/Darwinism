// Status item: the keyboard layout in use, and a menu to change it. Hidden
// while there is only one. A theme may have pictures of the layouts
// (panel.status.input_pictures); without one it shows the layout's letters.
// Settings: [status.input].

import QtQuick
import Quickshell
import Shell.Native
import ".."

StatusItem {
    id: item

    readonly property var words: (panel.settings.config.status ?? ({})).input ?? ({})

    KeyboardLayouts {
        id: layouts
    }
    onOpening: layouts.refresh()

    // Layouts chosen in Settings reach the compositor a moment later, which
    // doesn't say when.
    readonly property string wished: ["keyboard_layout", "keyboard_variant"]
        .map(key => panel.choices?.value("input", key) ?? "").join("/")
    onWishedChanged: {
        soon.left = 20
        soon.start()
    }
    Timer {
        id: soon
        property int left: 0
        interval: 500
        repeat: true
        onTriggered: {
            layouts.refresh()
            left -= 1
            if (left <= 0) {
                stop()
            }
        }
    }

    shown: layouts.names.length > 1
    readonly property string current: layouts.names[layouts.current] ?? ""

    // As the config says, until the menu changes it.
    readonly property bool showsName: (panel.choices?.value("status", "input") ?? words).show_name ?? false
    readonly property string code: layouts.codes[layouts.current] ?? ""
    readonly property string flag: flagOf(code)
    text: showsName ? current
        : (flag !== "" ? "" : (code.split("(")[0] || current.substring(0, 2)).toUpperCase())
    pictureSource: flag
    pictureTinted: false
    pictureFirst: true

    // The theme's picture of a layout, or of the layout a variant belongs to;
    // "" without one.
    function flagOf(layout) {
        const pictures = statusLooks.input_pictures ?? ({})
        const own = pictures[layout] ?? pictures[layout.split("(")[0]]
        return own !== undefined ? "file://" + panel.themeDirectory + "/" + own : ""
    }

    readonly property int showNameId: 1
    readonly property int settingsId: 2
    readonly property int layoutBaseId: 100

    function entry(id, label, more) {
        return Object.assign({ id: id, label: label, enabled: true, separator: false,
                               checkable: false, checked: false, shortcut: [], children: [] }, more ?? {})
    }
    menuItems: {
        const items = layouts.names.map((name, index) => entry(layoutBaseId + index, name, {
            checkable: true, checked: index === layouts.current, icon: flagOf(layouts.codes[index] ?? "")
        }))
        items.push(entry(0, "", { separator: true, enabled: false }))
        items.push(entry(showNameId, showsName ? (words.hide_name_label ?? "Hide the layout's name")
                                               : (words.show_name_label ?? "Show the layout's name")))
        if ((words.settings_command ?? []).length > 0) {
            items.push(entry(settingsId, words.settings_label ?? "Keyboard Settings…"))
        }
        return items
    }
    onChosen: id => {
        if (id === showNameId) {
            panel.choices?.set("status", "input", { show_name: !showsName })
        } else if (id === settingsId) {
            Quickshell.execDetached(words.settings_command)
        } else if (id >= layoutBaseId) {
            layouts.choose(id - layoutBaseId)
        }
    }
}
