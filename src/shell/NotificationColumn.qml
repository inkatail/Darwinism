// The notification list laid out as OS X 10.9's Notification Center: a Do Not
// Disturb row above the top that scrolls into view, one section per program
// under a heading that stays while its section scrolls by, and a button to
// the settings in the corner. Used with [notifications.list] layout =
// "sections"; measured in docs/re/RE_SPEC_NotificationCenter.md.

import QtQuick
import Quickshell
import "NotificationTimes.js" as NotificationTimes
import "ThemeValues.js" as ThemeValues

Item {
    id: column

    // The NotificationList.
    required property var owner
    // Points at the foot kept clear, for the dock.
    property real roomBelow: 0

    readonly property var looks: owner.looks
    readonly property var fonts: owner.theme.fonts
    readonly property var words: owner.words
    readonly property var banners: owner.banners
    readonly property string themeDirectory: owner.themeDirectory

    function picture(name) {
        return name !== undefined && name !== "" ? "file://" + themeDirectory + "/" + name : ""
    }

    IconSource {
        id: themeIcons
    }
    SystemClock {
        id: clock
        enabled: column.owner.showing
        precision: SystemClock.Minutes
    }

    // A program's newest few; the rest stay kept, and move up as these go.
    readonly property var sections: owner.sections.map(section => {
        const most = banners.wishesOf(section.id).most
        return most > 0 ? Object.assign({}, section, { notifications: section.notifications.slice(0, most) }) : section
    })

    // --- Do Not Disturb -------------------------------------------------------
    readonly property var quietLooks: looks.quiet ?? null
    readonly property real quietHeight: quietLooks !== null ? (quietLooks.height ?? 60) : 0

    // The row hides above the top until scrolled to, unless it is on or
    // the list was opened to show it.
    function rest() {
        settling.stop()
        entries.cancelFlick()
        entries.contentY = banners.doNotDisturb || owner.showsQuietRow ? 0 : quietHeight
        owner.showsQuietRow = false
    }
    Component.onCompleted: rest()
    Connections {
        target: column.owner
        function onOpenChanged() {
            column.marked = null
            if (column.owner.open) {
                column.rest()
            }
        }
    }

    // --- Keys: up, down and Return ---------------------------------------------
    property var marked: null
    readonly property var shownEntries: sections.reduce((all, section) => all.concat(section.notifications), [])
    function takeKey(event) {
        if (event.key === Qt.Key_Escape) {
            owner.open = false
        } else if (event.key === Qt.Key_Down || event.key === Qt.Key_Up) {
            const step = event.key === Qt.Key_Down ? 1 : -1
            const now = shownEntries.indexOf(marked)
            const next = now < 0 ? (step > 0 ? 0 : shownEntries.length - 1) : now + step
            if (next >= 0 && next < shownEntries.length) {
                marked = shownEntries[next]
            }
        } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            if (marked !== null) {
                view(marked)
            }
        } else {
            return
        }
        event.accepted = true
    }
    // Shows a notification's program and shuts the list.
    function view(notification) {
        owner.open = false
        banners.answerKept(notification)
    }
    function bringIntoView(item) {
        const top = item.mapToItem(entries.contentItem, 0, 0).y - (looks.section_height ?? 24)
        const bottom = top + item.height + (looks.section_height ?? 24)
        if (top < entries.contentY) {
            entries.contentY = top
        } else if (bottom > entries.contentY + entries.height) {
            entries.contentY = bottom - entries.height
        }
    }

    // White text on a soft shadow one point below it.
    component ListText: Text {
        property string role: "notification_list"
        color: ThemeValues.color(column.looks.text_color ?? "#ffffff")
        style: column.looks.text_shadow_color !== undefined ? Text.Raised : Text.Normal
        styleColor: ThemeValues.color(column.looks.text_shadow_color ?? "#00000000")
        font.family: column.fonts[role].family
        font.pixelSize: column.fonts[role].size
        font.bold: column.fonts[role].bold ?? false
        font.hintingPreference: Font.PreferNoHinting
        renderType: Text.NativeRendering
        textFormat: Text.PlainText
        elide: Text.ElideRight
    }

    Flickable {
        id: entries
        y: column.looks.top ?? 0
        width: parent.width
        height: parent.height - y - Math.max(column.looks.least_room_below ?? 0, column.roomBelow)
        // Tall enough for the Do Not Disturb row to go out of view.
        contentHeight: Math.max(height + column.quietHeight, content.height)
        clip: true

        TrackpadScroll {
            // Left just open or just shut, the row goes to the nearer.
            onScrollSettled: entries.settle()
            // One notch of a mouse's wheel brings the whole row in or out,
            // instead of leaving it cut off.
            takeNotch: up => {
                const within = up ? entries.contentY > 0 && entries.contentY <= column.quietHeight
                                  : entries.contentY < column.quietHeight
                if (within) {
                    entries.cancelFlick()
                    settling.stop()
                    settling.to = up ? 0 : column.quietHeight
                    settling.start()
                }
                return within
            }
        }
        onMovementEnded: settle()
        function settle() {
            if (!column.banners.doNotDisturb && contentY > 0 && contentY < column.quietHeight) {
                settling.to = contentY < column.quietHeight / 2 ? 0 : column.quietHeight
                settling.start()
            }
        }
        NumberAnimation {
            id: settling
            target: entries
            property: "contentY"
            duration: 200
            easing.type: Easing.OutQuad
        }

        ListText {
            visible: column.owner.sections.length === 0
            anchors.horizontalCenter: parent.horizontalCenter
            role: column.fonts.notification_list_empty !== undefined ? "notification_list_empty" : "notification_list"
            // In the middle of all that scrolls, the Do Not Disturb row
            // included, or at the theme's height below the list's top.
            y: column.looks.empty_text_centered ?? false
                ? Math.round((entries.height + column.quietHeight - height) / 2)
                : (column.looks.empty_text_top ?? 280) + column.quietHeight - entries.y
            text: column.words.none_label ?? "No notifications"
            font.bold: true
        }

        Column {
            id: content
            width: parent.width

            Item {
                id: quiet
                visible: column.quietLooks !== null
                width: parent.width
                height: column.quietHeight
                // Until when it holds, under the name while it is on.
                readonly property bool explained: column.banners.doNotDisturb

                ListText {
                    x: column.looks.text_left ?? 30
                    y: quiet.explained ? 11 : 25
                    Behavior on y { NumberAnimation { duration: 250; easing.type: Easing.InOutQuad } }
                    text: column.words.quiet_label ?? "Do Not Disturb"
                    font.bold: true
                }
                ListText {
                    role: "notification_list_time"
                    x: column.looks.text_left ?? 30
                    y: 29
                    font.bold: false
                    opacity: quiet.explained ? 1 : 0
                    Behavior on opacity { NumberAnimation { duration: 250 } }
                    text: column.banners.quietWords
                }
                NotificationSwitch {
                    anchors.right: parent.right
                    anchors.rightMargin: column.quietLooks?.switch_right ?? 10
                    y: quiet.explained ? 17 : 22
                    Behavior on y { NumberAnimation { duration: 250; easing.type: Easing.InOutQuad } }
                    looks: column.quietLooks ?? ({})
                    themeDirectory: column.themeDirectory
                    on: column.banners.doNotDisturb
                    onToggled: on => column.banners.switchQuiet(on)
                }
            }

            Repeater {
                model: column.sections

                Column {
                    id: section
                    required property int index
                    required property var modelData
                    width: content.width

                    Item {
                        id: heading
                        width: parent.width
                        height: column.looks.section_height ?? 24
                        z: 1
                        // Held at the top while its section scrolls by.
                        readonly property real held: Math.max(0, Math.min(section.height - height,
                                                                          entries.contentY - section.y))
                        transform: Translate { y: heading.held }

                        Rectangle {
                            visible: heading.held > 0
                            anchors.fill: parent
                            color: ThemeValues.color(column.looks.section_floating_color ?? "#303030")
                        }
                        Fill {
                            anchors.fill: parent
                            fill: column.looks.section_background ?? ({ color: "#00000040" })
                            themeDirectory: column.themeDirectory
                        }
                        Image {
                            x: column.looks.icon_left ?? 10
                            anchors.verticalCenter: parent.verticalCenter
                            width: 16
                            height: 16
                            sourceSize: Qt.size(16, 16)
                            source: section.modelData.icon !== "" ? themeIcons.find(section.modelData.icon) : ""
                        }
                        ListText {
                            role: "notification_list_heading"
                            x: column.looks.text_left ?? 30
                            width: parent.width - x - 34
                            anchors.verticalCenter: parent.verticalCenter
                            text: section.modelData.name
                        }
                        // Clears the whole program, the ones not shown too.
                        Item {
                            width: 25
                            height: 19
                            x: parent.width - width - (column.looks.close_right ?? 7)
                            anchors.verticalCenter: parent.verticalCenter
                            Image {
                                anchors.centerIn: parent
                                source: column.picture(closeArea.pressed
                                    ? (column.looks.close_pressed_image ?? column.looks.close_image)
                                    : column.looks.close_image)
                            }
                            MouseArea {
                                id: closeArea
                                anchors.fill: parent
                                onClicked: column.banners.dismissProgram(section.modelData.name)
                            }
                        }
                    }

                    Repeater {
                        model: section.modelData.notifications

                        Item {
                            id: entry
                            required property var modelData
                            required property int index
                            readonly property bool isMarked: column.marked === modelData
                            onIsMarkedChanged: {
                                if (isMarked) {
                                    column.bringIntoView(entry)
                                }
                            }
                            readonly property bool hasBody: body.text !== ""
                            readonly property bool hasPicture: picture.source.toString() !== ""

                            width: section.width
                            height: Math.max(hasBody ? body.y + body.height + 7 : title.y + 24,
                                             time.y + 21,
                                             hasPicture ? picture.y + picture.height + 10 : 0)

                            Rectangle {
                                anchors.fill: parent
                                visible: entry.isMarked
                                color: "#30ffffff"
                            }
                            Image {
                                anchors.bottom: parent.bottom
                                width: parent.width
                                fillMode: Image.TileHorizontally
                                // The next section's heading draws its own edge.
                                visible: entry.index < section.modelData.notifications.length - 1
                                         || section.index === column.sections.length - 1
                                source: column.picture(column.looks.divider_image)
                                // A plain line for a theme without the picture.
                                Rectangle {
                                    visible: column.looks.divider_image === undefined
                                             && column.looks.divider_color !== undefined
                                    anchors.bottom: parent.bottom
                                    width: parent.width
                                    height: 1
                                    color: ThemeValues.color(column.looks.divider_color ?? "#00000000")
                                }
                            }
                            Image {
                                // Centred in a square 17 wide, 9 from the edge.
                                x: 9 + (17 - width) / 2
                                anchors.verticalCenter: parent.verticalCenter
                                source: column.picture(column.looks.unread_image)
                            }
                            ListText {
                                id: title
                                x: column.looks.text_left ?? 30
                                y: 2
                                width: time.x - x - 6
                                text: entry.modelData.summary !== "" ? entry.modelData.summary : section.modelData.name
                                font.bold: true
                            }
                            ListText {
                                id: time
                                role: "notification_list_time"
                                anchors.right: parent.right
                                anchors.rightMargin: column.looks.time_right ?? 12
                                y: 5
                                text: NotificationTimes.ago(column.banners.arrivedAt(entry.modelData),
                                                            clock.date.getTime(), column.words, Qt.formatDateTime)
                            }
                            ListText {
                                id: body
                                x: title.x
                                y: 18
                                width: (entry.hasPicture ? picture.x - 8 : parent.width - (column.looks.time_right ?? 12)) - x
                                text: entry.modelData.body
                                wrapMode: Text.WordWrap
                                maximumLineCount: 3
                                lineHeightMode: Text.FixedHeight
                                lineHeight: 17
                            }
                            // A picture sent along, in a white frame.
                            Rectangle {
                                visible: entry.hasPicture
                                anchors.fill: picture
                                anchors.margins: -2
                                border { width: 1; color: "#26000000" }
                                color: "#ffffff"
                            }
                            Image {
                                id: picture
                                readonly property real most: column.looks.picture_size ?? 64
                                readonly property real shrunk:
                                    Math.min(1, most / Math.max(1, implicitWidth, implicitHeight))
                                visible: entry.hasPicture
                                source: column.banners.pictureOf(entry.modelData)
                                width: implicitWidth * shrunk
                                height: implicitHeight * shrunk
                                x: parent.width - width - 12
                                y: 24
                                mipmap: true
                            }
                            MouseArea {
                                anchors.fill: parent
                                onClicked: column.view(entry.modelData)
                            }
                        }
                    }
                }
            }
        }
    }

    // Opens the settings, in the corner beside the dock.
    Item {
        visible: column.looks.settings_image !== undefined
        width: 28
        height: 26
        anchors { right: parent.right; rightMargin: 8; bottom: parent.bottom; bottomMargin: 8 }
        Image {
            anchors.centerIn: parent
            opacity: settingsArea.pressed ? 0.6 : 1
            source: column.picture(column.looks.settings_image)
        }
        MouseArea {
            id: settingsArea
            anchors.fill: parent
            onClicked: {
                column.owner.open = false
                Quickshell.execDetached(column.words.settings_command ?? ["darwinism-settings", "notifications"])
            }
        }
    }
}
