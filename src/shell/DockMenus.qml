// What the dock's menus list: a place's menu on a secondary press (a
// program, the trash, a minimised window, a folder, the dock itself) and a
// folder shown as a list. Wording is the config's (dock.words). Each item
// has an id; the dock (Dock.qml, menuChosen) does what the chosen id says.
//
// Items are plain objects in MenuBox's form.

import QtQuick

QtObject {
    id: menus

    // The config's [dock] table and its words, and the dock's DockFolders (dockFolders).
    required property var config
    required property var words
    required property var dockFolders
    // What some entries say: whether magnification is on, whether minimised
    // windows fold into their application's icon, whether the trash is empty.
    property bool magnificationWanted: false
    property bool minimizeIntoAppIcon: false
    // An IconSource, for the documents among a program's entries.
    property var icons: null
    // The picture before each window's title, the theme's; "" for none.
    property string windowIcon: ""
    // Whether the dock hides itself, and the minimise effect in use: "genie",
    // "scale", or "none" where the theme has none to choose between.
    property bool hidingWanted: false
    property string minimizeEffect: "none"
    property bool trashIsEmpty: true
    // Where the dock is, and whether its theme has a shelf for the sides.
    property string position: "bottom"
    property bool fitsSides: true
    // The user has given the dock a size of their own.
    property bool resizedByUser: false
    // Folders the dock's own menu offers to add ([{ label, kept }], see
    // Dock.qml, addableFolders); one already kept is greyed.
    property var addableFolders: []

    // --- Ids ------------------------------------------------------------------------

    readonly property int keepId: 1
    readonly property int removeId: 2
    readonly property int openId: 4
    readonly property int quitId: 5
    readonly property int emptyTrashId: 6
    readonly property int magnificationId: 7
    readonly property int openFolderId: 8
    readonly property int settingsId: 9
    readonly property int originalSizeId: 10
    readonly property int minimizeIntoIconId: 11
    readonly property int loginId: 12
    readonly property int revealId: 13
    readonly property int showAllId: 14
    readonly property int hideId: 15
    readonly property int hideOthersId: 16
    readonly property int showId: 17
    readonly property int forceQuitId: 18
    readonly property int relaunchId: 19
    readonly property int secureEmptyId: 20
    readonly property int hidingId: 21
    readonly property int genieId: 22
    readonly property int scaleId: 23
    readonly property int positionLeftId: 24
    readonly property int positionBottomId: 25
    readonly property int positionRightId: 26
    readonly property int assignEverywhereId: 27
    readonly property int assignHereId: 28
    readonly property int assignOtherId: 29
    readonly property int assignNoneId: 30
    readonly property int showRecentsId: 31
    // And one for each display. Below the ranges, which are told apart by
    // where they begin.
    readonly property int assignDisplayBaseId: 50
    // Ranges of ids, kept in ascending order: the dock tests them from the
    // highest down. A program's windows, a folder's orders and views, a
    // program's own entries (its desktop entry's actions), a listed folder's
    // files; before those, the documents a program used.
    readonly property int windowBaseId: 100
    readonly property int orderBaseId: 200
    readonly property int viewBaseId: 300
    readonly property int actionBaseId: 400
    readonly property int addFolderBaseId: 500
    readonly property int displayBaseId: 600
    readonly property int programBaseId: 700
    readonly property int recentBaseId: 800
    readonly property int fileBaseId: 10000

    function entry(id, label, enabled, children) {
        return { id: id, label: label, enabled: enabled ?? true, separator: false,
                 checkable: false, checked: false, shortcut: [], children: children ?? [] }
    }

    function separator() {
        return { id: -1, label: "", enabled: false, separator: true,
                 checkable: false, checked: false, shortcut: [], children: [] }
    }

    function ticked(id, label, isChosen) {
        const item = entry(id, label)
        item.checkable = true
        item.checked = isChosen
        return item
    }

    // An item with a submenu, or nothing if that would be empty.
    function submenu(label, children) {
        return children.length > 0 ? [entry(-1, label, true, children)] : []
    }

    // Groups of items with a separator between those that have any.
    function grouped(groups) {
        return groups.filter(group => group.length > 0)
            .reduce((items, group) => items.length > 0 ? items.concat([separator()], group) : group, [])
    }

    // --- A place's menu -----------------------------------------------------------

    // The menu of a place in the dock (Dock.qml's places), whose tile is
    // `tile`. `state` is what the dock knows of a program:
    //   opensAtLogin  whether it does; undefined where it cannot be told
    //   canReveal     whether there is a file to show in the file manager
    //   canHide       whether another program would stay in view
    //   hung          the program does not respond
    //   desktops      how many desktops there are, and `desktop` the one shown
    //   firstDesktop  the first of them that takes windows; the Dashboard does not
    //   displays      with more than one: { name, desktop }, the desktop each shows
    //   assigned      the desktop its windows are assigned to (-1 for all, or
    //                 { output, desktop }), undefined for none
    //   offersRelaunch  a modifier key was held as the menu was asked for
    function forPlace(place, tile, state) {
        if (place.isSeparator) {
            return forDock()
        }
        if (place.isTrash) {
            return [
                entry(openId, words.open ?? "Open"),
                separator(),
                // Nothing to empty, or no command for it: greyed.
                entry(emptyTrashId, words.empty_trash ?? "Empty trash",
                      !trashIsEmpty && config.trash_empty !== undefined)
            ].map(item => {
                if (item.id === emptyTrashId && config.trash_empty_securely !== undefined) {
                    item.alternates = [{ modifier: Qt.MetaModifier, id: secureEmptyId,
                                         label: words.secure_empty_trash ?? "Secure Empty Trash" }]
                }
                return item
            })
        }
        if (place.window !== null) {
            return [entry(openId, (words.open_named ?? "Open “%1”").arg(tile.titleOf(place.window)))]
        }
        if (place.custom?.folder !== undefined || dockFolders.isProgramFolder(place.custom)) {
            return forFolder(place.custom)
        }
        if (tile.entry === null && !tile.running) {
            return forItem(place, state)
        }
        return forProgram(place, tile, state)
    }

    // The dock's own menu, from a separator. [dock] menu_extras adds what the
    // original's does not have.
    function forDock() {
        const extras = config.menu_extras ?? true
        const switches = [
            entry(hidingId, hidingWanted ? (words.hiding_off ?? "Turn Hiding Off")
                                         : (words.hiding_on ?? "Turn Hiding On")),
            entry(magnificationId, magnificationWanted
                ? (words.magnification_off ?? "Turn Magnification Off")
                : (words.magnification_on ?? "Turn Magnification On")),
        ]
        const sides = [ticked(positionLeftId, words.position_left ?? "Left", position === "left"),
                       ticked(positionBottomId, words.position_bottom ?? "Bottom", position === "bottom"),
                       ticked(positionRightId, words.position_right ?? "Right", position === "right")]
        sides[0].enabled = fitsSides
        sides[2].enabled = fitsSides
        switches.push(...submenu(words.position ?? "Position on Screen", sides))
        if (minimizeEffect !== "none") {
            switches.push(...submenu(words.minimize_using ?? "Minimize Using", [
                ticked(genieId, words.minimize_genie ?? "Genie Effect", minimizeEffect === "genie"),
                ticked(scaleId, words.minimize_scale ?? "Scale Effect", minimizeEffect === "scale")]))
        }
        if (extras && resizedByUser) {
            switches.push(entry(originalSizeId, words.original_size ?? "Reset to Original Size"))
        }
        if (extras) {
            switches.push(ticked(minimizeIntoIconId,
                words.minimize_into_app_icon ?? "Minimize windows into application icon",
                minimizeIntoAppIcon))
        }

        const addable = []
        if (extras && addableFolders.length > 0) {
            addable.push(entry(-1, words.add_to_dock ?? "Add to Dock", false))
            addableFolders.forEach((folder, number) =>
                addable.push(entry(addFolderBaseId + number, folder.label, !folder.kept)))
        }
        const settings = config.settings_command !== undefined
            ? [entry(settingsId, words.settings ?? "Dock settings…")] : []
        return grouped([switches, addable, settings])
    }

    function removeItem() {
        return entry(removeId, words.remove ?? "Remove from Dock")
    }
    function revealItem() {
        return entry(revealId, words.show_in_file_manager ?? "Show in File Manager")
    }

    // A kept file, or something of the shell's own.
    function forItem(place, state) {
        const options = [removeItem()]
        if (state.canReveal) {
            options.push(revealItem())
        }
        const isFile = state.canReveal
        return grouped([submenu(words.options ?? "Options", options),
                        [entry(openId, isFile ? (words.open_named ?? "Open “%1”").arg(place.custom?.name ?? "")
                                              : (words.open ?? "Open"))]])
    }

    function forProgram(place, tile, state) {
        // One that always runs has its whole menu without a window, too.
        const running = tile.running || tile.alwaysRunning
        // Its windows: the one in front ticked, minimised ones with a diamond.
        const windows = tile.windows.map((window, number) => {
            const item = ticked(windowBaseId + number, tile.titleOf(window), window.activated)
            item.icon = windowIcon
            if (window.minimized) {
                item.checked = false
                item.mark = "◆"
            }
            return item
        })

        // The program's own entries, such as "New Window", from its desktop
        // entry, after its windows as on the original. The original offers
        // them only while the program runs; [dock] actions_when_closed
        // offers them always, to start a program straight into one.
        const offered = running || (config.actions_when_closed ?? true)
        // A menu the program gives for its icon comes instead of them; for a
        // closed one, what [dock.closed_menus] has for it.
        const given = running ? (tile.programMenu ?? []) : (state.closedMenu ?? [])
        const actions = given.length > 0 ? given.map((item, number) => {
            if (item.separator) {
                return separator()
            }
            const shown = entry(programBaseId + number, item.label, item.enabled)
            shown.checkable = item.checkable ?? false
            shown.checked = item.checked ?? false
            return shown
        }) : offered ? (tile.entry?.actions ?? []).map(
            (action, number) => entry(actionBaseId + number, action.name)) : []

        // A running program can be kept or let go; a kept idle one only
        // removed. One without a desktop entry (no listedAs) cannot be kept.
        // The file manager, which is always there, has only its desktop.
        const options = []
        if (!tile.alwaysRunning) {
            if (place.listedAs !== undefined) {
                options.push(running ? ticked(keepId, words.keep ?? "Keep in Dock", place.kept) : removeItem())
            }
            if (state.opensAtLogin !== undefined) {
                options.push(ticked(loginId, words.open_at_login ?? "Open at Login", state.opensAtLogin))
            }
            if (state.canReveal) {
                options.push(revealItem())
            }
        }

        // Among the options once there are several desktops.
        const first = state.firstDesktop ?? 0
        const displays = state.displays ?? []
        if ((state.desktops ?? 1) - first > 1) {
            const bound = typeof state.assigned === "object" ? state.assigned
                : state.assigned >= 0 ? { desktop: state.assigned } : null
            const here = bound !== null && bound.desktop === state.desktop
            if (options.length > 0) {
                options.push(separator())
            }
            options.push(entry(-1, words.assign_to ?? "Assign to", false),
                ticked(assignEverywhereId, words.assign_everywhere ?? "All desktops", state.assigned === -1))
            if (displays.length > 1) {
                displays.forEach((display, index) => {
                    const chosen = bound !== null && bound.output === display.name
                    if (display.desktop >= first) {
                        options.push(ticked(assignDisplayBaseId + index,
                            (words.assign_display ?? "Desktop on display %1").arg(index + 1),
                            chosen && bound.desktop === display.desktop))
                    }
                    if (chosen && bound.desktop !== display.desktop) {
                        options.push(ticked(assignOtherId, (words.assign_other_display ?? "Desktop %1 on display %2")
                            .arg(bound.desktop - first + 1).arg(index + 1), true))
                    }
                })
            } else {
                if (state.desktop >= first) {
                    options.push(ticked(assignHereId, words.assign_here ?? "This desktop", here))
                }
                if (bound !== null && !here) {
                    options.push(ticked(assignOtherId,
                        (words.assign_other ?? "Desktop %1").arg(bound.desktop - first + 1), true))
                }
            }
            options.push(ticked(assignNoneId, words.assign_none ?? "None", state.assigned === undefined))
        }

        const commands = []
        if (running && state.hung) {
            commands.push(entry(forceQuitId, words.force_quit ?? "Force Quit"))
        } else if (running) {
            commands.push(entry(showAllId, words.show_all_windows ?? "Show All Windows"))
            if (tile.hiddenAway) {
                commands.push(entry(showId, words.show ?? "Show"))
            } else {
                const hide = entry(hideId, words.hide ?? "Hide", state.canHide)
                hide.alternates = [{ modifier: Qt.AltModifier, id: hideOthersId,
                                     label: words.hide_others ?? "Hide Others" }]
                commands.push(hide)
            }
            if (!tile.alwaysRunning) {
                const quit = entry(quitId, words.quit ?? "Quit")
                quit.alternates = [{ modifier: Qt.AltModifier, id: forceQuitId,
                                     label: words.force_quit ?? "Force Quit" }]
                commands.push(quit)
            } else if (state.offersRelaunch) {
                commands.push(entry(relaunchId, words.relaunch ?? "Relaunch"))
            }
        } else {
            commands.push(entry(showRecentsId, words.show_recents ?? "Show Recents"))
            commands.push(entry(openId, words.open ?? "Open"))
        }
        const notice = running && state.hung
            ? [entry(-1, words.not_responding ?? "Not responding", false)] : []
        // At the head, as on the original: what it had open lately.
        const recents = (state.recents ?? []).map((document, number) => {
            const item = entry(recentBaseId + number, document.name)
            item.path = document.path
            item.icon = icons === null ? "" : icons.forFolderEntry(document)
            return item
        })
        return grouped([recents, notice, state.hung ? [] : windows, state.hung ? [] : actions,
                        submenu(words.options ?? "Options", options), commands])
    }

    // How a folder is sorted, looks in the dock and shows its contents.
    function folderChoices(folder) {
        const heading = label => entry(-1, label, false)
        const orderWords = [words.sort_name ?? "Name", words.sort_added ?? "Date Added",
                            words.sort_modified ?? "Date Modified",
                            words.sort_created ?? "Date Created", words.sort_kind ?? "Kind"]
        const displayWords = { stack: words.display_stack ?? "Stack",
                               folder: words.display_folder ?? "Folder" }
        const viewWords = { fan: words.view_fan ?? "Fan", grid: words.view_grid ?? "Grid",
                            list: words.view_list ?? "List", auto: words.view_auto ?? "Automatic" }
        return [
            [heading(words.sort_by ?? "Sort by")].concat(dockFolders.orders.map((order, number) =>
                ticked(orderBaseId + number, orderWords[number], (folder.order ?? "name") === order))),
            [heading(words.display_as ?? "Display as")].concat(dockFolders.displays.map((display, number) =>
                ticked(displayBaseId + number, displayWords[display], dockFolders.displayOf(folder) === display))),
            [heading(words.view_as ?? "View content as")].concat(dockFolders.views.map((view, number) =>
                ticked(viewBaseId + number, viewWords[view], dockFolders.viewOf(folder) === view))),
        ]
    }

    // A folder's menu: its order and view, removing it, opening it.
    function forFolder(folder) {
        const options = [removeItem()]
        if (!dockFolders.isProgramFolder(folder)) {
            options.push(revealItem())
        }
        return grouped(folderChoices(folder).concat([
            submenu(words.options ?? "Options", options),
            [entry(openFolderId, (words.open_named ?? "Open “%1”").arg(folder.name ?? ""))]]))
    }

    // --- A folder as a list --------------------------------------------------------

    // The list of a folder's entries, then its options and the entry that opens it:
    // { items, files }, where the files are the ones the items offer, a
    // file's id being fileBaseId plus its place among them. `icons` is an
    // IconSource.
    function folderList(folder, entries, icons) {
        const files = []
        const end = submenu(words.options ?? "Options", grouped(folderChoices(folder)))
        end.push(entry(openFolderId, dockFolders.openWholeLabel(folder)))
        return { items: grouped([listItems(entries, files, icons), end]), files: files }
    }

    // Items for entries, with their icons; a folder inside is a submenu of its
    // own entries. Each file is added to `files`.
    function listItems(entries, files, icons) {
        return entries.map(file => {
            let item
            if (file.entries !== undefined) {
                item = entry(-1, file.name, true, listItems(file.entries, files, icons))
            } else {
                item = entry(fileBaseId + files.length, file.name)
                files.push(file)
            }
            item.icon = icons.forFolderEntry(file)
            return item
        })
    }
}
