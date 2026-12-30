// Weather: now, and with a click the next six days. The back has the city,
// the unit and whether to show lows. The forecast is Open-Meteo's.

import QtQuick
import "ThemeValues.js" as ThemeValues

Item {
    id: root
    width: 284

    // { city, lat, lon, fahrenheit, lows, folded }
    property var widgetConfig: ({})
    property string themeDir: ""
    property string fontFamily: ""
    property int flipMs: 700
    property bool hovered: false
    readonly property var closeInset: [13, 10]
    signal configChanged(var cfg)

    property bool flipped: false
    readonly property bool folded: widgetConfig.folded ?? false
    readonly property bool lows: widgetConfig.lows ?? false
    readonly property bool fahrenheit: widgetConfig.fahrenheit
        ?? Qt.locale().measurementSystem === Locale.ImperialUSSystem
    readonly property string city: widgetConfig.city ?? "Cupertino"

    readonly property int fullHeight: lows ? 182 : 162
    height: flipped ? 162 : folded ? 71 : fullHeight
    property bool settled: false
    Component.onCompleted: Qt.callLater(() => settled = true)
    property int unfoldMs: 250
    Behavior on height {
        enabled: root.settled
        NumberAnimation { duration: root.unfoldMs; easing.type: Easing.InOutSine }
    }

    readonly property string pictures: themeDir !== "" ? "file://" + themeDir + "/images/dashboard/weather/" : ""
    readonly property string shared: themeDir !== "" ? "file://" + themeDir + "/images/dashboard/shared/" : ""

    function change(what) {
        configChanged(Object.assign({}, widgetConfig, what))
    }

    // --- The weather ---

    // Open-Meteo's answer: { current, daily }, in degrees Celsius; null until
    // it came.
    property var weather: null
    readonly property bool night: weather !== null && weather.current.is_day === 0
    onCityChanged: Qt.callLater(fetchWeather)

    function degrees(celsius) {
        return Math.round(fahrenheit ? celsius * 9 / 5 + 32 : celsius) + "º"
    }

    // The World Meteorological Organization's codes as the pictures' names:
    // [large, small].
    function look(code, atNight) {
        if (code === 0) return [atNight ? "moon" : "sun", "sun"]
        if (code <= 2) return [atNight ? "moon-clouds" : "partlycloudy", "sun-cloud"]
        if (code === 3) return ["cloudy", "clouds"]
        if (code <= 48) return ["fog", "fog"]
        if (code === 56 || code === 57 || code === 66 || code === 67) return ["ice", "ice"]
        if (code <= 65) return ["rain", "rain"]
        if (code === 77 || code === 85) return ["flurries", "flurries"]
        if (code <= 75 || code === 86) return ["snow", "snow"]
        if (code <= 82) return [atNight ? "rain" : "rain&sun", atNight ? "rain" : "sun-rain"]
        if (code >= 96) return ["hail", "hail"]
        return ["lightening", "lightning"]
    }
    // Each large picture's size, and how far its top is above the widget's
    // and its left from it.
    readonly property var largePictures: ({
        "sun": [135, 135, 41, 76], "partlycloudy": [201, 135, 41, 46], "cloudy": [138, 82, 14, 75],
        "rain": [115, 151, 6, 86], "lightening": [151, 110, 28, 69], "snow": [264, 139, 84, 11],
        "hail": [264, 166, 146, 15], "moon": [65, 68, 0, 110], "flurries": [227, 155, 78, 30],
        "fog": [352, 87, 1, -31], "ice": [126, 72, 5, 77], "partlycomboclouds": [201, 57, 4, 50],
        "rain&sun": [134, 168, 37, 76]
    })
    readonly property string large: weather !== null ? look(weather.current.weather_code, night)[0] : ""
    readonly property string moonPicture: {
        // Of 24, the 13th is the full moon.
        const age = ((Date.now() / 86400000 - 10962.76) % 29.530588 + 29.530588) % 29.530588
        return "moonphases/moon-" + (Math.round(age / 29.530588 * 24) % 24 + 1)
    }

    function ask(address, answered) {
        const request = new XMLHttpRequest()
        request.onreadystatechange = () => {
            if (request.readyState !== XMLHttpRequest.DONE) {
                return
            }
            let answer = null
            try {
                answer = request.status === 200 ? JSON.parse(request.responseText) : null
            } catch (e) {
                console.warn("Weather: " + e)
            }
            answered(answer)
        }
        request.open("GET", address)
        request.send()
    }

    function fetchWeather() {
        ask("https://api.open-meteo.com/v1/forecast?latitude=" + (widgetConfig.lat ?? 37.323)
            + "&longitude=" + (widgetConfig.lon ?? -122.032)
            + "&current=temperature_2m,weather_code,is_day"
            + "&daily=weather_code,temperature_2m_max,temperature_2m_min&timezone=auto", answer => {
            if (answer?.current && answer?.daily) {
                root.weather = answer
            }
        })
    }

    property string searchState: ""
    function findCity(name) {
        const wanted = name.trim()
        if (wanted === "" || wanted === city) {
            flipped = false
            return
        }
        searchState = "Validating…"
        // "City, State" is looked up as the city, then narrowed down.
        const [place, region] = wanted.split(",").map(part => part.trim())
        ask("https://geocoding-api.open-meteo.com/v1/search?count=10&name=" + encodeURIComponent(place), answer => {
            const found = answer?.results ?? []
            const near = found.find(one => region && [one.admin1, one.country, one.country_code]
                .some(part => (part ?? "").toLowerCase().startsWith(region.toLowerCase()))) ?? found[0]
            if (!near) {
                root.searchState = "No cities found."
                return
            }
            root.searchState = ""
            root.change({ city: near.name, lat: near.latitude, lon: near.longitude })
            root.flipped = false
        })
    }

    Timer {
        interval: 1800000
        running: root.visible
        repeat: true
        triggeredOnStart: true
        onTriggered: root.fetchWeather()
    }

    component Words: DashboardText {
        font.family: root.fontFamily
        font.bold: true
    }

    DashboardFlip {
        anchors.fill: parent
        flipped: root.flipped
        duration: root.flipMs

        Item {
            anchors.fill: parent
            readonly property string half: root.pictures === "" ? ""
                : root.pictures + "weather_" + (root.night ? "night_" : "day_")

            Image {
                id: topPart
                width: 284
                height: 30
                source: parent.half !== "" ? parent.half + "top.png" : ""
            }
            Image {
                y: 30
                width: 284
                height: parent.height - 56
                source: parent.half !== "" ? parent.half + "middle.png" : ""
            }
            Image {
                y: parent.height - 26
                width: 284
                height: 26
                source: parent.half !== "" ? parent.half + "bottom.png" : ""
            }
            Rectangle {
                visible: topPart.status !== Image.Ready
                anchors.fill: parent
                anchors.margins: 8
                radius: 6
                color: "#3d5a80"
            }
        }

        Repeater {
            model: root.large === "" ? []
                : root.large === "moon-clouds" ? ["moon", "partlycomboclouds"] : [root.large]
            Image {
                required property string modelData
                readonly property var place: root.largePictures[modelData]
                x: place[3]
                y: -place[2]
                width: place[0]
                height: place[1]
                source: root.pictures !== "" ? root.pictures + "Icons/"
                    + encodeURIComponent(modelData === "moon" ? root.moonPicture : modelData)
                        .replace("%2F", "/") + ".png" : ""
            }
        }

        Words {
            x: 19
            width: 90
            y: 10
            horizontalAlignment: Text.AlignHCenter
            visible: root.weather !== null
            text: root.weather !== null ? "H: " + root.degrees(root.weather.daily.temperature_2m_max[0]) : ""
            color: ThemeValues.color("#ffffffb3")
            font.pixelSize: 10
        }
        Words {
            x: 19
            width: 90
            y: 22
            horizontalAlignment: Text.AlignHCenter
            text: root.city
            elide: Text.ElideRight
            font.pixelSize: 13
            font.letterSpacing: -0.4
        }
        Words {
            x: 19
            width: 90
            y: 37
            horizontalAlignment: Text.AlignHCenter
            visible: root.weather !== null
            text: root.weather !== null ? "L: " + root.degrees(root.weather.daily.temperature_2m_min[0]) : ""
            color: ThemeValues.color("#ffffffb3")
            font.pixelSize: 10
        }
        DashboardText {
            anchors.right: parent.right
            anchors.rightMargin: 27
            y: Math.round(31 - height / 2)
            visible: root.weather !== null
            text: root.weather !== null ? root.degrees(root.weather.current.temperature_2m).replace("º", "") : ""
            font.family: root.fontFamily
            font.weight: Font.Light
            font.pixelSize: 49
        }
        Image {
            x: 256
            y: 12
            visible: root.weather !== null
            source: root.pictures !== "" ? root.pictures + "degree.png" : ""
        }

        Item {
            y: 60
            width: parent.width
            height: Math.max(0, parent.height - 60 - 10)
            clip: true
            visible: height > 2

            Image {
                x: 14
                y: 1
                width: 256
                height: 21
                source: root.pictures !== "" ? root.pictures + "forecast_dayband" + (root.night ? "_night" : "") + ".png" : ""
            }
            Image {
                x: 13
                width: 259
                height: 84 + (root.fullHeight - 162)
                source: root.pictures !== "" ? root.pictures + "forecast_grid.png" : ""
            }
            Repeater {
                model: root.weather !== null ? Math.min(6, root.weather.daily.time.length) : 0
                Item {
                    id: day
                    required property int index
                    readonly property var daily: root.weather.daily
                    x: [15, 58, 100, 141, 182, 227][index]
                    width: 42
                    Words {
                        width: parent.width
                        y: 4
                        horizontalAlignment: Text.AlignHCenter
                        text: Qt.locale("en_US").dayName(new Date(day.daily.time[day.index] + "T12:00").getDay(),
                                                  Locale.ShortFormat).toUpperCase()
                        font.pixelSize: 12
                    }
                    Image {
                        x: 1
                        y: 23
                        width: 40
                        fillMode: Image.PreserveAspectFit
                        source: root.pictures !== "" ? root.pictures + "Minis/"
                            + root.look(day.daily.weather_code[day.index], false)[1] + ".png" : ""
                    }
                    Words {
                        width: parent.width
                        y: 54
                        horizontalAlignment: Text.AlignHCenter
                        text: root.degrees(day.daily.temperature_2m_max[day.index])
                        font.pixelSize: 18
                        font.letterSpacing: -0.5
                    }
                    Words {
                        visible: root.lows
                        width: parent.width
                        y: 77
                        horizontalAlignment: Text.AlignHCenter
                        text: root.degrees(day.daily.temperature_2m_min[day.index])
                        color: root.night ? "#58525a" : "#7696c1"
                        font.pixelSize: 14
                    }
                }
            }
        }

        MouseArea {
            anchors.fill: parent
            onClicked: mouse => {
                root.unfoldMs = mouse.modifiers & Qt.ShiftModifier ? 2500 : 250
                root.change({ folded: !root.folded })
            }
        }
        DashboardInfoButton {
            x: 258
            y: parent.height - 27
            pictures: root.shared
            widgetHovered: root.hovered
            onClicked: {
                cityField.text = root.city
                root.searchState = ""
                root.flipped = true
                cityField.forceActiveFocus()
                cityField.selectAll()
            }
        }

        back: [
            Image {
                id: backPicture
                anchors.fill: parent
                source: root.pictures !== "" ? root.pictures + "weather_backside.png" : ""
            },
            Rectangle {
                visible: backPicture.status !== Image.Ready
                anchors.fill: parent
                anchors.margins: 8
                radius: 6
                color: "#2c2c30"
            },
            Words {
                x: 22
                y: 11
                text: "City, State, or ZIP Code:"
                font.pixelSize: 10
            },
            Rectangle {
                x: 22
                y: 25
                width: 160
                height: 19
                color: "#ffffff"
                border.color: "#808080"
                TextInput {
                    id: cityField
                    anchors.fill: parent
                    anchors.leftMargin: 4
                    anchors.rightMargin: 4
                    verticalAlignment: TextInput.AlignVCenter
                    clip: true
                    font.family: root.fontFamily
                    font.pixelSize: 11
                    renderType: TextInput.NativeRendering
                    selectByMouse: true
                    onAccepted: root.findCity(text)
                }
            },
            Words {
                x: 22
                y: 50
                text: root.searchState
                font.pixelSize: 10
            },
            Words {
                x: 192
                y: 11
                text: "Degrees:"
                font.pixelSize: 10
            },
            Item {
                x: 23
                y: 131
                width: 140
                height: 14
                Rectangle {
                    y: 1
                    width: 12
                    height: 12
                    radius: 2
                    color: "#f4f4f4"
                    border.color: "#707070"
                    Text {
                        anchors.centerIn: parent
                        visible: root.lows
                        text: "✓"
                        font.pixelSize: 11
                        font.bold: true
                    }
                }
                Words {
                    x: 17
                    anchors.verticalCenter: parent.verticalCenter
                    text: "Include lows in 6-day forecast"
                    font.pixelSize: 10
                }
                MouseArea {
                    anchors.fill: parent
                    onClicked: root.change({ lows: !root.lows })
                }
            },
            DashboardDoneButton {
                x: parent.width - 25 - width
                y: 128
                pictures: root.shared
                fontFamily: root.fontFamily
                onClicked: root.findCity(cityField.text)
            },
            DashboardPopup {
                x: 192
                y: 25
                width: 50
                fontFamily: root.fontFamily
                entries: [{ text: "°F", value: true }, { text: "°C", value: false }]
                value: root.fahrenheit
                onChosen: value => root.change({ fahrenheit: value })
            }
        ]
    }
}
