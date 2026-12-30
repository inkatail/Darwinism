// Status item: who is logged in (fast user switching). Its menu lists the
// people who use this computer, shows one's session, and leads to the login
// window. Hidden while there is only one. Settings: [status.user].

import QtQuick
import Quickshell
import Quickshell.Io
import ".."

StatusItem {
    id: item

    readonly property var words: (panel.settings.config.status ?? ({})).user ?? ({})
    // [{ name, full_name, picture, current, logged_in }]
    property var people: []
    readonly property var self: people.find(person => person.current) ?? null

    shown: people.length > 1 || ((words.show_alone ?? false) && people.length > 0)

    // "name" (the full name), "account" or "icon".
    readonly property string display: words.display ?? "name"
    iconName: display === "icon" ? "system-users" : ""
    text: self === null || display === "icon" ? "" : (display === "account" ? self.name : self.full_name)

    bold: words.bold ?? false
    textInk: statusLooks.user_color

    IconSource {
        id: icons
        choices: item.panel.choices
    }

    Process {
        id: list
        running: true
        command: ["darwinism-switch-user", "list"]
        stdout: StdioCollector {
            onStreamFinished: {
                try {
                    item.people = JSON.parse(text)
                } catch (problem) {
                    console.warn("status item user: darwinism-switch-user list gave no list:", problem)
                }
            }
        }
    }
    // Others log in and out meanwhile.
    onOpening: list.running = true

    readonly property int loginWindowId: 1
    readonly property int settingsId: 2
    readonly property int personBaseId: 100

    function entry(id, label, more) {
        return Object.assign({ id: id, label: label, enabled: true, separator: false,
                               checkable: false, checked: false, shortcut: [], children: [] }, more ?? {})
    }
    menuItems: {
        const items = people.map((person, index) => entry(personBaseId + index, person.full_name, {
            enabled: !person.current,
            checkable: true,
            checked: person.logged_in && !person.current,
            icon: person.picture !== "" ? "file://" + person.picture : icons.path("avatar-default", "system-users")
        }))
        items.push(entry(0, "", { separator: true, enabled: false }))
        items.push(entry(loginWindowId, words.login_window_label ?? "Login Window…"))
        if ((words.settings_command ?? []).length > 0) {
            items.push(entry(0, "", { separator: true, enabled: false }))
            items.push(entry(settingsId, words.settings_label ?? "User Settings…"))
        }
        return items
    }
    onChosen: id => {
        if (id === loginWindowId) {
            Quickshell.execDetached(["darwinism-switch-user", "login-window"])
        } else if (id === settingsId) {
            Quickshell.execDetached(words.settings_command)
        } else if (id >= personBaseId) {
            Quickshell.execDetached(["darwinism-switch-user", "to", people[id - personBaseId].name])
        }
    }
}
