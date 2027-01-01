// The Dashboard, a space of its own on the far left (workspace 0). Its
// backdrop is the theme's [dashboard]; without one it is the blurred desktop
// picture. Widgets are kept in ~/.config/darwinism/dashboard.json.
// Spec: docs/re/RE_SPEC_Dashboard.md.

import QtQuick
import QtQuick.Effects
import Quickshell
import Quickshell.Io
import Quickshell.Wayland
import Shell.Native
import "ThemeValues.js" as ThemeValues

PanelWindow {
    id: dashboard

    WlrLayershell.namespace: "desktop-dashboard"
    WlrLayershell.layer: WlrLayer.Bottom
    WlrLayershell.keyboardFocus: active ? WlrKeyboardFocus.OnDemand : WlrKeyboardFocus.None

    required property var settings
    required property var desktopFill
    required property var choices

    readonly property bool dashboardEnabled:
        choices?.value("desktops", "dashboard") ?? (settings.config.desktops?.dashboard ?? true)
    // The theme's [dashboard], or null.
    readonly property var looks: settings.theme.dashboard ?? null
    readonly property var widgetFont: (settings.theme.fonts ?? ({})).dashboard ?? ({})
    readonly property bool isDark:
        settings.theme_directory.toLowerCase().includes("-dark")
        || (settings.theme.theme?.dark ?? false)

    readonly property bool active: dashboardEnabled && desktops.current === 0
    // Neither the panel nor the dock are on it: [dashboard] covers_screen.
    readonly property bool coversScreen: active && (looks?.covers_screen ?? false)
    property int lastDesktop: 1
    property bool picking: false
    property bool removeMode: false
    property bool initialJumpDone: false

    Desktops {
        id: desktops
        screenName: dashboard.screen?.name ?? ""
        onChanged: {
            if (desktops.current > 0) {
                dashboard.lastDesktop = desktops.current
            }
            if (!dashboard.initialJumpDone && dashboard.dashboardEnabled && desktops.count > 1) {
                if (!startupSentinel.loaded) {
                    startupSentinel.reload()
                } else if (startupSentinel.needsJump) {
                    startupSentinel.needsJump = false
                    dashboard.initialJumpDone = true
                    if (desktops.current === 0) {
                        desktops.show(1)
                    }
                } else {
                    dashboard.initialJumpDone = true
                }
            }
        }
    }

    // Start fresh logins on Desktop 1 (workspace 1) rather than Dashboard (workspace 0),
    // without jumping away on shell restarts.
    FileView {
        id: startupSentinel
        path: (Quickshell.env("XDG_RUNTIME_DIR") || "/tmp") + "/darwinism/dashboard-started"
        property bool loaded: false
        property bool needsJump: false
        onLoaded: {
            loaded = true
            dashboard.initialJumpDone = true
        }
        onLoadFailed: {
            loaded = true
            if (dashboard.dashboardEnabled && desktops.count > 1) {
                dashboard.initialJumpDone = true
                if (desktops.current === 0) {
                    desktops.show(1)
                }
            } else {
                needsJump = true
            }
            setText("1\n")
        }
    }

    function toggle() {
        if (!dashboardEnabled) {
            return
        }
        if (desktops.current === 0) {
            takePicture()
            desktops.show(lastDesktop >= 1 && lastDesktop < desktops.count ? lastDesktop : 1)
        } else {
            lastDesktop = desktops.current
            desktops.show(0)
        }
    }

    // --- A picture of it, for the window overview ----------------------------------

    property var grabbed: null
    readonly property url lastPicture: grabbed?.url ?? ""
    function takePicture() {
        // As large as the screen: the overview enlarges it to that.
        if (active && !picking && contents.width > 0) {
            contents.grabToImage(result => dashboard.grabbed = result)
        }
    }
    Timer {
        // For the overview, which is enlarging it for the first time meanwhile.
        running: dashboard.active && dashboard.grabbed === null
        interval: 60
        onTriggered: dashboard.takePicture()
    }
    Timer {
        // Once it and its widgets are there.
        running: dashboard.active
        interval: 1500
        onTriggered: dashboard.takePicture()
    }

    anchors {
        top: true
        bottom: true
        left: true
        right: true
    }
    exclusionMode: ExclusionMode.Ignore
    exclusiveZone: 0
    color: "transparent"
    visible: active

    // --- Widgets and the file they are kept in ----------------------------------

    readonly property string statePath:
        (Quickshell.env("XDG_CONFIG_HOME") || (Quickshell.env("HOME") + "/.config"))
        + "/darwinism/dashboard.json"

    readonly property var kinds: [
        { type: "calculator", name: "Calculator" },
        { type: "calendar", name: "Calendar" },
        { type: "contacts", name: "Contacts" },
        { type: "dictionary", name: "Dictionary" },
        { type: "espn", name: "ESPN" },
        { type: "flights", name: "Flight Tracker" },
        { type: "movies", name: "Movies" },
        { type: "ski", name: "Ski Report" },
        { type: "stickies", name: "Stickies" },
        { type: "stocks", name: "Stocks" },
        { type: "tiles", name: "Tile Game" },
        { type: "translation", name: "Translation" },
        { type: "units", name: "Unit Converter" },
        { type: "weather", name: "Weather" },
        { type: "webclip", name: "Web Clip" },
        { type: "clock", name: "World Clock" }
    ].concat(looks === null ? [{ type: "monitor", name: "System" }] : [])
    readonly property var pickable: kinds.map(kind => ({
        type: kind.type, name: kind.name,
        icon: "file://" + settings.theme_directory + "/images/dashboard/icons/" + kind.type + ".png"
    }))

    // [{ id, type, x, y, config }]; the last one lies on top.
    property var widgets: []
    property int nextId: 1
    property var widgetIds: []
    onWidgetsChanged: {
        const ids = widgets.map(entry => entry.id).sort((one, other) => one - other)
        if (ids.join() !== widgetIds.join()) {
            widgetIds = ids
        }
    }
    // No file yet: the first widgets wait for the screen's size.
    property bool wantsFirstWidgets: false
    onWantsFirstWidgetsChanged: placeFirstWidgets()
    // The window itself has its size only once it is shown.
    readonly property real screenWidth: screen?.width ?? 0
    readonly property real screenHeight: screen?.height ?? 0
    onScreenWidthChanged: placeFirstWidgets()
    onScreenHeightChanged: placeFirstWidgets()

    function placeFirstWidgets() {
        if (!wantsFirstWidgets || screenWidth <= 0 || screenHeight <= 0) {
            return
        }
        const x = Math.trunc(screenWidth / 2 - 375)
        const y = Math.trunc(screenHeight / 2 - 216.5)
        widgets = [
            { id: 1, type: "calculator", x: x, y: y + 65, config: {} },
            { id: 2, type: "weather", x: x + 235, y: y + 14, config: {} },
            { id: 3, type: "calendar", x: x + 210, y: y + 228, config: {} },
            { id: 4, type: "clock", x: x + 579, y: y + 93, config: {} }
        ]
        nextId = 5
        wantsFirstWidgets = false
        saveWidgets()
    }

    function saveWidgets() {
        widgetsFile.setText(JSON.stringify({ nextId: nextId, widgets: widgets }, null, 2))
    }

    function widget(id) {
        return widgets.find(entry => entry.id === id) ?? null
    }

    // Its place is the screen's middle, known once it is loaded.
    function addWidget(type) {
        landing = nextId
        widgets = widgets.concat([{ id: nextId++, type: type, x: null, y: null, config: {} }])
        picking = false
        removeMode = false
    }

    // --- The water around a widget that lands ---

    // The one being added, until it has its place.
    property int landing: -1
    // The widget the water runs around, 0 to 1 the time it takes.
    property var wet: null
    property real rippled: 0
    readonly property var ripple: looks?.ripple ?? null
    NumberAnimation {
        id: rippling
        target: dashboard
        property: "rippled"
        from: 0
        to: 1
        onFinished: dashboard.wet = null
    }
    function drop(host) {
        landing = -1
        if (ripple === null) {
            return
        }
        rippling.stop()
        wet = host
        rippling.duration = (ripple.duration_ms ?? 3000) * (slowly ? 5 : 1)
        rippling.start()
    }
    property bool slowly: false
    onActiveChanged: {
        picking = false
        removeMode = false
        if (!active) {
            rippling.stop()
            wet = null
        }
    }

    // The widget on its way into its close box, and how far it is, 0 to 1.
    property var leaving: null
    property int leavingId: -1
    property real gone: 0
    NumberAnimation {
        id: suckedIn
        target: dashboard
        property: "gone"
        from: 0
        to: 1
        onFinished: dashboard.endLeaving()
    }
    function endLeaving() {
        if (leaving !== null) {
            leaving = null
            removeWidget(leavingId)
        }
    }
    // With [dashboard] remove_ms it is sucked into its close box, otherwise it goes at once.
    function suckIn(host, slowly) {
        endLeaving()
        const length = looks?.remove_ms ?? 0
        if (length <= 0) {
            removeWidget(host.modelData)
            return
        }
        leavingId = host.modelData
        gone = 0
        leaving = host
        suckedIn.duration = slowly ? 10 * length : length
        suckedIn.restart()
    }

    function removeWidget(id) {
        widgets = widgets.filter(entry => entry.id !== id)
        if (widgets.length === 0) {
            removeMode = false
        }
        saveWidgets()
    }

    function changeWidget(id, change) {
        widgets = widgets.map(entry => entry.id === id ? Object.assign({}, entry, change) : entry)
        saveWidgets()
    }

    function raise(id) {
        if (widgets.length > 0 && widgets[widgets.length - 1].id !== id && widget(id) !== null) {
            widgets = widgets.filter(entry => entry.id !== id).concat([widget(id)])
            saveWidgets()
        }
    }

    FileView {
        id: widgetsFile
        path: dashboard.statePath
        printErrors: false
        onLoaded: {
            try {
                const parsed = JSON.parse(text())
                if (Array.isArray(parsed.widgets)) {
                    dashboard.widgets = parsed.widgets
                    dashboard.nextId = parsed.nextId ?? (parsed.widgets.length + 1)
                    return
                }
            } catch (e) {
                console.warn("Dashboard: cannot read " + path + ": " + e)
            }
            dashboard.wantsFirstWidgets = true
        }
        onLoadFailed: dashboard.wantsFirstWidgets = true
    }

    onPickingChanged: {
        if (picking) {
            removeMode = false
            page.takeKeys()
        } else {
            keys.forceActiveFocus()
        }
    }

    // Alt held over a widget shows that one's close box.
    property bool altHeld: false

    // A part of the leaving widget on its way into the middle of the close box.
    component SuckedIn: ShaderEffect {
        id: suckedPart
        property Item part: null
        readonly property var host: dashboard.leaving
        readonly property real margin: part === host?.closeBox ? 0 : 16
        function eased(share) {
            return 0.5 - 0.5 * Math.cos(Math.PI * share)
        }
        readonly property size size: Qt.size(width, height)
        // Two points wide.
        readonly property vector4d hole: {
            const box = host?.closeBox
            const middleX = (box ? box.x + box.width / 2 : 0) - (part?.x ?? 0) + margin
            const middleY = (box ? box.y + box.height / 2 : 0) - (part?.y ?? 0) + margin
            return Qt.vector4d(middleX - 1, middleY - 1, middleX + 1, middleY + 1)
        }
        // At the end as far as the farthest corner has to go.
        readonly property real travel: eased(eased(dashboard.gone)) * Math.hypot(
            Math.max(Math.abs(hole.x), Math.abs(width - hole.z)),
            Math.max(Math.abs(hole.y), Math.abs(height - hole.w)))
        readonly property ShaderEffectSource source: ShaderEffectSource {
            sourceItem: suckedPart.part
            sourceRect: Qt.rect(-suckedPart.margin, -suckedPart.margin, suckedPart.width, suckedPart.height)
            hideSource: suckedPart.part !== null
        }
        visible: part !== null
        z: host?.z ?? 0
        x: (host?.x ?? 0) + (part?.x ?? 0) - margin
        y: (host?.y ?? 0) + (part?.y ?? 0) - margin
        width: (part?.width ?? 0) + 2 * margin
        height: (part?.height ?? 0) + 2 * margin
        opacity: 1 - eased(dashboard.gone)
        mesh: GridMesh { resolution: Qt.size(20, 20) }
        vertexShader: "shaders/suck-in.vert.qsb"
        fragmentShader: "shaders/suck-in.frag.qsb"
    }

    // All that is on it, for its picture.
    Item {
        id: contents
        anchors.fill: parent

        // --- Backdrop ---------------------------------------------------------------

        // What the water bends: the backdrop and the widgets.
        Item {
            id: pond
            anchors.fill: parent
            layer.enabled: dashboard.wet !== null
            layer.effect: ShaderEffect {
                // The widget as it bobs, without its shadow.
                readonly property var shape: {
                    const host = dashboard.wet
                    if (host === null) {
                        return Qt.vector4d(0, 0, 0, 0)
                    }
                    const wide = (host.width / 2 - 8) * host.scale
                    const tall = (host.height / 2 - 8) * host.scale
                    const x = host.x + host.width / 2
                    const y = host.y + host.height / 2
                    return Qt.vector4d(x - wide, y - tall, x + wide, y + tall)
                }
                readonly property size size: Qt.size(width, height)
                readonly property real corner: 8
                readonly property real phase: dashboard.rippled * (dashboard.ripple?.travel ?? 450)
                readonly property real reach: dashboard.ripple?.reach ?? 175
                readonly property real strength: dashboard.ripple?.strength ?? 14
                fragmentShader: "shaders/ripple.frag.qsb"
            }

            Loader {
                anchors.fill: parent
                active: dashboard.active
                sourceComponent: dashboard.looks !== null ? ownBackdrop : blurredDesktop
            }

            // The empty Dashboard: ends removing, takes the keyboard from a widget.
            MouseArea {
                anchors.fill: parent
                onPressed: {
                    dashboard.removeMode = false
                    keys.forceActiveFocus()
                }
            }
        }
        Component {
            id: ownBackdrop
            DashboardBackdrop {
                looks: dashboard.looks
                themeDirectory: dashboard.settings.theme_directory
            }
        }
        Component {
            id: blurredDesktop
            Item {
                clip: true
                Fill {
                    anchors.fill: parent
                    anchors.margins: -96
                    fill: dashboard.desktopFill
                    themeDirectory: dashboard.settings.theme_directory
                    layer.enabled: true
                    layer.effect: MultiEffect {
                        readonly property real baseOffset: dashboard.settings.theme.blur?.offset ?? 1.7
                        readonly property real chosenOffset: dashboard.choices?.value("blur", "offset") ?? baseOffset
                        readonly property real blurScale: baseOffset > 0 ? chosenOffset / baseOffset : 1.0
                        blurEnabled: true
                        blurMax: 64
                        blur: Math.min(1, 0.55 * blurScale)
                        autoPaddingEnabled: false
                    }
                }
                Rectangle {
                    anchors.fill: parent
                    color: ThemeValues.color(dashboard.isDark ? "#00000059" : "#0000002e")
                }
            }
        }

        Item {
            id: keys
            focus: true
            Keys.onEscapePressed: dashboard.removeMode ? dashboard.removeMode = false : dashboard.toggle()
        }

        // --- Widgets ----------------------------------------------------------------

        Item {
            id: widgetLayer
            parent: pond
            anchors.fill: parent
            // Without a backdrop of its own the picker lies on the desktop's.
            opacity: 1 - page.opacity
            visible: opacity > 0

            Repeater {
                // The numbers only, so that a change to one keeps the others' state.
                model: ScriptModel {
                    values: dashboard.widgetIds
                }

                Item {
                    id: host
                    required property var modelData
                    readonly property var entry: dashboard.widget(modelData)
                    readonly property var item: loader.item
                    z: dashboard.widgets.findIndex(entry => entry.id === modelData)
                    width: item?.width ?? 0
                    height: item?.height ?? 0
                    // One that lands bobs on its own water.
                    readonly property var bob: dashboard.wet === host ? dashboard.ripple?.bob ?? null : null
                    scale: bob === null ? 1
                        : 1 + bob[0] * Math.exp(-bob[1] * dashboard.rippled) * Math.sin(-bob[2] * dashboard.rippled)

                    function takePlace() {
                        if (dragger.active || entry === null || item === null) {
                            return
                        }
                        if (entry.x === null || entry.y === null) {
                            dashboard.changeWidget(modelData, {
                                x: Math.round((dashboard.screenWidth - width) / 2),
                                y: Math.round((dashboard.screenHeight - height) / 2)
                            })
                            return
                        }
                        x = entry.x
                        y = entry.y
                        if (dashboard.landing === modelData) {
                            dashboard.drop(host)
                        }
                    }
                    onEntryChanged: takePlace()

                    HoverHandler {
                        id: hover
                    }
                    DragHandler {
                        id: dragger
                        target: host
                        onActiveChanged: {
                            if (!active) {
                                // At least a corner to take it by stays on the screen.
                                dashboard.changeWidget(host.modelData, {
                                    x: Math.round(Math.max(40 - host.width, Math.min(dashboard.width - 40, host.x))),
                                    y: Math.round(Math.max(40 - host.height, Math.min(dashboard.height - 40, host.y)))
                                })
                            }
                        }
                    }

                    Loader {
                        id: loader
                        source: ({
                            clock: "DashboardClock.qml",
                            weather: "DashboardWeather.qml",
                            calendar: "DashboardCalendar.qml",
                            calculator: "DashboardCalculator.qml",
                            stickies: "DashboardStickies.qml",
                            contacts: "DashboardContacts.qml",
                            dictionary: "DashboardDictionary.qml",
                            espn: "DashboardScores.qml",
                            flights: "DashboardFlights.qml",
                            movies: "DashboardMovies.qml",
                            ski: "DashboardSki.qml",
                            stocks: "DashboardStocks.qml",
                            tiles: "DashboardTiles.qml",
                            translation: "DashboardTranslation.qml",
                            units: "DashboardUnits.qml",
                            webclip: "DashboardWebClip.qml",
                            monitor: "DashboardMonitor.qml"
                        })[host.entry?.type] ?? ""
                        onLoaded: {
                            item.widgetConfig = Qt.binding(() => host.entry?.config ?? ({}))
                            item.themeDir = Qt.binding(() => dashboard.settings.theme_directory)
                            item.fontFamily = Qt.binding(() => dashboard.widgetFont.family ?? "")
                            if (item.themeNoteFont !== undefined) {
                                item.themeNoteFont = Qt.binding(() => (dashboard.settings.theme.fonts ?? ({})).dashboard_note ?? ({}))
                            }
                            if (item.shown !== undefined) {
                                item.shown = Qt.binding(() => dashboard.active)
                            }
                            item.flipMs = Qt.binding(() => dashboard.looks?.flip_ms ?? 700)
                            item.hovered = Qt.binding(() => hover.hovered)
                            item.configChanged.connect(config => dashboard.changeWidget(host.modelData, { config: config }))
                            host.takePlace()
                        }
                    }

                    // Sees each press first and hands it on.
                    MouseArea {
                        anchors.fill: parent
                        onPressed: mouse => {
                            dashboard.raise(host.modelData)
                            host.item?.takeKeys?.()
                            mouse.accepted = false
                        }
                    }

                    readonly property alias closeBox: closeBox
                    readonly property alias widget: loader
                    Item {
                        id: closeBox
                        readonly property var inset: host.item?.closeInset ?? [0, 0]
                        visible: dashboard.removeMode || (hover.hovered && dashboard.altHeld)
                            || dashboard.leaving === host
                        x: inset[0] - 15
                        y: inset[1] - 15
                        width: 30
                        height: 30

                        Image {
                            id: closePicture
                            anchors.fill: parent
                            source: "file://" + dashboard.settings.theme_directory + "/images/dashboard/"
                                + (closePress.pressed ? "closebox_pressed.png" : "closebox.png")
                        }
                        Rectangle {
                            visible: closePicture.status !== Image.Ready
                            anchors.centerIn: parent
                            width: 22
                            height: 22
                            radius: 11
                            color: "#1a1a1d"
                            border.color: ThemeValues.color("#ffffffcc")
                            border.width: 2
                            Text {
                                anchors.centerIn: parent
                                text: "×"
                                color: "#ffffff"
                                font.pixelSize: 14
                                font.bold: true
                            }
                        }
                        MouseArea {
                            id: closePress
                            anchors.fill: parent
                            onClicked: mouse => dashboard.suckIn(host, (mouse.modifiers & Qt.ShiftModifier) !== 0)
                        }
                    }
                }
            }

            // The widget and its close box, each by its own farthest corner.
            SuckedIn {
                part: dashboard.leaving?.widget ?? null
            }
            SuckedIn {
                part: dashboard.leaving?.closeBox ?? null
            }
        }

        // --- The page of widgets to choose from ---------------------------------------

        Loader {
            anchors.fill: parent
            active: dashboard.active && dashboard.looks !== null
            opacity: page.opacity
            visible: opacity > 0
            sourceComponent: DashboardBackdrop {
                looks: Object.assign({}, dashboard.looks,
                    { background: dashboard.looks.picker_background ?? dashboard.looks.background })
                themeDirectory: dashboard.settings.theme_directory
                readonly property real blurred: dashboard.looks.picker_blur ?? 0
                layer.enabled: blurred > 0
                layer.effect: MultiEffect {
                    blurEnabled: true
                    blurMax: 8
                    blur: Math.min(1, 4 * (dashboard.looks.picker_blur ?? 0) / blurMax)
                    autoPaddingEnabled: false
                }
            }
        }
        DashboardPicker {
            id: page
            anchors.fill: parent
            settings: dashboard.settings
            widgets: dashboard.pickable
            opacity: dashboard.picking ? 1 : 0
            visible: opacity > 0
            enabled: dashboard.picking
            Behavior on opacity {
                NumberAnimation { duration: 300 }
            }
            moreAddress: dashboard.settings.config.desktops?.more_widgets ?? ""
            onChosen: (type, slowly) => {
                dashboard.slowly = slowly
                dashboard.addWidget(type)
            }
            onDismissed: dashboard.picking = false
        }
        HeldKeys {
            id: heldKeys
            onTold: modifiers => dashboard.altHeld = (modifiers & Qt.AltModifier) !== 0
        }
        Timer {
            running: dashboard.active && dashboard.widgets.length > 0
            interval: 120
            repeat: true
            onTriggered: heldKeys.tell()
        }

        // --- Plus, minus and the way out ----------------------------------------------

        DashboardRoundButton {
            x: 28 - width / 2
            y: parent.height - 27 - height / 2
            plus: true
            sunk: dashboard.picking
            onClicked: dashboard.picking = !dashboard.picking
        }
        DashboardRoundButton {
            x: 73 - width / 2
            y: parent.height - 27 - height / 2
            sunk: dashboard.removeMode
            // Among the widgets to choose from it removes added ones; there are none.
            onClicked: {
                if (!dashboard.picking) {
                    dashboard.removeMode = !dashboard.removeMode
                }
            }
        }

        Item {
            visible: !dashboard.picking
            x: parent.width - 28 - width / 2
            y: parent.height - 28 - height / 2
            width: 36
            height: 36

            Image {
                id: exitPicture
                anchors.centerIn: parent
                source: dashboard.looks?.exit_arrow
                        ? "file://" + dashboard.settings.theme_directory + "/" + dashboard.looks.exit_arrow : ""
                opacity: exitPress.pressed ? 0.6 : 1
            }
            Rectangle {
                visible: exitPicture.status !== Image.Ready
                anchors.fill: parent
                anchors.margins: 1
                radius: width / 2
                color: ThemeValues.color("#00000080")
                border.color: ThemeValues.color("#ffffffcc")
                border.width: 2.5
                Text {
                    anchors.centerIn: parent
                    text: "›"
                    color: "#ffffff"
                    font.pixelSize: 22
                }
            }
            MouseArea {
                id: exitPress
                anchors.fill: parent
                onClicked: dashboard.toggle()
            }
        }
    }
}
