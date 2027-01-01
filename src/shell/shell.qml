// The desktop shell: everything on the desktop that is not a window. Run by
// Quickshell; DESKTOP_SHELL_SETTINGS names the JSON settings file written
// by src/session/make_shell_config.py.

import QtQuick
import Quickshell
import Quickshell.Io
import Quickshell.Services.Mpris
import Quickshell.Wayland
import Shell.Native
import "ApplicationEntry.js" as ApplicationEntry
import "QuitItem.js" as QuitItem
import "PanelWindows.js" as PanelWindows

ShellRoot {
    id: shell

    FileView {
        id: settingsFile
        path: Quickshell.env("DESKTOP_SHELL_SETTINGS")
        // Every component needs the settings from its first moment.
        blockLoading: true
    }

    readonly property var settings: JSON.parse(settingsFile.text())


    // The screen for the panel, dock and overlays: [display] main_screen, else
    // the first one.
    readonly property var mainScreen: {
        // The settings' Display pane may change it while the shell runs.
        const wanted = userChoices.value("display", "main_screen")
        const screens = Quickshell.screens
        return screens.find(screen => screen.name === wanted) ?? screens[0] ?? null
    }
    property var dockScreen: mainScreen
    onMainScreenChanged: dockScreen = mainScreen

    readonly property string focusedScreenName: {
        const active = ToplevelManager.activeToplevel
        if (active && active.screens && active.screens.length > 0) {
            return active.screens[0].name
        }
        return mainScreen ? mainScreen.name : ""
    }

    // X11 programs, games above all, take the main screen for their own.
    MainScreen {
        name: shell.mainScreen ? shell.mainScreen.name : ""
    }

    Variants {
        id: desktopVariants
        readonly property var rootSounds: sounds
        model: Quickshell.screens
        DesktopBackground {
            required property var modelData
            screen: modelData
            settings: shell.settings
            fill: shell.desktopFill
            onPictureFailed: shell.unreadablePicture = shell.chosenPicture
            showsFiles: modelData === shell.mainScreen
            concealed: dashboard.active
            // (Not named `userChoices` there, which would shadow this id.)
            choices: userChoices
            dockPosition: dock.position
            roomAtRight: dock.atRight && dock.screen === modelData ? dock.exclusiveZone : 0
            sounds: desktopVariants.rootSounds
            optionsShown: shell.desktopOptionsShown
        }
    }

    // [desktop] picture: a full path, or a path inside the theme; empty for the
    // theme's background.
    readonly property string chosenPicture: userChoices.value("desktop", "picture") ?? ""
    // The desktop's name in the panel while no window is active; Settings,
    // Desktop changes it while the session runs.
    readonly property string desktopName: userChoices.value("desktop_menus", "name") ?? ""
    // A chosen picture that failed to load; the theme's background is shown.
    property string unreadablePicture: ""
    readonly property var desktopFill: {
        if (chosenPicture === "" || chosenPicture === unreadablePicture) {
            return settings.theme.desktop.background
        }
        return { image: chosenPicture, fit: "cover" }
    }

    // Global menus. The registrar's name must be owned before applications
    // start, or they keep their menu bars in their windows.
    MenuRegistrar {}

    ActiveWindow {
        id: activeWindow
    }

    // The window whose program the menu bar stands for: the active one, or
    // null for the desktop. A panel of a faceless process ([window]
    // panel_app_ids) takes the keyboard without making its program the active
    // one, as a non-activating NSPanel does: the program that was in front
    // before it keeps the menu bar.
    readonly property var frontWindow: {
        const active = ToplevelManager.activeToplevel
        if (active === null || !PanelWindows.isPanel(settings.config, active.appId ?? "")) {
            return active
        }
        return ToplevelManager.toplevels.values.includes(windowBeforePanel) ? windowBeforePanel : null
    }
    property var windowBeforePanel: null
    property var menuBeforePanel: ({ service: "", path: "" })
    readonly property bool panelIsActive: PanelWindows.isPanel(settings.config, activeWindow.appId)

    function noteFront() {
        const active = ToplevelManager.activeToplevel
        if (!PanelWindows.isPanel(settings.config, active?.appId ?? "")) {
            windowBeforePanel = active
        }
        if (!panelIsActive) {
            menuBeforePanel = { service: activeWindow.menuService, path: activeWindow.menuPath }
        }
    }
    Connections {
        target: ToplevelManager
        function onActiveToplevelChanged() {
            shell.noteFront()
        }
    }
    Connections {
        target: activeWindow
        function onChanged() {
            shell.noteFront()
        }
    }

    // The programs with a window, each as darwinism-start-program takes it.
    function openPrograms() {
        const found = {}
        for (const toplevel of ToplevelManager.toplevels.values) {
            const entry = PanelWindows.isPanel(settings.config, toplevel.appId ?? "")
                ? null : ApplicationEntry.of(DesktopEntries, toplevel.appId ?? "")
            if (entry !== null && (entry.command ?? []).length > 0) {
                found[entry.id] = { id: entry.id, folder: entry.workingDirectory ?? "", command: Array.from(entry.command) }
            }
        }
        return Object.values(found)
    }

    // Without a front window the address is of a program that has just gone: it
    // is not taken back while a dialog of the shell has the keyboard.
    readonly property var frontMenu: frontWindow === null
        ? { service: "", path: "" }
        : panelIsActive ? menuBeforePanel : { service: activeWindow.menuService, path: activeWindow.menuPath }

    ApplicationMenu {
        id: applicationMenu
        service: shell.frontMenu.service !== ""
            ? shell.frontMenu.service
            : (shell.frontWindow === null ? "org.darwinism.Finder" : "")
        path: shell.frontMenu.path !== ""
            ? shell.frontMenu.path
            : (shell.frontWindow === null ? "/org/darwinism/Finder/DesktopMenu" : "")
    }

    ConfirmDialog {
        screen: shell.mainScreen
        id: confirmDialog
        settings: shell.settings
        choices: userChoices
        // The one option there is: the programs with a window start again at
        // the next login.
        onOptionAgreed: (option, command) =>
            Quickshell.execDetached(["darwinism-end-session", JSON.stringify(shell.openPrograms())].concat(command))
        onRequestChanged: {
            if (request !== null) {
                sounds.play("dialog-question")
            }
        }
    }

    TouchIdDialog {
        screen: shell.mainScreen
        id: touchIdDialog
        settings: shell.settings
        onRequestChanged: {
            if (request !== null) {
                sounds.play("dialog-question")
            }
        }
    }

    AuthenticationDialog {
        screen: shell.mainScreen
        id: authenticationDialog
        settings: shell.settings
    }

    ForceQuitDialog {
        screen: shell.mainScreen
        id: forceQuitDialog
        settings: shell.settings
        choices: userChoices
    }

    readonly property bool doNotDisturb: banners.doNotDisturb

    Banners {
        id: banners
        screen: shell.mainScreen
        settings: shell.settings
        choices: userChoices
        sounds: sounds
        keeps: !features.isOff("notification_center")
        onMinimizedWindowWanted: window => dock.bringBack(window)
        locked: lockScreen.locked
    }

    readonly property bool searchOpen: searchBox.open
    readonly property bool notificationListOpen: notificationCenter.item?.open ?? false
    readonly property var notificationBanners: banners

    WindowOverview {
        id: windowOverview
        screen: shell.mainScreen
        settings: shell.settings
        desktopFill: shell.desktopFill
        userChoices: userChoices
        dock: dock
        dashboard: dashboard
    }

    Dashboard {
        id: dashboard
        screen: shell.mainScreen
        settings: shell.settings
        desktopFill: shell.desktopFill
        choices: userChoices
    }

    ProgramSwitcher {
        id: programSwitcher
        screen: shell.mainScreen
        settings: shell.settings
        choices: userChoices
        onMinimizedChosen: window => dock.bringBack(window)
    }

    Search {
        id: searchBox
        screen: shell.mainScreen
        settings: shell.settings
        choices: userChoices
    }

    Features {
        id: features
        settings: shell.settings
        userChoices: userChoices
    }

    FeatureSlot {
        id: notificationCenter
        feature: "notification_center"
        features: features
        given: ({
            screen: Qt.binding(() => shell.mainScreen),
            settings: shell.settings,
            banners: banners,
            fullScreen: fullScreen,
            choices: userChoices,
            // For a list that ends at the dock.
            roomBelow: Qt.binding(() => (dock.sideways ? 0 : dock.exclusiveZone) + (shell.settings.theme.panel?.height ?? 0))
        })
    }

    Classic {
        id: classic
        userChoices: userChoices
        settings: shell.settings
    }

    UserChoices {
        id: userChoices
        settings: shell.settings
    }

    Extensions {
        id: extensions
        settings: shell.settings
        userChoices: userChoices
        shell: shell
        screen: shell.mainScreen
    }

    Sounds {
        id: sounds
        settings: shell.settings
        choices: userChoices
    }

    OutputVolume {
        id: outputVolume
        sounds: sounds
        playsFeedback: userChoices.value("sounds", "volume_feedback") ?? true
        onChangedHere: volumeDisplay.show()
    }

    Backlight {
        id: backlight
        onChanged: level => volumeDisplay.showBrightness(level)
    }

    VolumeDisplay {
        id: volumeDisplay
        screen: shell.mainScreen
        settings: shell.settings
        outputVolume: outputVolume
    }

    FullScreen {
        id: fullScreen
        screen: shell.mainScreen
        settings: shell.settings
        choices: userChoices
    }

    Variants {
        id: panelVariants
        readonly property var rootShell: shell
        readonly property var rootApplicationMenu: applicationMenu
        readonly property var rootConfirmDialog: confirmDialog
        readonly property var rootOutputVolume: outputVolume
        readonly property var rootExtensions: extensions
        readonly property var rootFeatures: features
        model: Quickshell.screens
        Panel {
            required property var modelData
            screen: modelData
            settings: panelVariants.rootShell.settings
            desktopFill: panelVariants.rootShell.desktopFill
            applicationMenu: panelVariants.rootApplicationMenu
            confirmDialog: panelVariants.rootConfirmDialog
            outputVolume: panelVariants.rootOutputVolume
            shell: panelVariants.rootShell
            extensions: panelVariants.rootExtensions
            features: panelVariants.rootFeatures
            choices: userChoices
            isActiveDisplay: panelVariants.rootShell.focusedScreenName === ""
                ? (modelData === panelVariants.rootShell.mainScreen)
                : (modelData.name === panelVariants.rootShell.focusedScreenName)
            // Out of sight while a full-screen overlay covers the screen.
            concealed: (modelData === panelVariants.rootShell.mainScreen)
                && (appGrid.open || windowOverview.showing || dashboard.coversScreen)
        }
    }

    AppGrid {
        screen: shell.mainScreen
        id: appGrid
        fullScreen: fullScreen
        settings: shell.settings
        choices: userChoices
        features: features
        desktopFill: shell.desktopFill
        onDragMoved: (entry, iconSource, screenX, screenY) =>
            dock.dragFromOutside(entry.id, iconSource, screenX, screenY)
        onDragEnded: dock.endDrag()
        onDragGivenUp: dock.giveUpDrag()
        dock: dock
        badges: dock
    }

    LockScreen {
        id: lockScreen
        settings: shell.settings
        banners: banners
        desktopFill: shell.desktopFill
    }

    Idle {
        choices: userChoices
        lockScreen: lockScreen
    }

    ThemeSchedule {
        settings: shell.settings
        choices: userChoices
        banners: banners
    }

    Authentication {
        settings: shell.settings
        choices: userChoices
        dialog: shell.settings.theme.dialog?.authentication?.layout === "window" ? authenticationDialog : touchIdDialog
    }

    BluetoothPairing {
        settings: shell.settings
        dialog: confirmDialog
    }

    // For menus that offer to empty it.
    readonly property bool trashIsEmpty: dock.trashIsEmpty

    // [sounds] volume_step, a share of the full loudness.
    readonly property real volumeStep: (settings.config.sounds ?? ({})).volume_step ?? 0.05

    // The pointer is on its way to asking for `action`: what takes a moment
    // to build is built now.
    function prepare(action) {
        if (action === "app_grid") {
            appGrid.warmUp()
        }
    }

    // The window overview with some programs' windows only, and documents
    // ([{ name, icon, command }]) to choose from.
    function showWindowsOf(appIds, documents) {
        windowOverview.showOnly(appIds, documents)
    }

    function run(action) {
        // A feature that is off took its actions with it.
        if (features.missingActions.includes(action)) {
            return
        }
        if (action === "app_grid") {
            appGrid.toggle()
        } else if (action === "dashboard") {
            dashboard.toggle()
        } else if (action === "volume_up") {
            outputVolume.changeBy(volumeStep)
        } else if (action === "volume_down") {
            outputVolume.changeBy(-volumeStep)
        } else if (action === "volume_mute") {
            outputVolume.toggleMute()
        } else if (action === "brightness_up") {
            backlight.changeBy(1 / 16)
        } else if (action === "brightness_down") {
            backlight.changeBy(-1 / 16)
        } else if (action === "media_play_pause" || action === "media_next" || action === "media_previous") {
            controlMedia(action)
        } else if (action === "lock") {
            lockScreen.lock()
        } else if (action === "notification_list") {
            notificationCenter.item?.toggle()
        } else if (action === "do_not_disturb") {
            notificationCenter.item?.openAtQuietRow?.()
        } else if (action === "search") {
            searchBox.toggle()
        } else if (action === "help_menu") {
            panelVariants.instances.find(panel => panel.isActiveDisplay)?.toggleSearchedMenu()
        } else if (action === "window_overview") {
            windowOverview.toggle()
        } else if (action === "switch_program") {
            programSwitcher.step(1)
        } else if (action === "switch_program_back") {
            programSwitcher.step(-1)
        } else if (action === "empty_trash") {
            dock.emptyTrash()
        } else if (action === "quit_app") {
            quitActiveApp()
        } else if (action === "force_quit") {
            forceQuitDialog.showDialog()
        } else if (action === "log_out" || action === "log_out_without_asking") {
            const entry = (settings.config.panel?.logo_menu ?? []).find(one => one.named === "log_out")
            if (entry !== undefined) {
                confirmDialog.run(action === "log_out" ? entry : entry.with_option ?? entry)
            }
        } else {
            console.warn("shell: the config asks for an action the shell does not have:", action,
                         "- known: app_grid, volume_up, volume_down, volume_mute, brightness_up, brightness_down,",
                         "media_play_pause, media_next, media_previous, lock, notification_list, search,",
                         "window_overview, switch_program, switch_program_back, empty_trash, quit_app, force_quit,",
                         "log_out, log_out_without_asking, help_menu")
        }
    }

    function controlMedia(action) {
        const players = Mpris.players.values
        const player = players.find(p => p.isPlaying)
            ?? players.find(p => p.canControl)
            ?? players[0]
            ?? null
        if (player === null) {
            return
        }
        if (action === "media_play_pause" && player.canTogglePlaying) {
            player.togglePlaying()
        } else if (action === "media_next" && player.canGoNext) {
            player.next()
        } else if (action === "media_previous" && player.canGoPrevious) {
            player.previous()
        }
    }

    // Asks every window of the active window's program to close; the
    // program may still ask about unsaved work.
    function quitActiveApp() {
        const active = ToplevelManager.activeToplevel
        if (!active) {
            return
        }
        // The program's own Quit, if its menus have one: it also ends one
        // that goes on without windows, and asks about unsaved work once.
        if (applicationMenu.items[0]?.noQuit ?? false) {
            return
        }
        const own = QuitItem.own(applicationMenu.items[0]?.children ?? [], settings.config.panel?.quit_label ?? "Quit %1")
        if (own !== null && own.enabled) {
            applicationMenu.activate(own.id)
            return
        }
        for (const window of ToplevelManager.toplevels.values) {
            if (window !== active && window.appId !== "" && window.appId === active.appId) {
                window.close()
            }
        }
        active.close()
    }

    // App Nap: gently throttles idle background apps without blocking notifications/audio.
    AppNap {
        settings: shell.settings
    }

    // The compositor's key bindings run `qs ipc call shell run ACTION`.
    IpcHandler {
        target: "shell"
        function run(action: string): void {
            shell.run(action)
        }
    }

    // `darwinism-keep-in-dock PATH...` runs `qs ipc call dock keep PATH`.
    IpcHandler {
        target: "dock"
        function keep(path: string): void {
            dock.keepPath(path)
        }
    }

    // `darwinism-desktop-options-shown true|false` says whether the window with
    // the desktop's options is open.
    property bool desktopOptionsShown: false
    IpcHandler {
        target: "desktop"
        function optionsShown(shown: bool): void {
            shell.desktopOptionsShown = shown
        }
    }

    // `darwinism-sound EVENT` runs `qs ipc call sounds play EVENT`.
    IpcHandler {
        target: "sounds"
        function play(event: string): void {
            sounds.play(event)
            // Screenshots may also flash the screen ([screenshot] flash).
            if (event === "screen-capture" && (userChoices.value("screenshot", "flash") ?? false)) {
                screenFlash.flash()
            }
        }
    }

    ScreenFlash {
        id: screenFlash
        screen: shell.mainScreen
        settings: shell.settings
    }

    Component.onCompleted: {
        noteFront()
        // Off unless [session] reload_shell_on_change: an update changes these
        // files under a running desktop, which should keep going until next login.
        Quickshell.watchFiles = (settings.config.session ?? ({})).reload_shell_on_change ?? false

        sounds.play("desktop-login")
    }

    Dock {
        id: dock
        sourceDrawsIcon: appGrid.looks.dragged !== undefined
        screen: shell.sideDockScreen ?? shell.dockScreen ?? shell.mainScreen
        settings: shell.settings
        shell: shell
        classic: classic
        choices: userChoices
        sounds: sounds
        banners: banners
        confirmDialog: confirmDialog
        concealed: dock.screen === shell.mainScreen
            && (windowOverview.leavingDock || dashboard.coversScreen && !windowOverview.open)
        // In front of overlays that reach down behind it.
        raised: appGrid.open || ((notificationCenter.item?.showing ?? false) && !(notificationCenter.item?.underDesktop ?? false)) || windowOverview.showing
    }

    // At a side the dock is at the far end of all the screens, and does not move.
    readonly property var sideDockScreen: {
        if (!dock.sideways) {
            return null
        }
        const across = Array.from(Quickshell.screens).sort((one, other) => one.x - other.x)
        return (dock.atRight ? across[across.length - 1] : across[0]) ?? null
    }

    property var pendingDockScreen: null
    Timer {
        id: dockScreenSwap
        interval: Math.max(16, dock.hideMotion.duration_ms ?? 250)
        onTriggered: {
            if (shell.pendingDockScreen !== null) {
                shell.dockScreen = shell.pendingDockScreen
                shell.pendingDockScreen = null
            }
            dock.switchingScreen = false
        }
    }

    Variants {
        model: Quickshell.screens
        PanelWindow {
            required property var modelData
            screen: modelData
            visible: !dock.sideways && Quickshell.screens.length > 1 && modelData !== (shell.dockScreen ?? shell.mainScreen)
            anchors { left: true; right: true; bottom: true }
            implicitHeight: 2
            exclusionMode: ExclusionMode.Ignore
            exclusiveZone: 0
            WlrLayershell.namespace: "darwinism-dock-edge"
            WlrLayershell.layer: WlrLayer.Overlay
            color: "transparent"
            Rectangle { anchors.fill: parent; color: "#01000000" }
            HoverHandler {
                onHoveredChanged: {
                    if (hovered && shell.dockScreen !== modelData && shell.pendingDockScreen !== modelData) {
                        shell.pendingDockScreen = modelData
                        dock.switchingScreen = true
                        dockScreenSwap.restart()
                    }
                }
            }
        }
    }
}
