// Finding entries of a program's menus by their names, for the search field
// in its Help menu (MenuSearchBar.qml).

.pragma library

// Submenus deeper than this are not looked through; a menu may contain itself.
const deepest = 10

// Every entry that is not greyed in `menus`, each { title, label, items }
// with `title` the panel title that opens it, as
// { title, path, id, label }. `path` holds the ids that lead to the entry, and
// `label` names it with the menu it is in; `id` is null for one that only
// opens a submenu.
function entries(menus) {
    const found = []
    for (const menu of menus) {
        collect(found, menu.title, [], menu.label, menu.items, 1)
    }
    return found
}

function collect(found, title, path, menuLabel, items, depth) {
    if (depth > deepest) {
        return
    }
    let last = ""
    for (const item of items ?? []) {
        if (item.separator || item.enabled === false) {
            continue
        }
        const here = path.concat([item.id])
        // A submenu's own entry is found too; there is nothing to choose in it.
        const opensSubmenu = item.hasSubmenu || (item.children ?? []).length > 0
        // What an entry turns into with a key held counts as well, unless only
        // its dots or the like differ.
        for (const form of [item].concat(item.alternates ?? [])) {
            const name = form.label ?? ""
            if (name === "" || form.enabled === false || (form !== item && bare(name) === bare(last))) {
                continue
            }
            last = name
            found.push({ title: title, path: here, id: opensSubmenu ? null : form.id,
                         label: menuLabel + " > " + name })
        }
        collect(found, title, here, item.label, item.children, depth + 1)
    }
}

// Without the dots and spaces around it.
function bare(name) {
    return name.replace(/^[\s.,:;…"'“”()-]+|[\s.,:;…"'“”()-]+$/g, "")
}

// The words of a search; what stands in quotes is one.
function terms(text) {
    const found = []
    for (const word of text.match(/"[^"]+"?|[^\s"]+/g) ?? []) {
        found.push({ text: word.replace(/"/g, "").toLowerCase(), anywhere: word.startsWith("\"") })
    }
    return found
}

function isInWord(character) {
    return /[0-9_]/.test(character) || character.toLowerCase() !== character.toUpperCase()
}

function matches(label, wanted) {
    const name = label.toLowerCase()
    return wanted.every(term => {
        for (let at = name.indexOf(term.text); at >= 0; at = name.indexOf(term.text, at + 1)) {
            if (term.anywhere || at === 0 || !isInWord(name.charAt(at - 1))) {
                return true
            }
        }
        return false
    })
}

// The first `most` entries with a word that starts with each of the search's.
function found(entries, text, most) {
    const wanted = terms(text)
    return wanted.length === 0 ? [] : entries.filter(entry => matches(entry.label, wanted)).slice(0, most)
}
