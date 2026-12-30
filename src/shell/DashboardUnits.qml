// Unit Converter: an amount in one unit on the left, in another on the right;
// either can be typed. The currencies' rates are the European Central Bank's,
// from frankfurter.dev.

import QtQuick
import "ThemeValues.js" as ThemeValues
import "UnitTables.js" as UnitTables

DashboardWidget {
    id: root
    kind: "units"
    width: 351
    height: 163
    closeInset: [8, 3]

    // { category, units: { category: [from, to] } }, units by their names.
    readonly property var category:
        UnitTables.categories.find(one => one.name === widgetConfig.category) ?? UnitTables.categories[0]
    readonly property bool currency: category.name === "Currency"
    readonly property var units: currency ? currencies : category.units
    readonly property var chosen: (widgetConfig.units ?? ({}))[category.name]
        ?? (currency ? homeCurrencies() : [])
    readonly property var from: units.find(unit => unit[0] === chosen[0]) ?? units[category.from]
    readonly property var to: units.find(unit => unit[0] === chosen[1]) ?? units[category.to]
    readonly property string point: Qt.locale().decimalPoint
    readonly property int digits: currency ? Math.min(from?.[3] ?? 2, to?.[3] ?? 2) : category.digits

    // [name, dollars for one, 0, places after the point]
    property var currencies: []
    property string rateDate: ""
    property bool rateless: false

    function homeCurrencies() {
        const home = Qt.locale().currencySymbol(Locale.CurrencyIsoCode)
        const named = code => currencies.find(unit => unit[4] === code)?.[0]
        return home !== "USD" && named(home) ? [named("USD"), named(home)] : [named("USD"), named("EUR")]
    }

    function takeKeys() {
        if (!flipped && !left.activeFocus && !right.activeFocus) {
            left.forceActiveFocus()
        }
    }

    // Writes the other side of `side`.
    function convert(side) {
        const amount = UnitTables.read(side.text, point)
        const other = side === left ? right : left
        if (!from || !to || isNaN(amount)) {
            if (side.text.trim() === "") {
                other.text = ""
            }
            return
        }
        const value = side === left ? UnitTables.convert(amount, from, to) : UnitTables.convert(amount, to, from)
        other.text = UnitTables.written(value, digits, point)
    }

    function chooseCategory(name) {
        if (name !== category.name) {
            left.text = ""
            right.text = ""
            change({ category: name })
        }
    }
    function chooseUnits(one, other) {
        const kept = Object.assign({}, widgetConfig.units)
        kept[category.name] = [one, other]
        change({ units: kept })
    }
    // The amount typed stays, the other follows its new unit.
    onFromChanged: Qt.callLater(convert, right.text !== "" && left.activeFocus === false ? right : left)
    onToChanged: Qt.callLater(convert, left)

    function fetchRates() {
        ask("names", "https://api.frankfurter.dev/v1/currencies", names => {
            root.ask("rates", "https://api.frankfurter.dev/v1/latest?base=USD", answer => {
                root.rateless = !names || !answer?.rates
                if (root.rateless) {
                    return
                }
                const rates = Object.assign({ USD: 1 }, answer.rates)
                root.rateDate = answer.date
                root.currencies = Object.keys(rates).map(code => {
                    const places = ["JPY", "KRW", "IDR", "HUF", "ISK"].includes(code) ? 0 : 2
                    return [(names[code] ?? code) + " (" + code + ")", 1 / rates[code], 0, places, code]
                }).sort((one, other) => one[4] === "USD" ? -1 : other[4] === "USD" ? 1
                                        : one[0].localeCompare(other[0]))
            })
        })
    }
    Timer {
        interval: root.rateless ? 30000 : 3600000
        running: root.currency && root.shown
        repeat: true
        triggeredOnStart: true
        onTriggered: root.fetchRates()
    }

    component Words: DashboardText {
        font.family: root.fontFamily
        font.pixelSize: 12
        font.bold: true
        color: "#444444"
        style: Text.Raised
        styleColor: "#ffffff"
        elide: Text.ElideRight
    }
    component BackWords: DashboardText {
        font.family: root.fontFamily
        font.pixelSize: 10
        font.bold: true
    }
    component Amount: DashboardField {
        y: 102
        width: 139
        height: 24
        bare: front.status === Image.Ready
        fontFamily: root.fontFamily
        fontSize: 18
        input.maximumLength: 13
    }

    DashboardFlip {
        anchors.fill: parent
        flipped: root.flipped
        duration: root.flipMs

        Image {
            id: front
            anchors.fill: parent
            source: root.picture("front")
        }
        Rectangle {
            visible: front.status !== Image.Ready
            anchors.fill: parent
            anchors.margins: 6
            radius: 8
            color: "#d8d8d8"
            border.color: "#909090"
        }
        Image {
            x: 16
            y: 1
            width: 319
            height: 24
            source: root.category.name === "Time"
                ? root.picture(clock.halves ? (clock.now.getHours() < 12 ? "Time_am" : "Time_pm") : "Time_24")
                : root.picture(root.category.name)
        }

        // The Time category's picture is a clock.
        Item {
            id: clock
            property var now: new Date()
            readonly property bool halves: Qt.locale().timeFormat(Locale.ShortFormat).toLowerCase().includes("a")
            visible: root.category.name === "Time" && front.status === Image.Ready
            Timer {
                interval: 1000
                running: clock.visible && root.shown
                repeat: true
                triggeredOnStart: true
                onTriggered: clock.now = new Date()
            }
            component Digits: DashboardText {
                y: 7
                font.family: "UC LCD"
                font.pixelSize: 16
                color: "#14c9c3"
            }
            Digits {
                x: 139
                width: 21
                horizontalAlignment: Text.AlignRight
                text: clock.halves ? (clock.now.getHours() + 11) % 12 + 1 : clock.now.getHours()
            }
            Digits {
                x: 167
                text: String(clock.now.getMinutes()).padStart(2, "0")
            }
            Digits {
                x: 193
                text: String(clock.now.getSeconds()).padStart(2, "0")
            }
        }

        Words {
            x: 16
            y: 31
            width: 82
            horizontalAlignment: Text.AlignRight
            text: "Convert"
        }
        Words {
            x: 113
            y: 31
            width: 118
            text: root.category.name
        }
        Words {
            x: 32
            y: 77
            width: 118
            text: root.from?.[0] ?? ""
        }
        Words {
            x: 194
            y: 77
            width: 118
            text: root.to?.[0] ?? ""
        }
        Amount {
            id: left
            x: 25
            onEdited: root.convert(left)
            input.KeyNavigation.tab: right
        }
        Amount {
            id: right
            x: 187
            onEdited: root.convert(right)
            input.KeyNavigation.tab: left
        }
        DashboardText {
            x: 25
            width: 298
            y: root.height - 18 - height
            horizontalAlignment: Text.AlignHCenter
            visible: root.currency
            text: root.rateless ? "Data unavailable." : root.rateDate === "" ? "Retrieving data."
                : "Last updated: " + Qt.formatDate(new Date(root.rateDate + "T12:00"), Qt.locale(), Locale.ShortFormat)
            color: "#232323"
            style: Text.Raised
            styleColor: "#ffffff"
            font.family: root.fontFamily
            font.pixelSize: 9
            font.bold: true
        }
        DashboardInfoButton {
            x: 327
            y: 130
            visible: root.currency
            pictures: root.shared
            tone: "black"
            widgetHovered: root.hovered
            onClicked: root.flipped = true
        }

        DashboardPopup {
            x: 25
            y: 70
            width: 140
            height: 28
            bare: front.status === Image.Ready
            fontFamily: root.fontFamily
            entries: root.units.map(unit => ({ text: unit[0], value: unit[0] }))
            value: root.from?.[0]
            onChosen: name => {
                root.chooseUnits(name, root.to[0])
                right.input.forceActiveFocus()
            }
        }
        DashboardPopup {
            x: 186
            y: 70
            width: 140
            height: 28
            bare: front.status === Image.Ready
            fontFamily: root.fontFamily
            entries: root.units.map(unit => ({ text: unit[0], value: unit[0] }))
            value: root.to?.[0]
            onChosen: name => {
                root.chooseUnits(root.from[0], name)
                left.input.forceActiveFocus()
            }
        }
        DashboardPopup {
            x: 107
            y: 25
            width: 140
            height: 28
            bare: front.status === Image.Ready
            fontFamily: root.fontFamily
            entries: UnitTables.categories.map(one => ({ text: one.name, value: one.name }))
            value: root.category.name
            onChosen: name => root.chooseCategory(name)
        }

        back: [
            Image {
                id: backPicture
                anchors.fill: parent
                source: root.picture("backside")
            },
            Rectangle {
                visible: backPicture.status !== Image.Ready
                anchors.fill: parent
                anchors.margins: 6
                radius: 8
                color: ThemeValues.color("#4d4d50")
            },
            BackWords {
                x: 100
                y: 51
                text: "Currency conversion provided by"
            },
            BackWords {
                x: 102
                y: 75
                text: "European Central Bank, frankfurter.dev"
            },
            DashboardDoneButton {
                x: parent.width - 18 - width
                y: parent.height - 22 - height
                pictures: root.shared
                fontFamily: root.fontFamily
                onClicked: root.flipped = false
            }
        ]
    }
}
