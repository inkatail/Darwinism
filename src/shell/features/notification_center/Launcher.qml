// The button at the top of the "launcher" list: which program it opens, how the
// top is drawn, and the sheet to choose the program. Kept under [classic]
// launch_button and browser; choose_launch_button brings the sheet up.

import QtQuick
import Quickshell
import Quickshell.Io
import Quickshell.Wayland

Scope {
    id: root

    required property var settings
    required property var userChoices
    property var screen: null

    readonly property string themeDirectory: settings.theme_directory
    // Pictures an imported look brings; without them the top is drawn plainly.
    readonly property string imagesDirectory: "app-assets/classic-images/"
    readonly property var chosen: ({
        launch_button: userChoices.value("classic", "launch_button") ?? "Music",
        browser: userChoices.value("classic", "browser") ?? "",
        choose_launch_button: userChoices.value("classic", "choose_launch_button") ?? false
    })
    readonly property var words: ({
        show_alerts: "Show Alerts and Banners",
        on: "ON",
        off: "OFF",
        launch: "Click to Open %1"
    })
    readonly property string fontFamily:
        settings?.theme?.fonts?.panel?.family ?? settings?.theme?.fonts?.interface?.family ?? "Lucida Grande"
    readonly property var looks: ({
        switch_row_height: 50, switch_row_text_left: 34, switch_row_text_color: "#ffffff",
        switch_row_text_shadow: "#00000099", switch_right: 11, switch_top: 15, switch_width: 64,
        switch_height: 21, button_row_height: 42, button_side: 25, button_top: 9, button_height: 24,
        button_icon_size: 16, button_icon_gap: 5, button_text_color: "#b4b6bb",
        button_text_pressed_color: "#ffffff", button_text_shadow: "#00000080",
        font_family: fontFamily, font_size: 12, menu_background: "#f2f2f2f5",
        menu_text_color: "#000000", menu_highlight: "#3d80df", menu_highlight_text: "#ffffff",
        menu_row_height: 22, menu_radius: 5, notification_list_top_height: 92
    })
    readonly property var asExtension: ({
        classicImagesDir: themeDirectory + "/app-assets/classic-images",
        looks: looks,
        settings: chosen,
        manifest: { words: words }
    })
    // Over the theme's [notifications.list].
    readonly property var listLooks: ({
        width: 300,
        background: linen.status === Image.Ready
            ? { image: imagesDirectory + "list-linen.png", fit: "cover" } : { color: "#2c333a" },
        edge_shadow: ["#2c3035", "#33383f", "#3e434c", "#45495a"],
        show_heading: false,
        text_color: "#ffffff"
    })
    Image {
        id: linen
        source: "file://" + root.themeDirectory + "/" + root.imagesDirectory + "list-linen.png"
    }

    readonly property var choices: [
        { name: "iTunes", ids: ["darwinism-itunes", "itunes"] },
        { name: "Discord", ids: ["discord", "com.discordapp.Discord", "vesktop", "dev.vencord.Vesktop", "webcord"] },
        { name: "Notes", ids: ["darwinism-notes"] },
        { name: "Browser", ids: [] },
        { name: "Mail", ids: ["darwinism-mail"] },
        { name: "Activity Monitor", ids: ["darwinism-activity-monitor"] }
    ]

    function normal(text) {
        return String(text ?? "").trim().toLowerCase().replace(/[\s_-]+/g, "")
    }
    readonly property var launchChoice: {
        const wanted = normal(chosen.launch_button)
        return choices.find(c => normal(c.name) === wanted) ?? choices[0]
    }

    property string defaultBrowser: ""
    Process {
        running: true
        command: ["xdg-settings", "get", "default-web-browser"]
        stdout: StdioCollector {
            id: browserOutput
            onStreamFinished: root.defaultBrowser = browserOutput.text.trim().replace(/\.desktop$/, "")
        }
    }

    function entryFor(choice) {
        DesktopEntries.applications.values
        const ids = choice.name === "Browser"
            ? [String(chosen.browser ?? ""), defaultBrowser, "zen", "zen-browser", "app.zen_browser.zen",
               "firefox", "chromium"].filter(id => id !== "")
            : choice.ids
        for (const id of ids) {
            const found = DesktopEntries.byId(id.replace(/\.desktop$/, "")) ?? DesktopEntries.heuristicLookup(id)
            if (found) {
                return found
            }
        }
        return null
    }
    function iconFor(choice) {
        const entry = entryFor(choice)
        return entry && entry.icon !== "" ? Quickshell.iconPath(entry.icon, true) : ""
    }
    function nameFor(choice) {
        const entry = entryFor(choice)
        return choice.name === "Browser" && entry ? entry.name : choice.name
    }
    function labelFor(choice) {
        return (words.launch ?? "Click to Open %1").arg(nameFor(choice))
    }
    function launch() {
        const entry = entryFor(launchChoice)
        if (entry === null) {
            choose()
            return false
        }
        entry.execute()
        return true
    }
    function pick(choice) {
        userChoices.set("classic", "launch_button", choice.name)
    }
    function choose() {
        picker.visible = true
    }

    property bool started: false
    Component.onCompleted: Qt.callLater(() => root.started = true)
    readonly property bool chooseClicked: chosen.choose_launch_button === true
    onChooseClickedChanged: if (started) choose()

    PanelWindow {
        id: picker
        visible: false
        screen: root.screen ?? null
        anchors {
            left: true
            right: true
            top: true
            bottom: true
        }
        exclusionMode: ExclusionMode.Ignore
        WlrLayershell.layer: WlrLayer.Overlay
        WlrLayershell.namespace: "darwinism-classic-launch-button"
        WlrLayershell.keyboardFocus: WlrKeyboardFocus.Exclusive
        color: "#40000000"

        MouseArea {
            anchors.fill: parent
            onClicked: picker.visible = false
        }

        Rectangle {
            id: sheet
            width: 340
            height: 92 + root.choices.length * 34
            x: Math.round((parent.width - width) / 2)
            y: Math.round((parent.height - height) / 3)
            color: "#ececec"
            radius: 5
            border.color: "#8c8c8c"
            focus: true
            Keys.onEscapePressed: picker.visible = false
            Keys.onReturnPressed: picker.visible = false

            MouseArea {
                anchors.fill: parent
            }

            Text {
                x: 20
                y: 16
                width: parent.width - 40
                text: "Choose what the button at the top of Notification Center opens:"
                wrapMode: Text.WordWrap
                font.family: root.fontFamily
                font.pixelSize: 13
                color: "#000000"
            }

            Rectangle {
                id: box
                x: 20
                y: 52
                width: parent.width - 40
                height: root.choices.length * 34 + 2
                color: "#ffffff"
                border.color: "#a5a5a5"

                Column {
                    x: 1
                    y: 1
                    width: parent.width - 2
                    Repeater {
                        model: root.choices
                        Rectangle {
                            id: row
                            required property var modelData
                            readonly property bool selected: root.launchChoice === modelData
                            readonly property bool installed: root.entryFor(modelData) !== null
                            width: parent.width
                            height: 34
                            gradient: Gradient {
                                GradientStop { position: 0; color: row.selected ? "#5d94d6" : "transparent" }
                                GradientStop { position: 1; color: row.selected ? "#2a63bd" : "transparent" }
                            }
                            Image {
                                x: 10
                                anchors.verticalCenter: parent.verticalCenter
                                width: 24
                                height: 24
                                sourceSize: Qt.size(48, 48)
                                source: root.iconFor(row.modelData)
                                opacity: row.installed ? 1 : 0.4
                            }
                            Text {
                                x: 44
                                anchors.verticalCenter: parent.verticalCenter
                                text: root.nameFor(row.modelData) + (row.installed ? "" : "  (not installed)")
                                color: row.selected ? "#ffffff" : (row.installed ? "#000000" : "#808080")
                                font.family: root.fontFamily
                                font.pixelSize: 13
                                font.bold: row.selected
                            }
                            MouseArea {
                                anchors.fill: parent
                                onClicked: root.pick(row.modelData)
                                onDoubleClicked: {
                                    root.pick(row.modelData)
                                    picker.visible = false
                                }
                            }
                        }
                    }
                }
            }

            Rectangle {
                width: 72
                height: 22
                x: parent.width - width - 20
                y: box.y + box.height + 10
                radius: 11
                border.color: "#3b66b3"
                gradient: Gradient {
                    GradientStop { position: 0; color: doneArea.pressed ? "#5f97e2" : "#a6cbf5" }
                    GradientStop { position: 0.5; color: doneArea.pressed ? "#3c7ad4" : "#6aa8ee" }
                    GradientStop { position: 1; color: doneArea.pressed ? "#5f97e2" : "#a9d1f7" }
                }
                Text {
                    anchors.centerIn: parent
                    text: "Done"
                    font.family: root.fontFamily
                    font.pixelSize: 13
                    color: "#000000"
                }
                MouseArea {
                    id: doneArea
                    anchors.fill: parent
                    onClicked: picker.visible = false
                }
            }
        }
    }
}
