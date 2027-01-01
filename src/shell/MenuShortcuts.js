// The shortcuts of the panel's menus, for lighting up a menu's title when
// one is pressed.

.pragma library

// { title, keys } for every shortcut of the panel's titles (PanelTitle.qml).
function byTitle(titles) {
    const found = []
    for (const title of titles) {
        for (const keys of of(title.menuItems.concat(title.hiddenItems))) {
            found.push({ title: title, keys: keys })
        }
    }
    return found
}

// The shortcuts of `entries` and of their submenus, as they are pressed.
// Greyed entries do nothing, so their keys light nothing.
function of(entries) {
    const found = []
    for (const entry of entries ?? []) {
        if (entry.separator || entry.enabled === false) {
            continue
        }
        const children = entry.children ?? []
        if (children.length > 0) {
            found.push(...of(children))
            continue
        }
        for (const one of [entry].concat(entry.alternates ?? [])) {
            if (one.enabled !== false && (one.shortcut ?? []).length > 0) {
                found.push(asPressed(one.shortcut, entry.controlIsCommand ?? false))
            }
        }
    }
    return found
}

// Darwinism's programs name their shortcuts by what a Mac's keys are called:
// Command, published as "Super", is the Control key here, and the other way
// round. Other programs name the keys themselves.
function asPressed(shortcut, controlIsCommand) {
    if (!controlIsCommand) {
        return shortcut
    }
    const keys = { Super: "Control", Control: "Super" }
    return shortcut.map(name => keys[name] ?? name)
}
