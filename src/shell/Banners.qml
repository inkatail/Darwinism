// Notifications: the shell is the session's notification service. Each
// notification shows as a banner in the screen's top right corner for
// notifications.banner_seconds, then moves to `kept`, the list of past
// notifications. Looks: the theme's [notifications.banner] and [animation.banner].

import QtQuick
import Quickshell
import Quickshell.Io
import Quickshell.Wayland
import Quickshell.Services.Notifications
import Shell.Native
import "ApplicationEntry.js" as ApplicationEntry
import "NotificationPrograms.js" as NotificationPrograms
import "ThemeValues.js" as ThemeValues

Scope {
    id: root

    IconSource {
        id: themeIcons
    }

    required property var settings
    // May be null.
    property var sounds: null
    property var screen: null

    readonly property var theme: settings.theme
    readonly property var looks: (theme.notifications ?? ({})).banner ?? ({})
    readonly property var wishes: settings.config.notifications ?? ({})
    // The shell's UserChoices, for the banner time chosen in Settings.
    property var choices: null
    readonly property string themeDirectory: settings.theme_directory

    // Each of `arrive` and `leave` (or one for both): { kind, duration_ms, curve,
    // fade }, kind being "none", "fade", "slide" (sideways), "drop" (from above) or
    // "swing" (turning down into place about a bar `radius` in front of it).
    // `replaced`, if given, is how one leaves that is closed or makes way.
    readonly property var motion: (theme.animation ?? ({})).banner ?? ({ kind: "none" })
    readonly property var arriving: motion.arrive ?? motion
    readonly property var leaving: motion.leave ?? motion
    readonly property var replaced: motion.replaced ?? leaving
    function durationOf(way) {
        return (way.kind ?? "none") === "none" ? 0 : (way.duration_ms ?? 150)
    }

    property var showing: []

    // Banners that went unanswered, newest first, until they are closed.
    property var kept: []
    // Arrival time in milliseconds since 1970, by notification id.
    property var arrivals: ({})

    // A sender's icon given by name arrives as an image too
    // ("image://icon/NAME"); only another image is a picture of its own.
    readonly property string iconImage: "image://icon/"
    function pictureOf(notification) {
        const image = notification.image
        if (!image.startsWith(iconImage)) {
            return image
        }
        // A file's path, though it came the same way.
        const name = image.substring(iconImage.length)
        return name.startsWith("/") ? "file://" + name : ""
    }
    function iconOf(notification) {
        if (notification.appIcon !== "") {
            return notification.appIcon
        }
        return notification.image.startsWith(iconImage) && pictureOf(notification) === ""
            ? notification.image.substring(iconImage.length).replace(/\?.*$/, "") : ""
    }

    function arrivedAt(notification) {
        return arrivals[notification.id] ?? Date.now()
    }

    // With no Notification Center there is no list to keep them for.
    property bool keeps: true
    onKeepsChanged: {
        if (!keeps) {
            dismissAll()
        }
    }

    // Leaves its program's list alone if the user wants it out of there.
    function keep(notification) {
        if (!keeps) {
            Qt.callLater(() => notification.dismiss())
            return
        }
        if (!(notification.fromShell ?? false) && !wishesFor(notification).in_list) {
            // Later: closing it takes away the banner this may be called from.
            Qt.callLater(() => notification.expire())
            return
        }
        kept = [notification].concat(kept)
    }

    // --- What the user chose for each program ---------------------------------
    readonly property var programs: choices?.value("notifications", "programs") ?? ({})
    // Program ids by notification id, looked up once.
    property var programIds: ({})
    function programOf(notification) {
        const known = programIds[notification.id]
        if (known !== undefined) {
            return known
        }
        const names = [notification.desktopEntry, notification.appName].filter(name => name !== "")
        const entry = names.map(name => ApplicationEntry.of(DesktopEntries, name)).find(found => found) ?? null
        const id = NotificationPrograms.plainId(entry?.id ?? names[0] ?? "")
        programIds[notification.id] = id
        return id
    }
    function wishesOf(id) {
        return NotificationPrograms.wishesOf(programs, id, choices?.value("notifications", "most_of_a_program") ?? 0)
    }
    function wishesFor(notification) {
        return wishesOf(programOf(notification))
    }
    // Notes who sends notifications, for the settings to list.
    function noteSender(notification) {
        const id = programOf(notification)
        const seen = choices?.value("notifications", "seen") ?? ({})
        if (choices === null || id === "" || seen[id] !== undefined) {
            return
        }
        const sender = { name: notification.appName !== "" ? notification.appName : id, icon: iconOf(notification) }
        choices.set("notifications", "seen", Object.assign({}, seen, { [id]: sender }))
    }

    // A program that sends several at once is heard once a second.
    property var lastHeard: ({})
    function sound(notification) {
        const id = programOf(notification)
        const now = Date.now()
        if (sounds === null || now - (lastHeard[id] ?? 0) <= 1000
                || (!(notification.fromShell ?? false) && !wishesOf(id).sound)) {
            return
        }
        lastHeard[id] = now
        sounds.play("message")
    }

    // A minimised window of the program a pressed notification came from;
    // shell.qml has the dock bring it back, perhaps from another desktop.
    signal minimizedWindowWanted(var window)

    // Tells the program its notification was pressed and brings its window
    // to the front: on Wayland, a program cannot raise itself on its own.
    function answer(notification) {
        for (const action of notification.actions) {
            if (action.identifier === "default") {
                action.invoke()
            }
        }
        if (!(notification.fromShell ?? false)) {
            bringForward(notification)
        }
    }

    // The program's window in view, or else a minimised one; a program
    // without windows is left alone.
    function bringForward(notification) {
        const names = [notification.desktopEntry, notification.appName].filter(name => name !== "")
        const entry = names.map(name => ApplicationEntry.of(DesktopEntries, name)).find(found => found) ?? null
        const windows = ToplevelManager.toplevels.values.filter(window =>
            names.includes(window.appId)
            || (entry !== null && ApplicationEntry.of(DesktopEntries, window.appId) === entry))
        const inView = windows.find(window => !window.minimized)
        if (inView !== undefined) {
            inView.activate()
        } else if (windows.length > 0) {
            minimizedWindowWanted(windows[0])
        }
    }

    function answerKept(notification) {
        answer(notification)
        dismiss(notification)
    }

    function dismiss(notification) {
        kept = kept.filter(other => other !== notification)
        notification.dismiss()
    }

    function dismissAll() {
        for (const notification of kept) {
            dismiss(notification)
        }
    }

    function dismissProgram(name) {
        for (const notification of kept.filter(other => other.appName === name)) {
            dismiss(notification)
        }
    }

    // A notice of the shell's own (ShellNotice.qml), shown like a program's.
    function showOwn(notice) {
        arrivals[notice.id] = Date.now()
        notice.closed.connect(() => {
            root.kept = root.kept.filter(other => other !== notice)
            root.remove(notice)
            notice.destroy()
        })
        show(notice)
    }

    property bool paused: false

    // --- Do Not Disturb -------------------------------------------------------
    // Switched by hand, it stays so until midnight; otherwise it follows the
    // hours chosen in the settings.
    // Without a Notification Center nobody could switch it off.
    readonly property bool doNotDisturb: keeps && quiet.on
    readonly property var quiet: NotificationPrograms.quietState(
        quietDay === today ? quietChosen : null, quietMirrored, quietScheduled, minute, quietFrom, quietTo)
    readonly property string quietWords: NotificationPrograms.quietWords(quiet.reason, minute, quietTo, wishes,
        minutes => Qt.formatTime(new Date(2000, 0, 1, Math.floor(minutes / 60), minutes % 60),
                                 wishes.time_today ?? "h:mm AP"))
    property bool quietChosen: false
    property string quietDay: ""
    readonly property bool quietMirrored: mirroring.active
        && (choices?.value("notifications", "quiet_when_mirroring") ?? true)
    ScreenMirroring {
        id: mirroring
    }
    readonly property bool quietScheduled: choices?.value("notifications", "quiet_scheduled") ?? false
    readonly property int quietFrom: choices?.value("notifications", "quiet_from") ?? 1320
    readonly property int quietTo: choices?.value("notifications", "quiet_to") ?? 420
    readonly property string quietHours: `${quietScheduled} ${quietFrom} ${quietTo}`
    // New hours count at once, whatever the switch was last put to.
    onQuietHoursChanged: {
        if (ready) {
            quietDay = ""
        }
    }
    readonly property string today: Qt.formatDate(quietClock.date, "yyyy-MM-dd")
    readonly property int minute: quietClock.date.getHours() * 60 + quietClock.date.getMinutes()
    // The compositor doesn't tell when the screen with the copy is unplugged.
    onMinuteChanged: mirroring.ask()
    SystemClock {
        id: quietClock
        precision: SystemClock.Minutes
    }
    function switchQuiet(on) {
        quietChosen = on
        quietDay = today
        // On for today, it is still on after logging in again.
        choices?.set("notifications", "quiet_day", on ? today : "")
    }
    property bool ready: false
    Component.onCompleted: {
        if (choices?.value("notifications", "quiet_day") === today) {
            quietChosen = true
            quietDay = today
        }
        ready = true
    }

    // An alert stays until answered; everything else is a banner. Only for
    // themes that say how alerts look ([notifications.banner.alert]).
    readonly property var alertLooks: looks.alert ?? null
    function isAlert(notification) {
        return alertLooks !== null && !(notification.fromShell ?? false)
            && NotificationPrograms.styleOf(wishesFor(notification), lasts(notification)) === "alert"
    }
    function lasts(notification) {
        return notification.urgency === NotificationUrgency.Critical || notification.expireTimeout === 0
    }

    // [notifications.banner] one_at_a_time: a banner makes way for another
    // program's; the same program's takes its place, each for `turn_ms` at least.
    readonly property bool oneAtATime: looks.one_at_a_time ?? false
    property var waiting: []
    // Shown without arriving, in place of the one before.
    property var inPlace: null
    signal makeWay(var notification)
    Timer {
        id: turn
        interval: root.looks.turn_ms ?? 1000
        onTriggered: root.showNext()
    }
    function showNext() {
        if (waiting.length === 0) {
            return
        }
        const next = waiting[0]
        waiting = waiting.slice(1)
        const before = showing.find(other => !isAlert(other)) ?? null
        if (before !== null && before.appName === next.appName) {
            inPlace = next
            showing = showing.map(other => other === before ? next : other)
            keep(before)
        } else {
            if (before !== null) {
                makeWay(before)
            }
            showing = [next].concat(showing)
        }
        turn.restart()
    }

    // --- While the screen is locked --------------------------------------------
    // Those the lock screen shows (LockNotifications.qml), newest first.
    property bool locked: false
    property var sinceLocked: []
    onLockedChanged: {
        const shown = sinceLocked
        sinceLocked = []
        // They were left out of the list, but had to last until now.
        for (const notification of shown.filter(other => !wishesFor(other).in_list)) {
            notification.expire()
        }
    }
    function showLocked(notification) {
        const wishes = wishesFor(notification)
        if (wishes.lock_screen && NotificationPrograms.styleOf(wishes, lasts(notification)) !== "none") {
            sinceLocked = [notification].concat(sinceLocked)
            if (!wishes.in_list) {
                return
            }
        }
        keep(notification)
    }

    function show(notification) {
        if ((paused || doNotDisturb) && !(notification.fromShell ?? false)) {
            keep(notification)
            return
        }
        sound(notification)
        if (locked && !(notification.fromShell ?? false)) {
            showLocked(notification)
            return
        }
        if (!(notification.fromShell ?? false)
                && NotificationPrograms.styleOf(wishesFor(notification), lasts(notification)) === "none") {
            keep(notification)
            return
        }
        if (isAlert(notification)) {
            showing = showing.concat([notification])
        } else if (oneAtATime) {
            waiting = waiting.concat([notification])
            if (!turn.running) {
                showNext()
            }
        } else {
            showing = showing.concat([notification])
        }
    }

    function remove(notification) {
        if (waiting.includes(notification)) {
            waiting = waiting.filter(other => other !== notification)
        }
        if (showing.includes(notification)) {
            showing = showing.filter(other => other !== notification)
        }
    }

    NotificationServer {
        bodySupported: true
        actionsSupported: true
        imageSupported: true

        onNotification: notification => {
            notification.tracked = true
            root.arrivals[notification.id] = Date.now()
            // Quickshell destroys the notification as soon as this handler returns, so
            // it must leave both lists now: a Repeater over a list holding a destroyed
            // object crashes the shell (a Qt bug).
            notification.closed.connect(() => {
                root.kept = root.kept.filter(other => other !== notification)
                root.sinceLocked = root.sinceLocked.filter(other => other !== notification)
                root.remove(notification)
                delete root.programIds[notification.id]
            })
            root.noteSender(notification)
            root.show(notification)
        }
    }

    // The further actions of an alert, under its button and ending with it.
    MenuOverlay {
        id: actionMenu
        screen: root.screen
        settings: root.settings
        property Item banner: null
        property real fromRight: 0
        property real fromTop: 0
        function show(asker, right, top) {
            banner = asker
            fromRight = right
            fromTop = top
            items = asker.moreActions.map((action, index) => (
                { id: index + 1, label: action.text, separator: false, enabled: true,
                  checkable: false, checked: false, shortcut: [], children: [] }))
            open = true
        }
        menuX: width - fromRight - menuWidth
        menuY: fromTop + (root.alertLooks?.menu_gap ?? 2)
        onDismissed: open = false
        onChosen: id => {
            const asker = banner
            open = false
            if (asker?.present ?? false) {
                const action = asker.moreActions[id - 1]
                // First: its program may take the notification away at once.
                asker.close()
                action.invoke()
            }
        }
    }
    Connections {
        target: root
        // The alert may go meanwhile, closed by its program.
        function onShowingChanged() {
            if (actionMenu.open && !root.showing.includes(actionMenu.banner?.modelData)) {
                actionMenu.open = false
            }
        }
    }

    PanelWindow {
        screen: root.screen
        id: stackWindow

        visible: root.showing.length > 0

        // The banner pictures may have room for a shadow around the panel
        // (background_margins: top, right, bottom, left).
        readonly property var margin: root.looks.background_margins ?? [0, 0, 0, 0]
        readonly property var panelLooks: root.theme.panel ?? ({})
        readonly property bool panelOnTop: (root.settings.config.panel?.position ?? "top") === "top"

        anchors {
            top: true
            right: true
        }
        exclusionMode: ExclusionMode.Ignore
        WlrLayershell.namespace: "desktop-banner"
        WlrLayershell.layer: WlrLayer.Overlay
        WlrLayershell.keyboardFocus: WlrKeyboardFocus.None
        margins.top: (panelOnTop ? (panelLooks.height ?? 0) : 0) + (root.looks.top_gap ?? 8) - margin[0]
        margins.right: (root.looks.edge_gap ?? 8) - margin[1]
        color: "transparent"

        implicitWidth: (root.looks.width ?? 320) + margin[1] + margin[3]
        implicitHeight: stack.height + margin[0] + margin[2]

        // Only the banners take the pointer, not their shadows or the gaps between.
        mask: Region {
            item: stack
        }

        Column {
            id: stack
            x: stackWindow.margin[3]
            y: stackWindow.margin[0]
            width: root.looks.width ?? 320
            spacing: root.looks.gap ?? 8

            Repeater {
                // A ScriptModel keeps the banners that stay when the list changes; a
                // Repeater over the list itself rebuilds every banner, restarting its time.
                model: ScriptModel {
                    values: root.showing
                }

                Item {
                    id: banner

                    required property var modelData
                    readonly property var notification: modelData

                    readonly property int textLines: notification.body === "" ? 0 : Math.min(body.lineCount, 2)
                    readonly property var heights: root.looks.heights ?? [44, 60, 76]

                    width: stack.width
                    readonly property bool alert: root.isAlert(notification)
                    height: Math.max(heights[textLines], alert ? (root.alertLooks.height ?? 66) : 0)
                    // Buttons come from the sender's own actions.
                    readonly property var otherAction: alert
                        ? ((notification.actions ?? []).find(action => action.identifier !== "default") ?? null) : null
                    // The ones after it are in that button's menu. A program can ask
                    // for the button to be nothing but the menu's title.
                    readonly property var moreActions: alert
                        ? (notification.actions ?? []).filter(action => action.identifier !== "default").slice(1) : []
                    readonly property bool onlyMenu: moreActions.length > 0
                        && (notification.hints?.["x-darwinism-action-menu"] ?? false)
                    readonly property bool hasDefault: alert
                        && (notification.actions ?? []).some(action => action.identifier === "default")

                    // `come` runs from 0 to 1 as the banner arrives, `gone` as it leaves.
                    property bool present: false
                    property bool settled: false
                    Component.onCompleted: {
                        if (root.inPlace === modelData) {
                            settled = true
                        }
                        present = true
                    }
                    property var way: root.leaving
                    property real come: present || gone > 0 || throwing.running ? 1 : 0
                    property real gone: 0
                    Behavior on come {
                        enabled: !banner.settled
                        NumberAnimation {
                            duration: root.durationOf(root.arriving)
                            easing.type: ThemeValues.easing(root.arriving.curve ?? "ease-out")
                        }
                    }
                    NumberAnimation {
                        id: going
                        target: banner
                        property: "gone"
                        to: 1
                        duration: root.durationOf(banner.way)
                        easing.type: ThemeValues.easing(banner.way.curve ?? "ease-in")
                    }

                    function share(way, kind, along) {
                        return (way.kind ?? "none") === kind ? along : 0
                    }
                    function fades(way) {
                        return way.kind === "fade" || (way.fade ?? false)
                    }
                    opacity: (fades(root.arriving) ? come : 1) * (fades(way) ? 1 - gone : 1)
                    transform: [swing, moving]
                    // The banner turns about a bar across its middle, `radius` in
                    // front of it, from edge-on above its place down into it.
                    Matrix4x4 {
                        id: swing
                        matrix: {
                            const left = banner.share(root.arriving, "swing", 1 - banner.come)
                            if (left === 0) {
                                return Qt.matrix4x4()
                            }
                            const angle = left * (root.arriving.angle ?? 93) * Math.PI / 180
                            const radius = root.arriving.radius ?? 64
                            const eye = root.arriving.eye_distance ?? 1317
                            const c = Math.cos(angle)
                            const s = Math.sin(angle)
                            const cx = banner.width / 2
                            const cy = banner.height / 2
                            const lift = left * (root.arriving.lower ?? 0)
                            // Depth of a point: radius - radius c - (y - cy) s, towards the eye.
                            const w = Qt.matrix4x4(1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0,
                                                   0, s / eye, 0, 1 - (radius - radius * c) / eye)
                            const turn = Qt.matrix4x4(1, 0, 0, 0, 0, c, 0, -radius * s, 0, 0, 1, 0, 0, 0, 0, 1)
                            const to = Qt.matrix4x4(1, 0, 0, cx, 0, 1, 0, cy + lift, 0, 0, 1, 0, 0, 0, 0, 1)
                            const from = Qt.matrix4x4(1, 0, 0, -cx, 0, 1, 0, -cy, 0, 0, 1, 0, 0, 0, 0, 1)
                            // w works on the point before it is turned, so it is added last.
                            const flat = turn.times(from)
                            const seen = w.times(from)
                            const both = Qt.matrix4x4(
                                flat.m11, flat.m12, 0, flat.m14, flat.m21, flat.m22, 0, flat.m24,
                                0, 0, 1, 0, seen.m41, seen.m42, 0, seen.m44)
                            return to.times(both)
                        }
                    }
                    Translate {
                        id: moving
                        x: (banner.share(root.arriving, "slide", 1 - banner.come) + banner.share(banner.way, "slide", banner.gone))
                           * (banner.width + stackWindow.margin[1]) + banner.swiped
                        // Up past the window's top, so the banner comes out from under the panel.
                        y: -(banner.share(root.arriving, "drop", 1 - banner.come) + banner.share(banner.way, "drop", banner.gone))
                           * (banner.y + banner.height + stackWindow.margin[0])
                    }

                    property bool answered: false
                    // Done with, without its program being told: closed by its button.
                    property bool closed: false
                    function close() {
                        closed = true
                        way = root.replaced
                        leave(false)
                    }
                    Connections {
                        target: root
                        function onMakeWay(notification) {
                            if (notification === banner.modelData) {
                                banner.way = root.replaced
                                banner.leave(false)
                            }
                        }
                    }
                    HoverHandler {
                        id: bannerHover
                    }

                    function leave(tellProgram) {
                        if (!present) {
                            return
                        }
                        present = false
                        answered = tellProgram
                        stay.stop()
                        // First, so that a banner never stays invisible yet holding its corner.
                        going.start()
                        goodbye.start()
                        if (tellProgram) {
                            root.answer(notification)
                        }
                    }

                    // Swiped to the right, a banner follows the pointer or the fingers on
                    // a touchpad; let go far or fast enough, it is thrown off the screen
                    // into the notification list, as if its time had run out.
                    property real swiped: 0
                    readonly property real throwDistance: width / 3
                    readonly property real throwSpeed: 800
                    readonly property bool swiping: swipeDrag.active || swipeQuiet.running
                    Behavior on swiped {
                        enabled: !banner.swiping && !throwing.running
                        NumberAnimation { duration: 150; easing.type: Easing.OutCubic }
                    }
                    // Pixels a second to the right, as the pointer last moved.
                    property real swipeSpeed: 0
                    onSwipingChanged: {
                        if (swiping) {
                            stay.stop()
                            swipeSpeed = 0
                        } else if (present && (swiped > throwDistance || swipeSpeed > throwSpeed)) {
                            present = false
                            throwing.start()
                        } else if (present) {
                            swiped = 0
                            if (!banner.alert) {
                                stay.restart()
                            }
                        }
                    }
                    NumberAnimation {
                        id: throwing
                        target: banner
                        property: "swiped"
                        to: banner.width + stackWindow.margin[1]
                        duration: 150
                        easing.type: Easing.InCubic
                        onFinished: {
                            if (!root.keeps) {
                                banner.notification.dismiss()
                                return
                            }
                            root.keep(banner.notification)
                            // Last: this removes the banner.
                            root.remove(banner.notification)
                        }
                    }

                    // The program's own time is in milliseconds (the notification protocol's
                    // unit, though Quickshell's documentation says seconds).
                    Timer {
                        id: stay
                        running: !banner.alert
                        interval: banner.notification.expireTimeout > 0
                                  ? banner.notification.expireTimeout
                                  : 1000 * (root.choices?.value("notifications", "banner_seconds") ?? 5)
                        // Under the pointer it waits, and goes a while after.
                        onTriggered: {
                            if (bannerHover.hovered) {
                                interval = root.looks.hover_wait_ms ?? 2000
                                restart()
                            } else {
                                banner.leave(false)
                            }
                        }
                    }
                    Timer {
                        id: goodbye
                        interval: root.durationOf(banner.way)
                        onTriggered: {
                            const notification = banner.notification
                            // A pressed banner is done with; an unanswered one goes to `kept`.
                            if (banner.answered || banner.closed || !root.keeps) {
                                // Closing the notification removes this banner too.
                                notification.dismiss()
                            } else {
                                root.keep(notification)
                                // Last: this removes the banner.
                                root.remove(notification)
                            }
                        }
                    }

                    Fill {
                        x: -stackWindow.margin[3]
                        y: -stackWindow.margin[0]
                        width: parent.width + stackWindow.margin[1] + stackWindow.margin[3]
                        height: parent.height + stackWindow.margin[0] + stackWindow.margin[2]
                        themeDirectory: root.themeDirectory
                        fill: (root.looks.backgrounds ?? [])[banner.textLines] ?? ({ color: "#f4f4f4" })
                    }

                    // The program's own icon beside the title, when a picture
                    // sent along takes the large one's place.
                    readonly property real smallIcon: root.looks.small_icon_size ?? 0
                    readonly property bool showsSmallIcon: smallIcon > 0
                        && root.pictureOf(notification) !== "" && root.iconOf(notification) !== ""
                    Image {
                        visible: banner.showsSmallIcon
                        x: root.looks.text_left ?? 48
                        anchors.verticalCenter: title.verticalCenter
                        width: banner.smallIcon
                        height: width
                        sourceSize: Qt.size(width, height)
                        source: visible ? themeIcons.find(root.iconOf(banner.notification)) : ""
                    }

                    // An alert's buttons, one above the other at its right.
                    Column {
                        id: buttons
                        visible: banner.alert
                        z: 1
                        HoverHandler {
                            id: buttonsHover
                        }
                        x: parent.width - width - (root.alertLooks?.button_right ?? 8)
                        y: root.alertLooks?.button_top ?? 8
                        // As wide as the wider label, up to a third of the alert.
                        width: Math.min(banner.width / 3, Math.max(root.alertLooks?.button_width ?? 56,
                            closeButton.wantedWidth, actionButton.visible ? actionButton.wantedWidth : 0))
                        spacing: root.alertLooks?.button_gap ?? 6
                        PushButton {
                            id: closeButton
                            width: parent.width
                            looks: Object.assign({}, root.theme.dialog ?? ({}), { button_min_width: 0 }, root.alertLooks ?? ({}))
                            fonts: root.theme.fonts
                            labelFont: root.theme.fonts.banner_text
                            themeDirectory: root.themeDirectory
                            text: root.wishes.close_label ?? "Close"
                            onClicked: banner.close()
                        }
                        PushButton {
                            id: actionButton
                            visible: banner.otherAction !== null || banner.hasDefault
                            width: parent.width
                            looks: Object.assign({}, root.theme.dialog ?? ({}), { button_min_width: 0 }, root.alertLooks ?? ({}))
                            fonts: root.theme.fonts
                            labelFont: root.theme.fonts.banner_text
                            themeDirectory: root.themeDirectory
                            text: banner.otherAction?.text ?? root.wishes.show_label ?? "Show"
                            menuDelayMs: banner.moreActions.length === 0 ? -1
                                : banner.onlyMenu ? 0 : (root.alertLooks?.menu_delay_ms ?? 250)
                            keepsArrowRoom: banner.onlyMenu
                            arrow: banner.onlyMenu && (bannerHover.hovered || showsMenu)
                                ? (root.alertLooks?.menu_arrow ?? "") : ""
                            showsMenu: actionMenu.banner === banner && actionMenu.open
                            onHeld: {
                                const corner = mapToItem(stack, width, height)
                                actionMenu.show(banner, stackWindow.margins.right + stackWindow.margin[1] + stack.width - corner.x,
                                                stackWindow.margins.top + stackWindow.margin[0] + corner.y)
                            }
                            onDraggedInMenu: (x, y) => actionMenu.markAt(placeInMenu(x, y).x, placeInMenu(x, y).y)
                            onReleasedInMenu: (x, y) => actionMenu.chooseAt(placeInMenu(x, y).x, placeInMenu(x, y).y)
                            function placeInMenu(x, y) {
                                return Qt.point(actionMenu.width - actionMenu.fromRight - width + x,
                                                actionMenu.fromTop - height + y)
                            }
                            onClicked: {
                                if (banner.otherAction !== null) {
                                    const action = banner.otherAction
                                    banner.close()
                                    action.invoke()
                                } else {
                                    banner.leave(true)
                                }
                            }
                        }
                    }

                    Image {
                        id: icon
                        readonly property var inset: root.looks.icon_inset ?? [8, 6]
                        x: inset[0]
                        y: inset[1]
                        width: root.looks.icon_size ?? 32
                        height: width
                        sourceSize: Qt.size(width, height)
                        readonly property string sent: root.pictureOf(banner.notification)
                        readonly property string named: root.iconOf(banner.notification)
                        source: sent !== "" ? sent : (named !== "" ? themeIcons.find(named) : "")
                    }

                    Text {
                        id: title
                        x: (root.looks.text_left ?? 48) + (banner.showsSmallIcon ? banner.smallIcon + 5 : 0)
                        width: parent.width - x - (banner.alert ? parent.width - buttons.x + 6 : (root.looks.text_right ?? 12))
                        y: (root.looks.title_baseline_row ?? 20) - baselineOffset
                        elide: Text.ElideRight
                        // Programs may send markup; it is shown as typed.
                        textFormat: Text.PlainText
                        text: banner.notification.summary
                        color: ThemeValues.color(root.looks.title_color ?? "#000000")
                        font.family: root.theme.fonts.banner_title.family
                        font.pixelSize: root.theme.fonts.banner_title.size
                        font.bold: root.theme.fonts.banner_title.bold ?? false
                        font.hintingPreference: Font.PreferNoHinting
                        renderType: Text.NativeRendering
                    }

                    Text {
                        id: body
                        x: root.looks.text_left ?? 48
                        width: title.width + title.x - x
                        y: (root.looks.text_baseline_row ?? 36) - baselineOffset
                        wrapMode: Text.WordWrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                        textFormat: Text.PlainText
                        text: banner.notification.body
                        color: ThemeValues.color(root.looks.text_color ?? "#000000")
                        font.family: root.theme.fonts.banner_text.family
                        font.pixelSize: root.theme.fonts.banner_text.size
                        font.bold: root.theme.fonts.banner_text.bold ?? false
                        font.hintingPreference: Font.PreferNoHinting
                        renderType: Text.NativeRendering
                        lineHeightMode: Text.FixedHeight
                        lineHeight: root.looks.text_line_height ?? 14
                    }

                    // A press; once the pointer moves, the swipe below takes over and it
                    // is not one.
                    TapHandler {
                        enabled: !buttonsHover.hovered
                        onTapped: banner.leave(true)
                    }
                    DragHandler {
                        id: swipeDrag
                        target: null
                        yAxis.enabled: false
                        enabled: banner.present
                        onTranslationChanged: {
                            banner.swiped = Math.max(0, translation.x)
                            banner.swipeSpeed = centroid.velocity.x
                        }
                    }
                    WheelHandler {
                        enabled: banner.present
                        acceptedDevices: PointerDevice.TouchPad
                        onWheel: event => {
                            if (Math.abs(event.pixelDelta.x) < Math.abs(event.pixelDelta.y)) {
                                return
                            }
                            banner.swiped = Math.max(0, banner.swiped + event.pixelDelta.x)
                            if (event.phase === Qt.ScrollEnd) {
                                // Ends the swipe.
                                swipeQuiet.stop()
                            } else {
                                swipeQuiet.restart()
                            }
                        }
                    }
                    // A touchpad does not always say when the fingers have left it.
                    Timer {
                        id: swipeQuiet
                        interval: 150
                    }
                }
            }
        }
    }
}
