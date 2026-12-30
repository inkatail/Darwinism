// Flight Tracker: an airline and a flight number, and the flight on the map.
// Where airplanes are comes from their own signals (adsb.lol), their routes
// from adsbdb.com; neither knows timetables, gates or delays.

import QtQuick
import "FlightMap.js" as FlightMap
import "ThemeValues.js" as ThemeValues

DashboardWidget {
    id: root
    kind: "flights"
    width: 457
    height: 213
    closeInset: [8, 5]

    // { airline: ICAO code, number }; each airline by name, ICAO and IATA code.
    readonly property var airlines: [
        ["Aer Lingus", "EIN", "EI"], ["Aeromexico", "AMX", "AM"], ["Air Canada", "ACA", "AC"],
        ["Air China", "CCA", "CA"], ["Air France", "AFR", "AF"], ["Air India", "AIC", "AI"],
        ["Air New Zealand", "ANZ", "NZ"], ["Alaska Airlines", "ASA", "AS"], ["All Nippon Airways", "ANA", "NH"],
        ["American Airlines", "AAL", "AA"], ["Austrian Airlines", "AUA", "OS"], ["Avianca", "AVA", "AV"],
        ["British Airways", "BAW", "BA"], ["Brussels Airlines", "BEL", "SN"], ["Cathay Pacific", "CPA", "CX"],
        ["China Eastern", "CES", "MU"], ["China Southern", "CSN", "CZ"], ["Delta Air Lines", "DAL", "DL"],
        ["easyJet", "EZY", "U2"], ["Emirates", "UAE", "EK"], ["Etihad Airways", "ETD", "EY"],
        ["Eurowings", "EWG", "EW"], ["Finnair", "FIN", "AY"], ["Frontier Airlines", "FFT", "F9"],
        ["Iberia", "IBE", "IB"], ["Icelandair", "ICE", "FI"], ["ITA Airways", "ITY", "AZ"],
        ["Japan Airlines", "JAL", "JL"], ["JetBlue Airways", "JBU", "B6"], ["KLM", "KLM", "KL"],
        ["Korean Air", "KAL", "KE"], ["LATAM", "LAN", "LA"], ["LOT Polish Airlines", "LOT", "LO"],
        ["Lufthansa", "DLH", "LH"], ["Norwegian", "NOZ", "DY"], ["Qantas", "QFA", "QF"],
        ["Qatar Airways", "QTR", "QR"], ["Ryanair", "RYR", "FR"], ["SAS", "SAS", "SK"],
        ["Singapore Airlines", "SIA", "SQ"], ["Southwest Airlines", "SWA", "WN"],
        ["Spirit Airlines", "NKS", "NK"], ["SWISS", "SWR", "LX"], ["TAP Air Portugal", "TAP", "TP"],
        ["Turkish Airlines", "THY", "TK"], ["United Airlines", "UAL", "UA"], ["Virgin Atlantic", "VIR", "VS"],
        ["Vueling", "VLG", "VY"], ["WestJet", "WJA", "WS"], ["Wizz Air", "WZZ", "W6"]
    ]
    readonly property string airline: widgetConfig.airline ?? ""
    readonly property string airlineName: airlines.find(one => one[1] === airline)?.[0] ?? "All Airlines"

    // { from, to: airports, plane: { longitude, latitude, altitude (ft), speed (kn) } or null, name }
    property var flight: null
    property string notice: "Track your flight by airline, city, or flight number."
    property bool searching: false
    // 0: the whole map, 1: the flight.
    property real zoom: 0
    property bool zoomed: false
    property int zoomMs: 3000
    NumberAnimation {
        id: zooming
        target: root
        property: "zoom"
        duration: root.zoomMs
        easing.type: Easing.InOutSine
    }
    function zoomTo(near, slowly) {
        zooming.stop()
        zoomMs = slowly ? 15000 : 3000
        zoomed = near
        zooming.to = near ? 1 : 0
        zooming.start()
    }

    readonly property var ends: {
        if (flight === null) {
            return null
        }
        const from = FlightMap.place(flight.from.longitude, flight.from.latitude)
        return [from, FlightMap.place(flight.to.longitude, flight.to.latitude, from)]
    }
    readonly property var view: {
        const whole = { x: 0, y: 0, width: FlightMap.mapWidth, height: FlightMap.mapHeight }
        if (ends === null) {
            return whole
        }
        const near = FlightMap.frame(ends[0], ends[1])
        const between = key => whole[key] + (near[key] - whole[key]) * zoom
        return { x: between("x"), y: between("y"), width: between("width"), height: between("height") }
    }

    function forget() {
        flight = null
        zooming.stop()
        zoom = 0
        zoomed = false
        notice = "Track your flight by airline, city, or flight number."
    }

    // "LO 3", "LOT3" or, with an airline chosen, "3", as "LOT3".
    function callsign() {
        const typed = number.text.toUpperCase().replace(/[^A-Z0-9]/g, "")
        const known = airlines.find(one => typed.startsWith(one[2]) && /^\d+[A-Z]?$/.test(typed.slice(2)))
        if (known !== undefined && !(airline !== "" && /^\d+$/.test(typed))) {
            return known[1] + typed.slice(2)
        }
        return /^\d+[A-Z]*$/.test(typed) ? airline + typed : typed
    }
    function track(again) {
        const sign = callsign()
        if (!/^[A-Z]{3}\d/.test(sign)) {
            forget()
            notice = "Please enter an airline and a flight number."
            return
        }
        if (!again) {
            flight = null
            zoom = 0
            searching = true
            notice = "Getting flight information"
            change({ number: number.text })
        }
        ask("route", "https://api.adsbdb.com/v0/callsign/" + encodeURIComponent(sign), answer => {
            const route = answer?.response?.flightroute
            if (!route?.origin || !route?.destination) {
                if (!again) {
                    root.searching = false
                    root.notice = "No flights found."
                }
                return
            }
            root.ask("plane", "https://api.adsb.lol/v2/callsign/" + encodeURIComponent(route.callsign_icao ?? sign), signals => {
                const plane = (signals?.ac ?? []).find(one => typeof one.lat === "number")
                root.searching = false
                root.notice = ""
                root.flight = {
                    name: (route.airline?.name ?? root.airlineName) + " " + (route.callsign_iata ?? sign),
                    from: route.origin, to: route.destination,
                    plane: !plane ? null : { longitude: plane.lon, latitude: plane.lat,
                        altitude: typeof plane.alt_baro === "number" ? plane.alt_baro : 0, speed: plane.gs ?? 0 }
                }
                if (!again) {
                    root.zoomTo(true, false)
                }
            })
        })
    }
    Timer {
        interval: 60000
        running: root.flight !== null && root.shown
        repeat: true
        onTriggered: root.track(true)
    }

    readonly property string status: {
        if (flight === null) return ""
        const plane = flight.plane
        if (plane === null) return "Not in the air"
        const metric = Qt.locale().measurementSystem === Locale.MetricSystem
        const left = FlightMap.distance(plane, flight.to)
        const minutes = plane.speed > 100 ? Math.round(left / (plane.speed * 1.852) * 60) : -1
        return "En Route  " + (metric ? Math.round(plane.altitude * 0.3048 / 10) * 10 + " m, " + Math.round(plane.speed * 1.852) + " km/h"
                                       : plane.altitude + " Feet, " + Math.round(plane.speed * 1.151) + " MPH")
            + (minutes >= 0 ? ", ~" + (minutes >= 60 ? Math.floor(minutes / 60) + " hr " : "") + minutes % 60 + " mins left" : "")
    }

    component Label: DashboardText {
        x: 13
        font.family: root.fontFamily
        font.pixelSize: 12
        font.bold: true
    }
    component Amber: DashboardText {
        x: 12
        width: 150
        color: "#fdba27"
        font.family: root.fontFamily
        font.pixelSize: 11
        font.bold: true
        elide: Text.ElideRight
    }

    DashboardFlip {
        anchors.fill: parent
        flipped: root.flipped
        duration: root.flipMs

        Image {
            id: ground
            source: root.picture("Default")
        }
        Rectangle {
            visible: ground.status !== Image.Ready
            width: 449
            height: 204
            x: 4
            radius: 10
            color: "#38383a"
            border.color: "#a0a0a0"
        }

        Item {
            id: window
            x: 180
            y: 2
            width: FlightMap.viewWidth
            height: FlightMap.viewHeight
            clip: true

            // Until a flight is found there is the grey map.
            Image {
                visible: root.flight === null
                x: 17
                y: 14
                width: 237
                height: 172
                opacity: root.searching ? 0.6 : 1
                source: root.picture("mercatormap_gray")
            }
            Image {
                visible: root.flight !== null
                opacity: Math.min(1, 0.3 + root.zoom)
                x: -root.view.x * FlightMap.viewWidth / root.view.width
                y: -root.view.y * FlightMap.viewHeight / root.view.height
                width: FlightMap.mapWidth * FlightMap.viewWidth / root.view.width
                height: FlightMap.mapHeight * FlightMap.viewHeight / root.view.height
                asynchronous: true
                sourceSize: Qt.size(FlightMap.mapWidth * 2, FlightMap.mapHeight * 2)
                mipmap: true
                source: root.flight !== null && root.pictures !== "" ? root.pictures + "mercatormap_color.svg" : ""
            }
            Rectangle {
                visible: root.flight !== null
                anchors.fill: parent
                color: ThemeValues.color("#52525280")
            }
            Canvas {
                id: path
                anchors.fill: parent
                visible: root.flight !== null
                readonly property var watched: [root.view, root.flight]
                onWatchedChanged: requestPaint()
                onPaint: {
                    const ctx = getContext("2d")
                    ctx.reset()
                    if (root.ends === null) {
                        return
                    }
                    const one = FlightMap.onView(root.ends[0], root.view)
                    const other = FlightMap.onView(root.ends[1], root.view)
                    const middle = FlightMap.bend(one, other)
                    const glow = ctx.createLinearGradient(one.x, one.y, other.x, other.y)
                    glow.addColorStop(0, Qt.rgba(1, 1, 1, 0.5))
                    glow.addColorStop(0.5, Qt.rgba(1, 0.69, 0.157, 0.85))
                    glow.addColorStop(1, Qt.rgba(1, 1, 1, 0.5))
                    ctx.beginPath()
                    ctx.moveTo(one.x, one.y)
                    ctx.quadraticCurveTo(middle.x, middle.y, other.x, other.y)
                    ctx.quadraticCurveTo(middle.x, middle.y - 6, one.x, one.y)
                    ctx.fillStyle = glow
                    ctx.fill()
                }
            }
            Item {
                id: plane
                visible: root.flight !== null && root.flight.plane !== null
                readonly property var spot: {
                    if (!visible) {
                        return { x: 0, y: 0, angle: 0, part: 0 }
                    }
                    const at = FlightMap.onView(FlightMap.place(root.flight.plane.longitude, root.flight.plane.latitude, root.ends[0]), root.view)
                    return FlightMap.nearest(FlightMap.onView(root.ends[0], root.view), FlightMap.onView(root.ends[1], root.view), at)
                }
                x: spot.x
                y: spot.y
                Repeater {
                    // The shadow lies the lower the higher it flies.
                    model: [["plane_shadow", -2, (root.flight?.plane?.altitude ?? 0) / 3800], ["plane", 0, 0]]
                    Image {
                        id: shape
                        required property var modelData
                        x: -10.5 + modelData[1]
                        y: -9 + modelData[2]
                        width: 21
                        height: 18
                        rotation: plane.spot.angle * 180 / Math.PI
                        source: root.picture(modelData[0])
                        Rectangle {
                            visible: shape.status !== Image.Ready && shape.modelData[0] === "plane"
                            anchors.centerIn: parent
                            width: 10
                            height: 4
                            radius: 2
                            color: "#ffffff"
                        }
                    }
                }
            }
            MouseArea {
                anchors.fill: parent
                enabled: root.flight !== null
                onClicked: mouse => root.zoomTo(!root.zoomed, (mouse.modifiers & Qt.ShiftModifier) !== 0)
            }
            Rectangle {
                visible: root.flight !== null
                width: parent.width
                height: 33
                color: "#f8bd1d"
                opacity: 0.88
                DashboardText {
                    x: 7
                    y: 2
                    width: 257
                    elide: Text.ElideRight
                    text: root.flight ? root.flight.name + "  " + root.flight.from.municipality + " – " + root.flight.to.municipality : ""
                    color: "#3c2e07"
                    font.family: root.fontFamily
                    font.pixelSize: 12
                    font.bold: true
                }
                DashboardText {
                    x: 7
                    y: 17
                    width: 257
                    elide: Text.ElideRight
                    text: root.status
                    color: "#3c2e07"
                    font.family: root.fontFamily
                    font.pixelSize: 11
                }
            }
        }
        Image {
            x: 180
            y: 2
            source: root.picture("sep_line_vert")
        }
        DashboardText {
            visible: root.flight === null
            x: 200
            y: 80
            width: 234
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            text: root.notice
            color: "#fdba27"
            font.family: root.fontFamily
            font.pixelSize: 18
            font.bold: true
        }

        Image {
            id: boxes
            x: 7
            y: 21
            source: root.picture("bg_combobox")
        }
        Repeater {
            model: boxes.status !== Image.Ready ? [21, 63, 104, 148] : []
            Rectangle {
                required property int modelData
                x: 9
                y: modelData
                width: 169
                height: 18
                radius: 3
                color: "#1d1d1f"
                border.color: "#6a6a6a"
            }
        }
        Label {
            y: 6
            text: "Airline:"
        }
        Label {
            y: 46
            text: "Depart City:"
        }
        Label {
            y: 89
            text: "Arrive City:"
        }
        Label {
            y: 131
            text: "Flight #:"
        }
        Amber {
            y: 24
            text: root.airlineName
        }
        // Without a timetable the cities only tell of the flight found.
        Amber {
            y: 66
            text: root.flight?.from.municipality ?? ""
        }
        Amber {
            y: 107
            text: root.flight?.to.municipality ?? ""
        }
        DashboardField {
            id: number
            x: 8
            y: 147
            width: 167
            height: 20
            bare: true
            bold: true
            textColor: "#fdba27"
            fontFamily: root.fontFamily
            Component.onCompleted: Qt.callLater(() => text = root.widgetConfig.number ?? "")
            onAccepted: root.track(false)
            onDismissed: root.forget()
        }
        Item {
            x: 64
            y: 176
            width: 60
            height: 17
            Image {
                id: trackButton
                source: root.picture(trackPress.pressed ? "bg_button_inactive" : "bg_button_active")
            }
            Rectangle {
                visible: trackButton.status !== Image.Ready
                anchors.fill: parent
                radius: 8
                color: trackPress.pressed ? "#5a5a5c" : "#1d1d1f"
            }
            DashboardText {
                anchors.centerIn: parent
                text: "Track"
                color: number.text !== "" ? "#e8e8e8" : "#848484"
                font.family: root.fontFamily
                font.pixelSize: 12
                font.bold: true
            }
            MouseArea {
                id: trackPress
                anchors.fill: parent
                onClicked: root.track(false)
            }
        }
        Item {
            visible: root.flight !== null
            x: 14
            y: 177
            width: 43
            height: 17
            Image {
                source: root.picture("bg_backArrowBtn")
            }
            Image {
                x: 12
                y: 4
                source: root.picture("backArrow-button")
            }
            MouseArea {
                anchors.fill: parent
                onClicked: root.forget()
            }
        }
        DashboardInfoButton {
            x: 429
            y: 185
            pictures: root.shared
            widgetHovered: root.hovered
            onClicked: root.flipped = true
        }
        DashboardPopup {
            x: 9
            y: 21
            width: 171
            bare: true
            fontFamily: root.fontFamily
            entries: [{ text: "All Airlines", value: "" }].concat(root.airlines.map(one => ({ text: one[0], value: one[1] })))
            value: root.airline
            onChosen: code => root.change({ airline: code })
        }

        back: [
            Image {
                id: backPicture
                source: root.picture("backside")
            },
            Rectangle {
                visible: backPicture.status !== Image.Ready
                width: 449
                height: 204
                x: 4
                radius: 10
                color: ThemeValues.color("#4d4d50")
            },
            DashboardText {
                x: 40
                y: 80
                width: 377
                horizontalAlignment: Text.AlignHCenter
                text: "Flight information by adsb.lol and adsbdb.com"
                font.family: root.fontFamily
                font.pixelSize: 12
                font.bold: true
            },
            DashboardDoneButton {
                x: parent.width - 15 - width
                y: 168
                pictures: root.shared
                fontFamily: root.fontFamily
                onClicked: root.flipped = false
            }
        ]
    }
}
