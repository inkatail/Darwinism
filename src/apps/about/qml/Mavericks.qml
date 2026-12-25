// OS X 10.9's About This Mac: a text-only toolbar and six pages whose
// sizes and places come from System Information.app's SPInfo*.nib files.
// The compositor draws the 22-pixel title bar above this item; Sea Lion
// joins it to the toolbar (joined_tool_bar_apps in the desktop config).

import QtQuick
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

    // The regular 32-pixel button and the 20-pixel button used on the
    // Support, Service and Memory pages. Overview keeps the theme's small
    // button, whose artwork already has the original's 28-pixel height.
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
    readonly property var miniButtonLooks: ({
        button_height: looks.mini_button_height ?? 20,
        button_padding: looks.button_padding ?? 17,
        button_text_baseline_row: looks.mini_button_text_baseline_row ?? 14,
        text_color: looks.text_color ?? "#000000",
        button_disabled_text_color: looks.button_disabled_text_color ?? "#00000060",
        button: looks.mini_button ?? looks.button ?? ({}),
        button_pressed: looks.mini_button_pressed ?? looks.button_pressed ?? ({}),
        button_disabled: looks.mini_button_disabled ?? looks.button_disabled ?? ({})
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
                ? (root.looks.toolbar ?? ({ gradient: ["#d1d1d1", "#b4b4b4"] }))
                : (root.looks.toolbar_inactive ?? ({ gradient: ["#eeeeee", "#e1e1e1"] }))
        }

        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width
            height: 1
            color: ThemeValues.color(root.host.active
                ? (root.looks.toolbar_border_color ?? "#6a6a6a")
                : (root.looks.toolbar_border_color_inactive ?? "#a6a6a6"))
        }

        Row {
            x: 4
            spacing: 1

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
            anchors.rightMargin: 7
            spacing: 3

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
                fill: ({ image: root.looks.picture ?? "images/about.png" })
            }

            Text {
                x: 305
                y: 25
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
                x: 305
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
                    // at x=306. The value follows its own label, not a fixed column.
                    x: 306
                    y: modelData.top
                    width: 263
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
                        width: Math.max(0, 263 - labelText.implicitWidth - 8)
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
                text: root.word("more", "System Report…")
                enabled: root.hasCommand("more_command")
                onClicked: root.run("more_command")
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

                width: parent.width
                height: 341
                clip: true
                model: Qt.application.screens
                spacing: 0

                delegate: Item {
                    required property var modelData
                    width: displayList.width
                    height: 340

                    Image {
                        x: 77
                        y: 15
                        width: 246
                        height: 174
                        asynchronous: true
                        fillMode: Image.PreserveAspectFit
                        source: root.picture("display_picture", "images/about-display.png")
                    }

                    Rectangle {
                        x: 3
                        y: 209
                        width: 394
                        height: 1
                        color: ThemeValues.color(root.looks.separator_color ?? "#c8c8c8")
                    }

                    Text {
                        x: 27
                        y: 242
                        width: 272
                        height: 19
                        elide: Text.ElideRight
                        text: modelData.name || root.word("display", "Display")
                        color: root.textColor()
                        font.family: root.host.typeFor("about_label").family
                        font.pixelSize: 13
                        font.bold: true
                    }
                    Text {
                        x: 27
                        y: 262
                        width: 272
                        height: 14
                        text: modelData.width + " x " + modelData.height
                        color: root.textColor()
                        font.family: root.host.typeFor("about_value").family
                        font.pixelSize: 11
                    }
                    Text {
                        x: 27
                        y: 282
                        width: 272
                        height: 14
                        elide: Text.ElideRight
                        text: root.fact("graphics")
                        color: root.textColor()
                        font.family: root.host.typeFor("about_value").family
                        font.pixelSize: 11
                    }

                    Shell.PushButton {
                        x: 27
                        y: 311
                        width: 100
                        looks: root.miniButtonLooks
                        fonts: root.host.fonts
                        labelFont: root.host.typeFor("about_button")
                        themeDirectory: root.host.themeDirectory
                        text: root.word("display_manual", "User manual")
                        enabled: root.hasCommand("manual_command")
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
                labelFont: root.host.typeFor("about_button")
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
            height: 494

            ListView {
                id: storageList

                width: parent.width
                height: 435
                clip: true
                model: [root.storageInfo]

                delegate: Item {
                    id: storageDelegate
                    required property var modelData
                    width: 568
                    height: 149

                    Rectangle {
                        width: parent.width
                        height: 1
                        color: ThemeValues.color(root.looks.separator_color ?? "#c8c8c8")
                    }

                    Text {
                        x: 7
                        y: 110
                        width: 110
                        height: 36
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                        text: root.gigabytes(modelData.total_gb) + " GB\n" + root.word("disk", "Disk")
                        color: root.textColor()
                        font.family: root.host.typeFor("about_label").family
                        font.pixelSize: 11
                        font.bold: true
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

                    Rectangle {
                        x: 124
                        y: 32
                        width: 447
                        height: 114
                        radius: 4
                        color: "transparent"
                        border.width: 1
                        border.color: ThemeValues.color(root.looks.separator_color ?? "#a8a8a8")
                    }

                    Text {
                        x: 140
                        y: 46
                        width: 280
                        height: 16
                        elide: Text.ElideRight
                        text: modelData.name || root.word("startup_disk", "Startup Disk")
                        color: root.textColor()
                        font.family: root.host.typeFor("about_label").family
                        font.pixelSize: 13
                        font.bold: true
                    }
                    Text {
                        x: 424
                        y: 46
                        width: 131
                        height: 16
                        horizontalAlignment: Text.AlignRight
                        elide: Text.ElideRight
                        text: root.gigabytes(modelData.available_gb) + " GB " + root.word("free", "Free")
                        color: root.secondaryColor()
                        font.family: root.host.typeFor("about_value").family
                        font.pixelSize: 11
                    }

                    Rectangle {
                        x: 155
                        y: 81
                        width: 348
                        height: 20
                        radius: 2
                        color: ThemeValues.color(root.looks.storage_free_color ?? "#8bc49a")
                        border.width: 1
                        border.color: ThemeValues.color(root.looks.separator_color ?? "#8a8a8a")

                        Rectangle {
                            x: 1
                            y: 1
                            height: parent.height - 2
                            width: Math.max(0, (parent.width - 2) * Math.min(1, Math.max(0,
                                modelData.used_fraction ?? 0)))
                            color: ThemeValues.color(root.looks.storage_used_color ?? "#e5a84b")
                        }
                    }

                    Row {
                        x: 155
                        y: 115
                        spacing: 18

                        Repeater {
                            model: [
                                { label: root.word("other", "Other"), value: storageDelegate.modelData.used_gb,
                                  color: root.looks.storage_used_color ?? "#e5a84b" },
                                { label: root.word("free", "Free"), value: storageDelegate.modelData.available_gb,
                                  color: root.looks.storage_free_color ?? "#8bc49a" }
                            ]

                            Row {
                                required property var modelData
                                spacing: 5

                                Rectangle {
                                    width: 10
                                    height: 10
                                    anchors.verticalCenter: parent.verticalCenter
                                    color: ThemeValues.color(modelData.color)
                                    border.width: 1
                                    border.color: ThemeValues.color(root.looks.separator_color ?? "#8a8a8a")
                                }
                                Text {
                                    text: modelData.label + "  " + root.gigabytes(modelData.value) + " GB"
                                    color: root.textColor()
                                    font.family: root.host.typeFor("about_value").family
                                    font.pixelSize: 11
                                }
                            }
                        }
                    }
                }
            }

            Shell.PushButton {
                x: 450
                y: 450
                width: 122
                looks: root.largeButtonLooks
                fonts: root.host.fonts
                labelFont: root.host.typeFor("about_button")
                themeDirectory: root.host.themeDirectory
                text: root.word("disk_utility", "Disk Utility…")
                enabled: root.hasCommand("storage_command")
                onClicked: root.run("storage_command")
            }
        }

        // --- Memory: SPInfoMemoryView.nib ----------------------------------------

        Item {
            visible: root.host.activeTab === 3
            width: parent.width
            height: 413

            Rectangle {
                x: 40
                y: 20
                width: 99
                height: 55
                radius: 6
                gradient: Gradient {
                    GradientStop { position: 0; color: "#f4f4f4" }
                    GradientStop { position: 1; color: "#c8c8c8" }
                }
                border.width: 1
                border.color: "#8a8a8a"

                Text {
                    anchors.top: parent.top
                    anchors.topMargin: 3
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: root.gigabytes(root.memoryInfo.total_gb) + " GB"
                    color: root.textColor()
                    font.family: root.host.typeFor("about_heading").family
                    font.pixelSize: 18
                    font.bold: true
                }
                Text {
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: 5
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: root.word("installed", "Installed")
                    color: root.textColor()
                    font.family: root.host.typeFor("about_value").family
                    font.pixelSize: 11
                }
            }

            Text {
                x: 179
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
                x: 179
                y: 59
                width: 375
                height: 14
                elide: Text.ElideRight
                text: root.memorySlotSummary()
                color: root.textColor()
                font.family: root.host.typeFor("about_value").family
                font.pixelSize: 11
            }

            Rectangle {
                x: 37
                y: 93
                width: 512
                height: 276
                radius: 4
                color: "transparent"
                border.width: 1
                border.color: ThemeValues.color(root.looks.separator_color ?? "#a8a8a8")
            }

            ListView {
                x: 59
                y: 116
                width: 466
                height: 230
                clip: true
                model: root.memoryInfo.modules ?? []

                delegate: Row {
                    required property var modelData
                    width: 466
                    height: 40
                    spacing: 12

                    Text {
                        width: 130
                        elide: Text.ElideRight
                        text: modelData.name
                        color: root.textColor()
                        font.family: root.host.typeFor("about_label").family
                        font.pixelSize: 11
                        font.bold: true
                    }
                    Text {
                        width: 324
                        elide: Text.ElideRight
                        text: root.moduleDescription(modelData)
                        color: modelData.empty ? root.secondaryColor() : root.textColor()
                        font.family: root.host.typeFor("about_value").family
                        font.pixelSize: 11
                    }
                }
            }

            Shell.PushButton {
                x: 375
                y: 378
                width: 191
                looks: root.miniButtonLooks
                fonts: root.host.fonts
                labelFont: root.host.typeFor("about_button")
                themeDirectory: root.host.themeDirectory
                text: root.word("memory_upgrade", "Memory Upgrade Instructions")
                enabled: root.hasCommand("memory_command")
                onClicked: root.run("memory_command")
            }
        }

        // --- Support: SPInfoDiagnosticView.nib -----------------------------------

        Item {
            visible: root.host.activeTab === 4
            width: parent.width
            height: 310

            Text {
                x: 60
                y: 67
                width: 150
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
                fillMode: Image.PreserveAspectFit
                source: root.picture("os_picture", "images/about-os.png")
            }
            Rectangle {
                x: 47
                y: 142
                width: 492
                height: 1
                color: ThemeValues.color(root.looks.separator_color ?? "#c8c8c8")
            }
            Text {
                x: 60
                y: 221
                width: 150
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

                Shell.PushButton {
                    required property var modelData
                    x: modelData.x
                    y: modelData.y
                    width: modelData.width
                    looks: root.miniButtonLooks
                    fonts: root.host.fonts
                    labelFont: root.host.typeFor("about_button")
                    themeDirectory: root.host.themeDirectory
                    text: modelData.label
                    enabled: root.hasCommand(modelData.command)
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
                x: 161
                y: 27
                width: 398
                height: 112
                wrapMode: Text.WordWrap
                text: root.word("service_text",
                    "Service and support coverage information is not available for this computer.")
                color: root.textColor()
                font.family: root.host.typeFor("about_value").family
                font.pixelSize: 11
            }

            Shell.PushButton {
                x: 193
                y: 153
                width: 281
                looks: root.miniButtonLooks
                fonts: root.host.fonts
                labelFont: root.host.typeFor("about_button")
                themeDirectory: root.host.themeDirectory
                text: root.word("service_status", "Check my service and support coverage status")
                enabled: root.hasCommand("service_status_command")
                onClicked: root.run("service_status_command")
            }
            Shell.PushButton {
                x: 193
                y: 184
                width: 223
                looks: root.miniButtonLooks
                fonts: root.host.fonts
                labelFont: root.host.typeFor("about_button")
                themeDirectory: root.host.themeDirectory
                text: root.word("service_options", "Show my service and repair options")
                enabled: root.hasCommand("service_command")
                onClicked: root.run("service_command")
            }

            Rectangle {
                x: 17
                y: 224
                width: 552
                height: 144
                radius: 4
                color: "transparent"
                border.width: 1
                border.color: ThemeValues.color(root.looks.separator_color ?? "#a8a8a8")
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
                x: 161
                y: 254
                width: 398
                height: 42
                wrapMode: Text.WordWrap
                text: root.word("service_plan_text",
                    "No extended service plan is offered for this computer.")
                color: root.textColor()
                font.family: root.host.typeFor("about_value").family
                font.pixelSize: 11
            }
            Shell.PushButton {
                x: 193
                y: 318
                width: 300
                looks: root.miniButtonLooks
                fonts: root.host.fonts
                labelFont: root.host.typeFor("about_button")
                themeDirectory: root.host.themeDirectory
                text: root.word("service_plan", "Tell me more about the AppleCare Protection Plan")
                enabled: root.hasCommand("service_plan_command")
                onClicked: root.run("service_plan_command")
            }
        }
    }

    function memoryDescription() {
        const slots = Number(memoryInfo.slots ?? 0)
        if (slots === 0) {
            return word("memory_slots_zero", "No user-installable memory slots exist.")
        }
        const reportedKind = memoryInfo.kind || ""
        const kind = ["", "RAM", "Unknown", "Other"].includes(reportedKind)
            ? word("memory_module", "memory") : reportedKind
        if (slots === 1) {
            return word("memory_info_1", "Your Mac contains a single memory slot which accepts\na %1 memory module.")
                .replace("%1", kind)
        }
        return word("memory_info_n", "Your Mac contains %1 memory slots, each of which accepts\na %2 memory module.")
            .replace("%1", slots).replace("%2", kind)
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

    function moduleDescription(module) {
        if (module.empty) {
            return word("memory_empty", "Empty")
        }
        const parts = [gigabytes(module.size_gb) + " GB"]
        if (module.speed) {
            parts.push(module.speed + " MHz")
        }
        if (module.kind) {
            parts.push(module.kind)
        }
        return parts.join("  ")
    }

    component TabButton: Item {
        id: tab

        property int tabIndex: 0
        property string text: ""
        property bool selected: false
        signal chosen()

        width: Math.ceil(label.implicitWidth) + 8
        height: root.toolbarHeight - 4

        Shell.Fill {
            anchors.fill: parent
            visible: tab.selected || area.pressed
            themeDirectory: root.host.themeDirectory
            fill: tab.selected
                ? (root.host.active
                    ? (root.looks.tab_selected ?? ({ gradient: ["#f4f4f4", "#c8c8c8"], radius: 3 }))
                    : (root.looks.tab_selected_inactive ?? root.looks.tab_selected
                        ?? ({ gradient: ["#f4f4f4", "#c8c8c8"], radius: 3 })))
                : (root.looks.tab_pressed ?? ({ color: "#00000018", radius: 3 }))
        }

        Text {
            id: label
            anchors.centerIn: parent
            text: tab.text
            color: root.textColor()
            font.family: root.host.typeFor("about_button").family
            font.pixelSize: root.host.typeFor("about_button").size
        }

        MouseArea {
            id: area
            anchors.fill: parent
            onClicked: tab.chosen()
        }
    }
}
