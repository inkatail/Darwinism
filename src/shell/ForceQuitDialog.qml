// The "Force Quit Applications" window opened from the Apple menu
// (action = "force_quit", shortcut Alt+Super+Esc). It stays above the other
// windows, which go on working: only its own shape takes the pointer. Looks:
// the theme's [window] frame, [dialog] controls and [dialog.force_quit];
// words and the programs started again: the config's [force_quit].

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Effects
import Quickshell
import Quickshell.Wayland
import Shell.Native
import "ApplicationEntry.js" as ApplicationEntry
import "ApplicationName.js" as ApplicationName
import "PanelWindows.js" as PanelWindows
import "ThemeValues.js" as ThemeValues

PanelWindow {
    id: overlay

    required property var settings
    required property var choices

    IconSource {
        id: themeIcons
        choices: overlay.choices
    }

    RunningApps {
        id: runningApps
    }

    // Asked only while the window shows.
    ProgramRules {
        id: programRules
        watching: overlay.open
    }

    property bool open: false
    // The chosen programs' app IDs, and the one the keyboard moves from.
    property var chosen: []
    property string lastChosen: ""
    // The programs the window is asking about before they are force quit:
    // null while no question is shown.
    property var confirming: null

    readonly property var theme: settings.theme
    readonly property var looks: theme.dialog ?? ({})
    readonly property var layout: Object.assign({
        // x, y, width, height below the title bar; the last two at the
        // window's first size, growing with it.
        size: [346, 268],
        prompt: [22, 12, 302, 35],
        list: [20, 53, 306, 154],
        note: [22, 227, 198, 28],
        button: [221, 223, 111, 32],
        row_height: 22,
        sheet: [422, 124],
        sheet_icon: [24, 15, 64, 64],
        sheet_title: [103, 15, 296, 37],
        sheet_text: [103, 60, 296, 14],
        sheet_cancel: [187, 80, 102, 32],
        sheet_button: [289, 80, 115, 32],
        sheet_ms: 195,
        sheet_spread_ms: 0,
        list_border_color: "#bebebe",
        list_border_top_color: "#8e8e8e",
        hung_color: "#9b0000",
        hung_note_color: "#999999"
    }, looks.force_quit ?? ({}))
    readonly property var frame: theme.window
    readonly property string themeDirectory: settings.theme_directory
    readonly property real panelHeight: theme.panel?.height ?? 0
    readonly property real titleBarHeight: frame.titlebar.height
    readonly property var config: settings.config.force_quit ?? ({})
    readonly property var words: config.words ?? ({})
    // Programs the desktop needs, app ID to command: listed last and started
    // again after they were ended.
    readonly property var restarted: config.restarted ?? ({})
    // The list takes the colours of the theme's text views.
    readonly property var controls: theme.controls ?? ({})
    readonly property color listBackground: ThemeValues.color(controls.base_color ?? "#ffffff")
    readonly property color listText: ThemeValues.color(controls.text_color ?? looks.text_color ?? "#000000")
    readonly property color listSelection: ThemeValues.color(controls.highlight_color ?? "#3875d7")
    readonly property color listSelectionText: ThemeValues.color(controls.highlight_text_color ?? "#ffffff")
    readonly property color textColor: ThemeValues.color(looks.text_color ?? "#000000")
    readonly property bool active: box.Window.active

    function described(appId, title, pids) {
        const entry = appId !== "" ? ApplicationEntry.of(DesktopEntries, appId) : null
        const name = ApplicationName.of(entry, overlay.choices, appId) ?? (appId !== "" ? appId : title)
        return {
            id: appId !== "" ? appId : "pid:" + pids[0],
            appId: appId,
            name: name,
            icon: entry !== null ? themeIcons.forEntry(entry) : themeIcons.path(appId, "application-x-executable"),
            pids: pids,
            restarted: restarted[appId] !== undefined
        }
    }

    // Panels of faceless processes ([window] panel_app_ids) are not
    // applications, as on OS X, so the list leaves them out.
    readonly property var listedApps: {
        const apps = runningApps.apps
            .filter(app => !PanelWindows.isPanel(settings.config, app.appId) && restarted[app.appId] === undefined)
            .map(app => described(app.appId, app.title, app.pids))
        for (const appId of Object.keys(restarted)) {
            // Such a program runs without a window as well.
            const pids = runningApps.apps.find(app => app.appId === appId)?.pids
                ?? runningApps.processes(restarted[appId][0] ?? "")
            if (pids.length > 0) {
                apps.push(described(appId, "", pids))
            }
        }
        return apps.sort((a, b) => a.restarted !== b.restarted ? (a.restarted ? 1 : -1)
                                                               : a.name.localeCompare(b.name))
    }
    readonly property var chosenApps: listedApps.filter(app => chosen.includes(app.id))
    readonly property string buttonText: chosenApps.length === 1 && chosenApps[0].restarted
        ? (words.restart ?? "Relaunch") : (words.force_quit ?? "Force Quit")

    function choose(id) {
        chosen = id === "" ? [] : [id]
        if (id !== "") {
            wanted = ""
        }
        lastChosen = id
        appView.positionViewAtIndex(Math.max(0, listedApps.findIndex(app => app.id === id)), ListView.Contain)
    }

    function showDialog() {
        const front = ToplevelManager.activeToplevel?.appId ?? ""
        runningApps.refresh()
        if (!open) {
            confirming = null
            box.place()
            open = true
        }
        takesKeyboard = true
        wanted = front
        choose("")
        chooseWanted()
        box.forceActiveFocus()
    }

    // The program in front is chosen first, once the list has it.
    property string wanted: ""
    onListedAppsChanged: chooseWanted()
    function chooseWanted() {
        if (wanted !== "" && listedApps.some(app => app.id === wanted)) {
            choose(wanted)
        }
    }

    function dismiss() {
        confirming = null
        open = false
    }

    // Asks first: a force quit loses unsaved work, so neither Return nor the
    // button may do it straight away.
    function askAboutChosen() {
        if (confirming === null && chosenApps.length > 0) {
            confirming = chosenApps
        }
    }

    function confirmForceQuit() {
        const ended = confirming ?? []
        confirming = null
        for (const app of ended) {
            runningApps.forceQuit(app.pids)
            if (app.restarted) {
                restart.commands = restart.commands.concat([restarted[app.appId]])
                restart.restart()
            }
        }
        choose("")
    }

    // Started again once the old one is gone.
    Timer {
        id: restart
        property var commands: []
        interval: 500
        onTriggered: {
            for (const command of commands) {
                Quickshell.execDetached(command)
            }
            commands = []
            runningApps.refresh()
        }
    }

    // A double click on a program brings it to the front.
    function bringToFront(app) {
        for (const window of ToplevelManager.toplevels.values) {
            if (window.appId === app.appId) {
                window.activate()
            }
        }
    }

    readonly property int toplevelCount: ToplevelManager.toplevels.values.length
    onToplevelCountChanged: {
        if (open) {
            runningApps.refresh()
        }
    }

    visible: open && keepShown.canShow
    KeepShown {
        id: keepShown
        target: overlay
    }

    anchors {
        left: true
        right: true
        top: true
        bottom: true
    }
    exclusionMode: ExclusionMode.Ignore
    mask: Region {
        item: box
        Region {
            item: sheetPlace
        }
    }
    // The keyboard is taken as the window opens, and then given to whatever
    // is clicked, as with any window.
    property bool takesKeyboard: false
    Timer {
        running: overlay.takesKeyboard && overlay.active
        interval: 50
        onTriggered: overlay.takesKeyboard = false
    }
    WlrLayershell.layer: WlrLayer.Top
    WlrLayershell.keyboardFocus: takesKeyboard ? WlrKeyboardFocus.Exclusive : WlrKeyboardFocus.OnDemand
    color: "transparent"

    component Words: Text {
        property var place: [0, 0, 0, 0]
        x: place[0]
        y: place[1]
        width: place[2]
        wrapMode: Text.WordWrap
        color: overlay.textColor
        renderType: Text.NativeRendering
        font.hintingPreference: Font.PreferNoHinting
    }

    // One of the title bar's buttons.
    component TitleButton: Item {
        id: titleButton
        property string what: ""
        property bool usable: true
        signal clicked()
        readonly property var size: overlay.frame.buttons?.size ?? [16, 16]
        width: size[0]
        height: size[1]
        Fill {
            anchors.fill: parent
            themeDirectory: overlay.themeDirectory
            readonly property var pictures: overlay.frame.buttons?.[titleButton.what] ?? ({})
            fill: (!titleButton.usable ? pictures.disabled ?? pictures.inactive
                 : press.pressed && press.containsMouse ? pictures.pressed
                 : buttonsHover.hovered ? pictures.hover
                 : overlay.active ? pictures.normal : pictures.inactive) ?? pictures.normal ?? ({})
        }
        MouseArea {
            id: press
            anchors.fill: parent
            enabled: titleButton.usable
            onClicked: titleButton.clicked()
        }
    }

    Item {
        id: box

        property var normal: null
        function place() {
            width = overlay.layout.size[0]
            height = overlay.titleBarHeight + overlay.layout.size[1]
            x = Math.floor((overlay.width - width) / 2)
            y = Math.round(overlay.panelHeight
                           + (overlay.height - overlay.panelHeight - height) * (overlay.looks.top_share ?? 0.35))
            normal = null
        }
        // The title bar's zoom button: as large as the screen allows, and back.
        function zoom() {
            if (normal !== null) {
                x = normal.x; y = normal.y; width = normal.width; height = normal.height
                normal = null
                return
            }
            normal = Qt.rect(x, y, width, height)
            x = 0; y = overlay.panelHeight; width = overlay.width; height = overlay.height - overlay.panelHeight
        }
        // The screen's size is known only once the window is up.
        property bool placed: false
        Connections {
            target: overlay
            function onWidthChanged() {
                if (!box.placed && overlay.width > 0) {
                    box.placed = true
                    box.place()
                }
            }
        }

        readonly property real moreWidth: width - overlay.layout.size[0]
        readonly property real moreHeight: height - overlay.titleBarHeight - overlay.layout.size[1]

        property string typed: ""
        Timer {
            id: typing
            interval: 1000
            onTriggered: box.typed = ""
        }

        focus: overlay.open
        Keys.onPressed: event => {
            const asking = overlay.confirming !== null
            event.accepted = true
            if (event.key === Qt.Key_Escape) {
                asking ? overlay.confirming = null : overlay.dismiss()
            } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                asking ? overlay.confirmForceQuit() : overlay.askAboutChosen()
            } else if (asking) {
                // The Cancel button has the focus.
                if (event.key === Qt.Key_Space) {
                    overlay.confirming = null
                }
            } else if (event.key === Qt.Key_W && event.modifiers & Qt.MetaModifier) {
                overlay.dismiss()
            } else if (event.key === Qt.Key_Up || event.key === Qt.Key_Down) {
                const last = overlay.listedApps.length - 1
                const now = overlay.listedApps.findIndex(app => app.id === overlay.lastChosen)
                const next = event.key === Qt.Key_Down ? Math.min(last, now + 1) : now < 0 ? last : Math.max(0, now - 1)
                if (last >= 0) {
                    overlay.choose(overlay.listedApps[next].id)
                }
            } else if (event.text.length === 1 && event.text >= " " && !(event.modifiers & (Qt.MetaModifier | Qt.ControlModifier))) {
                typed += event.text.toLowerCase()
                typing.restart()
                const found = overlay.listedApps.find(app => app.name.toLowerCase().startsWith(typed))
                if (found !== undefined) {
                    overlay.choose(found.id)
                }
            } else {
                event.accepted = false
            }
        }

        RectangularShadow {
            readonly property var looks: overlay.frame.shadow ?? ({})
            readonly property var place: (overlay.active ? undefined : looks.offset_inactive) ?? looks.offset ?? [0, 0]
            visible: overlay.frame.shadow !== undefined
            anchors.fill: parent
            radius: overlay.frame.frame.corner_radius ?? 0
            color: ThemeValues.color((overlay.active ? undefined : looks.color_inactive) ?? looks.color)
            blur: (overlay.active ? undefined : looks.blur_radius_inactive) ?? looks.blur_radius ?? 0
            offset: Qt.vector2d(place[0], place[1])
        }

        // Rounded hairline rim following the window frame's corner radius.
        readonly property var rim: (overlay.active ? undefined : overlay.frame.frame.rim_inactive)
                                   ?? overlay.frame.frame.rim ?? []
        Rectangle {
            visible: box.rim.length === 3
            anchors.fill: parent
            anchors.margins: -1
            radius: (overlay.frame.frame.corner_radius ?? 0) + 1
            color: "transparent"
            border.width: 1
            border.color: ThemeValues.color(box.rim[0])
        }

        Item {
            id: inside
            anchors.fill: parent
            layer.enabled: true
            layer.effect: MultiEffect {
                maskEnabled: true
                maskSource: cornerShape
            }

            Fill {
                anchors.fill: parent
                fill: ThemeValues.asFill(overlay.looks.background, "#f0f0f0")
                themeDirectory: overlay.themeDirectory
            }
            // Nothing under the window is clicked.
            MouseArea {
                anchors.fill: parent
            }

            Item {
                id: titleBar
                readonly property var bar: overlay.frame.titlebar
                width: parent.width
                height: overlay.titleBarHeight

                Fill {
                    anchors.fill: parent
                    fill: (overlay.active ? undefined : titleBar.bar.background_inactive) ?? titleBar.bar.background
                    themeDirectory: overlay.themeDirectory
                }
                Column {
                    Repeater {
                        model: (overlay.active ? undefined : titleBar.bar.highlight_inactive) ?? titleBar.bar.highlight ?? []
                        Rectangle {
                            required property string modelData
                            width: inside.width
                            height: 1
                            color: ThemeValues.color(modelData)
                        }
                    }
                }
                Column {
                    anchors.bottom: parent.bottom
                    Repeater {
                        model: (overlay.active ? undefined : titleBar.bar.separator_inactive) ?? titleBar.bar.separator ?? []
                        Rectangle {
                            required property string modelData
                            width: inside.width
                            height: 1
                            color: ThemeValues.color(modelData)
                        }
                    }
                }
                Words {
                    visible: titleBar.bar.title_emboss_color !== undefined
                    x: title.x
                    y: title.y + 1
                    width: implicitWidth
                    text: title.text
                    font: title.font
                    color: ThemeValues.color((overlay.active ? undefined : titleBar.bar.title_emboss_color_inactive)
                                             ?? titleBar.bar.title_emboss_color ?? "#00000000")
                }
                Words {
                    id: title
                    x: Math.round((parent.width - width) / 2)
                    y: Math.round((parent.height - height) / 2)
                    width: implicitWidth
                    text: overlay.words.title ?? "Force Quit Applications"
                    font.family: overlay.theme.fonts.window_title.family
                    font.pixelSize: overlay.theme.fonts.window_title.size
                    font.bold: overlay.theme.fonts.window_title.bold ?? false
                    color: ThemeValues.color((overlay.active ? undefined : titleBar.bar.title_color_inactive)
                                             ?? titleBar.bar.title_color ?? "#000000")
                }
                MouseArea {
                    anchors.fill: parent
                    property point from
                    onPressed: event => from = Qt.point(event.x, event.y)
                    onPositionChanged: event => {
                        // The bar stays below the menu bar and within reach.
                        box.x = Math.max(40 - box.width, Math.min(overlay.width - 40, box.x + event.x - from.x))
                        box.y = Math.max(overlay.panelHeight, Math.min(overlay.height - overlay.titleBarHeight, box.y + event.y - from.y))
                    }
                }
                Row {
                    x: overlay.frame.buttons?.edge_inset ?? 6
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: overlay.frame.buttons?.spacing ?? 4
                    HoverHandler {
                        id: buttonsHover
                    }
                    TitleButton {
                        what: "close"
                        usable: overlay.confirming === null
                        onClicked: overlay.dismiss()
                    }
                    TitleButton {
                        what: "minimize"
                        usable: false
                    }
                    TitleButton {
                        what: "maximize"
                        onClicked: box.zoom()
                    }
                }
            }

            Item {
                id: content
                y: overlay.titleBarHeight
                width: parent.width
                height: parent.height - y

                Words {
                    place: overlay.layout.prompt
                    text: overlay.chosenApps.length === 1 && overlay.chosenApps[0].restarted
                        ? (overlay.words.prompt_restart ?? "If an application doesn’t respond for a while, select its name and click Relaunch.")
                        : (overlay.words.prompt ?? "If an application doesn’t respond for a while, select its name and click Force Quit.")
                    font.family: overlay.theme.fonts.interface.family
                    font.pixelSize: overlay.theme.fonts.interface.size
                    lineHeightMode: Text.FixedHeight
                    lineHeight: overlay.looks.title_line_height ?? 17
                }

                Rectangle {
                    id: listWell
                    x: overlay.layout.list[0]
                    y: overlay.layout.list[1]
                    width: overlay.layout.list[2] + box.moreWidth
                    height: overlay.layout.list[3] + box.moreHeight
                    color: overlay.listBackground
                    border.width: 1
                    border.color: ThemeValues.color(overlay.layout.list_border_color)

                    Rectangle {
                        width: parent.width
                        height: 1
                        color: ThemeValues.color(overlay.layout.list_border_top_color)
                    }

                    ListView {
                        id: appView
                        anchors.fill: parent
                        anchors.margins: 1
                        clip: true
                        boundsBehavior: Flickable.StopAtBounds
                        model: overlay.listedApps

                        delegate: Item {
                            id: appRow
                            required property var modelData
                            readonly property bool chosen: overlay.chosen.includes(modelData.id)
                            readonly property bool hung: programRules.hung.includes(modelData.appId)
                            width: appView.width
                            height: overlay.layout.row_height

                            Rectangle {
                                width: parent.width
                                height: parent.height - 1
                                visible: appRow.chosen
                                color: overlay.active ? overlay.listSelection
                                                      : ThemeValues.color(overlay.controls.text_highlight_inactive_color ?? "#d4d4d4")
                            }
                            Image {
                                x: 4
                                y: 2
                                width: 16
                                height: 16
                                sourceSize: Qt.size(Math.ceil(width * Screen.devicePixelRatio),
                                                    Math.ceil(height * Screen.devicePixelRatio))
                                source: appRow.modelData.icon
                            }
                            Row {
                                x: 25
                                y: Math.round((20 - height) / 2)
                                Words {
                                    width: Math.min(implicitWidth, appRow.width - 30)
                                    wrapMode: Text.NoWrap
                                    elide: Text.ElideRight
                                    text: appRow.modelData.name
                                    color: appRow.chosen && overlay.active ? overlay.listSelectionText
                                         : appRow.hung ? ThemeValues.color(overlay.layout.hung_color) : overlay.listText
                                    font.family: overlay.theme.fonts.interface.family
                                    font.pixelSize: overlay.theme.fonts.interface.size
                                }
                                Words {
                                    visible: appRow.hung
                                    width: implicitWidth
                                    wrapMode: Text.NoWrap
                                    text: overlay.words.not_responding ?? " (not responding)"
                                    color: appRow.chosen && overlay.active ? overlay.listSelectionText
                                                                           : ThemeValues.color(overlay.layout.hung_note_color)
                                    font.family: overlay.theme.fonts.interface.family
                                    font.pixelSize: overlay.theme.fonts.interface.size
                                }
                            }
                            MouseArea {
                                anchors.fill: parent
                                onPressed: event => {
                                    const id = appRow.modelData.id
                                    const order = overlay.listedApps.map(app => app.id)
                                    const from = order.indexOf(overlay.lastChosen)
                                    const to = order.indexOf(id)
                                    if (event.modifiers & Qt.ShiftModifier && from >= 0) {
                                        overlay.chosen = order.slice(Math.min(from, to), Math.max(from, to) + 1)
                                    } else if (event.modifiers & Qt.MetaModifier) {
                                        overlay.chosen = overlay.chosen.includes(id)
                                            ? overlay.chosen.filter(one => one !== id) : overlay.chosen.concat([id])
                                        overlay.lastChosen = id
                                    } else {
                                        overlay.choose(id)
                                    }
                                }
                                onDoubleClicked: overlay.bringToFront(appRow.modelData)
                            }
                        }
                        // A click below the last program chooses none.
                        MouseArea {
                            z: -1
                            width: appView.width
                            height: appView.height
                            onPressed: overlay.choose("")
                        }
                    }
                }

                Words {
                    place: overlay.layout.note
                    y: place[1] + box.moreHeight
                    text: overlay.words.note ?? "You can open this window by pressing Command-Option-Escape."
                    font.family: overlay.theme.fonts.dialog_text.family
                    font.pixelSize: overlay.layout.note_size ?? 10
                    lineHeightMode: Text.FixedHeight
                    lineHeight: overlay.layout.note_line_height ?? 13
                }

                PushButton {
                    id: quitButton
                    looks: overlay.looks
                    fonts: overlay.theme.fonts
                    themeDirectory: overlay.themeDirectory
                    // Its right end stays when its words change.
                    width: overlay.layout.button[2]
                    x: overlay.layout.button[0] + box.moreWidth
                    y: overlay.layout.button[1] + box.moreHeight
                    isDefault: enabled && overlay.active && overlay.confirming === null
                    enabled: overlay.chosenApps.length > 0
                    text: overlay.buttonText
                    onClicked: overlay.askAboutChosen()
                }
            }
        }

        // The lower right corner makes the window larger.
        MouseArea {
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            width: overlay.frame.frame.resize_corner ?? 12
            height: width
            cursorShape: Qt.SizeFDiagCursor
            property point from
            onPressed: event => from = Qt.point(event.x, event.y)
            onPositionChanged: event => {
                box.normal = null
                box.width = Math.max(overlay.layout.size[0], box.width + event.x - from.x)
                box.height = Math.max(overlay.titleBarHeight + overlay.layout.size[1], box.height + event.y - from.y)
            }
        }

        // The question asked before a force quit: a sheet from under the title bar.
        Item {
            id: sheetPlace
            clip: true
            // Room for the sheet's shadow at its sides and below.
            readonly property real room: Math.max((sheetLooks.shadow?.blur ?? 0) * 2 + (sheetLooks.shadow?.offset?.[1] ?? 0),
                Math.ceil(sheet.width / 2 * bulge / (eyeDistance - bulge)))
            readonly property var sheetLooks: overlay.looks.sheet ?? ({})
            // It bends on its way if the theme says so, and where the shaders were built.
            readonly property real bulge: bent.status === ShaderEffect.Error ? 0 : sheetLooks.bulge ?? 0
            readonly property real eyeDistance: sheetLooks.eye_distance ?? 500
            readonly property bool moving: progress > 0 && progress < 1
            readonly property bool bending: moving && bulge > 0
            // Down, then as wide as it is: a sheet wider than its window comes out of a slit of the window's width.
            readonly property real falls: overlay.layout.sheet_ms / Math.max(1, overlay.layout.sheet_ms + overlay.layout.sheet_spread_ms)
            property real progress: sheet.shown ? 1 : 0
            Behavior on progress {
                enabled: overlay.open
                NumberAnimation {
                    duration: overlay.layout.sheet_ms + overlay.layout.sheet_spread_ms
                    easing.type: Easing.InOutSine
                }
            }
            visible: progress > 0
            x: Math.round((box.width - sheet.width) / 2) - room
            y: overlay.titleBarHeight
            width: visible ? sheet.width + 2 * room : 0
            height: visible ? sheet.height + room : 0

            RectangularShadow {
                visible: sheetPlace.sheetLooks.shadow !== undefined && !sheetPlace.bending
                anchors.fill: sheet
                color: ThemeValues.color(sheetPlace.sheetLooks.shadow?.color ?? "#00000000")
                blur: sheetPlace.sheetLooks.shadow?.blur ?? 0
                offset: Qt.vector2d(sheetPlace.sheetLooks.shadow?.offset?.[0] ?? 0, sheetPlace.sheetLooks.shadow?.offset?.[1] ?? 0)
            }
            Item {
                id: sheet
                readonly property bool shown: overlay.confirming !== null
                // What it asks about, kept while it slides away.
                property var asked: []
                Connections {
                    target: overlay
                    function onConfirmingChanged() {
                        if (overlay.confirming !== null) {
                            sheet.asked = overlay.confirming
                        }
                    }
                }
                x: sheetPlace.room
                width: overlay.layout.sheet[0]
                height: overlay.layout.sheet[1]
                y: sheetPlace.bulge > 0 ? 0 : height * (sheetPlace.progress - 1)

                // What is behind it, blurred.
                ShaderEffectSource {
                    id: behind
                    anchors.fill: parent
                    visible: false
                    sourceItem: inside
                    sourceRect: Qt.rect(sheetPlace.x + sheet.x, sheetPlace.y + sheet.y, sheet.width, sheet.height)
                }
                MultiEffect {
                    anchors.fill: parent
                    source: behind
                    autoPaddingEnabled: false
                    blurEnabled: true
                    blurMax: 16
                    blur: Math.min(1, (sheetPlace.sheetLooks.background_blur ?? 0) / 16)
                }
                Fill {
                    anchors.fill: parent
                    fill: ThemeValues.asFill(sheetPlace.sheetLooks.background ?? overlay.looks.background, "#f0f0f0")
                    themeDirectory: overlay.themeDirectory
                }
                MouseArea {
                    anchors.fill: parent
                }

                // The sign of a warning, with the program's icon in its corner.
                Item {
                    readonly property var place: overlay.layout.sheet_icon
                    x: place[0]
                    y: place[1]
                    width: place[2]
                    height: place[3]
                    Image {
                        anchors.fill: parent
                        sourceSize: Qt.size(Math.ceil(width * Screen.devicePixelRatio), Math.ceil(height * Screen.devicePixelRatio))
                        source: themeIcons.path("dialog-warning", "")
                    }
                    Image {
                        x: parent.width / 2
                        y: parent.height / 2
                        width: parent.width / 2
                        height: parent.height / 2
                        sourceSize: Qt.size(Math.ceil(width * Screen.devicePixelRatio), Math.ceil(height * Screen.devicePixelRatio))
                        source: sheet.asked[0]?.icon ?? ""
                    }
                }
                Words {
                    place: overlay.layout.sheet_title
                    text: sheet.asked.length > 1
                        ? (overlay.words.confirm_several ?? "Do you want to force the %1 selected applications to quit?").arg(sheet.asked.length)
                        : (overlay.words.confirm ?? "Do you want to force %1 to quit?").arg(sheet.asked[0]?.name ?? "")
                    font.family: overlay.theme.fonts.dialog_title.family
                    font.pixelSize: overlay.theme.fonts.dialog_title.size
                    font.bold: true
                    lineHeightMode: Text.FixedHeight
                    lineHeight: overlay.looks.title_line_height ?? 17
                }
                Words {
                    place: overlay.layout.sheet_text
                    text: overlay.words.confirm_detail ?? "You will lose any unsaved changes."
                    font.family: overlay.theme.fonts.dialog_text.family
                    font.pixelSize: overlay.theme.fonts.dialog_text.size
                }
                // The keyboard's focus is on Cancel.
                Repeater {
                    model: overlay.theme.lock?.field?.focus_rings ?? []
                    Rectangle {
                        required property string modelData
                        required property int index
                        anchors.fill: cancelButton
                        anchors.leftMargin: 6 - index - 1
                        anchors.rightMargin: 6 - index - 1
                        anchors.topMargin: 4 - index
                        anchors.bottomMargin: 7 - index
                        radius: 4 + index
                        color: "transparent"
                        border.width: 1
                        border.color: ThemeValues.color(modelData)
                    }
                }
                PushButton {
                    id: cancelButton
                    looks: overlay.looks
                    fonts: overlay.theme.fonts
                    themeDirectory: overlay.themeDirectory
                    x: overlay.layout.sheet_cancel[0]
                    y: overlay.layout.sheet_cancel[1]
                    width: overlay.layout.sheet_cancel[2]
                    text: overlay.words.cancel ?? "Cancel"
                    onClicked: overlay.confirming = null
                }
                PushButton {
                    looks: overlay.looks
                    fonts: overlay.theme.fonts
                    themeDirectory: overlay.themeDirectory
                    x: overlay.layout.sheet_button[0]
                    y: overlay.layout.sheet_button[1]
                    width: overlay.layout.sheet_button[2]
                    isDefault: overlay.active
                    text: sheet.asked[0]?.restarted ? (overlay.words.restart ?? "Relaunch")
                                                    : (overlay.words.force_quit ?? "Force Quit")
                    onClicked: overlay.confirmForceQuit()
                }
            }
            ShaderEffectSource {
                id: flat
                sourceItem: sheetPlace.bending ? sheet : null
                hideSource: sheetPlace.bending
                visible: false
            }
            ShaderEffect {
                id: bent
                visible: sheetPlace.bending
                x: sheet.x
                width: sheet.width
                height: sheet.height
                readonly property ShaderEffectSource source: flat
                readonly property size size: Qt.size(width, height)
                readonly property real slit: Math.min(width, box.width)
                readonly property real fallen: Math.min(1, sheetPlace.progress / sheetPlace.falls)
                readonly property real spread: sheetPlace.falls < 1 ? Math.max(0, (sheetPlace.progress - sheetPlace.falls) / (1 - sheetPlace.falls)) : 1
                readonly property real bulge: sheetPlace.sheetLooks.bulge ?? 0
                readonly property real eyeDistance: sheetPlace.eyeDistance
                mesh: GridMesh { resolution: Qt.size(1, 64) }
                vertexShader: "shaders/sheet.vert.qsb"
                fragmentShader: "shaders/sheet.frag.qsb"
            }
            // The title bar's shadow on the sheet.
            Column {
                x: -sheetPlace.x
                visible: sheet.shown
                Repeater {
                    model: sheetPlace.sheetLooks.top_shadow ?? []
                    Rectangle {
                        required property string modelData
                        width: box.width
                        height: 1
                        color: ThemeValues.color(modelData)
                    }
                }
            }
        }

        Rectangle {
            id: cornerShape
            anchors.fill: parent
            visible: false
            layer.enabled: true
            topLeftRadius: overlay.frame.frame.corner_radius ?? 0
            topRightRadius: topLeftRadius
            bottomLeftRadius: overlay.frame.frame.bottom_corner_radius ?? topLeftRadius
            bottomRightRadius: bottomLeftRadius
        }
    }
}
