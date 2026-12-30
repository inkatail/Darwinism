// Ski Report: a resort's new snow, base, trails and kind of snow, on signs
// on a wooden board. Open-Meteo's model knows the snow and the temperature,
// not the lifts and trails.

import QtQuick
import "ThemeValues.js" as ThemeValues

DashboardWidget {
    id: root
    kind: "ski"
    width: 275
    height: 187
    closeInset: [10, 48]

    // { name, lat, lon, fahrenheit }
    readonly property string resort: widgetConfig.name ?? "Heavenly"
    readonly property bool fahrenheit: widgetConfig.fahrenheit
        ?? Qt.locale().measurementSystem === Locale.ImperialUSSystem

    // { temperature: °C, base: m, fresh: cm, code }, or null.
    property var report: null
    property bool unavailable: false
    readonly property real baseInches: (report?.base ?? 0) * 39.37
    readonly property bool closed: unavailable || (report !== null && baseInches < 0.5)

    // What lies there, from the day's weather: [words, picture].
    readonly property var condition: {
        if (report === null) return ["", ""]
        if (report.fresh >= 5) return ["powder", "Powder"]
        if (report.temperature > 3) return ["wet", "Wet"]
        if (report.warmest > 1 && report.temperature < -1) return ["icy", "Icy"]
        if (report.fresh > 0) return ["packed\npowder", "Packed"]
        return ["groomed", "groomed"]
    }

    // Inches up to 99, then feet; centimetres up to 99, then metres.
    function depth(metres) {
        const small = fahrenheit ? metres * 39.37 : metres * 100
        const large = fahrenheit ? small / 12 : metres
        return small <= 99 ? [Math.round(small), fahrenheit ? "\"" : "cm"]
            : [Math.round(large) < 10 ? large.toFixed(1) : Math.round(large), fahrenheit ? "'" : "m"]
    }

    function fetchReport() {
        ask("report", "https://api.open-meteo.com/v1/forecast?latitude=" + (widgetConfig.lat ?? 38.935)
            + "&longitude=" + (widgetConfig.lon ?? -119.94)
            + "&current=temperature_2m,snow_depth&daily=snowfall_sum,temperature_2m_max&past_days=1&forecast_days=1&timezone=auto",
            answer => {
            root.unavailable = !answer?.current
            root.report = answer?.current ? {
                temperature: answer.current.temperature_2m,
                base: answer.current.snow_depth ?? 0,
                fresh: Math.max(...(answer.daily?.snowfall_sum ?? [0])),
                warmest: Math.max(...(answer.daily?.temperature_2m_max ?? [0]))
            } : null
        })
    }
    onResortChanged: Qt.callLater(fetchReport)
    Timer {
        interval: root.unavailable ? 60000 : 3600000
        running: root.shown
        repeat: true
        triggeredOnStart: true
        onTriggered: root.fetchReport()
    }

    property string notice: ""
    function find(name) {
        const wanted = name.trim()
        if (wanted === "" || wanted === resort) {
            flipped = false
            return
        }
        notice = "Validating"
        const [place, region] = wanted.split(",").map(part => part.trim())
        ask("place", "https://photon.komoot.io/api/?limit=1&osm_tag=landuse:winter_sports&q="
            + encodeURIComponent(wanted), answer => {
            const slope = answer?.features?.[0]
            if (slope) {
                root.take(slope.properties.name ?? place, slope.geometry.coordinates[1], slope.geometry.coordinates[0])
                return
            }
            root.ask("place", "https://geocoding-api.open-meteo.com/v1/search?count=10&name="
                + encodeURIComponent(place), towns => {
                const found = towns?.results ?? []
                const near = found.find(one => region && [one.admin1, one.country, one.country_code]
                    .some(part => (part ?? "").toLowerCase().startsWith(region.toLowerCase()))) ?? found[0]
                if (near) {
                    root.take(near.name, near.latitude, near.longitude)
                } else {
                    root.notice = "No resorts found"
                }
            })
        })
    }
    function take(name, lat, lon) {
        notice = ""
        report = null
        change({ name: name, lat: Number(lat), lon: Number(lon) })
        flipped = false
    }

    component Words: DashboardText {
        font.family: root.fontFamily
        font.bold: true
    }
    component Sign: Item {
        id: sign
        property var value: ["", ""]
        property string label: ""
        width: 47
        height: 55
        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            y: 3
            spacing: 2
            Words {
                text: sign.value[0]
                font.pixelSize: 24
                font.letterSpacing: -1
            }
            Words {
                visible: text !== ""
                y: root.fahrenheit ? 0 : 6
                text: sign.value[1]
                font.pixelSize: root.fahrenheit ? 17 : 9
            }
        }
        Words {
            width: parent.width
            y: 31
            horizontalAlignment: Text.AlignHCenter
            text: sign.label
            font.pixelSize: 14
            font.bold: false
        }
    }

    DashboardFlip {
        anchors.fill: parent
        flipped: root.flipped
        duration: root.flipMs

        Image {
            id: board
            y: parent.height - height
            source: root.picture("Base")
        }
        Rectangle {
            visible: board.status !== Image.Ready
            x: 8
            y: 48
            width: 258
            height: 128
            radius: 5
            color: "#a5622c"
        }
        Image {
            x: 8
            y: 4
            visible: !root.closed && root.report !== null
            source: root.picture("Snow" + (root.baseInches >= 30 ? 3 : root.baseInches >= 15 ? 2 : root.baseInches >= 3 ? 1 : 0))
        }
        DashboardText {
            id: name
            x: 21
            y: Math.round(73 - height / 2)
            width: 186
            text: root.resort.toUpperCase()
            fontSizeMode: Text.HorizontalFit
            minimumPixelSize: 9
            elide: Text.ElideRight
            style: Text.Raised
            styleColor: "#6d6e71"
            font.family: "Arial Rounded MT Bold"
            font.pixelSize: 22
            font.bold: true
            MouseArea {
                anchors.fill: parent
                onClicked: Qt.openUrlExternally("https://www.openstreetmap.org/?mlat=" + (root.widgetConfig.lat ?? 38.935)
                    + "&mlon=" + (root.widgetConfig.lon ?? -119.94) + "#map=12/"
                    + (root.widgetConfig.lat ?? 38.935) + "/" + (root.widgetConfig.lon ?? -119.94))
            }
        }
        DashboardText {
            x: parent.width - 33 - width
            y: Math.round(73 - height / 2)
            text: root.report === null ? "- -"
                : Math.round(root.fahrenheit ? root.report.temperature * 9 / 5 + 32 : root.report.temperature)
            style: Text.Raised
            styleColor: "#3f0b00"
            font.family: "Arial Rounded MT Bold"
            font.pixelSize: 28
            font.bold: true
        }
        Image {
            x: 244
            y: 59
            source: root.picture(root.report === null && !root.unavailable ? "dot" : "Degrees")
        }

        Item {
            visible: !root.closed
            x: 20
            y: 109
            width: 235
            height: 55
            Image {
                id: signs
                source: root.picture("Signs")
            }
            Repeater {
                model: signs.status !== Image.Ready ? ["#3fae12", "#2256c8", "#6a2ac0", "#d8161a"] : []
                Rectangle {
                    required property string modelData
                    required property int index
                    x: index * 61 + 2
                    width: 48
                    height: 52
                    radius: 2
                    color: modelData
                }
            }
            Sign {
                x: 3
                visible: root.report !== null
                value: root.depth((root.report?.fresh ?? 0) / 100)
                label: "new"
            }
            Sign {
                x: 64
                visible: root.report !== null
                value: root.depth(root.report?.base ?? 0)
                label: "base"
            }
            Sign {
                x: 125
                visible: root.report !== null
                value: ["–", ""]
                label: "trails"
            }
            Image {
                x: 197
                y: 6
                source: root.condition[1] !== "" ? root.picture(root.condition[1]) : ""
            }
            Words {
                x: 188
                y: Math.round(38 - height / 2)
                width: 42
                horizontalAlignment: Text.AlignHCenter
                text: root.condition[0]
                lineHeight: 0.8
                font.pixelSize: text.length > 7 ? 9 : 13
                font.bold: false
            }
        }
        Item {
            visible: root.closed
            x: 20
            y: 109
            width: 235
            height: 55
            Image {
                id: closedSign
                source: root.picture("Closed")
            }
            Rectangle {
                visible: closedSign.status !== Image.Ready
                anchors.fill: parent
                radius: 2
                color: "#b01818"
            }
            Words {
                width: 233
                anchors.verticalCenter: parent.verticalCenter
                horizontalAlignment: Text.AlignHCenter
                text: root.unavailable ? "Resort conditions unavailable." : "CLOSED"
                font.pixelSize: root.unavailable ? 14 : 24
            }
        }
        DashboardInfoButton {
            x: 249
            y: 158
            pictures: root.shared
            widgetHovered: root.hovered
            onClicked: {
                root.notice = ""
                root.flipped = true
                field.text = root.resort
                field.selectAll()
            }
        }

        back: [
            Image {
                id: backPicture
                y: 40
                source: root.picture("back")
            },
            Rectangle {
                visible: backPicture.status !== Image.Ready
                x: 8
                y: 48
                width: 258
                height: 128
                radius: 5
                color: ThemeValues.color("#4d4d50")
            },
            Words {
                x: 23
                y: 51
                text: "Ski Resort:"
                font.pixelSize: 10
            },
            DashboardField {
                id: field
                x: 22
                y: 65
                width: 177
                fontFamily: root.fontFamily
                fontSize: 12
                onAccepted: root.find(text)
                onDismissed: root.flipped = false
            },
            Words {
                x: 208
                y: 50
                text: "Degrees:"
                font.pixelSize: 10
            },
            Words {
                x: 23
                y: 88
                text: root.notice
                font.pixelSize: 10
            },
            DashboardText {
                x: 23
                y: 146
                text: "Open-Meteo, © OpenStreetMap"
                font.family: root.fontFamily
                font.pixelSize: 10
            },
            DashboardDoneButton {
                x: 255 - width
                y: 139
                pictures: root.shared
                fontFamily: root.fontFamily
                onClicked: root.find(field.text)
            },
            DashboardPopup {
                x: 206
                y: 65
                width: 48
                fontFamily: root.fontFamily
                entries: [{ text: "°F", value: true }, { text: "°C", value: false }]
                value: root.fahrenheit
                onChosen: value => root.change({ fahrenheit: value })
            }
        ]
    }
}
