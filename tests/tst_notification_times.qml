// The time beside a notification (docs/re/RE_SPEC_NotificationCenter.md).
//
//   qmltestrunner -input tests/tst_notification_times.qml

import QtQuick
import QtTest
import "../src/shell/NotificationTimes.js" as NotificationTimes

TestCase {
    name: "NotificationTimes"

    readonly property var words: ({
        time_now: "now", time_minutes: "%1m ago", time_hours: "%1h ago", time_today: "h:mm",
        time_yesterday: "Yesterday, %1", time_days: "%1 days ago", time_date: "M/d/yy"
    })
    readonly property var now: new Date(2014, 2, 20, 15, 30)

    function ago(then, wording) {
        return NotificationTimes.ago(then.getTime(), now.getTime(), wording,
                                     (date, pattern) => Qt.formatDateTime(date, pattern))
    }

    function test_wording_data() {
        return [
            { tag: "now", then: new Date(2014, 2, 20, 15, 29, 30), text: "now" },
            { tag: "minutes", then: new Date(2014, 2, 20, 14, 31), text: "59m ago" },
            { tag: "today", then: new Date(2014, 2, 20, 0, 5), text: "0:05" },
            { tag: "yesterday", then: new Date(2014, 2, 19, 23, 50), text: "Yesterday, 23:50" },
            { tag: "days", then: new Date(2014, 2, 14, 12, 0), text: "6 days ago" },
            { tag: "date", then: new Date(2014, 2, 13, 12, 0), text: "3/13/14" }
        ]
    }
    function test_wording(data) {
        compare(ago(data.then, words), data.text)
    }

    function test_hoursWithoutATimeOfDay() {
        compare(ago(new Date(2014, 2, 18, 15, 30), { time_hours: "%1h ago" }), "48h ago")
    }
}
