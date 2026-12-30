// Status item: the keyboard layout in use, and a menu to change it. Hidden
// while there is only one. Settings: [status.input].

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

    shown: layouts.names.length > 1
    readonly property string current: layouts.names[layouts.current] ?? ""

    // As the config says, until the menu changes it.
    readonly property bool showsName: (panel.choices?.value("status", "input") ?? words).show_name ?? false
    text: showsName ? current : (layouts.codes[layouts.current] || current.substring(0, 2)).toUpperCase()

    readonly property int showNameId: 1
    readonly property int settingsId: 2
    readonly property int layoutBaseId: 100

    function entry(id, label, more) {
        return Object.assign({ id: id, label: label, enabled: true, separator: false,
                               checkable: false, checked: false, shortcut: [], children: [] }, more ?? {})
    }
    menuItems: {
        const items = layouts.names.map((name, index) => entry(layoutBaseId + index, name, {
            checkable: true, checked: index === layouts.current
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
