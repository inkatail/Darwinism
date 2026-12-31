// The choices for each program's notifications, their order, and when Do Not
// Disturb is on (src/shell/NotificationPrograms.js).

import QtQuick
import QtTest
import "../src/shell/NotificationPrograms.js" as NotificationPrograms

TestCase {
    name: "NotificationPrograms"

    readonly property int evening: 22 * 60
    readonly property int morning: 7 * 60

    function test_ids() {
        compare(NotificationPrograms.plainId("org.kde.Foo.desktop"), "org.kde.foo")
        compare(NotificationPrograms.plainId(undefined), "")
    }

    function test_wishes() {
        const none = NotificationPrograms.wishesOf(undefined, "mail", 5)
        compare(none.in_list, true)
        compare(none.most, 5)
        compare(none.preview, "always")
        const some = NotificationPrograms.wishesOf({ mail: { sound: false, most: 1 } }, "mail", 5)
        compare(some.sound, false)
        compare(some.badge, true)
        compare(some.most, 1)
    }

    function test_style() {
        const chosen = style => NotificationPrograms.wishesOf({ mail: { style: style } }, "mail", 0)
        compare(NotificationPrograms.styleOf(chosen(""), false), "banner")
        compare(NotificationPrograms.styleOf(chosen(""), true), "alert")
        // A choice wins over the sender.
        compare(NotificationPrograms.styleOf(chosen("banner"), true), "banner")
        compare(NotificationPrograms.styleOf(chosen("none"), true), "none")
        compare(NotificationPrograms.styleOf(chosen("alert"), false), "alert")
    }

    function test_order() {
        const ids = sections => sections.map(section => section.id).join(" ")
        const came = ["c", "a", "b", "d"].map(id => ({ id: id }))
        compare(ids(NotificationPrograms.ordered(came, ["a", "x", "c"], true)), "a c b d")
        compare(ids(NotificationPrograms.ordered(came, undefined, true)), "c a b d")
        compare(ids(NotificationPrograms.ordered(came, ["a"], false)), "c a b d")
    }

    function test_hours() {
        // Past midnight.
        verify(NotificationPrograms.inSpan(evening, evening, morning))
        verify(NotificationPrograms.inSpan(0, evening, morning))
        verify(!NotificationPrograms.inSpan(morning, evening, morning))
        verify(!NotificationPrograms.inSpan(12 * 60, evening, morning))
        // Within a day, and no time at all.
        verify(NotificationPrograms.inSpan(600, 540, 660))
        verify(!NotificationPrograms.inSpan(660, 540, 660))
        verify(!NotificationPrograms.inSpan(540, 540, 540))
    }

    function test_quiet() {
        const state = (chosen, mirrored, scheduled, minute) =>
            NotificationPrograms.quietState(chosen, mirrored, scheduled, minute, evening, morning)
        compare(state(null, false, true, 0).reason, "hours")
        compare(state(null, false, false, 0).on, false)
        compare(state(null, true, false, 0).reason, "mirrored")
        // The switch wins over both.
        compare(state(false, true, true, 0).on, false)
        compare(state(true, false, false, 720).reason, "chosen")
    }

    function test_lock_screen() {
        const wishes = id => NotificationPrograms.wishesOf({ chat: { preview: "unlocked" } }, id, 0)
        const banners = ids => NotificationPrograms.lockBanners(ids.map((id, index) => ({ id, index })), one => one.id, wishes)
        const shown = ids => banners(ids).map(one => `${one.id}${one.count}${one.hidden ? "-" : ""}`).join(" ")
        compare(shown([]), "")
        // One shows its words unless its program keeps them to itself.
        compare(shown(["mail", "chat"]), "mail1 chat1-")
        // Several are only counted; the newest stands for them.
        compare(shown(["mail", "chat", "mail"]), "mail2- chat1-")
        compare(banners(["mail", "mail"])[0].notification.index, 0)
    }

    function test_words() {
        const words = (reason, minute) =>
            NotificationPrograms.quietWords(reason, minute, morning, {}, minutes => `${minutes / 60}:00`)
        compare(words("chosen", 0), "Will turn off tomorrow")
        compare(words("hours", 60), "Will turn off at 7:00")
        compare(words("hours", evening), "Will turn off tomorrow at 7:00")
        compare(words("mirrored", 0), "Enabled while mirrored")
    }
}
