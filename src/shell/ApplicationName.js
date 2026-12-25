// An application's name wherever the desktop shows it: the one the user gave
// it (the config's [app_names], by desktop entry ID, set in Settings, App
// Icons & Names), else the theme's [apps.names], else its desktop entry's.

.pragma library

// Undefined without an entry or id, so callers can fall back to an app ID.
// `choices` is the shell's UserChoices, or null. `appId` lets a window without
// a desktop entry still use its user-chosen or theme name.
function of(entry, choices, appId) {
    const id = entry?.id ?? appId
    if (!id) {
        return undefined
    }
    // String(): a name typed into the config by hand may be a number.
    const chosen = choices ? String(choices.value("app_names", id) ?? "").trim() : ""
    if (chosen !== "") {
        return chosen
    }
    const themeNames = choices?.settings?.theme?.apps?.names ?? null
    const themed = themeNames ? String(themeNames[id] ?? "").trim() : ""
    return themed !== "" ? themed : entry?.name
}
