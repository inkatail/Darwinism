// A window's title as the desktop writes it: without its program's name,
// which many toolkits put at the end ("Notes.txt — Editor").

.pragma library

// `names` are what the program is called: its own name, the theme's, the
// user's. A title that is nothing but a name stays.
function of(title, names) {
    const parts = /^(.*\S)\s+[—–-]\s+(.+?)\s*$/.exec(title ?? "")
    if (parts === null) {
        return title ?? ""
    }
    const end = parts[2].toLowerCase()
    return names.some(name => name && (end === name.toLowerCase()
                                       || end.endsWith(" " + name.toLowerCase()))) ? parts[1] : title
}
