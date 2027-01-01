// OS X 10.9's About This Mac: a text-only toolbar and six pages whose
// sizes and places come from System Information.app's SPInfo*.nib files.
// The compositor draws the 22-pixel title bar above this item; Sea Lion
// joins it to the toolbar (joined_tool_bar_apps in the desktop config).

import QtQuick
import Darwinism.About 1.0
import "../../../shell" as Shell
import "../../../shell/ThemeValues.js" as ThemeValues

Item {
    id: root

    // Set by Main.qml's Loader as soon as this file has loaded.
    property var host
    readonly property var looks: host ? host.looks : ({})
    readonly property var wishes: host ? host.wishes : ({})
    readonly property var words: wishes.words ?? ({})
    readonly property real toolbarHeight: looks.toolbar_height ?? 20
    readonly property var memoryInfo: host ? host.memoryInfo : ({})
    readonly property var storageInfo: host ? host.storageInfo : ({})
    // Displays' and Storage's buttons have the regular size (the nibs' 13).
    readonly property var largeButtonFont: ({ family: host ? host.typeFor("interface").family : "", size: 13 })
    readonly property bool storageScanning: host ? (host.storageScanning ?? false) : false

    width: host ? host.wantedWidth : 586
    height: host ? host.wantedHeight : 310

    function word(name, fallback) {
        return words[name] ?? fallback
    }

    function fact(name) {
        return host ? host.factFor(name) : ""
    }

    function hasCommand(name) {
        return (wishes[name] ?? []).length > 0
    }

    function run(name) {
        if (host) {
            host.runCommand(wishes[name] ?? [])
        }
    }

    function picture(name, fallback) {
        const relative = looks[name] ?? fallback
        return "file://" + host.themeDirectory + "/" + relative
    }

    function textColor() {
        return ThemeValues.color(looks.text_color ?? "#000000")
    }

    function secondaryColor() {
        return ThemeValues.color(looks.version_color ?? looks.text_color ?? "#666666")
    }

    function gigabytes(value) {
        return Number(Number(value ?? 0).toFixed(1)).toString()
    }

    // NSLocalizedFileSizeDescription(size, 0, flags) exactly as OS X 10.9.5
    // Foundation computes it (verified by decompilation: fraction-digit table
    // [0,0,1,2,2,2,2,2,2] for bytes..YB, decimal base 1000, unit chosen as the
    // first whose value rounded at that unit's precision falls below 1000,
    // NSNumberFormatter decimal style with maximumFractionDigits only
    // (trailing zeros dropped), rounding half-up, grouping separator, and
    // "Zero KB" for nothing). flags bit 0x400000 selects the adaptive
    // ~3-significant-digit mode SPInfoDisk displayName uses for the disk
    // title; every other caller (partition capacity field, legend sizes,
    // report byte sizes) passes flags 0.
    function fileSizeDescription(bytes, adaptive) {
        const value = Number(bytes ?? 0)
        if (!(value > 0)) {
            return word("zero_kb", "Zero KB")
        }
        const units = ["bytes", "KB", "MB", "GB", "TB", "PB", "EB", "ZB", "YB"]
        const fixedDigits = [0, 0, 1, 2, 2, 2, 2, 2, 2]
        const base = 1000
        function digitsFor(v, unit) {
            if (!adaptive) {
                return fixedDigits[unit]
            }
            if (v >= 1e-20 && v < 100) {
                return Math.max(0, 2 - Math.floor(Math.log10(v)))
            }
            return 0
        }
        let unit = 0
        let divisor = 1
        while (unit < units.length - 1) {
            const v = value / divisor
            const scale = Math.pow(10, digitsFor(v, unit))
            // C round() — half away from zero; values here are positive.
            const rounded = Math.round(v * scale) / scale
            if (rounded < base) {
                break
            }
            divisor *= base
            unit++
        }
        const v = value / divisor
        const digits = digitsFor(v, unit)
        const scale = Math.pow(10, digits)
        let text = (Math.round(v * scale) / scale).toFixed(digits)
        if (text.indexOf(".") >= 0) {
            text = text.replace(/0+$/, "").replace(/\.$/, "")
        }
        const parts = text.split(".")
        parts[0] = parts[0].replace(/\B(?=(\d{3})+(?!\d))/g, ",")
        text = parts.join(".")
        const unitName = units[unit]
        return text + " " + (unit === 0 ? word("bytes", "bytes") : unitName)
    }

    // flags = 0: fixed fraction digits (partition capacity field, legend
    // sizes, System Report byte sizes).
    function fileSize(bytes) {
        return fileSizeDescription(bytes, false)
    }

    // flags = 0x440000: adaptive ~3 significant digits, forced decimal base
    // (SPInfoDisk displayName's disk title size).
    function fileSizeAdaptive(bytes) {
        return fileSizeDescription(bytes, true)
    }

    // "%1"/"%2" substitution for the format words below.
    function format2(format, first, second) {
        return String(format).replace("%1", String(first)).replace("%2", String(second))
    }

    // SPInfoDisk displayName's verified format-key tree (binary
    // @0x100009696): _isHybrid > _isOnboardFlash > _isRAID > solid state >
    // plain, the protocol choosing the *_TYPE variant (its length is what
    // the original checks). Only solid state and plain disks have an EXT_*
    // variant for external ones. The
    // size argument is NSLocalizedFileSizeDescription with flags 0x440000
    // (adaptive ~3 significant digits), unlike every other size here.
    function diskTitle(disk) {
        const size = fileSizeAdaptive(disk.total_bytes)
        const typeName = disk.protocol ? String(disk.protocol) : ""
        let key, format
        if (disk.fusion) {
            key = "disk_size_fusion"
            format = "%1\n" + word("fusion_drive", "Fusion Drive")
        } else if (disk.flash) {
            key = "disk_size_flash"
            format = "%1\n" + word("flash_storage", "Flash Storage")
        } else if (disk.raid) {
            key = "disk_size_raid"
            format = "%1\n" + word("raid_storage", "RAID Storage")
        } else if (disk.solid_state) {
            if (typeName) {
                key = "disk_size_type_ssd"
                format = "%1\n" + word("solid_state", "Solid State") + " %2 " + word("drive", "Drive")
            } else {
                key = "disk_size_ssd"
                format = "%1\n" + word("solid_state_drive", "Solid State Drive")
            }
        } else if (typeName) {
            key = "disk_size_type"
            format = "%1\n%2 " + word("disk", "Disk")
        } else {
            key = "disk_size"
            format = "%1\n" + word("disk", "Disk")
        }
        format = word(key, format)
        if (disk.internal === false && !disk.fusion && !disk.flash && !disk.raid) {
            format = word("ext_" + key, "External " + format)
        }
        return format2(format, size, typeName)
    }

    // SPInfoDiskPartition displayName: the volume name when it has one,
    // else "Encrypted Volume" for an encrypted volume, else "Untitled"
    // (the original's key is the typo'd DISC_UNTITLED).
    function partitionTitle(partition) {
        // The startup volume is called as the Finder calls it.
        const name = String(partition.name || (partition.boot ? word("startup_volume", host.factFor("startup_disk")) : ""))
        if (name.length > 0) {
            return name
        }
        return partition.encrypted
            ? word("disk_encrypted", "Encrypted Volume")
            : word("disc_untitled", "Untitled")
    }

    // SPInfoDiskCell layoutSubviews' verified box-height rule: the sum of
    // the partition cells' heights (92 when there are none), replaced by
    // 126 when the stack is shorter than 126 and the disk title's longest
    // line is wider than the title field minus 8. The cell itself is 30
    // points taller than the box, and the box's top sits at y=27.
    function storageBoxHeight(disk) {
        const partitions = disk.partitions ?? []
        let stack = 0
        for (const partition of partitions) {
            stack += 112 // design height; SPInfoPartitionCell layoutSubviews is empty
        }
        if (stack === 0) {
            stack = 92
        }
        let measured = 0
        for (const line of String(diskTitle(disk)).split("\n")) {
            measured = Math.max(measured, storageTitleMetrics.advanceWidth(line))
        }
        return (126 > stack && measured > 121 - 8) ? 126 : stack
    }

    FontMetrics {
        id: storageTitleMetrics
        font.family: root.host ? root.host.typeFor("about_label").family : ""
        font.pixelSize: 11
    }

    // As high as all disks together (SPInfoDisksView layoutSubviews).
    readonly property real storageDocumentHeight: {
        let height = 3
        for (const disk of storageInfo.disks ?? []) {
            height += 30 + storageBoxHeight(disk)
        }
        return height
    }

    // The capacity bar's segments in drawRect:'s order (color indices
    // 0,1,2,3,4,7 — 5 and 6 are unused). Values are fractions of the
    // capacity. "Other" is the used remainder, which the original computes
    // inside drawRect: (setValue:forColorIndex: rejects index 7); the free
    // rest shows the track. A Time Machine volume whose backups count is
    // zero gets the used remainder as Backups instead (verified rule).
    function storageSegments(partition) {
        const capacity = Number(partition.capacity_bytes ?? 0)
        if (!(capacity > 0)) {
            return []
        }
        const used = Number(partition.used_bytes ?? 0)
        const music = Number(partition.music_bytes ?? 0)
        const movies = Number(partition.movies_bytes ?? 0)
        const photos = Number(partition.photos_bytes ?? 0)
        const apps = Number(partition.apps_bytes ?? 0)
        let backups = Number(partition.backups_bytes ?? 0)
        if (backups === 0 && partition.time_machine) {
            backups = Math.max(0, used - music - movies - photos - apps)
        }
        const categories = [
            [music, "storage_audio_color", "#6e9ed4"],
            [movies, "storage_movies_color", "#a25fa5"],
            [photos, "storage_photos_color", "#f58f62"],
            [apps, "storage_apps_color", "#89d263"],
            [backups, "storage_backups_color", "#d281c3"],
        ]
        const segments = []
        let sum = 0
        for (const category of categories) {
            if (category[0] > 0) {
                segments.push({ from: sum / capacity, to: (sum + category[0]) / capacity,
                                color: root.looks[category[1]] ?? category[2] })
                sum += category[0]
            }
        }
        const other = Math.max(0, used - sum)
        if (other > 0) {
            segments.push({ from: sum / capacity, to: (sum + other) / capacity,
                            color: root.looks.storage_other_color ?? "#e7d741" })
        }
        return segments
    }

    // The six legend sizes in column order: the category byte counts and
    // the used remainder for "Other" (scanDone:'s verified formula).
    function storageLegendSizes(partition) {
        const used = Number(partition.used_bytes ?? 0)
        const music = Number(partition.music_bytes ?? 0)
        const movies = Number(partition.movies_bytes ?? 0)
        const photos = Number(partition.photos_bytes ?? 0)
        const apps = Number(partition.apps_bytes ?? 0)
        let backups = Number(partition.backups_bytes ?? 0)
        if (backups === 0 && partition.time_machine) {
            backups = Math.max(0, used - music - movies - photos - apps)
        }
        const other = Math.max(0, used - music - movies - photos - apps - backups)
        return [fileSize(music), fileSize(movies), fileSize(photos),
                fileSize(apps), fileSize(backups), fileSize(other)]
    }

    function displayCellWidth(width, count) {
        if (count === 1) {
            return width - 50
        }
        const half = Math.floor((width - 10) * 0.5)
        return half - (count === 2 ? 20 : 30)
    }

    function displayInitialX(count) {
        return count === 1 || count === 2 ? 20 : 0
    }

    function appleDisplay(screen) {
        const maker = String(screen.manufacturer ?? "").toLowerCase()
        const model = String(screen.model ?? "").toLowerCase()
        return maker.includes("apple") || model.includes("apple")
    }

    function displayName(screen) {
        // SPInfoDisplayDevice displayName: the EDID name, prefixed per the
        // DISP_* keys when it does not already say what it is. The built-in
        // branch (DISP_BUILTIN_*) needs isBuiltIn/isRetina data Qt does not
        // expose, so built-in panels take the external path here.
        const name = String(screen.name ?? "") || word("display", "Display")
        const lower = name.toLowerCase()
        const hasDisplay = lower.includes("display")
        if (appleDisplay(screen) && !lower.includes("apple")) {
            return (hasDisplay
                    ? word("display_apple_name", "Apple %@")
                    : word("display_apple_display_name", "Apple %@ Display"))
                .replace("%@", name)
        }
        if (hasDisplay) {
            return name
        }
        return word("display_name", "%@ Display").replace("%@", name)
    }

    // SPInfoDisplayCell's text container sits at design x=51 in a 400-wide
    // cell and is 306 wide; AppKit splits a width change between the two
    // flexible side margins proportionally to their sizes (51:43), so the
    // container's x is (cellWidth-306)*51/94 and the texts sit 27 inside it.
    function displayContainerX(cellWidth) {
        return (cellWidth - 306) * 51 / 94
    }

    function displayGraphics() {
        const name = fact("graphics")
        if (name === "") {
            return ""
        }
        // DISP_GFX is "%@ %@ graphics". Linux does not expose a reliable
        // VRAM size on every driver, so an unknown second field stays empty
        // rather than borrowing the PCI aperture size.
        return word("display_graphics", "%1 %2 graphics")
            .replace("%1", name).replace("%2", fact("graphics_memory"))
            .replace(/ {2,}/g, " ").trim()
    }

    function displayPicture(screen) {
        if (!appleDisplay(screen)) {
            return picture("generic_display_picture", "images/about-generic-display.png")
        }
        return picture("display_picture", "images/about-display.png")
    }

    function memoryRows(slotCount) {
        switch (slotCount) {
        case 1: return 1
        case 2: return 1
        case 4: return 2
        case 6: return 3
        case 8: return 4
        case 12: return 4
        default: return 0
        }
    }

    function memoryColumns(slotCount) {
        if (slotCount === 1) {
            return 1
        }
        return slotCount === 12 ? 3 : 2
    }

    // SPInfoMemoryView::loadData changes the nib's 413-pixel view by the
    // difference between its 230-pixel slot view and 58*rows-16.
    function memoryPageHeight(slotCount) {
        return 167 + 58 * memoryRows(slotCount)
    }

    // Displays and Storage use the regular 32-pixel button. Overview keeps
    // the theme's small button; link buttons draw their own hover bezel.
    readonly property var largeButtonLooks: ({
        button_height: looks.large_button_height ?? 32,
        button_padding: looks.button_padding ?? 17,
        button_text_baseline_row: looks.large_button_text_baseline_row ?? 19,
        text_color: looks.text_color ?? "#000000",
        button_disabled_text_color: looks.button_disabled_text_color ?? "#00000060",
        button: looks.large_button ?? looks.button ?? ({}),
        button_pressed: looks.large_button_pressed ?? looks.button_pressed ?? ({}),
        button_disabled: looks.large_button_disabled ?? looks.button_disabled ?? ({})
    })
    Rectangle {
        anchors.fill: parent
        color: ThemeValues.color(looks.background ?? "#f7f7f7")
    }

    // --- The toolbar -------------------------------------------------------------

    Item {
        id: toolbar

        width: parent.width
        height: root.toolbarHeight

        Shell.Fill {
            anchors.fill: parent
            themeDirectory: root.host.themeDirectory
            fill: root.host.active
                ? (root.looks.toolbar ?? ({ gradient: ["#d2d2d2", "#bdbdbd"] }))
                : (root.looks.toolbar_inactive ?? ({ gradient: ["#eeeeee", "#e5e5e5"] }))
        }

        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width
            height: 1
            color: ThemeValues.color(root.host.active
                ? (root.looks.toolbar_border_color ?? "#6a6a6a")
                : (root.looks.toolbar_border_color_inactive ?? "#a6a6a6"))
        }
        Rectangle {
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 1
            width: parent.width
            height: 1
            color: ThemeValues.color(root.host.active
                ? (root.looks.toolbar_border_light_color ?? "#00000000")
                : (root.looks.toolbar_border_light_color_inactive ?? "#00000000"))
        }

        Row {
            x: root.looks.toolbar_left_margin ?? 0
            spacing: 0

            Repeater {
                model: 4

                TabButton {
                    required property int index
                    tabIndex: index
                    text: root.host.mavericksTabNames[index]
                    selected: root.host.activeTab === index
                    onChosen: root.host.activeTab = tabIndex
                }
            }
        }

        Row {
            anchors.right: parent.right
            anchors.rightMargin: 4
            spacing: 0

            Repeater {
                model: 2

                TabButton {
                    required property int index
                    tabIndex: index + 4
                    text: root.host.mavericksTabNames[tabIndex]
                    selected: root.host.activeTab === tabIndex
                    onChosen: root.host.activeTab = tabIndex
                }
            }
        }
    }

    Item {
        id: content

        y: root.toolbarHeight
        width: parent.width
        height: parent.height - y

        // --- Overview: SPInfoSystemView.nib, 586 x 290 ---------------------------

        Item {
            visible: root.host.activeTab === 0
            width: parent.width
            height: 290

            Shell.Fill {
                x: 30
                y: 21
                width: 248
                height: 248
                themeDirectory: root.host.themeDirectory
                // SPInfoSystemView.nib's _macIconView scales the picture
                // proportionally up or down and centres it (NSImageCell
                // NSScale 3, NSAlign 0), so it fits inside its frame.
                fill: ({ image: root.looks.picture ?? "images/about.png", fit: "contain" })
            }

            // A text field holds its text 2 in from its frame: so this and the
            // other texts of these pages.
            Text {
                x: 307
                y: 24
                width: 263
                height: 29
                elide: Text.ElideRight
                text: root.fact("computer") || root.word("mac", "Mac")
                color: root.textColor()
                font.family: root.host.typeFor("about_heading").family
                font.pixelSize: 24
                font.bold: true
            }

            Text {
                x: 307
                y: 56
                width: 263
                height: 17
                visible: text !== ""
                elide: Text.ElideRight
                text: root.host.filled(root.wishes.model_line ?? "")
                color: root.secondaryColor()
                font.family: root.host.typeFor("about_value").family
                font.pixelSize: 13
            }

            Repeater {
                model: [
                    { top: 97, label: root.word("processor", "Processor"), value: root.fact("processor") },
                    { top: 123, label: root.word("memory", "Memory"), value: root.fact("memory") },
                    { top: 149, label: root.word("graphics", "Graphics"), value: root.fact("graphics") },
                    { top: 175, label: root.word("serial_number", "Serial Number"),
                        value: root.fact("serial_number") || root.word("unknown", "Unknown") },
                    { top: 201, label: root.word("software", "Software"), value: root.fact("software") }
                ]

                Row {
                    required property var modelData
                    // SPInfoSystemView.nib gives every row one 263-pixel field
                    // at x=306, its text 2 in. The value follows its own label, not a fixed column.
                    x: 308
                    y: modelData.top
                    width: 259
                    height: 14
                    visible: modelData.value !== ""
                    spacing: 8

                    Text {
                        id: labelText
                        width: implicitWidth
                        horizontalAlignment: Text.AlignLeft
                        text: modelData.label
                        color: root.textColor()
                        font.family: root.host.typeFor("about_label").family
                        font.pixelSize: 11
                        font.bold: true
                    }
                    Text {
                        width: Math.max(0, 259 - labelText.implicitWidth - 8)
                        elide: Text.ElideRight
                        text: modelData.value
                        color: root.textColor()
                        font.family: root.host.typeFor("about_value").family
                        font.pixelSize: 11
                    }
                }
            }

            Shell.PushButton {
                x: 303
                y: 238
                width: 114
                looks: root.looks
                fonts: root.host.fonts
                labelFont: root.host.typeFor("about_button")
                themeDirectory: root.host.themeDirectory
                // SPInfoSystemView.nib _reportButton 'System Report…'
                // (ellipsis character), action newReportPressed: — opens
                // the System Report window, not the tabbed one.
                text: root.word("system_report", "System Report…")
                enabled: root.hasCommand("report_command")
                onClicked: root.run("report_command")
            }

            Shell.PushButton {
                x: 419
                y: 238
                width: 125
                looks: root.looks
                fonts: root.host.fonts
                labelFont: root.host.typeFor("about_button")
                themeDirectory: root.host.themeDirectory
                text: root.word("update", "Software Update…")
                enabled: root.hasCommand("update_command")
                onClicked: root.run("update_command")
            }
        }

        // --- Displays: SPInfoDisplayView.nib and SPInfoDisplayCell.nib ------------

        Item {
            visible: root.host.activeTab === 1
            width: parent.width
            height: 387

            ListView {
                id: displayList

                // Inside the scroll view's border (recording).
                y: 1
                width: 592
                height: 341
                clip: true
                model: Qt.application.screens
                orientation: ListView.Horizontal
                spacing: 0
                boundsBehavior: Flickable.StopAtBounds

                header: Item {
                    width: root.displayInitialX(displayList.count)
                    height: 340
                }

                delegate: Item {
                    id: displayDelegate
                    required property var modelData
                    width: root.displayCellWidth(displayList.width, displayList.count)
                    height: 340

                    Image {
                        x: (displayDelegate.width - 246) / 2
                        y: 15
                        width: 246
                        height: 174
                        asynchronous: true
                        fillMode: Image.PreserveAspectFit
                        source: root.displayPicture(modelData)
                    }

                    InfoSeparator {
                        x: 3
                        y: 209
                        width: displayDelegate.width - 6
                        height: 7
                    }

                    Text {
                        x: root.displayContainerX(displayDelegate.width) + 29
                        y: 234
                        width: 272
                        height: 19
                        elide: Text.ElideRight
                        text: root.displayName(modelData)
                        color: root.textColor()
                        font.family: root.host.typeFor("about_label").family
                        font.pixelSize: 16
                        font.bold: true
                    }
                    Text {
                        x: root.displayContainerX(displayDelegate.width) + 29
                        y: 261
                        width: 272
                        height: 14
                        text: modelData.width + " x " + modelData.height
                        color: root.textColor()
                        font.family: root.host.typeFor("about_value").family
                        font.pixelSize: 11
                    }
                    Text {
                        x: root.displayContainerX(displayDelegate.width) + 29
                        y: 281
                        width: 272
                        height: 14
                        elide: Text.ElideRight
                        text: root.displayGraphics()
                        color: root.textColor()
                        font.family: root.host.typeFor("about_value").family
                        font.pixelSize: 11
                    }

                    LinkButton {
                        x: root.displayContainerX(displayDelegate.width) + 27
                        y: 303
                        width: 100
                        height: 20
                        // setDevice: hides the manual link unless the display
                        // is an Apple one and not built in; Qt cannot tell a
                        // built-in panel, so the Apple test is all we have.
                        visible: root.appleDisplay(modelData)
                        text: root.word("display_manual", "User manual")
                        linkEnabled: root.hasCommand("manual_command")
                        onClicked: root.run("manual_command")
                    }
                }
            }

            Text {
                x: 108
                y: 163
                width: 371
                height: 17
                visible: displayList.count === 0
                text: root.word("no_displays", "No displays detected")
                color: root.secondaryColor()
                font.family: root.host.typeFor("about_value").family
                font.pixelSize: 13
            }

            Shell.PushButton {
                x: 393
                y: 343
                width: 183
                looks: root.largeButtonLooks
                fonts: root.host.fonts
                labelFont: root.largeButtonFont
                themeDirectory: root.host.themeDirectory
                text: root.word("displays_preferences", "Displays Preferences…")
                enabled: root.hasCommand("displays_command")
                onClicked: root.run("displays_command")
            }
        }

        // --- Storage: SPInfoHardDiskView.nib and SPInfoPartitionCell.nib -----------

        Item {
            visible: root.host.activeTab === 2
            width: parent.width
            height: parent.height

            ListView {
                id: storageList

                // The scroll view's edges lie outside the page, but for the
                // line below it.
                width: 585
                height: Math.max(0, parent.height - 61)
                clip: true
                model: root.storageInfo.disks ?? []
                boundsBehavior: Flickable.StopAtBounds
                // SPInfoDisksView layoutSubviews 0x100013d5c: the first disk
                // is 5 higher than the page, and 3 are left at the end.
                header: Item { height: -5 }
                footer: Item { height: 8 }

                delegate: Item {
                    id: storageDelegate
                    required property var modelData
                    required property int index

                    // The disk cell's design width is 568 (SPInfoDiskCell.nib),
                    // so with the list at page x=0 the cell spans page
                    // x 0..568, inside the 569-wide doc view.
                    width: 568
                    // SPInfoDiskCell layoutSubviews: cell height = 30 + box.
                    height: 30 + root.storageBoxHeight(modelData)

                    // SPInfoDiskCell drawRect: @0x10000add8 fills the cell
                    // with calibrated white 0.95 (#f2f2f2) before super
                    // draws the subviews.
                    Rectangle {
                        anchors.fill: parent
                        color: ThemeValues.color(root.looks.storage_disk_cell_background ?? "#f4f4f4")
                    }

                    InfoSeparator {
                        visible: storageDelegate.index > 0
                        y: 11
                        width: parent.width
                        height: 6
                    }

                    // _titleField: 11pt regular (the nib's font; setDisk:
                    // changes no fonts), the DISK_SIZE* wording, pinned to
                    // the cell's top at the design y=110.
                    Text {
                        x: 7
                        y: 110
                        width: 121
                        height: 52
                        horizontalAlignment: Text.AlignHCenter
                        lineHeightMode: Text.FixedHeight
                        lineHeight: 14
                        wrapMode: Text.WordWrap
                        text: root.diskTitle(storageDelegate.modelData)
                        color: root.textColor()
                        font.family: root.host.typeFor("about_label").family
                        font.pixelSize: 11
                    }

                    Image {
                        x: 28
                        y: 30
                        width: 80
                        height: 80
                        asynchronous: true
                        fillMode: Image.PreserveAspectFit
                        source: root.picture("disk_picture", "images/about-disk.png")
                    }

                    // _partitionsBox: a borderless NSBox used as the layout
                    // frame (NSBorderType 0 — no border of its own). At the
                    // runtime cell height its top-left y is 27; the
                    // partition cells stack from its top.
                    Item {
                        id: storagePartitionsBox
                        x: 124
                        y: 27
                        width: 447
                        height: root.storageBoxHeight(storageDelegate.modelData)

                        Repeater {
                            model: storageDelegate.modelData.partitions ?? []

                            delegate: Item {
                                id: partitionCell
                                required property var modelData
                                required property int index

                                // SPInfoPartitionCell.nib, design 426x112;
                                // layoutSubviews is empty, so cells keep
                                // their design height and stack by it.
                                x: 0
                                y: index * 112
                                width: 426
                                height: 112

                                property var legendSizes: root.storageLegendSizes(modelData)

                                // The outer NSBox {{10,2},{407,107}}. A
                                // group box (NSBoxType 0) is drawn 3 in
                                // from its frame.
                                Shell.Fill {
                                    visible: root.looks.group_box !== undefined
                                    x: 10
                                    y: 3
                                    width: 407
                                    height: 107
                                    themeDirectory: root.host.themeDirectory
                                    fill: root.looks.group_box ?? ({})
                                }
                                Rectangle {
                                    visible: root.looks.group_box === undefined
                                    x: 13
                                    y: 5
                                    width: 401
                                    height: 101
                                    radius: 4
                                    color: ThemeValues.color(root.looks.storage_box_fill ?? "#00000009")
                                    border.width: 1
                                    border.color: ThemeValues.color(root.looks.storage_box_line_color ?? "#0000001e")
                                }

                                // _titleField, 12pt regular: the volume name.
                                Text {
                                    x: 30
                                    y: 16
                                    width: 171
                                    height: 16
                                    elide: Text.ElideRight
                                    text: root.partitionTitle(partitionCell.modelData)
                                    color: root.textColor()
                                    font.family: root.host.typeFor("about_label").family
                                    font.pixelSize: 12
                                }

                                // _capacityField, 12pt, verified
                                // SPInfoPartitionCell setPartition: @0x1000086a0:
                                // capacity == 0 → empty; locked volume → the
                                // capacity size alone; otherwise
                                // DISK_FREE_CAPACITY ("%1$@ free out of %2$@")
                                // with both sizes through the flags-0
                                // file-size formatter.
                                Text {
                                    x: 197
                                    y: 16
                                    width: 201
                                    height: 16
                                    horizontalAlignment: Text.AlignRight
                                    elide: Text.ElideRight
                                    text: !partitionCell.modelData.capacity_bytes
                                        ? ""
                                        : partitionCell.modelData.locked
                                            ? root.fileSize(partitionCell.modelData.capacity_bytes)
                                            : root.format2(root.word("free_out_of", "%1 free out of %2"),
                                                           root.fileSize(partitionCell.modelData.free_bytes),
                                                           root.fileSize(partitionCell.modelData.capacity_bytes))
                                    color: root.textColor()
                                    font.family: root.host.typeFor("about_value").family
                                    font.pixelSize: 12
                                }

                                // _waitSpinner: startProfiler: shows it with
                                // startAnimation: when the scan begins and
                                // scanDone: stops and hides it on
                                // DiskScanCompleted (verified). It spins while
                                // the background category scan runs.
                                Image {
                                    id: scanSpinner
                                    x: 25
                                    y: 41
                                    width: 16
                                    height: 16
                                    visible: spinning
                                    readonly property bool spinning: root.storageScanning && partitionCell.modelData.scanned !== true
                                    source: root.picture("storage_spinner_picture", "images/spinner.png")

                                    sourceSize: Qt.size(32, 32)
                                    smooth: true
                                    mipmap: true

                                    // CoreUI: twelve steps, 24 of them a second.
                                    Timer {
                                        running: scanSpinner.spinning
                                        interval: 1000 / 24
                                        repeat: true
                                        onTriggered: scanSpinner.rotation = (scanSpinner.rotation + 30) % 360
                                    }
                                }

                                // _capacityBar, SPInfoCapacityBarView
                                // 348x20 — drawRect: @0x10000aeb7 verified
                                // recipe, painted in the view's bottom-left
                                // coordinates (isFlipped=NO) and converted
                                // to the canvas's top-left space: white-0.9
                                // rounded track (r=3); black-0.25 inset
                                // underlay (inset 1,1,W-2,H-1, r=3) that
                                // also clips everything inside it; flat
                                // category segments accumulated from the
                                // inset's left edge (cumulative fractions
                                // of capacity clamped at 1.0); the Other
                                // segment out to percentUsed (clamped at
                                // 1.0); when the bar is not full, the free
                                // portion's opaque white-0.8→0.95
                                // top-to-bottom gloss plus a 1pt black-0.05
                                // boundary line; and always the white-0.2
                                // and black-0.025 inner lines, the 5pt
                                // black-0.33 top inner shadow, the 2pt
                                // black-0.2 right and 3pt black-0.33 left
                                // edge shades, and the 1pt black-0.33
                                // top/bottom and black-0.2 left/right
                                // border lines.
                                Canvas {
                                    x: 43
                                    y: 39
                                    width: 348
                                    height: 20

                                    property var barSegments: root.storageSegments(partitionCell.modelData)
                                    onBarSegmentsChanged: requestPaint()

                                    onPaint: {
                                        var ctx = getContext("2d")
                                        var W = width, H = height
                                        ctx.clearRect(0, 0, W, H)
                                        // bottom-left y -> canvas top-left y
                                        function bly(y, h) { return H - y - h }
                                        function rrect(x, y, w, h, r) {
                                            ctx.beginPath()
                                            ctx.moveTo(x + r, y)
                                            ctx.arcTo(x + w, y, x + w, y + h, r)
                                            ctx.arcTo(x + w, y + h, x, y + h, r)
                                            ctx.arcTo(x, y + h, x, y, r)
                                            ctx.arcTo(x, y, x + w, y, r)
                                            ctx.closePath()
                                        }
                                        var track = ThemeValues.color(root.looks.storage_track_color ?? "#e6e6e6")
                                        var freeTop = ThemeValues.color(root.looks.storage_bar_free_top_color ?? "#cccccc")
                                        var freeBottom = ThemeValues.color(root.looks.storage_bar_free_bottom_color ?? "#f2f2f2")
                                        var shadow = ThemeValues.color(root.looks.storage_bar_shadow_color ?? "#000000")
                                        var highlight = ThemeValues.color(root.looks.storage_bar_highlight_color ?? "#ffffff")
                                        // inset rect, BL (1, 1, W-2, H-1)
                                        var ix = 1, iy = 1, iw = W - 2, ih = H - 1
                                        var cx = ix, cy = bly(iy, ih), cw = iw, ch = ih

                                        // track: rounded rect, white 0.9
                                        ctx.fillStyle = track
                                        rrect(0, 0, W, H, 3)
                                        ctx.fill()

                                        ctx.save()
                                        // inset underlay + clip
                                        rrect(cx, cy, cw, ch, 3)
                                        ctx.fillStyle = "rgba(0,0,0,0.25)"
                                        ctx.fill()
                                        ctx.clip()

                                        // category segments and Other, from
                                        // the inset's left edge; cumulative
                                        // fractions of capacity clamped at 1.0
                                        var x = cx
                                        var sum = 0
                                        var segs = barSegments
                                        for (var i = 0; i < segs.length; i++) {
                                            var to = Math.min(segs[i].to, 1.0)
                                            var w = (cx + cw * to) - x
                                            if (w > 0) {
                                                ctx.fillStyle = ThemeValues.color(segs[i].color)
                                                ctx.fillRect(x, cy, w, ch)
                                                x += w
                                            }
                                            sum = to
                                        }
                                        // free portion (percentUsed clamped
                                        // at 1.0 is the end of the last
                                        // segment; storageSegments' Other
                                        // ends at used/capacity)
                                        if (sum < 1.0) {
                                            var fw = (cx + cw) - x
                                            if (fw > 0) {
                                                var g = ctx.createLinearGradient(0, cy, 0, cy + ch)
                                                g.addColorStop(0.0, freeTop)
                                                g.addColorStop(1.0, freeBottom)
                                                ctx.fillStyle = g
                                                ctx.fillRect(x, cy, fw, ch)
                                                // 1pt black-0.05 boundary line
                                                ctx.fillStyle = "rgba(0,0,0,0.05)"
                                                ctx.fillRect(x, cy, 1, ch)
                                            }
                                        }
                                        // white-0.2 line, BL (ix+2, iy+1, iw-4, 1)
                                        ctx.globalAlpha = 0.2
                                        ctx.fillStyle = highlight
                                        ctx.fillRect(cx + 2, bly(iy + 1, 1), cw - 4, 1)
                                        // black-0.025 line, BL (ix+2, iy+2, iw-4, 1)
                                        ctx.globalAlpha = 0.025
                                        ctx.fillStyle = shadow
                                        ctx.fillRect(cx + 2, bly(iy + 2, 1), cw - 4, 1)
                                        ctx.globalAlpha = 1.0
                                        // 5pt top inner shadow, BL
                                        // (ix+1, iy+ih-5, iw-2, 5), black
                                        // 0.33 at the top fading to clear
                                        var sy = bly(iy + ih - 5, 5)
                                        var g2 = ctx.createLinearGradient(0, sy, 0, sy + 5)
                                        g2.addColorStop(0.0, "rgba(0,0,0,0.33)")
                                        g2.addColorStop(1.0, "rgba(0,0,0,0)")
                                        ctx.fillStyle = g2
                                        ctx.fillRect(cx + 1, sy, cw - 2, 5)
                                        // 2pt right edge shade, BL
                                        // (ix+iw-2, iy, 2, ih), black 0.2 at
                                        // the right fading to clear
                                        var g3 = ctx.createLinearGradient(cx + cw - 2, 0, cx + cw, 0)
                                        g3.addColorStop(0.0, "rgba(0,0,0,0)")
                                        g3.addColorStop(1.0, "rgba(0,0,0,0.2)")
                                        ctx.fillStyle = g3
                                        ctx.fillRect(cx + cw - 2, cy, 2, ch)
                                        // 3pt left edge shade, BL
                                        // (ix, iy, 3, ih), black 0.33 at the
                                        // left fading to clear
                                        var g4 = ctx.createLinearGradient(cx, 0, cx + 3, 0)
                                        g4.addColorStop(0.0, "rgba(0,0,0,0.33)")
                                        g4.addColorStop(1.0, "rgba(0,0,0,0)")
                                        ctx.fillStyle = g4
                                        ctx.fillRect(cx, cy, 3, ch)
                                        // border lines: black 0.33 top and
                                        // bottom, black 0.2 left and right
                                        ctx.fillStyle = "rgba(0,0,0,0.33)"
                                        ctx.fillRect(cx + 1, bly(iy, 1), cw - 2, 1)
                                        ctx.fillRect(cx + 1, bly(iy + ih - 1, 1), cw - 2, 1)
                                        ctx.fillStyle = "rgba(0,0,0,0.2)"
                                        ctx.fillRect(cx, bly(iy + 1, ih - 2), 1, ih - 2)
                                        ctx.fillRect(cx + cw - 1, bly(iy + 1, ih - 2), 1, ih - 2)
                                        ctx.restore()
                                    }
                                }

                                // _infoBox: the six-column legend — 10x10
                                // swatch, Bold-10 name, 9pt size — at the
                                // nib's verified column positions.
                                Item {
                                    x: 33
                                    y: 63
                                    width: 409
                                    height: 38

                                    Repeater {
                                        model: [
                                            { swatch: 9,   name: 23,  nameWidth: 38, size: 24,  label: root.word("audio", "Audio"),
                                              color: root.looks.storage_audio_color ?? "#6e9ed4" },
                                            { swatch: 67,  name: 81,  nameWidth: 44, size: 82,  label: root.word("movies", "Movies"),
                                              color: root.looks.storage_movies_color ?? "#a25fa5" },
                                            { swatch: 128, name: 142, nameWidth: 43, size: 143, label: root.word("photos", "Photos"),
                                              color: root.looks.storage_photos_color ?? "#f58f62" },
                                            { swatch: 191, name: 204, nameWidth: 33, size: 204, label: root.word("apps", "Apps"),
                                              color: root.looks.storage_apps_color ?? "#89d263" },
                                            { swatch: 252, name: 265, nameWidth: 47, size: 265, label: root.word("backups", "Backups"),
                                              color: root.looks.storage_backups_color ?? "#d281c3" },
                                            { swatch: 314, name: 328, nameWidth: 37, size: 327, label: root.word("other", "Other"),
                                              color: root.looks.storage_other_color ?? "#e7d741" },
                                        ]

                                        delegate: Item {
                                            required property var modelData
                                            required property int index
                                            width: 409
                                            height: 38

                                            // SPInfoCapacityBarLabel drawRect:
                                            // @0x10000b9fd (verified): the
                                            // category color from the shared
                                            // color table fills the bounds
                                            // inset by 0.5pt, then the same
                                            // inset rect is stroked with
                                            // black at alpha 0.5 at line
                                            // width 0.5 (+[NSBezierPath
                                            // setDefaultLineWidth:]) -- a
                                            // half-transparent black hairline
                                            // border, not an opaque gray. On
                                            // whole pixels that is an edge
                                            // half covered by the color, with
                                            // half of the line over it.
                                            Rectangle {
                                                id: swatch
                                                readonly property color full: ThemeValues.color(modelData.color)
                                                x: modelData.swatch
                                                y: 7
                                                width: 10
                                                height: 10
                                                color: Qt.rgba(full.r, full.g, full.b, 0.5)
                                                Rectangle {
                                                    anchors.fill: parent
                                                    color: ThemeValues.color(root.looks.storage_swatch_border_color ?? "#00000080")
                                                    opacity: 0.5
                                                }
                                                Rectangle {
                                                    anchors.fill: parent
                                                    anchors.margins: 1
                                                    color: swatch.full
                                                }
                                            }

                                            Text {
                                                x: modelData.name + 2
                                                y: 7
                                                width: modelData.nameWidth
                                                height: 13
                                                elide: Text.ElideRight
                                                text: modelData.label
                                                color: root.textColor()
                                                font.family: root.host.typeFor("about_value").family
                                                font.pixelSize: 10
                                                font.bold: true
                                            }

                                            Text {
                                                x: modelData.size + 2
                                                y: 22
                                                width: 50
                                                height: 12
                                                elide: Text.ElideRight
                                                text: partitionCell.legendSizes[index]
                                                color: root.textColor()
                                                font.family: root.host.typeFor("about_value").family
                                                font.pixelSize: 9
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            Rectangle {
                y: storageList.height
                width: parent.width
                height: 1
                color: ThemeValues.color(root.looks.storage_line_color ?? "#bebebe")
            }
            // The scroll view's border: its left and top sides lie outside the
            // page (SPInfoHardDiskView.nib, {{-1,60},{587,435}}).
            Rectangle {
                x: parent.width - 1
                width: 1
                height: storageList.height
                color: ThemeValues.color(root.looks.storage_line_color ?? "#bebebe")
            }

            Shell.PushButton {
                x: 450
                y: Math.max(0, parent.height - 44)
                width: 122
                looks: root.largeButtonLooks
                fonts: root.host.fonts
                labelFont: root.largeButtonFont
                themeDirectory: root.host.themeDirectory
                text: root.word("disk_utility", "Disk Utility…")
                // 10.9.5 never disables this button: the only setEnabled:
                // call in the whole System Information binary disables the
                // window's miniaturize button under isRunningFromInstaller,
                // and diskUtilPressed: always launches Disk Utility.app
                // (verified). The Linux command stays configurable; without
                // one the click is a clean no-op.
                enabled: true
                onClicked: root.run("storage_command")
            }
        }

        // --- Memory: SPInfoMemoryView.nib ----------------------------------------

        Item {
            id: memoryPage
            visible: root.host.activeTab === 3
            width: parent.width
            height: root.memoryPageHeight(Number(root.memoryInfo.slots ?? 0))

            readonly property int slotCount: Number(root.memoryInfo.slots ?? 0)
            readonly property int rows: root.memoryRows(slotCount)
            readonly property int columns: root.memoryColumns(slotCount)
            readonly property real slotsWidth: 466
            readonly property real tileWidth: columns === 3
                ? (slotsWidth - 32) / 3 : (slotsWidth - 16) / 2

            Item {
                x: 40
                y: 20
                width: 99
                height: 55

                Rectangle {
                    anchors.fill: parent
                    radius: 5
                    gradient: Gradient {
                        GradientStop { position: 0; color: ThemeValues.color(root.looks.memory_badge_top ?? "#299bcc") }
                        GradientStop { position: 1; color: ThemeValues.color(root.looks.memory_badge_bottom ?? "#1a6180") }
                    }
                }
                // A line of 0.5 (the default width Storage's labels leave
                // behind), centered 3 in: a quarter of it on each of the
                // pixels at its two sides.
                Rectangle {
                    x: 2
                    y: 2
                    width: parent.width - 4
                    height: parent.height - 4
                    radius: 4
                    color: "transparent"
                    opacity: 0.25
                    border.width: 2
                    border.color: ThemeValues.color(root.looks.memory_badge_border ?? "#ffffffe6")
                }

                Text {
                    x: 5
                    y: 10
                    width: 89
                    height: 22
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    elide: Text.ElideRight
                    text: root.gigabytes(root.memoryInfo.total_gb) + " GB"
                    color: ThemeValues.color(root.looks.memory_badge_text ?? "#ffffff")
                    font.family: root.host.typeFor("about_heading").family
                    font.pixelSize: 18
                    // SPInfoMemoryBadgeView.nib archives _memTotalText as
                    // .LucidaGrandeUI 18 REGULAR (NSfFlags 1044, bit 0 clear);
                    // a bold face would archive as .LucidaGrandeUI-Bold.
                }
                Text {
                    x: 5
                    y: 31
                    width: 89
                    height: 14
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    text: root.word("installed", "Installed")
                    color: ThemeValues.color(root.looks.memory_badge_text ?? "#ffffff")
                    font.family: root.host.typeFor("about_value").family
                    font.pixelSize: 11
                }
            }

            Text {
                x: 181
                y: 22
                width: 375
                height: 28
                wrapMode: Text.WordWrap
                text: root.memoryDescription()
                color: root.textColor()
                font.family: root.host.typeFor("about_value").family
                font.pixelSize: 11
            }
            Text {
                x: 181
                y: 59
                width: 375
                height: 14
                elide: Text.ElideRight
                text: root.memorySlotSummary()
                color: root.textColor()
                font.family: root.host.typeFor("about_value").family
                font.pixelSize: 11
            }

            Shell.Fill {
                visible: root.looks.group_box !== undefined
                x: 37
                y: 93
                width: 512
                height: 58 * memoryPage.rows + 30
                themeDirectory: root.host.themeDirectory
                fill: root.looks.group_box ?? ({})
            }
            Rectangle {
                visible: root.looks.group_box === undefined
                x: 37
                y: 93
                width: 512
                height: 58 * memoryPage.rows + 30
                radius: 4
                color: "transparent"
                border.width: 1
                border.color: ThemeValues.color(root.looks.separator_color ?? "#a8a8a8")
            }

            Item {
                x: 60
                y: 115
                width: memoryPage.slotsWidth
                height: Math.max(0, 58 * memoryPage.rows - 16)
                clip: true

                Repeater {
                    model: memoryPage.rows > 0 ? (root.memoryInfo.modules ?? []) : []

                    delegate: Item {
                        id: moduleTile
                        required property var modelData
                        required property int index

                        readonly property int column: Math.floor(index / memoryPage.rows)
                        readonly property int row: index % memoryPage.rows
                        x: memoryPage.columns === 1
                            ? (memoryPage.slotsWidth - memoryPage.tileWidth) / 2
                            : column * (memoryPage.tileWidth + 16)
                        y: row * 58
                        width: memoryPage.tileWidth
                        height: 42

                        Rectangle {
                            x: 1
                            y: 1
                            width: parent.width - 2
                            height: parent.height - 2
                            radius: 5
                            color: ThemeValues.color(moduleTile.modelData.empty
                                ? (root.looks.memory_slot_empty_fill ?? "#ffffff")
                                : (root.looks.memory_slot_fill ?? "#919191"))
                            border.width: moduleTile.modelData.empty ? 2 : 0
                            border.color: ThemeValues.color(root.looks.memory_slot_empty_border ?? "#919191")
                            // QML has no dashed Rectangle border; canvas below
                            // draws the original [5, 2] dash pattern instead.
                            visible: !moduleTile.modelData.empty
                        }
                        Canvas {
                            anchors.fill: parent
                            visible: moduleTile.modelData.empty
                            onPaint: {
                                const context = getContext("2d")
                                const left = 1
                                const top = 1
                                const right = width - 1
                                const bottom = height - 1
                                const radius = 5
                                context.clearRect(0, 0, width, height)
                                context.beginPath()
                                context.moveTo(left + radius, top)
                                context.lineTo(right - radius, top)
                                context.quadraticCurveTo(right, top, right, top + radius)
                                context.lineTo(right, bottom - radius)
                                context.quadraticCurveTo(right, bottom, right - radius, bottom)
                                context.lineTo(left + radius, bottom)
                                context.quadraticCurveTo(left, bottom, left, bottom - radius)
                                context.lineTo(left, top + radius)
                                context.quadraticCurveTo(left, top, left + radius, top)
                                context.closePath()
                                context.fillStyle = ThemeValues.color(root.looks.memory_slot_empty_fill ?? "#ffffff")
                                context.fill()
                                context.strokeStyle = ThemeValues.color(root.looks.memory_slot_empty_border ?? "#919191")
                                context.lineWidth = 2
                                context.setLineDash([5, 2])
                                context.stroke()
                            }
                        }
                        Text {
                            x: 8
                            y: 1
                            width: parent.width - 16
                            height: parent.height - 2
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                            elide: Text.ElideRight
                            text: moduleTile.modelData.empty
                                ? root.word("memory_empty", "Empty")
                                : root.gigabytes(moduleTile.modelData.size_gb) + " GB"
                            color: ThemeValues.color(moduleTile.modelData.empty
                                ? (root.looks.memory_slot_empty_text ?? "#aaaaaa")
                                : (root.looks.memory_slot_text ?? "#ffffff"))
                            font.family: root.host.typeFor("about_value").family
                            font.pixelSize: 16
                        }
                    }
                }
            }

            LinkButton {
                objectName: "memoryLinkButton"
                x: 375
                y: memoryPage.height - 35
                width: 191
                height: 20
                text: root.word("memory_upgrade", "Memory Upgrade Instructions")
                linkEnabled: root.hasCommand("memory_command")
                onClicked: root.run("memory_command")
            }
        }

        // --- Support: SPInfoDiagnosticView.nib -----------------------------------

        Item {
            visible: root.host.activeTab === 4
            width: parent.width
            height: 310

            Text {
                x: 62
                y: 67
                width: 92
                height: 14
                text: root.word("os_resources", "OS X Resources")
                color: root.textColor()
                font.family: root.host.typeFor("about_label").family
                font.pixelSize: 11
                font.bold: true
            }
            Image {
                x: 211
                y: 26
                width: 128
                height: 96
                // As large as it is: its cell only scales down (recording).
                fillMode: Image.Pad
                source: root.picture("resources_picture", "images/about-resources.png")
            }
            InfoSeparator {
                x: 47
                y: 142
                width: 492
                height: 4
            }
            Text {
                x: 62
                y: 221
                width: 126
                height: 14
                text: root.word("mac_resources", "Macintosh Resources")
                color: root.textColor()
                font.family: root.host.typeFor("about_label").family
                font.pixelSize: 11
                font.bold: true
            }
            Image {
                x: 211
                y: 180
                width: 128
                height: 96
                fillMode: Image.PreserveAspectFit
                source: root.picture("picture", "images/about.png")
            }

            Repeater {
                model: [
                    { x: 367, y: 46, width: 99, label: root.word("help_center", "Help Center"),
                      command: "help_command" },
                    { x: 367, y: 82, width: 104, label: root.word("os_support", "OS X Support"),
                      command: "os_support_command" },
                    { x: 367, y: 182, width: 99, label: root.word("user_manual", "User Manual"),
                      command: "manual_command" },
                    { x: 367, y: 218, width: 107, label: root.word("specifications", "Specifications"),
                      command: "specifications_command" },
                    { x: 367, y: 253, width: 130, label: root.word("hardware_support", "Hardware Support"),
                      command: "hardware_support_command" }
                ]

                LinkButton {
                    required property var modelData
                    x: modelData.x
                    y: modelData.y
                    width: modelData.width
                    height: 20
                    text: modelData.label
                    linkEnabled: root.hasCommand(modelData.command)
                    onClicked: root.run(modelData.command)
                }
            }
        }

        // --- Service: SPInfoAppleCareView.nib ------------------------------------

        Item {
            visible: root.host.activeTab === 5
            width: parent.width
            height: 372

            Image {
                x: 50
                y: 35
                width: 64
                height: 64
                fillMode: Image.PreserveAspectFit
                source: root.picture("service_picture", "images/about-service.png")
            }
            Text {
                x: 163
                y: 27
                width: 394
                height: 112
                wrapMode: Text.WordWrap
                lineHeightMode: Text.FixedHeight
                lineHeight: 14
                // SPInfoAppleCareView.nib's main text field, verbatim.
                text: root.word("service_text",
                    "Every Mac comes with a one-year limited warranty and up to 90 days of complimentary telephone technical support.\n\nIf you have purchased an AppleCare Protection Plan, your coverage is extended to three years from your computer's original purchase date.\n\nEven if your coverage has expired, you may still be able to pay for any repairs you need through an Apple-authorized technician.")
                color: root.textColor()
                font.family: root.host.typeFor("about_value").family
                font.pixelSize: 11
            }

            LinkButton {
                x: 193
                y: 153
                width: 281
                height: 20
                text: root.word("service_status", "Check my service and support coverage status")
                linkEnabled: root.hasCommand("service_status_command")
                onClicked: root.run("service_status_command")
            }
            LinkButton {
                x: 193
                y: 184
                width: 223
                height: 20
                text: root.word("service_options", "Show my service and repair options")
                linkEnabled: root.hasCommand("service_command")
                onClicked: root.run("service_command")
            }

            // SPInfoAppleCareView.nib's _appleCareBox is an NSBox with
            // NSBorderType 0 — no border and no fill — so nothing is drawn
            // here; its children are positioned box-content-relative.
            InfoSeparator {
                x: 45
                y: 227
                width: 496
                height: 1
            }
            Image {
                x: 18
                y: 237
                width: 128
                height: 128
                fillMode: Image.PreserveAspectFit
                source: root.picture("applecare_picture", "images/about-applecare.png")
            }
            Text {
                x: 163
                y: 254
                width: 394
                height: 42
                wrapMode: Text.WordWrap
                lineHeightMode: Text.FixedHeight
                lineHeight: 14
                // SPInfoAppleCareView.nib's box text field, verbatim.
                text: root.word("service_plan_text",
                    "At any time within your initial one-year warranty period, you can extend your service coverage up to three years from your computer's original purchase date with the AppleCare Protection Plan.")
                color: root.textColor()
                font.family: root.host.typeFor("about_value").family
                font.pixelSize: 11
            }
            LinkButton {
                x: 193
                y: 318
                width: 300
                height: 20
                text: root.word("service_plan", "Tell me more about the AppleCare Protection Plan")
                linkEnabled: root.hasCommand("service_plan_command")
                onClicked: root.run("service_plan_command")
            }
        }
    }

    function memoryModuleType() {
        const reportedKind = String(memoryInfo.kind ?? "")
        const generic = ["", "ram", "unknown", "other", "memory"].includes(reportedKind.toLowerCase())
        const kind = generic ? "" : reportedKind
        const reportedSpeed = String(memoryInfo.speed ?? "")
        const speed = reportedSpeed === "" ? "" : reportedSpeed + " MHz"
        return [speed, kind].filter(part => part !== "").join(" ")
    }

    function memoryDescription() {
        const slots = Number(memoryInfo.slots ?? 0)
        if (slots === 0) {
            return word("memory_slots_zero", "No user-installable memory slots exist.")
        }
        const type = memoryModuleType()
        if (slots === 1) {
            const description = word("memory_info_1", "Your Mac contains a single memory slot which accepts\na %1 memory module.")
            return type === "" ? description.replace("a %1 memory module", "a memory module")
                               : description.replace("%1", type)
        }
        const description = word("memory_info_n", "Your Mac contains %1 memory slots, each of which accepts\na %2 memory module.")
            .replace("%1", slots)
        return type === "" ? description.replace("a %2 memory module", "a memory module")
                           : description.replace("%2", type)
    }

    function memorySlotSummary() {
        const used = Number(memoryInfo.used ?? 0)
        const available = Number(memoryInfo.available ?? 0)
        if (used === 0 && available === 0) {
            return ""
        }
        if (used === 0 && available === 1) {
            return word("memory_slot_1", "1 memory slot available")
        }
        if (used === 0) {
            return word("memory_slots_n", "%1 memory slots available").replace("%1", available)
        }
        if (available === 0) {
            return word("memory_slots_full", "All memory slots are currently in use.")
        }
        if (used === 1 && available === 1) {
            return word("memory_slots_1_1", "1 memory slot in use, 1 available")
        }
        if (used === 1) {
            return word("memory_slots_1_n", "1 memory slot in use, %1 available").replace("%1", available)
        }
        if (available === 1) {
            return word("memory_slots_n_1", "%1 memory slots in use, 1 available").replace("%1", used)
        }
        return word("memory_slots_n_n", "%1 memory slots in use, %2 available")
            .replace("%1", used).replace("%2", available)
    }

    component LinkButton: Item {
        id: link

        property string text: ""
        property bool linkEnabled: true
        signal clicked()

        readonly property bool pressed: area.pressed && link.linkEnabled
        readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft

        Rectangle {
            anchors.fill: parent
            radius: 10
            visible: link.linkEnabled && (area.containsMouse || link.pressed)
            color: ThemeValues.color(link.pressed
                ? (root.looks.link_pressed_background ?? "#808080")
                : (root.looks.link_hover_background ?? "#d3d3d3"))
        }

        // SPInfoLinkButton drawInteriorWithFrame: @0x10000c799 [VERIFIED —
        // decompilation]: in LTR the arrow image is drawn at origin.x + 3
        // (LEFT of the text) and the text at origin.x + 21 (3 + 14 + 3 + 1).
        // In RTL the image is at the right edge and the text to its left.
        // The image is Arrow_Right (pointing toward the text) for LTR,
        // Arrow_Left for RTL; _Selected when pressed. The content is
        // left-aligned (LTR) / right-aligned (RTL), not centred.
        Item {
            anchors.fill: parent

            Image {
                x: link.rightToLeft ? parent.width - 3 - 14 : 3
                y: 3
                width: 14
                height: 14
                opacity: link.linkEnabled ? 1 : 0.5
                fillMode: Image.PreserveAspectFit
                source: root.picture(
                    link.rightToLeft ? "link_arrow_left" : "link_arrow_right",
                    link.rightToLeft ? "images/about-arrow-left.png" : "images/about-arrow-right.png")
                visible: !link.pressed
            }
            Image {
                x: link.rightToLeft ? parent.width - 3 - 14 : 3
                y: 3
                width: 14
                height: 14
                fillMode: Image.PreserveAspectFit
                source: root.picture(
                    link.rightToLeft ? "link_arrow_left_selected" : "link_arrow_right_selected",
                    link.rightToLeft ? "images/about-arrow-left-selected.png" : "images/about-arrow-right-selected.png")
                visible: link.pressed
            }
            Text {
                x: link.rightToLeft ? 0 : 21
                width: link.rightToLeft ? parent.width - 21 : parent.width - 21
                anchors.verticalCenter: parent.verticalCenter
                horizontalAlignment: link.rightToLeft ? Text.AlignRight : Text.AlignLeft
                text: link.text
                color: link.pressed
                    ? ThemeValues.color(root.looks.link_pressed_text ?? "#ffffff")
                    : (link.linkEnabled ? root.textColor()
                        : ThemeValues.color(root.looks.link_disabled_text ?? "#808080"))
                font.family: root.host.typeFor("about_button").family
                font.pixelSize: root.host.typeFor("about_button").size
                font.hintingPreference: Font.PreferNoHinting
                renderType: Text.NativeRendering
            }
        }

        MouseArea {
            id: area
            anchors.fill: parent
            enabled: link.linkEnabled
            hoverEnabled: true
            onClicked: link.clicked()
        }
    }

    component TabButton: Item {
        id: tab

        property int tabIndex: 0
        property string text: ""
        property bool selected: false
        signal chosen()

        // Where the label begins: in the middle, or where the theme says.
        readonly property real labelLeft: root.looks.tab_label_left ?? (width - label.width) / 2
        readonly property bool whitened: area.pressed && root.looks.tab_label_pressed_color !== undefined

        // From the middle to where the theme's line for the letters is.
        readonly property real labelShift: root.looks.tab_label_baseline !== undefined
            ? root.looks.tab_label_baseline - (height - label.height) / 2 - label.baselineOffset : 0

        TextMetrics {
            id: measured
            font: label.font
            text: tab.text
        }

        // AppKit's label cell adds 2 at each side of the text, and its
        // toolbar metrics 3 more (defaultAquaMetrics, 0xa45330).
        width: Math.ceil(measured.advanceWidth + 4) + 6
        height: root.toolbarHeight

        // SPInfoWindow.nib uses an NSToolbar with label-only, selectable
        // items (displayMode 3), not the App Store's rounded segmented
        // control. Verified against AppKit 10.9.5 disassembly
        // (docs/re/RE_SPEC_SystemInformation_About.md U2b): this window
        // (styleMask 0x1007, plain NSWindow) takes the Leopard path, so
        // AppKit draws the selection with CoreUI's ToolbarItemWell widget
        // at state "normal" (active window) or "inactive"
        // (window._hasActiveAppearanceIgnoringKeyFocus == NO). CoreUI
        // draws that well procedurally — five full-height strips, 1pt edge
        // columns, 1pt inner columns and a middle fill that stretches,
        // each a vertical gradient clear at the top and bottom and
        // darkest halfway down, the inactive window's ramps at half the
        // alpha — so ToolbarWellItem paints it from the theme's tab_well_*
        // colours. Themes without those keys (plain, or imported before
        // they existed) keep the older art below.
        ToolbarWellItem {
            width: parent.width
            height: root.looks.tab_well_height ?? parent.height
            visible: tab.selected && root.looks.tab_well_edge_mid !== undefined
            edgeEnd: ThemeValues.color(root.looks.tab_well_edge_end ?? "#00000000")
            edgeMid: ThemeValues.color(root.host.active
                ? (root.looks.tab_well_edge_mid ?? "#00000000")
                : (root.looks.tab_well_edge_mid_inactive ?? root.looks.tab_well_edge_mid ?? "#00000000"))
            innerEnd: ThemeValues.color(root.looks.tab_well_inner_end ?? "#00000000")
            innerMid: ThemeValues.color(root.host.active
                ? (root.looks.tab_well_inner_mid ?? "#00000000")
                : (root.looks.tab_well_inner_mid_inactive ?? root.looks.tab_well_inner_mid ?? "#00000000"))
            middleEnd: ThemeValues.color(root.looks.tab_well_middle_end ?? "#00000000")
            middleMid: ThemeValues.color(root.host.active
                ? (root.looks.tab_well_middle_mid ?? "#00000000")
                : (root.looks.tab_well_middle_mid_inactive ?? root.looks.tab_well_middle_mid ?? "#00000000"))
        }
        Shell.Fill {
            anchors.fill: parent
            visible: tab.selected && root.looks.tab_well_edge_mid === undefined
                && root.host.active && root.looks.tab_selected !== undefined
            themeDirectory: root.host.themeDirectory
            fill: root.looks.tab_selected ?? ({})
        }
        Rectangle {
            anchors.fill: parent
            visible: tab.selected && root.looks.tab_well_edge_mid === undefined
                && (!root.host.active || root.looks.tab_selected === undefined)
            gradient: Gradient {
                GradientStop {
                    position: 0
                    color: root.host.active
                        ? (root.looks.tab_selected_top ?? "#c4c4c4")
                        : (root.looks.tab_selected_inactive_top ?? "#e2e2e2")
                }
                GradientStop {
                    position: 1
                    color: root.host.active
                        ? (root.looks.tab_selected_bottom ?? "#bababa")
                        : (root.looks.tab_selected_inactive_bottom ?? "#dcdcdc")
                }
            }

            Rectangle {
                anchors.left: parent.left
                width: 1
                height: parent.height
                color: ThemeValues.color(root.looks.tab_selected_border ?? "#a6a6a6")
            }
            Rectangle {
                anchors.right: parent.right
                width: 1
                height: parent.height
                color: ThemeValues.color(root.looks.tab_selected_border ?? "#a6a6a6")
            }
        }
        // Pressed state, verified against AppKit 10.9.5 (RE_SPEC U5):
        // mouseDown: -> _setHighlighted:pieces:forItemAtIndex:displayNow:
        // sets the label cell's highlighted flag (NSCell _cFlags bit 1,
        // cellAttribute:5), and _NSToolbarItemViewerLabelCell
        // drawInteriorWithFrame:inView: @0x758f3f then draws the text
        // inside saveGraphicsState/restoreGraphicsState with
        // __NSSetToolbarLabelShadowTextAttributes @0x758db3 applied --
        // a CGStyle shadow (CGStyleCreateShadow) whose AppKit template
        // encodes a black shadow at alpha 1-0.3, offset magnitude 1.0
        // toward -90 degrees (1pt below the glyphs in the view's y-up
        // drawing space) and blur 1.0. _highlightColorForCell:
        // @0x75eddd returns nil, so the original draws NO pressed
        // background -- only the text shadow. The port approximates the
        // blurred shadow with a hard 1pt-down copy of the label.
        Text {
            x: tab.labelLeft
            anchors.verticalCenter: parent.verticalCenter
            anchors.verticalCenterOffset: tab.labelShift + 1
            text: tab.text
            color: ThemeValues.color(root.looks.tab_label_shadow_color ?? "#00000066")
            font.family: label.font.family
            font.pixelSize: root.host.typeFor("about_button").size
            visible: area.pressed
        }

        // The label's light emboss, a copy 1pt below the glyphs, as
        // AppKit's toolbar label attributes draw 10.9's tab labels
        // (RE_SPEC U7.3). Themes without tab_label_emboss_color
        // (plain) draw no emboss.
        Text {
            x: tab.labelLeft
            anchors.verticalCenter: parent.verticalCenter
            anchors.verticalCenterOffset: tab.labelShift + 1
            text: tab.text
            color: ThemeValues.color(root.looks.tab_label_emboss_color ?? "#00000000")
            font.family: label.font.family
            font.pixelSize: root.host.typeFor("about_button").size
            visible: root.looks.tab_label_emboss_color !== undefined && !tab.whitened
        }

        Text {
            id: label
            x: tab.labelLeft
            anchors.verticalCenter: parent.verticalCenter
            anchors.verticalCenterOffset: tab.labelShift
            text: tab.text
            color: tab.whitened ? ThemeValues.color(root.looks.tab_label_pressed_color)
                : root.looks.tab_label_color !== undefined ? ThemeValues.color(root.looks.tab_label_color) : root.textColor()
            // The system's own face: its letters are narrower than Lucida
            // Grande's.
            font.family: root.host.typeFor("interface").family
            font.pixelSize: root.host.typeFor("about_button").size
        }

        MouseArea {
            id: area
            anchors.fill: parent
            onClicked: tab.chosen()
        }
    }
}
