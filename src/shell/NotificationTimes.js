// The time beside a notification, worded as OS X 10.9 does
// (docs/re/RE_SPEC_NotificationCenter.md): "now", "9m ago", the time of day
// later the same day, "Yesterday, 4:35 PM", "3 days ago", then the date.
//
// `words` is the config's [notifications] table. Without `time_today`, times
// from an hour on are counted in hours, however old.

.pragma library

function daysBetween(earlier, later) {
    const midnight = moment => new Date(moment.getFullYear(), moment.getMonth(), moment.getDate()).getTime()
    // Rounded, as a day may last 23 or 25 hours.
    return Math.round((midnight(later) - midnight(earlier)) / 86400000)
}

// `moment` and `now` in milliseconds since 1970; `format` is
// (date, pattern) => text.
function ago(moment, now, words, format) {
    const minutes = Math.floor((now - moment) / 60000)
    if (minutes < 1) {
        return words.time_now ?? "now"
    }
    if (minutes < 60) {
        return (words.time_minutes ?? "%1m ago").replace("%1", minutes)
    }
    if (words.time_today === undefined) {
        return (words.time_hours ?? "%1h ago").replace("%1", Math.floor(minutes / 60))
    }
    const then = new Date(moment)
    const days = daysBetween(then, new Date(now))
    const clock = format(then, words.time_today)
    if (days <= 0) {
        return clock
    }
    if (days === 1) {
        return (words.time_yesterday ?? "Yesterday, %1").replace("%1", clock)
    }
    if (days <= 6) {
        return (words.time_days ?? "%1 days ago").replace("%1", days)
    }
    return format(then, words.time_date ?? "M/d/yy")
}
