// Calendar: a day card, a month card and a card with today's events; a click
// on the day unfolds one after the other, then folds them away.

import QtQuick
import Quickshell.Io
import "ThemeValues.js" as ThemeValues

Item {
    id: root

    // { cards: 1, 2 or 3 }
    property var widgetConfig: ({})
    property string themeDir: ""
    property string fontFamily: ""
    property int flipMs: 700
    property bool hovered: false
    readonly property var closeInset: [6, 3]
    signal configChanged(var cfg)

    readonly property int cards: Math.max(1, Math.min(3, widgetConfig.cards ?? 2))
    readonly property int wantedWidth: [167, 333, 485][cards - 1]
    width: wantedWidth
    height: 163
    property int unfoldMs: 250
    Behavior on width {
        enabled: root.settled
        NumberAnimation { duration: root.unfoldMs; easing.type: Easing.InOutSine }
    }
    property bool settled: false
    Component.onCompleted: Qt.callLater(() => settled = true)

    readonly property string pictures: themeDir !== "" ? "file://" + themeDir + "/images/dashboard/calendar/" : ""
    readonly property color lit: "#ccff00"

    // --- Days ---

    property date today: new Date()
    property int shownYear: today.getFullYear()
    property int shownMonth: today.getMonth()
    Timer {
        interval: 60000
        running: root.visible
        repeat: true
        triggeredOnStart: true
        onTriggered: {
            const now = new Date()
            if (now.toDateString() !== root.today.toDateString()) {
                root.today = now
                root.showToday()
            }
            events.running = true
        }
    }

    function showToday() {
        shownYear = today.getFullYear()
        shownMonth = today.getMonth()
    }
    function showMonth(step) {
        const month = new Date(shownYear, shownMonth + step, 1)
        shownYear = month.getFullYear()
        shownMonth = month.getMonth()
    }

    readonly property int firstWeekday: Qt.locale().firstDayOfWeek % 7
    // Six weeks from the one the month begins in.
    readonly property var days: {
        const before = (new Date(shownYear, shownMonth, 1).getDay() - firstWeekday + 7) % 7
        return Array.from({ length: 42 }, (_, index) => new Date(shownYear, shownMonth, 1 - before + index))
    }

    // --- Today's events ---

    // [{ title, all_day, start }], start in minutes; null until they are read.
    property var todaysEvents: null
    Process {
        id: events
        command: ["darwinism-today-events"]
        stdout: StdioCollector {
            onStreamFinished: {
                try {
                    root.todaysEvents = JSON.parse(text)
                } catch (e) {
                    root.todaysEvents = []
                }
            }
        }
    }
    Process {
        id: opensCalendar
        command: ["darwinism-ical"]
    }

    component Card: Item {
        id: card
        property string picture: ""
        height: 147
        y: 3
        Image {
            id: cardPicture
            anchors.fill: parent
            source: root.pictures !== "" ? root.pictures + card.picture : ""
        }
        Rectangle {
            visible: cardPicture.status !== Image.Ready
            anchors.fill: parent
            anchors.margins: 2
            radius: 5
            color: "#1a1a1a"
        }
    }

    Item {
        anchors.fill: parent
        clip: true

        Image {
            id: leftEnd
            width: 12
            height: 162
            source: root.pictures !== "" ? root.pictures + "background_left.png" : ""
        }
        Image {
            x: 12
            width: parent.width - 24
            height: 163
            source: root.pictures !== "" ? root.pictures + "background_middle.png" : ""
        }
        Image {
            x: parent.width - 12
            width: 12
            height: 162
            source: root.pictures !== "" ? root.pictures + "background_right.png" : ""
        }
        Rectangle {
            visible: leftEnd.status !== Image.Ready
            anchors.fill: parent
            anchors.margins: 4
            radius: 6
            color: "#d5d5d5"
        }

        Item {
            // Cards beyond the edge are cut off inside the frame.
            x: 6
            width: Math.max(0, parent.width - 12)
            height: parent.height
            clip: true

            Card {
                x: 320 + 3
                // 131 for the text and 8 each side.
                width: 147
                visible: root.width > 333
                picture: "daycard.png"
                Column {
                    x: 8
                    y: 7
                    width: 131
                    height: 133
                    clip: true
                    spacing: 3
                    readonly property bool none: (root.todaysEvents ?? []).length === 0
                    DashboardText {
                        visible: parent.none && root.todaysEvents !== null
                        width: parent.width
                        text: "No upcoming events"
                        wrapMode: Text.Wrap
                        color: root.lit
                        font.family: root.fontFamily
                        font.pixelSize: 16
                        font.bold: true
                    }
                    DashboardText {
                        visible: parent.none && root.todaysEvents !== null
                        width: parent.width
                        text: "There are no upcoming events in Calendar today."
                        wrapMode: Text.Wrap
                        font.family: root.fontFamily
                        font.pixelSize: 12
                    }
                    DashboardText {
                        visible: parent.none && root.todaysEvents !== null
                        text: "Add events"
                        font.family: root.fontFamily
                        font.pixelSize: 12
                        font.underline: true
                        MouseArea {
                            anchors.fill: parent
                            onClicked: opensCalendar.startDetached()
                        }
                    }
                    Repeater {
                        model: root.todaysEvents ?? []
                        Column {
                            id: line
                            required property var modelData
                            width: parent.width
                            DashboardText {
                                width: parent.width
                                visible: !line.modelData.all_day
                                text: Qt.formatTime(new Date(2000, 0, 1, Math.floor(line.modelData.start / 60),
                                                             line.modelData.start % 60), Qt.locale(), Locale.ShortFormat)
                                color: root.lit
                                font.family: root.fontFamily
                                font.pixelSize: 12
                                font.bold: true
                            }
                            DashboardText {
                                width: parent.width
                                text: line.modelData.title
                                elide: Text.ElideRight
                                font.family: root.fontFamily
                                font.pixelSize: 12
                                MouseArea {
                                    anchors.fill: parent
                                    onClicked: opensCalendar.startDetached()
                                }
                            }
                        }
                    }
                }
            }

            Card {
                x: 154
                width: 166
                visible: root.width > 167
                picture: "monthcard.png"

                DashboardText {
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: Math.round(14 - height / 2)
                    text: Qt.formatDate(new Date(root.shownYear, root.shownMonth, 1), "MMMM yyyy")
                    color: root.lit
                    font.family: root.fontFamily
                    font.pixelSize: 12
                    font.bold: true
                    MouseArea {
                        anchors.fill: parent
                        onClicked: root.showToday()
                    }
                }
                Repeater {
                    model: [{ name: "left", x: 16.5, step: -1 }, { name: "right", x: 146.5, step: 1 }]
                    Item {
                        id: arrow
                        required property var modelData
                        x: modelData.x
                        y: 9
                        width: 5
                        height: 9
                        Image {
                            anchors.fill: parent
                            source: root.pictures !== "" ? root.pictures + "bar_" + arrow.modelData.name
                                + (arrowPress.pressed ? "_pressed.png" : ".png") : ""
                        }
                        MouseArea {
                            id: arrowPress
                            anchors.fill: parent
                            anchors.margins: -8
                            onClicked: root.showMonth(arrow.modelData.step)
                        }
                    }
                }
                Repeater {
                    model: 7
                    DashboardText {
                        required property int index
                        x: index * 23
                        width: 23
                        y: Math.round(32 - height / 2)
                        horizontalAlignment: Text.AlignRight
                        text: Qt.locale("en_US").dayName((root.firstWeekday + index) % 7, Locale.LongFormat).charAt(0)
                        color: "#999999"
                        font.family: root.fontFamily
                        font.pixelSize: 13
                        font.bold: true
                    }
                }
                Repeater {
                    model: root.days
                    DashboardText {
                        required property date modelData
                        required property int index
                        x: (index % 7) * 23
                        width: 23
                        y: Math.round(49 + 17 * Math.floor(index / 7) - height / 2)
                        horizontalAlignment: Text.AlignRight
                        text: modelData.getDate()
                        color: modelData.getMonth() !== root.shownMonth ? "#333333"
                            : modelData.toDateString() === root.today.toDateString() ? root.lit : "#ffffff"
                        font.family: root.fontFamily
                        font.pixelSize: 13
                        font.bold: true
                    }
                }
            }

            Card {
                x: 3
                width: 148
                picture: "daycard.png"
                DashboardText {
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: Math.round(18 - height / 2)
                    text: Qt.formatDate(root.today, "dddd")
                    color: root.lit
                    style: Text.Raised
                    styleColor: "#000000"
                    font.family: root.fontFamily
                    font.pixelSize: 18
                    font.bold: true
                }
                DashboardText {
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: Math.round(87 - height / 2)
                    text: root.today.getDate()
                    font.family: root.fontFamily
                    font.pixelSize: 115
                    font.bold: true
                }
                Image {
                    x: 3
                    y: 83
                    width: 142
                    height: 3
                    source: root.pictures !== "" ? root.pictures + "divider_line.png" : ""
                }
                MouseArea {
                    anchors.fill: parent
                    onClicked: mouse => {
                        root.unfoldMs = mouse.modifiers & Qt.ShiftModifier ? 2500 : 250
                        root.configChanged(Object.assign({}, root.widgetConfig, { cards: root.cards % 3 + 1 }))
                    }
                }
            }
        }
    }
}
