// Which program a window's name (its app ID or an X11 WM_CLASS) means, for
// names Quickshell's own lookup does not know. X11 programs made with Qt or
// Electron call their windows what the program is called, "Free Download
// Manager", while its entry says something else.

.pragma library

function plain(name) {
    return (name ?? "").toLowerCase().replace(/\.desktop$/, "")
}

// Without what differs between ways to write a name: spaces, dots, dashes.
function bare(name) {
    return plain(name).replace(/[\s._-]+/g, "")
}

function lastPart(name) {
    return name.includes(".") ? name.split(".").pop() : name
}

// The program an entry runs, "" where the words after it say what that is
// ("python3 program.py", "flatpak run org.program").
function commandName(entry) {
    const words = entry.command ?? []
    return words.length > 0 && words.slice(1).every(word => word.startsWith("-"))
        ? plain(words[0].split("/").pop()) : ""
}

// The entry among `entries` (a list) for `name`, or null. Sure signs first.
function match(entries, name) {
    const whole = plain(name)
    const word = bare(name)
    if (word === "") {
        return null
    }
    const short_ = lastPart(whole)
    const has = test => entries.find(test) ?? null
    const found = has(entry => plain(entry.id) === whole)
        ?? has(entry => plain(entry.startupClass) === whole)
        ?? has(entry => entry.startupClass && plain(entry.startupClass) === short_)
        ?? has(entry => bare(entry.startupClass) === word)
        ?? has(entry => bare(entry.id) === word || bare(lastPart(plain(entry.id))) === word)
        ?? has(entry => bare(entry.name) === word)
    if (found !== null) {
        return found
    }
    // Two entries with one command say nothing about which it is.
    const running = entries.filter(entry => commandName(entry) === whole)
    return running.length === 1 ? running[0] : null
}
