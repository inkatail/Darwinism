// What the user has chosen for each program's notifications, their order in
// the list, and when Do Not Disturb is on. Kept in the user's
// [notifications]: `programs` (by id), `order`, `sort_manually`, `quiet_*`;
// `seen` holds the programs that have sent something, for the settings.

.pragma library

// As a desktop entry is named, in small letters.
function plainId(name) {
    return (name ?? "").toLowerCase().replace(/\.desktop$/, "")
}

// { in_list, most, style, badge, sound, lock_screen, preview }. An empty
// style is no choice yet: the notification's own urgency decides.
function wishesOf(programs, id, usualMost) {
    return Object.assign({
        in_list: true,
        most: usualMost,
        style: "",
        badge: true,
        sound: true,
        lock_screen: true,
        preview: "always"
    }, (programs ?? ({}))[id])
}

// "none", "banner" or "alert".
function styleOf(wishes, lasting) {
    return wishes.style !== "" ? wishes.style : (lasting ? "alert" : "banner")
}

// Sections ({ id, ... }) in the user's order; the others follow as they came.
// By time, they stay as they came: the newest notification's program first.
function ordered(sections, order, manually) {
    if (!manually) {
        return sections
    }
    const place = section => {
        const at = (order ?? []).indexOf(section.id)
        return at < 0 ? Infinity : at
    }
    return sections.map((section, index) => ({ section, index, place: place(section) }))
        .sort((one, other) => one.place === other.place ? one.index - other.index : one.place - other.place)
        .map(entry => entry.section)
}

// Whether `minute` of the day is in the span, which may go past midnight.
function inSpan(minute, from, to) {
    return from <= to ? (from !== to && minute >= from && minute < to) : (minute >= from || minute < to)
}

// { on, reason }: `chosen` is the switch as last pressed today (true or
// false), null if it was not; it wins over the mirroring and the hours.
function quietState(chosen, mirrored, scheduled, minute, from, to) {
    if (chosen !== null) {
        return { on: chosen, reason: chosen ? "chosen" : "" }
    }
    if (mirrored) {
        return { on: true, reason: "mirrored" }
    }
    return scheduled && inSpan(minute, from, to) ? { on: true, reason: "hours" } : { on: false, reason: "" }
}

// Until when it stays on, under the switch. `clock` writes a time of day.
function quietWords(reason, minute, to, words, clock) {
    if (reason === "mirrored") {
        return words.quiet_mirrored ?? "Enabled while mirrored"
    }
    if (reason === "hours") {
        const wording = to > minute
            ? (words.quiet_until_today ?? "Will turn off at %1")
            : (words.quiet_until_tomorrow ?? "Will turn off tomorrow at %1")
        return wording.replace("%1", clock(to))
    }
    return words.quiet_until ?? "Will turn off tomorrow"
}

// What the lock screen shows of the notifications that came while locked,
// newest first: one banner for each program, [{ id, notification, count,
// hidden }]. Several of one program, or those it keeps to itself, are only
// counted (`hidden`).
function lockBanners(notifications, idOf, wishesOf) {
    const banners = []
    for (const notification of notifications) {
        const id = idOf(notification)
        const known = banners.find(banner => banner.id === id)
        if (known !== undefined) {
            known.count++
            known.hidden = true
        } else {
            banners.push({ id, notification, count: 1, hidden: wishesOf(id).preview !== "always" })
        }
    }
    return banners
}
