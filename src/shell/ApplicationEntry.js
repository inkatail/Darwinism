// A window's desktop entry, from its app ID (an X11 program's WM_CLASS).
// Quickshell's heuristicLookup finds most; games that Steam starts call
// their windows "steam_app_N", while the entry Steam makes for the game
// runs "steam steam://rungameid/N", so those are found by that. Others are
// found by their names (EntryNames.js), or by what the session started them
// as (the native module's WindowPrograms).

.pragma library
.import Shell.Native as Native
.import "EntryNames.js" as EntryNames

// "steam_app_N" -> { count: how many entries there were, entry }.
const steamGames = {}

// `entries` is Quickshell's DesktopEntries; null if nothing matches.
function of(entries, appId) {
    if (!appId) {
        return null
    }
    const found = entries.heuristicLookup(appId)
    if (found) {
        return found
    }
    const named = EntryNames.match(entries.applications.values, appId)
    if (named !== null) {
        return named
    }
    const game = /^steam_app_(\d+)$/.exec(appId)
    if (game === null) {
        // What the program was started as, if its name says nothing.
        const id = Native.WindowPrograms.entryIds[appId]
        return id === undefined ? null
            : entries.applications.values.find(entry => EntryNames.plain(entry.id) === id.toLowerCase()) ?? null
    }
    // Many bindings ask this for every window: the search through every
    // entry is kept, until the entries change in number.
    const all = entries.applications.values
    const kept = steamGames[appId]
    if (kept !== undefined && kept.count === all.length) {
        return kept.entry
    }
    const launch = "steam://rungameid/" + game[1]
    const launcher = all.find(entry =>
        (entry.execString ?? (entry.command ?? []).join(" ")).split(/\s+/).includes(launch)) ?? null
    steamGames[appId] = { count: all.length, entry: launcher }
    return launcher
}

