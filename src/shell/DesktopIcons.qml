// The files on the desktop: the user's Desktop folder as icons with their
// names, in columns from the screen's far top corner. Icons can be picked,
// opened, dragged, dropped on and renamed; an icon dragged on the desktop
// stays where it was put.
//
// The shell only shows and picks; whatever is done to a file is done by the
// commands in the config's [desktop_files] (`gio` by default). Looks: the
// theme's [desktop.icons] table; a theme without it shows no files.

import QtCore
import QtQuick
import Quickshell
import Quickshell.Io
import Quickshell.Wayland
import Shell.Native
import "DroppedFiles.js" as DroppedFiles
import "ThemeValues.js" as ThemeValues

Item {
    id: icons

    IconSource {
        id: themeIcons
    }

    // The shell's UserChoices keep the chosen order; the screen is for the menu's window.
    required property var settings
    required property var userChoices
    required property var screen
    property var sounds: null

    readonly property var looks: (settings.theme.desktop ?? ({})).icons ?? null
    readonly property var wishes: settings.config.desktop_files ?? ({})
    readonly property var words: wishes.words ?? ({})
    readonly property var fonts: settings.theme.fonts
    readonly property string themeDirectory: settings.theme_directory

    // The settings' Desktop pane can turn the icons off without a new login.
    readonly property bool shown: looks !== null && (userChoices.value("desktop_files", "show") ?? false)
    visible: shown

    // The config's folder, "~" standing for the home folder.
    readonly property string folder: {
        const wanted = wishes.folder
        if (wanted === undefined) {
            return StandardPaths.writableLocation(StandardPaths.DesktopLocation).toString().replace(/^file:\/\//, "")
        }
        return wanted.startsWith("~") ? Quickshell.env("HOME") + wanted.substring(1) : wanted
    }
    readonly property string order: userChoices.value("desktop_files", "order") ?? "name"
    // "none" leaves every icon where it was put, "grid" too but on a slot. The
    // other orders sort. A desktop that does not offer "none" lets icons be
    // put by hand in any order.
    readonly property bool keepsPlaces: !offersNone || order === "none" || order === "grid"
    readonly property bool offersNone: words.sort_by_none !== undefined

    FolderContents {
        id: contents
        path: icons.shown ? icons.folder : ""
        order: icons.order
        details: icons.itemInfo
    }
    readonly property var entries: contents.entries

    // --- Where the icons go ---------------------------------------------------------

    readonly property real topRoom:
        (settings.config.panel?.position ?? "top") === "top" ? (settings.theme.panel?.height ?? 0) : 0
    // The user's size, distance, letters and so on, else the theme's.
    readonly property real iconSize: userChoices.value("desktop_files", "icon_size") ?? looks?.icon_size ?? 48
    readonly property real usualSpacing: looks?.grid_spacing ?? 50
    readonly property real spacing: userChoices.value("desktop_files", "grid_spacing") ?? usualSpacing
    readonly property bool itemInfo: userChoices.value("desktop_files", "item_info") ?? false
    readonly property bool iconPreview: userChoices.value("desktop_files", "icon_preview") ?? true
    readonly property bool namesBeside: userChoices.value("desktop_files", "names_beside") ?? false
    readonly property var nameLooks: looks?.name ?? ({})
    readonly property var nameFace: fonts.desktop_icon ?? fonts.interface
    readonly property real nameSize: userChoices.value("desktop_files", "text_size") ?? nameFace.size
    readonly property real plateHeight: (nameLooks.height ?? 18) + nameSize - nameFace.size
    readonly property real nameGap: nameLooks.gap ?? 4
    readonly property int nameLines: spacing > (nameLooks.one_line_up_to_spacing ?? 0) ? nameLooks.lines ?? 1 : 1

    // The theme's distances between icons of its own size, more or less of
    // them with the user's spacing, and never less than an icon with its name.
    function pitch(usual, least) {
        return Math.round(Math.max(least, iconSize + (usual - (looks?.icon_size ?? 48)) * spacing / usualSpacing))
    }
    readonly property real rowPitch: pitch(looks?.row_pitch ?? 96, namesBeside ? iconSize + 8 : iconSize + nameGap + plateHeight)
    readonly property real columnPitch: pitch(looks?.column_pitch ?? 96, iconSize + 16) + (namesBeside ? mostNameWidth : 0)
    readonly property real mostNameWidth: nameLooks.most_width ?? 110
    readonly property real nameWidth: namesBeside ? mostNameWidth : Math.min(mostNameWidth, columnPitch - 2)
    readonly property real edgeToMiddle: (looks?.edge_to_icon_middle ?? 60) + (namesBeside ? mostNameWidth : 0)
    // The dock: icons keep clear of it at the right, and reach further down
    // where it is not at the bottom.
    property string dockPosition: "bottom"
    property real roomAtRight: 0
    readonly property real bottomRoom: dockPosition === "bottom" ? (looks?.bottom_room ?? 100) : (looks?.top ?? 8)
    // The rows that fit between the panel and the room kept free at the bottom.
    readonly property int rows: Math.max(1, Math.floor(
        (height - topRoom - (looks?.top ?? 8) - bottomRoom) / rowPitch))

    // The top left corner of the icon in a slot. Slots are counted down the
    // columns, the first column at the screen's far side.
    function slotX(slot) {
        const column = Math.floor(slot / rows)
        return width - roomAtRight - edgeToMiddle - column * columnPitch - iconSize / 2
    }
    function slotY(slot) {
        return topRoom + (looks?.top ?? 8) + (slot % rows) * rowPitch
    }
    function slotAt(x, y) {
        const column = Math.max(0, Math.round(
            (width - roomAtRight - edgeToMiddle - iconSize / 2 - x) / columnPitch))
        const row = Math.max(0, Math.min(rows - 1, Math.round((y - topRoom - (looks?.top ?? 8)) / rowPitch)))
        return column * rows + row
    }

    // Files put by hand: name -> offset of the icon's left edge from the
    // screen's far side and its top from the screen's top. Measured from the
    // far side so the icons stay beside that edge on other screen sizes.
    readonly property var putByHand: keepsPlaces ? userChoices.value("desktop_files", "places") ?? ({}) : ({})

    // Whether an icon at (x, y) covers any of a slot: each takes a box one
    // pitch square, centred across on its picture.
    function coversSlot(x, y, slot) {
        const halfGap = (columnPitch - iconSize) / 2
        const left = x - halfGap
        const slotLeft = slotX(slot) - halfGap
        return left < slotLeft + columnPitch && slotLeft < left + columnPitch
            && y < slotY(slot) + rowPitch && slotY(slot) < y + rowPitch
    }

    // Where every file's icon is, in the order of `entries`: where it was put
    // by hand, else the next slot no hand-placed icon covers (one placed
    // between slots can cover up to four).
    readonly property var places: {
        const result = []
        const putPlaces = []
        for (const entry of entries) {
            const put = putByHand[entry.name]
            if (put !== undefined) {
                const place = Qt.point(width - roomAtRight - put[0], put[1])
                putPlaces.push(place)
                result.push(place)
            } else {
                result.push(null)
            }
        }
        const taken = {}
        const slotsToCheck = entries.length + 4 * putPlaces.length
        for (let slot = 0; slot < slotsToCheck; slot++) {
            for (const place of putPlaces) {
                if (coversSlot(place.x, place.y, slot)) {
                    taken[slot] = true
                    break
                }
            }
        }
        let slot = 0
        for (let index = 0; index < result.length; index++) {
            if (result[index] !== null) {
                continue
            }
            while (taken[slot]) {
                slot++
            }
            result[index] = Qt.point(slotX(slot), slotY(slot))
            slot++
        }
        return result
    }
    function iconX(index) {
        return places[index]?.x ?? 0
    }
    function iconY(index) {
        return places[index]?.y ?? 0
    }

    // Without an order nothing may move an icon once it is there: what has no
    // place of its own yet keeps the one it was given.
    Timer {
        id: settle
        interval: 1000
        onTriggered: {
            if (!icons.offersNone || !icons.keepsPlaces || icons.width <= 0 || icons.height <= 0) {
                return
            }
            const moved = {}
            icons.entries.forEach((entry, index) => {
                if (icons.putByHand[entry.name] === undefined) {
                    moved[entry.name] = icons.places[index]
                }
            })
            if (Object.keys(moved).length > 0) {
                icons.rememberPlaces(moved)
            }
        }
    }

    // Where the icons were while an order sorted them: they stay there when
    // the order is taken away.
    property var sortedPlaces: null
    onPlacesChanged: {
        if (!keepsPlaces) {
            const held = {}
            entries.forEach((entry, index) => { held[entry.name] = places[index] })
            sortedPlaces = held
        }
    }
    property string lastOrder: ""
    onOrderChanged: {
        if (lastOrder !== "" && offersNone && keepsPlaces) {
            if (sortedPlaces !== null) {
                rememberPlaces(sortedPlaces)
                sortedPlaces = null
            }
            if (order === "grid") {
                cleanUp()
            }
        }
        lastOrder = order
    }
    Component.onCompleted: {
        lastOrder = order
        settle.restart()
    }

    // Remembers places put by hand ({ name: Qt.point(left, top) }) and drops
    // files that are gone.
    function rememberPlaces(moved) {
        const next = {}
        for (const entry of entries) {
            const place = moved[entry.name]
            if (place !== undefined) {
                next[entry.name] = [Math.round(width - roomAtRight - place.x), Math.round(place.y)]
            } else if (putByHand[entry.name] !== undefined) {
                next[entry.name] = putByHand[entry.name]
            }
        }
        userChoices.set("desktop_files", "places", next)
    }

    // Moves the picked icons so the dragged one has its middle at a place,
    // keeping them on the screen and under the panel.
    function movePicked(draggedPath, middleX, middleY) {
        const draggedIndex = entries.findIndex(entry => entry.path === draggedPath)
        if (draggedIndex < 0 || !keepsPlaces) {
            return
        }
        const byX = middleX - iconSize / 2 - iconX(draggedIndex)
        const byY = middleY - iconSize / 2 - iconY(draggedIndex)
        const moved = {}
        for (let index = 0; index < entries.length; index++) {
            if (isPicked(entries[index].path)) {
                moved[entries[index].name] = Qt.point(
                    Math.max(0, Math.min(width - iconSize, iconX(index) + byX)),
                    Math.max(topRoom, Math.min(height - iconSize, iconY(index) + byY)))
            }
        }
        rememberPlaces(moved)
        if (order === "grid") {
            cleanUp()
        }
    }

    // Icons that are put in order go to their places on a way one can follow.
    readonly property int arrangeMs: looks?.arrange_ms ?? 0
    property bool arranging: false
    Timer {
        id: arranged
        interval: icons.arrangeMs + 50
        onTriggered: icons.arranging = false
    }
    function beginArranging() {
        if (arrangeMs > 0) {
            arranging = true
            arranged.restart()
        }
    }

    // Puts the icons in the slots of an order, once.
    function cleanUpBy(key) {
        beginArranging()
        const moved = {}
        contents.namesBy(key).forEach((name, slot) => { moved[name] = Qt.point(slotX(slot), slotY(slot)) })
        rememberPlaces(moved)
    }

    // Snaps every hand-placed icon to the nearest free slot. One that stands
    // in a slot already keeps it, whoever else is as near.
    function cleanUp() {
        beginArranging()
        const taken = {}
        const moved = {}
        const loose = []
        entries.forEach((entry, index) => {
            if (putByHand[entry.name] === undefined) {
                return
            }
            const x = iconX(index)
            const y = iconY(index)
            const slot = slotAt(x, y)
            if (!taken[slot] && Math.abs(slotX(slot) - x) < 2 && Math.abs(slotY(slot) - y) < 2) {
                taken[slot] = true
                moved[entry.name] = Qt.point(slotX(slot), slotY(slot))
            } else {
                loose.push({ name: entry.name, x: x, y: y })
            }
        })
        const slots = rows * Math.max(1, Math.ceil((width - roomAtRight) / columnPitch))
        for (const icon of loose) {
            let best = -1
            let bestDistance = Infinity
            for (let slot = 0; slot < slots; slot++) {
                const distance = (slotX(slot) - icon.x) ** 2 + (slotY(slot) - icon.y) ** 2
                if (!taken[slot] && slotX(slot) >= 0 && distance < bestDistance) {
                    best = slot
                    bestDistance = distance
                }
            }
            if (best < 0) {
                continue
            }
            taken[best] = true
            moved[icon.name] = Qt.point(slotX(best), slotY(best))
        }
        rememberPlaces(moved)
    }

    // --- What is picked ---------------------------------------------------------------

    property var pickedPaths: []

    function isPicked(path) {
        return pickedPaths.includes(path)
    }
    // By the arrow keys: the nearest icon that way, sideways counting double;
    // the first of all when none is picked.
    function pickToward(right, down) {
        const from = entries.findIndex(entry => entry.path === pickedPaths[pickedPaths.length - 1])
        if (from < 0) {
            if (entries.length > 0) {
                pickOnly(entries[0].path)
            }
            return
        }
        let best = -1
        let bestDistance = Infinity
        for (let index = 0; index < entries.length; index++) {
            const x = iconX(index) - iconX(from)
            const y = iconY(index) - iconY(from)
            const ahead = x * right + y * down
            const aside = Math.abs(x * down) + Math.abs(y * right)
            if (ahead > 0 && aside <= 2 * ahead && ahead + 2 * aside < bestDistance) {
                best = index
                bestDistance = ahead + 2 * aside
            }
        }
        if (best >= 0) {
            pickOnly(entries[best].path)
        }
    }
    function pickOnly(path) {
        pickedPaths = [path]
    }
    function togglePicked(path) {
        pickedPaths = isPicked(path) ? pickedPaths.filter(other => other !== path) : pickedPaths.concat([path])
    }
    function pickNone() {
        pickedPaths = []
    }
    onEntriesChanged: {
        const there = entries.map(entry => entry.path)
        pickedPaths = pickedPaths.filter(path => there.includes(path))
        takeNewFolder()
        settle.restart()
    }

    // --- What is done to files ------------------------------------------------------------

    function run(command, more) {
        if ((command ?? []).length > 0) {
            Quickshell.execDetached(command.concat(more))
        }
    }
    // An executable .desktop file is started, with any files given to it.
    function isLauncher(path) {
        return entries.some(entry => entry.path === path && entry.isLauncher)
    }
    function launch(launcher, files) {
        Quickshell.execDetached(["gio", "launch", launcher].concat(files ?? []))
    }
    Desktops {
        id: desktops
        screenName: icons.screen?.name ?? ""
    }
    // A window about to open belongs to this file's icon.
    function opensFrom(path) {
        const index = entries.findIndex(entry => entry.path === path)
        if (index >= 0) {
            desktops.openFrom(iconX(index), iconY(index), iconSize, iconSize)
        }
    }
    function openPicked() {
        const launchers = pickedPaths.filter(path => isLauncher(path))
        const files = pickedPaths.filter(path => !isLauncher(path))
        for (const launcher of launchers) {
            launch(launcher)
        }
        if (files.length > 0) {
            // Programs open their documents' windows their own way.
            if (entries.some(entry => entry.isFolder && entry.path === files[0])) {
                opensFrom(files[0])
            }
            run(wishes.open_command, files)
        }
    }
    function trashPicked() {
        if (pickedPaths.length > 0) {
            sounds?.play("file-trash")
            run(wishes.trash_command, pickedPaths)
        }
    }
    function duplicatePicked() {
        if (pickedPaths.length > 0) {
            run(wishes.duplicate_command, pickedPaths)
        }
    }

    property string renamingPath: ""
    function startRenaming() {
        if (pickedPaths.length === 1 && (wishes.rename_command ?? []).length > 0) {
            renamingPath = pickedPaths[0]
        }
    }
    function finishRenaming(newName) {
        const path = renamingPath
        renamingPath = ""
        const oldName = path.substring(path.lastIndexOf("/") + 1)
        if (newName !== "" && newName !== oldName) {
            if (putByHand[oldName] !== undefined) {
                const places = Object.assign({}, putByHand)
                places[newName] = places[oldName]
                delete places[oldName]
                userChoices.set("desktop_files", "places", places)
            }
            run(wishes.rename_command, [path, newName])
        }
    }

    // A new folder comes where the menu was asked for it, with its name ready to
    // be typed: once it is in the folder's listing. { middle, before, until }
    property var awaitedFolder: null

    function newFolder(middleX, middleY) {
        awaitedFolder = { middle: Qt.point(middleX, middleY), before: entries.map(entry => entry.path), until: Date.now() + 3000 }
        run(wishes.new_folder_command, [folder, words.new_folder_name ?? "New Folder"])
    }
    function takeNewFolder() {
        if (awaitedFolder === null) {
            return
        }
        const awaited = awaitedFolder
        const made = entries.find(entry => entry.isFolder && !awaited.before.includes(entry.path))
        if (made === undefined && Date.now() < awaited.until) {
            return
        }
        awaitedFolder = null
        if (made === undefined) {
            return
        }
        pickOnly(made.path)
        if (keepsPlaces) {
            movePicked(made.path, awaited.middle.x, awaited.middle.y)
        }
        startRenaming()
    }
    function showInfo(paths) {
        for (const path of paths) {
            opensFrom(path)
            run(wishes.info_command, [path])
        }
    }
    function quickLook() {
        if (pickedPaths.length > 0) {
            run(wishes.quick_look_command, pickedPaths)
        }
    }
    function takeIn(paths) {
        if (paths.length > 0) {
            sounds?.play("file-move")
            run(wishes.move_in_command, [folder].concat(paths))
        }
    }

    // --- The bare desktop: the band, the desktop's menu, dropped files ---------------------

    // The band: where the press was, where the pointer is, and what was picked
    // before it began (kept with Control or Shift).
    property bool banding: false
    property point bandFrom: Qt.point(0, 0)
    property point bandTo: Qt.point(0, 0)
    property var pickedBeforeBand: []
    readonly property rect band: Qt.rect(Math.min(bandFrom.x, bandTo.x), Math.min(bandFrom.y, bandTo.y),
                                         Math.abs(bandTo.x - bandFrom.x), Math.abs(bandTo.y - bandFrom.y))

    function pickInBand() {
        const reach = looks?.picked_reach ?? 4
        const touched = []
        for (let index = 0; index < entries.length; index++) {
            const left = iconX(index) - reach
            const top = iconY(index) - reach
            const side = iconSize + 2 * reach
            const apart = left > band.x + band.width || left + side < band.x
                || top > band.y + band.height || top + side < band.y
            if (!apart) {
                touched.push(entries[index].path)
            }
        }
        pickedPaths = pickedBeforeBand.filter(path => !touched.includes(path)).concat(touched)
    }

    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton | Qt.RightButton

        onPressed: mouse => {
            icons.forceActiveFocus()
            if (mouse.button === Qt.RightButton) {
                icons.pickNone()
                icons.openMenu("desktop", mouse.x, mouse.y)
                return
            }
            const adding = (mouse.modifiers & (Qt.ControlModifier | Qt.ShiftModifier)) !== 0
            icons.pickedBeforeBand = adding ? icons.pickedPaths : []
            if (!adding) {
                icons.pickNone()
            }
            icons.bandFrom = Qt.point(mouse.x, mouse.y)
            icons.bandTo = icons.bandFrom
            icons.banding = true
        }
        onPositionChanged: mouse => {
            if (icons.banding) {
                icons.bandTo = Qt.point(mouse.x, mouse.y)
                icons.pickInBand()
            }
        }
        onReleased: icons.banding = false
    }

    property string carriedPath: ""

    DropArea {
        anchors.fill: parent
        onEntered: drag => {
            if (!DroppedFiles.canDrop(drag)) {
                drag.accepted = false
            }
        }
        onDropped: drop => {
            const paths = DroppedFiles.paths(drop)
            if (paths.length === 0) {
                drop.accepted = false
                return
            }
            // The desktop's own icon dropped here is placed; other files are moved in.
            if (icons.carriedPath !== "" && paths.includes(icons.carriedPath)) {
                icons.movePicked(icons.carriedPath, drop.x, drop.y)
            } else {
                icons.takeIn(paths)
            }
            drop.accept(Qt.MoveAction)
        }
    }

    focus: true
    Keys.onDeletePressed: trashPicked()
    Keys.onEscapePressed: pickNone()
    Keys.onSpacePressed: quickLook()
    Keys.onReturnPressed: startRenaming()
    Keys.onEnterPressed: startRenaming()
    Keys.onPressed: event => {
        const command = (event.modifiers & Qt.ControlModifier) !== 0
        const ways = { [Qt.Key_Left]: [-1, 0], [Qt.Key_Right]: [1, 0], [Qt.Key_Up]: [0, -1], [Qt.Key_Down]: [0, 1] }
        if (command && (event.key === Qt.Key_Down || event.key === Qt.Key_O)) {
            openPicked()
        } else if (!command && ways[event.key] !== undefined) {
            pickToward(...ways[event.key])
        } else {
            return
        }
        event.accepted = true
    }

    // --- The icons -------------------------------------------------------------------------

    FontMetrics {
        id: letters
        font.family: icons.nameFace.family
        font.pixelSize: icons.nameSize
        font.bold: icons.nameFace.bold ?? false
    }

    // A name cut into the lines it may have: whole words as long as they fit,
    // and the last line with its middle left out.
    function linesOf(name) {
        const width = nameWidth
        if (nameLines < 2 || letters.advanceWidth(name) <= width) {
            return [letters.elidedText(name, Text.ElideMiddle, width)]
        }
        let fits = 1
        while (fits < name.length && letters.advanceWidth(name.substring(0, fits + 1).trim()) <= width) {
            fits++
        }
        const space = name.lastIndexOf(" ", fits)
        const end = space > 0 ? space : fits
        return [name.substring(0, end).trim(),
                letters.elidedText(name.substring(end).trim(), Text.ElideMiddle, width)]
    }

    // How much is in a folder, how large a picture is, else the file's size.
    function infoOf(entry) {
        if (entry.items !== undefined) {
            return entry.items === 1 ? words.one_item ?? "1 item"
                                     : (words.items ?? "%1 items").arg(entry.items === 0 ? words.no_items ?? "0" : entry.items)
        }
        if (entry.pictureWidth !== undefined) {
            return entry.pictureWidth + " × " + entry.pictureHeight
        }
        return entry.bytes === undefined ? "" : sizeText(entry.bytes)
    }

    function sizeText(bytes) {
        if (bytes < 1000) {
            return bytes === 0 ? words.no_bytes ?? "0 bytes" : (words.bytes ?? "%1 bytes").arg(bytes)
        }
        const units = ["KB", "MB", "GB", "TB"]
        let amount = bytes / 1000
        let unit = 0
        while (amount >= 999.5 && unit < units.length - 1) {
            amount /= 1000
            unit++
        }
        return Number(amount).toLocaleString(Qt.locale(), "f", unit === 0 ? 0 : unit === 1 ? 1 : 2) + " " + units[unit]
    }

    component NamePlate: Item {
        id: plate
        property string text
        property bool picked: false
        property alias color: label.color
        width: label.implicitWidth + 2 * (icons.nameLooks.padding ?? 6)
        height: icons.plateHeight
        x: icons.namesBeside ? 0 : (parent.width - width) / 2

        Fill {
            visible: plate.picked
            anchors.fill: parent
            fill: icons.nameLooks.picked_background ?? ({ color: "#3a6ea5", radius: 4 })
            themeDirectory: icons.themeDirectory
        }
        Text {
            id: label
            anchors.centerIn: parent
            text: plate.text
            renderType: Text.NativeRendering
            font: letters.font
            // A dark edge under the letters, readable on any picture.
            style: icons.nameLooks.shadow_color !== undefined ? Text.Raised : Text.Normal
            styleColor: ThemeValues.color(icons.nameLooks.shadow_color ?? "#00000000")
        }
    }

    Repeater {
        model: icons.entries

        Item {
            id: fileItem
            required property var modelData
            required property int index
            readonly property bool picked: icons.isPicked(modelData.path)

            x: icons.iconX(index)
            y: icons.iconY(index)
            width: icons.iconSize
            height: icons.iconSize
            Behavior on x {
                enabled: icons.arranging
                NumberAnimation { duration: icons.arrangeMs; easing.type: Easing.BezierSpline; easing.bezierCurve: [0.42, 0, 0.58, 1, 1, 1] }
            }
            Behavior on y {
                enabled: icons.arranging
                NumberAnimation { duration: icons.arrangeMs; easing.type: Easing.BezierSpline; easing.bezierCurve: [0.42, 0, 0.58, 1, 1, 1] }
            }

            Fill {
                readonly property real reach: icons.looks?.picked_reach ?? 4
                visible: fileItem.picked
                anchors.fill: parent
                anchors.margins: -reach
                fill: icons.looks?.picked ?? ({ color: "#00000040", radius: 4 })
                themeDirectory: icons.themeDirectory
            }
            // A picture is shown as itself, small, in the theme's frame; everything
            // else by the icon for its kind.
            readonly property bool isPicture: modelData.icon.startsWith("image-")
            readonly property string iconSource: themeIcons.path(modelData.icon, modelData.genericIcon)
            FramedPicture {
                id: preview
                anchors.fill: parent
                visible: fileItem.isPicture && icons.iconPreview && !failed
                source: fileItem.isPicture && icons.iconPreview ? "file://" + encodeURI(fileItem.modelData.path) : ""
                frame: icons.looks?.preview_frame ?? null
            }
            Image {
                id: picture
                anchors.fill: parent
                // Also for a picture in a format that cannot be read.
                visible: !preview.visible
                sourceSize: Qt.size(width * Screen.devicePixelRatio, height * Screen.devicePixelRatio)
                source: fileItem.iconSource
            }

            // The name on plates of its own, one for each line, and what the
            // item info says below it.
            Column {
                id: namePlate
                readonly property var lines: icons.renamingPath === fileItem.modelData.path
                    ? [] : icons.linesOf(fileItem.modelData.name)
                readonly property string info: icons.itemInfo ? icons.infoOf(fileItem.modelData) : ""
                x: icons.namesBeside ? parent.width + icons.nameGap : (parent.width - width) / 2
                y: icons.namesBeside ? (parent.height - height) / 2 : parent.height + icons.nameGap

                Repeater {
                    model: namePlate.lines

                    NamePlate {
                        required property string modelData
                        text: modelData
                        picked: fileItem.picked
                        color: ThemeValues.color(icons.nameLooks.color ?? "#ffffff")
                    }
                }
                NamePlate {
                    visible: namePlate.info !== ""
                    text: namePlate.info
                    color: ThemeValues.color(icons.nameLooks.info_color ?? icons.nameLooks.color ?? "#ffffff")
                }
            }

            // Drag data: the picked files' addresses, and their paths as plain text for
            // programs that take only text. Qt needs an item to move while dragging.
            Item {
                id: carried
                Drag.active: press.drag.active
                Drag.onActiveChanged: {
                    if (Drag.active) {
                        icons.carriedPath = fileItem.modelData.path
                    }
                }
                Drag.dragType: Drag.Automatic
                Drag.supportedActions: Qt.CopyAction | Qt.MoveAction | Qt.LinkAction
                Drag.mimeData: ({
                    "text/uri-list": icons.pickedPaths.map(path => "file://" + encodeURI(path)).join("\r\n") + "\r\n",
                    "text/plain": icons.pickedPaths.join("\n")
                })
                // What follows the pointer: a snapshot of the icon taken on press, else the
                // icon for the file's kind.
                Drag.imageSource: fileItem.dragPicture !== "" ? fileItem.dragPicture : fileItem.iconSource
                Drag.imageSourceSize: Qt.size(icons.iconSize, icons.iconSize)
                Drag.hotSpot: fileItem.dragPicture !== "" ? fileItem.dragHold
                                                          : Qt.point(icons.iconSize / 2, icons.iconSize / 2)
                Drag.onDragFinished: {
                    x = 0
                    y = 0
                    icons.carriedPath = ""
                }
            }

            property string dragPicture: ""
            property point dragHold: Qt.point(0, 0)
            function takeDragPicture(holdX, holdY) {
                dragHold = Qt.point(Math.max(0, Math.min(width, holdX)), Math.max(0, Math.min(height, holdY)))
                fileItem.grabToImage(result => { fileItem.dragPicture = result.url })
            }

            // Files dropped on a program launcher are given to its program; files
            // dropped on a folder are moved into it.
            DropArea {
                id: fileDrop
                enabled: fileItem.modelData.isLauncher || fileItem.modelData.isFolder
                anchors.fill: parent
                // An icon dragged over itself is left to the desktop, which places it.
                onEntered: drag => {
                    if ((icons.carriedPath !== "" && fileItem.picked) || !DroppedFiles.canDrop(drag)) {
                        drag.accepted = false
                    }
                }
                onDropped: drop => {
                    const paths = DroppedFiles.paths(drop)
                        .filter(path => path !== fileItem.modelData.path)
                    if (paths.length === 0) {
                        drop.accepted = false
                        return
                    }
                    if (fileItem.modelData.isLauncher) {
                        icons.launch(fileItem.modelData.path, paths)
                        drop.accept(Qt.CopyAction)
                    } else {
                        icons.sounds?.play("file-move")
                        icons.run(icons.wishes.move_in_command, [fileItem.modelData.path].concat(paths))
                        drop.accept(Qt.MoveAction)
                    }
                }
            }
            Fill {
                readonly property real reach: icons.looks?.picked_reach ?? 4
                visible: fileDrop.containsDrag
                anchors.fill: parent
                anchors.margins: -reach
                fill: icons.looks?.picked ?? ({ color: "#00000040", radius: 4 })
                themeDirectory: icons.themeDirectory
            }

            MouseArea {
                id: press
                x: Math.min(0, namePlate.x)
                width: Math.max(parent.width, namePlate.x + namePlate.width) - x
                height: Math.max(parent.height, namePlate.y + namePlate.height)
                acceptedButtons: Qt.LeftButton | Qt.RightButton
                drag.target: carried

                onPressed: mouse => {
                    icons.forceActiveFocus()
                    const path = fileItem.modelData.path
                    if (mouse.button === Qt.LeftButton) {
                        const held = mapToItem(fileItem, mouse.x, mouse.y)
                        fileItem.takeDragPicture(held.x, held.y)
                    }
                    if (mouse.button === Qt.RightButton) {
                        // A file that is not picked becomes the only one picked.
                        if (!fileItem.picked) {
                            icons.pickOnly(path)
                        }
                        const place = mapToItem(icons, mouse.x, mouse.y)
                        icons.openFileMenu(path, fileItem.modelData.isFolder, place.x, place.y)
                    } else if ((mouse.modifiers & (Qt.ControlModifier | Qt.ShiftModifier)) !== 0) {
                        icons.togglePicked(path)
                    } else if (!fileItem.picked) {
                        icons.pickOnly(path)
                    }
                }
                // A press on one of several picked files keeps them all picked so they can
                // be dragged together; released without a drag, it picks that file alone.
                onClicked: mouse => {
                    if (mouse.button === Qt.LeftButton
                        && (mouse.modifiers & (Qt.ControlModifier | Qt.ShiftModifier)) === 0) {
                        icons.pickOnly(fileItem.modelData.path)
                    }
                }
                onDoubleClicked: mouse => {
                    if (mouse.button === Qt.LeftButton) {
                        icons.openPicked()
                    }
                }
            }
        }
    }

    Rectangle {
        visible: icons.banding && (icons.band.width > 0 || icons.band.height > 0)
        x: icons.band.x
        y: icons.band.y
        width: icons.band.width
        height: icons.band.height
        color: ThemeValues.color(icons.looks?.band?.color ?? "#ffffff30")
        border.width: icons.looks?.band?.border_width ?? 1
        border.color: ThemeValues.color(icons.looks?.band?.border_color ?? "#ffffff90")
    }

    // --- Typing a new name ----------------------------------------------------------------
    //
    // The field for a new name: Return takes it, Escape or a press elsewhere
    // keeps the old one. It is a window of its own above the desktop because
    // the compositor gives the keyboard on request only to the layers in front,
    // and the background layer gets it only from a press.

    readonly property int renamingIndex: entries.findIndex(entry => entry.path === renamingPath)

    PanelWindow {
        screen: icons.screen
        visible: icons.renamingPath !== "" && icons.renamingIndex >= 0
        anchors {
            left: true
            right: true
            top: true
            bottom: true
        }
        exclusionMode: ExclusionMode.Ignore
        WlrLayershell.layer: WlrLayer.Overlay
        WlrLayershell.keyboardFocus: visible ? WlrKeyboardFocus.Exclusive : WlrKeyboardFocus.None
        WlrLayershell.namespace: "desktop-rename"
        color: "transparent"

        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
            onPressed: icons.finishRenaming("")
        }

        Loader {
            active: parent.visible
            sourceComponent: Rectangle {
                readonly property var field: icons.looks?.name_field ?? ({})
                x: icons.iconX(icons.renamingIndex)
                    + (icons.namesBeside ? icons.iconSize + icons.nameGap : icons.iconSize / 2 - width / 2)
                y: icons.iconY(icons.renamingIndex)
                    + (icons.namesBeside ? (icons.iconSize - height) / 2 : icons.iconSize + icons.nameGap)
                width: Math.max(input.implicitWidth + 10, 60)
                height: icons.plateHeight
                color: ThemeValues.color(field.color ?? "#ffffff")
                border.width: 1
                border.color: ThemeValues.color(field.border_color ?? "#808080")

                TextInput {
                    id: input
                    anchors.centerIn: parent
                    focus: true
                    text: icons.entries[icons.renamingIndex]?.name ?? ""
                    color: ThemeValues.color(parent.field.text_color ?? "#000000")
                    selectionColor: ThemeValues.color(parent.field.selection_color ?? "#b4d5fe")
                    selectedTextColor: color
                    renderType: TextInput.NativeRendering
                    font: letters.font
                    onAccepted: icons.finishRenaming(text)
                    Keys.onEscapePressed: icons.finishRenaming("")
                    // The name without its ending is selected, ready to be typed over; again
                    // when the keyboard arrives, since its arrival clears the selection.
                    function markStem() {
                        const dot = text.lastIndexOf(".")
                        select(0, dot > 0 ? dot : text.length)
                    }
                    Component.onCompleted: {
                        forceActiveFocus()
                        markStem()
                    }
                    onActiveFocusChanged: {
                        if (activeFocus) {
                            markStem()
                        }
                    }
                }
            }
        }
    }

    // --- The menus ---------------------------------------------------------------------------

    property string menuKind: ""
    property point menuAt: Qt.point(0, 0)

    function openMenu(kind, x, y) {
        menuAt = Qt.point(x, y)
        menuKind = kind
    }

    function openFileMenu(path, isFolder, x, y) {
        menuAt = Qt.point(x, y)
        menuKind = "file"
    }

    // The orders the desktop's menu offers, as the folder listing names them,
    // and those it can be put in once.
    readonly property var orders: ["none", "grid", "name", "kind", "opened", "added", "modified", "created", "size", "tags"]
    readonly property var cleanUpOrders: ["name", "kind", "modified", "created", "size", "tags"]
    // Whether the window with the desktop's options is open; who shows it says so.
    property bool optionsShown: false

    readonly property int idNewFolder: 1
    readonly property int idBackground: 2
    readonly property int idOpen: 3
    readonly property int idTrash: 4
    readonly property int idCleanUp: 5
    readonly property int idDuplicate: 6
    readonly property int idRename: 7
    readonly property int idInfo: 8
    readonly property int idOptions: 9
    readonly property int idQuickLook: 10
    readonly property int orderBase: 100
    readonly property int cleanUpBase: 200

    function does(command) {
        return (command ?? []).length > 0
    }

    readonly property var menuItems: {
        // Every field the menu's box reads has to be there.
        const separator = { id: 0, label: "", separator: true, enabled: false,
                            checkable: false, checked: false, shortcut: [], children: [] }
        const entry = (id, label, checked) =>
            ({ id: id, label: label, separator: false, enabled: true,
               checkable: checked !== undefined, checked: checked ?? false, shortcut: [], children: [] })
        const submenu = (label, children) => Object.assign(entry(0, label), { children: children })
        if (menuKind === "file") {
            const items = [entry(idOpen, words.open ?? "Open")]
            items.push(separator)
            if (pickedPaths.length === 1 && does(wishes.rename_command) && words.rename !== "") {
                items.push(entry(idRename, words.rename ?? "Rename"))
            }
            items.push(entry(idTrash, words.trash ?? "Move to Trash"))
            const more = []
            if (does(wishes.info_command)) {
                more.push(entry(idInfo, words.info ?? "Get Info"))
            }
            if (does(wishes.duplicate_command)) {
                more.push(entry(idDuplicate, words.duplicate ?? "Duplicate"))
            }
            if (does(wishes.quick_look_command)) {
                more.push(entry(idQuickLook, (words.quick_look ?? "Quick Look")
                    .replace("%1", pickedPaths.length === 1 ? entries.find(one => one.path === pickedPaths[0])?.name ?? ""
                                                            : (words.items ?? "%1 items").arg(pickedPaths.length))))
            }
            return more.length > 0 ? items.concat([separator], more) : items
        }
        const items = [entry(idNewFolder, words.new_folder ?? "New Folder")]
        if (does(wishes.info_command)) {
            items.push(separator)
            items.push(entry(idInfo, words.info ?? "Get Info"))
        }
        if (does(wishes.background_command)) {
            items.push(separator)
            items.push(entry(idBackground, words.change_background ?? "Change Background…"))
        }
        // The orders are in the menu itself, or in one of their own with a name.
        const inOne = words.sort_by === undefined
        if (inOne) {
            items.push(separator)
        }
        if (words.clean_up !== undefined && (inOne || (keepsPlaces && entries.length > 0))) {
            items.push(entry(idCleanUp, words.clean_up))
            if (words.clean_up_by !== undefined) {
                items.push(submenu(words.clean_up_by, cleanUpOrders
                    .map((order, number) => ({ order: order, number: number }))
                    .filter(one => words["sort_by_" + one.order] !== undefined)
                    .map(one => entry(cleanUpBase + one.number, words["sort_by_" + one.order]))))
            }
        }
        const sorts = []
        for (let number = 0; number < orders.length; number++) {
            const word = words["sort_by_" + orders[number]]
            if (word !== undefined) {
                // What does not sort stands apart.
                if (orders[number - 1] === "grid" && sorts.length > 0) {
                    sorts.push(separator)
                }
                sorts.push(entry(orderBase + number, word, icons.order === orders[number]))
            }
        }
        if (inOne) {
            return items.concat(sorts)
        }
        items.push(submenu(words.sort_by, sorts))
        if (does(wishes.options_command)) {
            items.push(entry(idOptions, optionsShown ? words.hide_options ?? "Hide Options" : words.show_options ?? "Show Options"))
        }
        return items
    }

    function menuChosen(id) {
        const onFile = menuKind === "file"
        menuKind = ""
        if (id === idNewFolder) {
            newFolder(menuAt.x, menuAt.y)
        } else if (id === idInfo) {
            showInfo(onFile ? pickedPaths : [folder])
        } else if (id === idOptions) {
            run(wishes.options_command, [optionsShown ? "hide" : "show"])
        } else if (id === idQuickLook) {
            quickLook()
        } else if (id === idBackground) {
            run(wishes.background_command, [])
        } else if (id === idOpen) {
            openPicked()
        } else if (id === idTrash) {
            trashPicked()
        } else if (id === idCleanUp) {
            cleanUp()
        } else if (id === idDuplicate) {
            duplicatePicked()
        } else if (id === idRename) {
            startRenaming()
        } else if (id >= cleanUpBase) {
            cleanUpBy(cleanUpOrders[id - cleanUpBase])
        } else if (id >= orderBase) {
            if (!offersNone) {
                userChoices.set("desktop_files", "places", ({}))
            }
            beginArranging()
            userChoices.set("desktop_files", "order", orders[id - orderBase])
        }
    }

    MenuOverlay {
        screen: icons.screen
        settings: icons.settings
        open: icons.menuKind !== ""
        items: icons.menuItems
        menuX: Math.max(0, Math.min(icons.menuAt.x, icons.width - menuWidth))
        menuY: Math.max(0, Math.min(icons.menuAt.y, icons.height - menuHeight))
        onChosen: id => icons.menuChosen(id)
        onDismissed: icons.menuKind = ""
    }
}
