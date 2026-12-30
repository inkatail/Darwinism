// World Clock (docs/re/RE_SPEC_Dashboard.md): a day and an evening face,
// hands that wobble with each second and spin to another city's time.

import QtQuick
import Quickshell.Io
import "ThemeValues.js" as ThemeValues

Item {
    id: root
    width: 172
    height: 172

    // { zone: "Europe/Paris" }; none is this computer's own zone. Files from
    // earlier versions have { city, tzOffset } instead.
    property var widgetConfig: ({})
    property string themeDir: ""
    property string fontFamily: ""
    property int flipMs: 700
    property bool hovered: false
    readonly property var closeInset: [14, 14]
    signal configChanged(var cfg)

    property bool flipped: false
    readonly property string pictures: themeDir !== "" ? "file://" + themeDir + "/images/dashboard/clock/" : ""
    readonly property string shared: themeDir !== "" ? "file://" + themeDir + "/images/dashboard/shared/" : ""

    // --- Time ---

    property string localZone: ""
    property var zones: []        // "Continent/City", as the system names them
    readonly property bool isOldChoice: widgetConfig.zone === undefined && widgetConfig.tzOffset !== undefined
        && widgetConfig.city !== undefined && widgetConfig.city !== "Local"
    readonly property string zone: widgetConfig.zone ?? localZone
    readonly property string city: isOldChoice ? widgetConfig.city : cityOf(zone)

    // Minutes from UTC, of the clock's place and of what the hands show now.
    property real offset: -(new Date()).getTimezoneOffset()
    property real shownOffset: offset
    property bool spins: false
    onOffsetChanged: {
        spin.stop()
        if (spins) {
            spin.start()
        } else {
            shownOffset = offset
        }
    }
    SequentialAnimation {
        id: spin
        PauseAnimation { duration: 800 }
        NumberAnimation {
            target: root
            property: "shownOffset"
            to: root.offset
            // Six minutes in each 15 ms, plus getting there and slowing down.
            duration: 700 + Math.abs(root.offset - root.shownOffset) / 6 * 15
            easing.type: Easing.InOutQuad
        }
        ScriptAction { script: root.spins = false }
    }

    property real now: Date.now()
    readonly property date shownTime: {
        const utc = new Date(now + shownOffset * 60000)
        return new Date(utc.getUTCFullYear(), utc.getUTCMonth(), utc.getUTCDate(),
                        utc.getUTCHours(), utc.getUTCMinutes(), utc.getUTCSeconds())
    }
    readonly property bool evening: shownTime.getHours() < 6 || shownTime.getHours() > 17

    Timer {
        interval: 1000 - Date.now() % 1000
        running: root.visible
        repeat: true
        triggeredOnStart: true
        onTriggered: {
            root.now = Date.now()
            interval = 1000 - root.now % 1000 + 2
            wobble.restart()
            if (root.shownTime.getSeconds() === 0) {
                root.askOffset()
            }
        }
    }

    function cityOf(name) {
        return name.slice(name.lastIndexOf("/") + 1).replace(/_/g, " ")
    }
    function continentOf(name) {
        return name.slice(0, name.indexOf("/"))
    }

    function askOffset() {
        if (isOldChoice) {
            offset = widgetConfig.tzOffset * 60
        } else if (zone !== "" && !offsetOf.running) {
            offsetOf.command = ["env", "TZ=" + zone, "date", "+%z"]
            offsetOf.running = true
        }
    }
    onZoneChanged: askOffset()
    onIsOldChoiceChanged: askOffset()
    Component.onCompleted: askOffset()

    Process {
        id: offsetOf
        stdout: StdioCollector {
            onStreamFinished: {
                const parts = text.trim().match(/^([+-])(\d\d)(\d\d)$/)
                if (parts) {
                    root.offset = (parts[1] === "-" ? -1 : 1) * (Number(parts[2]) * 60 + Number(parts[3]))
                }
            }
        }
    }
    Process {
        running: true
        command: ["sh", "-c", "readlink -f /etc/localtime; grep -v '^#' /usr/share/zoneinfo/zone.tab | cut -f3"]
        stdout: StdioCollector {
            onStreamFinished: {
                const lines = text.trim().split("\n")
                root.localZone = (lines[0].match(/zoneinfo\/(.+)$/) ?? ["", ""])[1]
                root.zones = lines.slice(1).filter(name => name.includes("/")).sort()
            }
        }
    }

    // --- Looks ---

    component Hand: Image {
        property real turn: 0
        property bool night: false
        property string stem: ""
        property real offX: 0
        property real offY: 0
        x: 30 + 56 + offX
        y: 26 + 55 + offY
        source: root.pictures !== "" ? root.pictures + (night ? "pm" : "") + stem + ".png" : ""
        smooth: true
        transform: Rotation {
            origin.x: -offX
            origin.y: -offY
            angle: turn
        }
    }
    component PlainHand: Rectangle {
        property real turn: 0
        property real reach: 40
        x: 86 - width / 2
        y: 81 - reach
        height: reach + 6
        antialiasing: true
        transform: Rotation {
            origin.x: width / 2
            origin.y: reach
            angle: turn
        }
    }

    readonly property real hourTurn: (shownTime.getHours() % 12 + shownTime.getMinutes() / 60) * 30
    readonly property real minuteTurn: (shownTime.getMinutes() + shownTime.getSeconds() / 60) * 6
    property real overshoot: 0
    readonly property real secondTurn: (shownTime.getSeconds() + overshoot) * 6

    SequentialAnimation {
        id: wobble
        // In seconds: how far the hand is off after each 35 ms.
        PropertyAction { target: root; property: "overshoot"; value: -0.3 }
        PauseAnimation { duration: 35 }
        PropertyAction { target: root; property: "overshoot"; value: 0.225 }
        PauseAnimation { duration: 35 }
        PropertyAction { target: root; property: "overshoot"; value: -0.15 }
        PauseAnimation { duration: 35 }
        PropertyAction { target: root; property: "overshoot"; value: 0.1125 }
        PauseAnimation { duration: 35 }
        PropertyAction { target: root; property: "overshoot"; value: -0.075 }
        PauseAnimation { duration: 35 }
        PropertyAction { target: root; property: "overshoot"; value: 0.0375 }
        PauseAnimation { duration: 35 }
        PropertyAction { target: root; property: "overshoot"; value: 0 }
    }

    DashboardFlip {
        anchors.fill: parent
        flipped: root.flipped
        duration: root.flipMs

        Rectangle {
            visible: eveningFace.status !== Image.Ready
            anchors.fill: parent
            anchors.margins: 13
            radius: 10
            color: "#1b1b1d"
            Rectangle {
                x: 17
                y: 12
                width: 112
                height: 112
                radius: 56
                color: root.evening ? "#3a3a3d" : "#f2f2f2"
            }
        }
        Image {
            id: eveningFace
            source: root.pictures !== "" ? root.pictures + "pmbase.png" : ""
        }
        Image {
            source: root.pictures !== "" ? root.pictures + "ambase.png" : ""
            opacity: root.evening ? 0 : 1
            Behavior on opacity {
                NumberAnimation { duration: 450; easing.type: Easing.InOutSine }
            }
        }

        DashboardText {
            anchors.horizontalCenter: parent.horizontalCenter
            y: 13
            text: Qt.locale("en_US").toString(root.shownTime, "AP")
            color: Qt.rgba(7 / 255, 7 / 255, 7 / 255, 0.8)
            style: Text.Raised
            styleColor: ThemeValues.color("#ffffff40")
            font.family: root.fontFamily
            font.pixelSize: 10
            font.bold: true
        }

        Hand { id: hourHand; stem: "hour"; night: root.evening; offX: -7; offY: -28.5; turn: root.hourTurn }
        Hand { stem: "mins"; night: root.evening; offX: -8.5; offY: -44; turn: root.minuteTurn }
        Hand { stem: "secs"; offX: -3.5; offY: -50.5; turn: root.secondTurn }
        // Themes imported before the hands were part of them.
        PlainHand { visible: hourHand.status !== Image.Ready; width: 5; reach: 28; radius: 2; turn: root.hourTurn; color: root.evening ? "#f0f0f0" : "#202020" }
        PlainHand { visible: hourHand.status !== Image.Ready; width: 4; reach: 43; radius: 2; turn: root.minuteTurn; color: root.evening ? "#f0f0f0" : "#202020" }
        PlainHand { visible: hourHand.status !== Image.Ready; width: 1.5; reach: 48; turn: root.secondTurn; color: "#e0302a" }

        DashboardText {
            x: 31
            y: 140
            width: 111
            horizontalAlignment: Text.AlignHCenter
            text: root.city.toUpperCase()
            color: "#c3c3c3"
            font.family: root.fontFamily
            font.pixelSize: 11
            font.bold: true
            elide: Text.ElideRight
        }
        DashboardInfoButton {
            x: 142
            y: 140
            pictures: root.shared
            widgetHovered: root.hovered
            onClicked: root.flipped = true
        }

        back: [
            Rectangle {
                visible: backFace.status !== Image.Ready
                anchors.fill: parent
                anchors.margins: 13
                radius: 10
                color: "#1b1b1d"
            },
            Image {
                id: backFace
                source: root.pictures !== "" ? root.pictures + "bkclock.png" : ""
            },
            DashboardText {
                x: 20
                y: 28
                text: "Continent:"
                font.family: root.fontFamily
                font.pixelSize: 10
                font.bold: true
            },
            DashboardPopup {
                x: 19
                y: 40
                width: 132
                fontFamily: root.fontFamily
                value: root.continentOf(root.zone)
                entries: [...new Set(root.zones.map(root.continentOf))].map(name => ({ text: name, value: name }))
                onChosen: value => {
                    const first = root.zones.find(name => root.continentOf(name) === value)
                    if (first && value !== root.continentOf(root.zone)) {
                        root.spins = true
                        root.configChanged({ zone: first })
                    }
                }
                z: open ? 100 : 2
            },
            DashboardText {
                x: 20
                y: 73
                text: "City:"
                font.family: root.fontFamily
                font.pixelSize: 10
                font.bold: true
            },
            DashboardPopup {
                x: 19
                y: 85
                width: 132
                fontFamily: root.fontFamily
                value: root.zone
                entries: root.zones.filter(name => root.continentOf(name) === root.continentOf(root.zone))
                    .map(name => ({ text: root.cityOf(name), value: name }))
                    .sort((one, other) => one.text.localeCompare(other.text))
                onChosen: value => {
                    root.spins = true
                    root.configChanged({ zone: value })
                }
            },
            DashboardDoneButton {
                anchors.right: parent.right
                anchors.rightMargin: 18
                y: 127
                pictures: root.shared
                fontFamily: root.fontFamily
                onClicked: root.flipped = false
            }
        ]
    }
}
