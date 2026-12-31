// The one "Quit" at the foot of the application's menu. On OS X every
// program's own menu ends with it and AppKit finds it by its action
// (-[NSApplication setMainMenu:]; docs/re/RE_SPEC_Dock_MenuBar.md). Here the
// panel provides it, as many programs export no menu under their name; one
// that a program brings itself is taken out of the list, and is what
// choosing the panel's runs.

.pragma library

// The program's own Quit among its menu's entries: the one on Command+Q.
// Darwinism programs publish Command as "Super" (docs/re/PARITY.md); other
// programs publish their literal "Control+Q". Else one worded like the
// panel's (`label`, as "Quit %1"); null for none.
function own(entries, label) {
    const items = entries.filter(entry => !entry.separator && (entry.children ?? []).length === 0)
    const byKey = items.find(entry => (entry.shortcut ?? []).length === 2
        && (entry.shortcut[0] === "Super" || entry.shortcut[0] === "Control")
        && String(entry.shortcut[1]).toUpperCase() === "Q")
    if (byKey !== undefined) {
        return byKey
    }
    const word = String(label ?? "").split("%1")[0].trim()
    return items.find(entry => word !== "" && (entry.label === word || entry.label.startsWith(word + " "))) ?? null
}

// The entries with `quit` last, after a line, and none of the program's own.
function placed(entries, quit, line, label) {
    let rest = entries.slice()
    for (let found = own(rest, label); found !== null; found = own(rest, label)) {
        rest = rest.filter(entry => entry !== found)
    }
    // Lines that stood around it.
    while (rest.length > 0 && rest[rest.length - 1].separator) {
        rest.pop()
    }
    rest = rest.filter((entry, index) => !(entry.separator && (index === 0 || rest[index - 1].separator)))
    return rest.length > 0 ? rest.concat([line, quit]) : [quit]
}

// A key as the config writes it ("<ctrl> <super> KEY_F | KEY_F11", the first
// of several) as a menu entry's shortcut, in the order menus show them.
function keys(binding) {
    const words = String(binding ?? "").split("|")[0].trim().split(/\s+/)
    const key = words.find(word => word.startsWith("KEY_"))
    if (key === undefined) {
        return []
    }
    const names = [["<ctrl>", "Control"], ["<alt>", "Alt"], ["<shift>", "Shift"], ["<super>", "Super"]]
    const name = key.substring(4)
    return names.filter(pair => words.includes(pair[0])).map(pair => pair[1])
        .concat([name.length > 1 ? name[0] + name.substring(1).toLowerCase() : name])
}
