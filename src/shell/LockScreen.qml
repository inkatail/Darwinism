// The lock screen. Locking itself is the compositor's (ext-session-lock):
// once locked, the screens stay locked even if the shell dies. The password
// is checked through PAM. Theme: [lock]; wording and PAM service: the
// config's [lock].
//
// The lock is also noted in a file, so that a shell restarted while locked
// (src/session/keep-running) locks again instead of leaving screens blank.

import QtQuick
import QtQuick.Effects
import Quickshell
import Quickshell.Io
import Quickshell.Wayland
import Quickshell.Services.Pam
import "ThemeValues.js" as ThemeValues

Item {
    id: lockScreen

    IconSource {
        id: themeIcons
    }

    required property var settings
    // Banners.qml, for the notifications that come while locked.
    property var banners: null
    // What the desktop shows behind its windows.
    property var desktopFill: settings.theme.desktop.background

    readonly property var theme: settings.theme
    readonly property var looks: theme.lock ?? ({})
    readonly property var wishes: settings.config.lock ?? ({})
    readonly property var user: settings.user ?? ({})
    readonly property string themeDirectory: settings.theme_directory

    property bool locked: false
    // True once the compositor shows nothing but the lock screen.
    readonly property bool secure: sessionLock.secure
    // "" (nothing yet), "wrong", or a message from PAM to show in the field.
    property string problem: ""
    // Counts wrong tries, each of which triggers the theme's shake.
    property int wrongTries: 0

    // --- Touch ID / Fingerprint state (shared across all monitor surfaces) ----
    readonly property bool fpSettingEnabled: wishes.touch_id ?? true
    readonly property string currentUser: user.name || Quickshell.env("USER") || Quickshell.env("LOGNAME") || ""
    property bool hasEnrolledFinger: false
    property bool fpReady: false
    property bool fpPasswordMode: false
    property bool fpTransientHint: false
    property string fpHintText: ""
    property int fpNoMatchCount: 0
    property int fpDisconnectCount: 0
    readonly property int fpMaxNoMatch: 5
    readonly property bool fpActive: locked && fpSettingEnabled && hasEnrolledFinger && fpReady && fpNoMatchCount < fpMaxNoMatch
    readonly property string fpPromptText: {
        if (fpTransientHint && fpHintText !== "") {
            return fpHintText
        }
        return wishes.fingerprint_prompt ?? "Use Fingerprint or Enter Password"
    }

    // Cancelled (the theme's [lock.cancel]): the screen is dark, but for what
    // comes, until a key or the pointer asks for the password again.
    property bool dark: false

    function lock() {
        dark = false
        locked = true
    }

    function unlock() {
        problem = ""
        fpPasswordMode = false
        fpTransientHint = false
        fpHintText = ""
        fpNoMatchCount = 0
        fpDisconnectCount = 0
        stopFingerprint()
        locked = false
    }

    function stopFingerprint() {
        fpRetryTimer.stop()
        fpHintTimer.stop()
        fpProbeProc.running = false
        fpVerifyProc.running = false
        fpReady = false
    }

    function startFingerprintProbe() {
        if (!locked || !fpSettingEnabled || currentUser === "") {
            return
        }
        fpProbeProc.running = false
        fpProbeProc.running = true
    }

    function startFingerprintVerify() {
        if (!locked || !fpSettingEnabled || !hasEnrolledFinger || pam.active || fpNoMatchCount >= fpMaxNoMatch) {
            return
        }
        fpReady = true
        fpVerifyProc.running = false
        fpVerifyProc.running = true
    }

    function showFpHint(text, resetMs) {
        fpHintText = text
        fpTransientHint = true
        fpHintTimer.interval = resetMs
        fpHintTimer.restart()
    }

    Timer {
        id: fpHintTimer
        repeat: false
        onTriggered: {
            lockScreen.fpTransientHint = false
            lockScreen.fpHintText = ""
        }
    }

    Timer {
        id: fpRetryTimer
        repeat: false
        onTriggered: lockScreen.startFingerprintVerify()
    }

    Process {
        id: fpProbeProc
        command: [
            "sh", "-c",
            "if command -v fprintd-list >/dev/null 2>&1 && fprintd-list \"$1\" 2>/dev/null | grep -q '^ - '; then echo 1; else echo 0; fi",
            "_", lockScreen.currentUser
        ]
        stdout: SplitParser {
            onRead: line => {
                lockScreen.hasEnrolledFinger = (line.trim() === "1")
            }
        }
        onExited: {
            if (lockScreen.locked && lockScreen.fpSettingEnabled && lockScreen.hasEnrolledFinger) {
                lockScreen.startFingerprintVerify()
            } else {
                lockScreen.fpReady = false
            }
        }
    }

    Process {
        id: fpVerifyProc
        property bool sawMatch: false
        property bool sawNoMatch: false
        property bool sawDisconnect: false

        command: ["fprintd-verify", lockScreen.currentUser]
        onRunningChanged: {
            if (running) {
                sawMatch = false
                sawNoMatch = false
                sawDisconnect = false
            }
        }
        stdout: SplitParser {
            onRead: line => {
                const msg = line.trim()
                if (msg.includes("verify-match")) {
                    fpVerifyProc.sawMatch = true
                } else if (msg.includes("verify-no-match")) {
                    fpVerifyProc.sawNoMatch = true
                } else if (msg.includes("verify-disconnected") || msg.includes("verify-unknown-error")) {
                    fpVerifyProc.sawDisconnect = true
                } else if (msg.includes("verify-retry-scan") || msg.includes("verify-finger-not-centered") || msg.includes("verify-swipe-too-short")) {
                    lockScreen.showFpHint("Try Again", 1500)
                }
            }
        }
        onExited: exitCode => {
            if (!lockScreen.locked) {
                return
            }
            if (exitCode === 0 && fpVerifyProc.sawMatch) {
                lockScreen.unlock()
                return
            }
            // If we stopped it ourselves (e.g. while checking a password), don't retry here.
            if (pam.active || !lockScreen.fpSettingEnabled) {
                return
            }
            if (fpVerifyProc.sawNoMatch) {
                lockScreen.fpNoMatchCount += 1
                lockScreen.wrongTries += 1
                if (lockScreen.fpNoMatchCount >= lockScreen.fpMaxNoMatch) {
                    lockScreen.fpReady = false
                    lockScreen.fpPasswordMode = true
                    lockScreen.problem = "Password required"
                } else {
                    lockScreen.showFpHint("Try Again", 1400)
                    fpRetryTimer.interval = 650
                    fpRetryTimer.restart()
                }
                return
            }
            // Transient disconnect (common right as the laptop wakes from sleep).
            if (fpVerifyProc.sawDisconnect || lockScreen.fpDisconnectCount < 5) {
                lockScreen.fpDisconnectCount += 1
                fpRetryTimer.interval = 1800
                fpRetryTimer.restart()
            } else {
                lockScreen.fpReady = false
            }
        }
    }

    // --- Remembering the lock across a restart of the shell --------------------

    FileView {
        id: lockedNote
        path: Quickshell.env("XDG_RUNTIME_DIR") + "/darwinism-locked"
        blockLoading: true
        printErrors: false
    }
    onLockedChanged: {
        lockedNote.setText(locked ? "locked\n" : "")
        if (locked) {
            problem = ""
            fpPasswordMode = false
            fpTransientHint = false
            fpHintText = ""
            fpNoMatchCount = 0
            fpDisconnectCount = 0
            startFingerprintProbe()
        } else {
            stopFingerprint()
        }
    }
    Component.onCompleted: {
        if (lockedNote.text().trim() === "locked") {
            locked = true
        }
    }

    // --- Checking the password ------------------------------------------------

    PamContext {
        id: pam
        // A file in /etc/pam.d/; the config may point at another folder.
        config: lockScreen.wishes.pam_service ?? "login"
        configDirectory: lockScreen.wishes.pam_config_directory ?? "/etc/pam.d"

        // Kept only until PAM asks for it.
        property string typed: ""

        onPamMessage: {
            if (responseRequired) {
                respond(typed)
                typed = ""
            } else if (messageIsError) {
                lockScreen.problem = message
            }
        }
        onCompleted: result => {
            typed = ""
            if (result === PamResult.Success) {
                lockScreen.unlock()
            } else {
                lockScreen.problem = "wrong"
                lockScreen.fpPasswordMode = true
                lockScreen.wrongTries += 1
                if (lockScreen.locked && lockScreen.fpSettingEnabled && lockScreen.hasEnrolledFinger) {
                    fpRetryTimer.interval = 350
                    fpRetryTimer.restart()
                }
            }
        }
        // No verdict counts as a wrong try (some PAM setups answer a wrong
        // password this way); the reason goes to the log.
        onError: error => {
            typed = ""
            console.warn("lock screen: the password could not be checked:", PamError.toString(error),
                         "- PAM service", config, "in", configDirectory)
            lockScreen.problem = "wrong"
            lockScreen.fpPasswordMode = true
            lockScreen.wrongTries += 1
            if (lockScreen.locked && lockScreen.fpSettingEnabled && lockScreen.hasEnrolledFinger) {
                fpRetryTimer.interval = 350
                fpRetryTimer.restart()
            }
        }
    }

    function tryPassword(password) {
        if (pam.active || password === "") {
            return
        }
        problem = ""
        fpPasswordMode = true
        fpRetryTimer.stop()
        fpVerifyProc.running = false
        pam.typed = password
        pam.start()
    }

    // --- What is shown ---------------------------------------------------------

    WlSessionLock {
        id: sessionLock
        locked: lockScreen.locked

        WlSessionLockSurface {
            id: surface
            color: "black"

            Item {
                id: backdropSource
                anchors.fill: parent
                visible: (lockScreen.looks.backdrop_blur ?? 0) <= 0
                layer.enabled: (lockScreen.looks.backdrop_blur ?? 0) > 0
                Fill {
                    anchors.fill: parent
                    fill: lockScreen.desktopFill
                    themeDirectory: lockScreen.themeDirectory
                }
            }
            MultiEffect {
                anchors.fill: parent
                visible: (lockScreen.looks.backdrop_blur ?? 0) > 0
                source: backdropSource
                blurEnabled: true
                blur: lockScreen.looks.backdrop_blur ?? 0
                blurMax: 64
                autoPaddingEnabled: false
            }
            Fill {
                anchors.fill: parent
                fill: lockScreen.looks.backdrop_veil ?? ({ color: "#00000080" })
                themeDirectory: lockScreen.themeDirectory
            }

            Rectangle {
                anchors.fill: parent
                visible: lockScreen.dark
                color: "black"
            }

            Text {
                readonly property var clockLooks: lockScreen.looks.clock ?? ({})
                visible: lockScreen.looks.clock !== undefined && !lockScreen.dark
                anchors.right: parent.right
                anchors.rightMargin: clockLooks.right ?? 24
                y: (clockLooks.baseline ?? 18) - baselineOffset
                color: ThemeValues.color(clockLooks.color ?? "#ffffff")
                font.family: lockScreen.theme.fonts.interface.family
                font.pixelSize: clockLooks.size ?? lockScreen.theme.fonts.interface.size
                style: clockLooks.shadow_color !== undefined ? Text.Raised : Text.Normal
                styleColor: ThemeValues.color(clockLooks.shadow_color ?? "#00000000")
                renderType: Text.NativeRendering
                font.hintingPreference: Font.PreferNoHinting
                text: Qt.formatDateTime(clock.date, lockScreen.settings.config.panel?.clock_format ?? "hh:mm")
                SystemClock {
                    id: clock
                    precision: SystemClock.Minutes
                }
            }

            Loader {
                anchors.fill: parent
                active: lockScreen.banners !== null
                sourceComponent: Item {
                    LockNotifications {
                        banners: lockScreen.banners
                        // They step back while the password is asked for.
                        opacity: lockScreen.dark ? 1 : lockScreen.looks.banner_opacity ?? 1
                        layer.enabled: opacity < 1
                    }
                }
            }

            Item {
                id: box
                readonly property var boxLooks: lockScreen.looks.box ?? ({})
                width: boxLooks.width ?? 260
                height: boxLooks.height ?? 240
                // Its centre is a share of the screen's height down.
                readonly property real restX: Math.round((surface.width - width) / 2)
                property real shakeOffset: 0
                x: restX + shakeOffset
                y: boxLooks.middle_above !== undefined
                    ? Math.round((surface.height - height) / 2) - boxLooks.middle_above
                    : Math.round(surface.height * (boxLooks.center_y ?? 0.5) - height / 2)
                visible: !lockScreen.dark

                RectangularShadow {
                    visible: box.boxLooks.shadow !== undefined
                        && (box.boxLooks.fill?.color ?? "") !== "#00000000"
                    anchors.fill: parent
                    radius: box.boxLooks.fill?.radius ?? 0
                    color: ThemeValues.color(box.boxLooks.shadow?.color)
                    blur: box.boxLooks.shadow?.blur ?? 0
                    offset: Qt.vector2d(box.boxLooks.shadow?.offset[0] ?? 0, box.boxLooks.shadow?.offset[1] ?? 0)
                }
                Fill {
                    anchors.fill: parent
                    fill: box.boxLooks.fill ?? ({ color: "#f0f0f0", radius: 6 })
                    themeDirectory: lockScreen.themeDirectory
                }

                readonly property real pictureSize: lockScreen.looks.picture?.size ?? 80
                Image {
                    id: picture
                    visible: false
                    width: box.pictureSize
                    height: box.pictureSize
                    sourceSize: Qt.size(width, height)
                    fillMode: Image.PreserveAspectCrop
                    source: lockScreen.user.picture
                        ? "file://" + lockScreen.user.picture
                        : themeIcons.path("avatar-default", "user-identity")
                }
                Rectangle {
                    id: pictureShape
                    visible: false
                    layer.enabled: true
                    width: box.pictureSize
                    height: box.pictureSize
                    radius: (lockScreen.looks.picture?.round ?? true) ? width / 2 : 0
                }
                MultiEffect {
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: lockScreen.looks.picture?.top ?? 30
                    width: box.pictureSize
                    height: box.pictureSize
                    source: picture
                    maskEnabled: true
                    maskSource: pictureShape
                    // A one-pixel soft edge instead of a jagged one.
                    maskThresholdMin: 0.5
                    maskSpreadAtMin: 1.0
                }
                Image {
                    readonly property string overlay: lockScreen.looks.picture?.overlay ?? ""
                    anchors.horizontalCenter: parent.horizontalCenter
                    // Larger than the picture, whose edge it covers.
                    y: (lockScreen.looks.picture?.top ?? 30) - (height - box.pictureSize) / 2
                    source: overlay === "" ? "" : "file://" + lockScreen.themeDirectory + "/" + overlay
                }

                Text {
                    visible: lockScreen.looks.text_shadow_color !== undefined
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: lockName.y + 1
                    text: lockName.text
                    color: ThemeValues.color(lockScreen.looks.text_shadow_color ?? "#00000000")
                    font: lockName.font
                }
                Text {
                    id: lockName
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: (lockScreen.looks.name_baseline ?? 140) - baselineOffset
                    text: lockScreen.user.full_name || lockScreen.user.name || ""
                    color: ThemeValues.color(lockScreen.looks.text_color ?? "#000000")
                    font.family: lockScreen.theme.fonts.lock_name.family
                    font.pixelSize: lockScreen.theme.fonts.lock_name.size
                    font.bold: lockScreen.theme.fonts.lock_name.bold ?? false
                    font.hintingPreference: Font.PreferNoHinting
                    renderType: Text.NativeRendering
                }

                Item {
                    id: field
                    readonly property var fieldLooks: lockScreen.looks.field ?? ({})
                    readonly property bool showingField: !lockScreen.fpActive
                        || lockScreen.fpPasswordMode
                        || password.text !== ""
                        || lockScreen.problem !== ""
                        || pam.active
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: fieldLooks.top ?? 180
                    width: fieldLooks.width ?? 160
                    height: fieldLooks.height ?? 22

                    // Shown instead of the password box until the user starts typing
                    // or clicks it (matching macOS "Touch ID or Enter Password").
                    Item {
                        id: fpPrompt
                        visible: opacity > 0.01
                        opacity: field.showingField ? 0.0 : 1.0
                        anchors.centerIn: parent
                        width: Math.max(field.width, fpPromptLabel.implicitWidth + 16)
                        height: field.height + 8
                        Behavior on opacity {
                            NumberAnimation { duration: 110; easing.type: Easing.OutQuad }
                        }

                        Text {
                            visible: lockScreen.looks.text_shadow_color !== undefined
                            anchors.horizontalCenter: parent.horizontalCenter
                            y: fpPromptLabel.y + 1
                            text: fpPromptLabel.text
                            color: ThemeValues.color(lockScreen.looks.text_shadow_color ?? "#00000080")
                            font: fpPromptLabel.font
                        }
                        Text {
                            id: fpPromptLabel
                            anchors.centerIn: parent
                            text: lockScreen.fpPromptText
                            color: ThemeValues.color(lockScreen.looks.text_color ?? "#ffffff")
                            font.family: lockScreen.theme.fonts.interface.family
                            font.pixelSize: lockScreen.theme.fonts.interface.size
                        }
                        MouseArea {
                            anchors.fill: parent
                            enabled: !field.showingField
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                lockScreen.fpPasswordMode = true
                                password.forceActiveFocus()
                            }
                        }
                    }

                    // Password entry box fades in right in the same spot once typing starts.
                    Item {
                        id: fieldChrome
                        anchors.fill: parent
                        opacity: field.showingField ? 1.0 : 0.0
                        Behavior on opacity {
                            NumberAnimation { duration: 120; easing.type: Easing.OutQuad }
                        }

                        // Focus glow rings, from the field's edge outwards.
                        Repeater {
                            model: field.fieldLooks.focus_rings ?? []
                            Rectangle {
                                required property int index
                                required property string modelData
                                anchors.fill: parent
                                anchors.margins: -(index + 1)
                                color: "transparent"
                                border.width: 1
                                border.color: ThemeValues.color(modelData)
                                radius: (field.fieldLooks.fill?.radius ?? 0) + index + 1
                            }
                        }
                        Fill {
                            anchors.fill: parent
                            fill: field.fieldLooks.fill ?? ({ color: "#ffffff", border: { width: 1, color: "#909090" } })
                            themeDirectory: lockScreen.themeDirectory
                        }
                        Text {
                            visible: password.text === ""
                            x: field.fieldLooks.text_inset ?? 4
                            anchors.verticalCenter: parent.verticalCenter
                            text: lockScreen.problem !== "" && lockScreen.problem !== "wrong"
                                ? lockScreen.problem
                                : (lockScreen.wishes.password_placeholder ?? "Password")
                            color: ThemeValues.color(field.fieldLooks.placeholder_color ?? "#808080")
                            font: password.font
                            renderType: Text.NativeRendering
                        }
                    }

                    // Always active and focused so the very first typed character pops the
                    // field open without ever losing a keystroke.
                    TextInput {
                        id: password
                        x: field.fieldLooks.text_inset ?? 4
                        width: parent.width - 2 * x - (submitArrow.visible ? submitArrow.width + 4 : 0)
                        anchors.verticalCenter: parent.verticalCenter
                        clip: true
                        focus: true
                        opacity: field.showingField ? 1.0 : 0.0
                        echoMode: TextInput.Password
                        // Never show the last typed character.
                        passwordMaskDelay: 0
                        enabled: !pam.active
                        color: ThemeValues.color(lockScreen.looks.text_color ?? "#000000")
                        font.family: lockScreen.theme.fonts.interface.family
                        font.pixelSize: field.fieldLooks.text_size ?? lockScreen.theme.fonts.interface.size
                        onTextChanged: {
                            if (text !== "" && !lockScreen.fpPasswordMode) {
                                lockScreen.fpPasswordMode = true
                            }
                        }
                        onAccepted: {
                            lockScreen.tryPassword(text)
                            text = ""
                        }
                        renderType: Text.NativeRendering
                        font.hintingPreference: Font.PreferNoHinting
                        Keys.onEscapePressed: {
                            if (text === "" && lockScreen.fpActive) {
                                lockScreen.fpPasswordMode = false
                                lockScreen.problem = ""
                            } else {
                                text = ""
                            }
                        }
                    }
                    Rectangle {
                        id: submitArrow
                        visible: field.showingField && password.text !== "" && !pam.active
                        anchors.right: parent.right
                        anchors.rightMargin: 4
                        anchors.verticalCenter: parent.verticalCenter
                        width: parent.height - 6
                        height: width
                        radius: width / 2
                        color: "#40ffffff"
                        Text {
                            anchors.centerIn: parent
                            text: "→"
                            color: ThemeValues.color(lockScreen.looks.text_color ?? "#ffffff")
                            font.pixelSize: Math.max(10, Math.round(parent.height * 0.72))
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                lockScreen.tryPassword(password.text)
                                password.text = ""
                            }
                        }
                    }
                }

                readonly property var wrongMotion:
                    (lockScreen.theme.animation ?? ({})).lock_wrong ?? ({ kind: "none" })
                // The shake: equal-length half-swings to either side (`swings`, negative is
                // left), or `times` swings of `distance` without a list.
                readonly property var swings: {
                    if (wrongMotion.swings !== undefined) {
                        return wrongMotion.swings
                    }
                    const list = []
                    for (let time = 0; time < (wrongMotion.times ?? 3); time++) {
                        list.push(-(wrongMotion.distance ?? 10), wrongMotion.distance ?? 10)
                    }
                    return list
                }
                property int swingNumber: -1
                function swingOn() {
                    swingNumber += 1
                    swing.to = swingNumber < swings.length ? swings[swingNumber] : 0
                    swing.start()
                }
                NumberAnimation {
                    id: swing
                    target: box
                    property: "shakeOffset"
                    // From rest and back to it is half a swing's way.
                    duration: (box.swingNumber === 0 || box.swingNumber === box.swings.length
                               ? box.wrongMotion.edge_ms : undefined) ?? box.wrongMotion.swing_ms ?? 60
                    easing.type: Easing.InOutSine
                    onFinished: {
                        if (box.swingNumber < box.swings.length) {
                            box.swingOn()
                        }
                    }
                }
                Connections {
                    target: lockScreen
                    function onWrongTriesChanged() {
                        if (box.wrongMotion.kind === "shake") {
                            swing.stop()
                            box.swingNumber = -1
                            box.swingOn()
                        }
                        password.forceActiveFocus()
                    }
                }
            }

            // Leaves the lock screen waiting in the dark.
            Item {
                id: cancelButton
                readonly property var buttonLooks: lockScreen.looks.cancel ?? ({})
                readonly property bool held: cancelPress.pressed && cancelPress.containsMouse
                visible: lockScreen.looks.cancel !== undefined && !lockScreen.dark
                anchors.horizontalCenter: parent.horizontalCenter
                y: surface.height - (buttonLooks.bottom ?? 35) - height
                width: cancelTitle.width
                height: buttonLooks.height ?? 56
                Image {
                    anchors.horizontalCenter: parent.horizontalCenter
                    source: cancelButton.buttonLooks.picture === undefined ? "" : "file://" + lockScreen.themeDirectory + "/"
                        + (cancelButton.held ? cancelButton.buttonLooks.pressed_picture ?? cancelButton.buttonLooks.picture
                                             : cancelButton.buttonLooks.picture)
                }
                Text {
                    id: cancelTitle
                    y: (cancelButton.buttonLooks.title_baseline ?? 52) - baselineOffset
                    text: lockScreen.wishes.cancel ?? "Cancel"
                    color: ThemeValues.color((cancelButton.held ? cancelButton.buttonLooks.pressed_text_color : undefined)
                        ?? cancelButton.buttonLooks.text_color ?? "#ffffff")
                    font.family: lockScreen.theme.fonts.interface.family
                    font.pixelSize: cancelButton.buttonLooks.text_size ?? lockScreen.theme.fonts.interface.size
                    font.hintingPreference: Font.PreferNoHinting
                    renderType: Text.NativeRendering
                    style: Text.Raised
                    styleColor: ThemeValues.color(cancelButton.buttonLooks.shadow_color ?? "#00000000")
                }
                MouseArea {
                    id: cancelPress
                    anchors.fill: parent
                    onClicked: {
                        password.text = ""
                        lockScreen.problem = ""
                        lockScreen.dark = true
                    }
                }
            }
            MouseArea {
                id: wakeArea
                property point restsAt
                anchors.fill: parent
                enabled: lockScreen.dark
                visible: enabled
                hoverEnabled: true
                cursorShape: Qt.BlankCursor
                function wake() {
                    lockScreen.dark = false
                    password.forceActiveFocus()
                }
                onEnabledChanged: {
                    if (enabled) {
                        restsAt = Qt.point(-1, -1)
                        forceActiveFocus()
                    }
                }
                // The hand leaving the button it just pressed does not count.
                onPositionChanged: mouse => {
                    if (restsAt.x < 0) {
                        restsAt = Qt.point(mouse.x, mouse.y)
                    } else if (Math.hypot(mouse.x - restsAt.x, mouse.y - restsAt.y) > 8) {
                        wake()
                    }
                }
                onPressed: wake()
                Keys.onPressed: event => {
                    event.accepted = true
                    wake()
                }
            }

            Component.onCompleted: password.forceActiveFocus()
            Connections {
                target: lockScreen
                function onLockedChanged() {
                    if (lockScreen.locked) {
                        password.text = ""
                        password.forceActiveFocus()
                    }
                }
            }
        }
    }
}
