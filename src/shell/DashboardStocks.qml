// Stocks: a list of prices with the day's change, and under it, unrolled by a
// click on a row, its chart, its figures and its news. The figures are Yahoo
// Finance's.

import QtQuick
import "ThemeValues.js" as ThemeValues

DashboardWidget {
    id: root
    kind: "stocks"
    width: 226
    closeInset: [8, 5]

    // { stocks: [{ symbol, name }], chosen, points, range }
    readonly property var stocks: widgetConfig.stocks ?? [
        { symbol: "^DJI", name: "DOW JONES INDUSTRIAL AVERAGE" }, { symbol: "^IXIC", name: "NASDAQ COMPOSITE" },
        { symbol: "AAPL", name: "Apple Inc." }, { symbol: "EBAY", name: "eBay" },
        { symbol: "GOOG", name: "Google Inc." }, { symbol: "AMZN", name: "Amazon.com, Inc." }
    ]
    // "" while the lower part is rolled up.
    readonly property string chosen: widgetConfig.chosen ?? stocks[0]?.symbol ?? ""
    readonly property bool points: widgetConfig.points ?? false
    readonly property string range: widgetConfig.range ?? "1d"
    readonly property var quote: quotes[chosen] ?? null
    property int page: 0

    property int slideMs: 250
    property real panelHeight: chosen !== "" ? 116 : 0
    Behavior on panelHeight {
        NumberAnimation { duration: root.slideMs; easing.type: Easing.InOutSine }
    }
    readonly property int panelTop: 4 + 30 * stocks.length + 5
    readonly property int fullHeight: Math.max(150, Math.round(panelTop + panelHeight + 46))
    height: flipped ? Math.max(260, fullHeight) : fullHeight

    // --- Prices ---

    // By symbol: Yahoo's `meta` of the day's chart, and `open`.
    property var quotes: ({})
    property var chart: null
    property string chartState: ""
    property var news: []
    property date fetched
    property bool failed: false

    function address(symbol, range, interval) {
        return "https://query1.finance.yahoo.com/v8/finance/chart/" + encodeURIComponent(symbol)
            + "?range=" + range + "&interval=" + interval
    }
    function fetchPrices() {
        for (const stock of stocks) {
            const symbol = stock.symbol
            ask("price " + symbol, address(symbol, "1d", "5m"), answer => {
                const result = answer?.chart?.result?.[0]
                root.failed = !result
                if (!result) {
                    return
                }
                const next = Object.assign({}, root.quotes)
                next[symbol] = Object.assign({}, result.meta,
                    { open: (result.indicators?.quote?.[0]?.open ?? []).find(price => price !== null) })
                root.quotes = next
                root.fetched = new Date()
            })
        }
        fetchChart()
        fetchNews()
    }
    readonly property var ranges: ({
        "1d": ["1d", "5m"], "1w": ["5d", "15m"], "1m": ["1mo", "1d"], "3m": ["3mo", "1d"],
        "6m": ["6mo", "1d"], "1y": ["1y", "1wk"], "2y": ["2y", "1wk"]
    })
    function fetchChart() {
        if (chosen === "") {
            return
        }
        const [span, interval] = ranges[range]
        if (chart === null) {
            chartState = "Retrieving Chart…"
        }
        ask("chart", address(chosen, span, interval), answer => {
            const result = answer?.chart?.result?.[0]
            const prices = result?.indicators?.quote?.[0]?.close ?? []
            const points = (result?.timestamp ?? []).map((time, index) => [time, prices[index]])
                .filter(point => typeof point[1] === "number")
            root.chartState = !result ? "Error retrieving chart" : points.length === 0 ? "No chart data" : ""
            root.chart = points.length > 0 ? { meta: result.meta, points: points } : null
        })
    }
    function fetchNews() {
        if (chosen !== "") {
            ask("news", "https://query1.finance.yahoo.com/v1/finance/search?quotesCount=0&newsCount=12&q="
                + encodeURIComponent(chosen), answer => root.news = answer?.news ?? [])
        }
    }
    onChosenChanged: {
        chart = null
        news = []
        Qt.callLater(fetchChart)
        Qt.callLater(fetchNews)
    }
    onRangeChanged: {
        chart = null
        Qt.callLater(fetchChart)
    }
    onStocksChanged: Qt.callLater(fetchPrices)
    Timer {
        interval: 120000
        running: root.shown
        repeat: true
        triggeredOnStart: true
        onTriggered: root.fetchPrices()
    }

    function shortName(symbol) {
        return ({ "^DJI": "DOW J", "^IXIC": "NASDAQ", "^GSPC": "S&P 500" })[symbol] ?? symbol
    }
    function amount(value) {
        return typeof value === "number" ? value.toFixed(2) : "—"
    }
    function volume(value) {
        return value ? (value / 1e6).toFixed(value >= 1e8 ? 1 : 2) + "M" : "—"
    }
    function changeOf(one) {
        const before = one?.previousClose ?? one?.chartPreviousClose
        return one && before ? one.regularMarketPrice - before : 0
    }
    readonly property bool marketsOpen: Object.values(quotes).some(one => {
        const regular = one.currentTradingPeriod?.regular
        return regular && fetched.getTime() / 1000 >= regular.start && fetched.getTime() / 1000 < regular.end
    })

    component Words: DashboardText {
        font.family: root.fontFamily
        font.pixelSize: 12
        font.bold: true
    }
    component Press: MouseArea {
        cursorShape: Qt.PointingHandCursor
    }

    DashboardFlip {
        anchors.fill: parent
        flipped: root.flipped
        duration: root.flipMs

        Rectangle {
            visible: topEdge.status !== Image.Ready
            anchors.fill: parent
            anchors.leftMargin: 5
            anchors.rightMargin: 5
            anchors.bottomMargin: 10
            radius: 4
            color: "#0a1c4a"
        }
        Image {
            id: topEdge
            source: root.picture("top")
        }
        Image {
            y: root.fullHeight - 16
            source: root.picture("bottom")
        }
        Repeater {
            model: [["shadowleft", 0, 5], ["insidetop_repeat", 5, 216], ["shadowright", 221, 5]]
            Image {
                required property var modelData
                x: modelData[1]
                y: 8
                width: modelData[2]
                height: root.fullHeight - 24
                source: root.picture(modelData[0])
            }
        }
        Image {
            x: 5
            y: 8
            source: root.picture("insidetop_top")
        }

        Column {
            x: 9
            y: 4
            Repeater {
                model: root.stocks
                Item {
                    id: row
                    required property var modelData
                    required property int index
                    readonly property var quote: root.quotes[modelData.symbol] ?? null
                    readonly property real change: root.changeOf(quote)
                    readonly property bool picked: root.chosen === modelData.symbol
                    readonly property bool last: index === root.stocks.length - 1
                    width: 208
                    height: 30

                    // The rows' pictures are 1 or 50 high: the 50's top or
                    // bottom 30 carry the list's round corners.
                    Item {
                        anchors.fill: parent
                        clip: true
                        Image {
                            id: ground
                            readonly property string stem: row.picked
                                ? "row_selected" + (row.index === 0 ? "_first" : row.last ? "_last" : "")
                                : row.index === 0 ? "row_first"
                                : (row.index % 2 === 0 ? "row_odd" : "row_even") + (row.last ? "_last" : "")
                            width: 208
                            height: ["row_odd", "row_even", "row_selected"].includes(stem) ? 30 : implicitHeight
                            y: row.last && row.index > 0 ? 30 - height : 0
                            fillMode: stem === "row_selected" ? Image.TileHorizontally : Image.Stretch
                            source: root.picture(stem)
                        }
                    }
                    Rectangle {
                        visible: ground.status !== Image.Ready
                        anchors.fill: parent
                        color: row.picked ? "#3b5fa8" : row.index % 2 === 0 ? "#aeb6cf" : "#8ea6cd"
                    }
                    Words {
                        x: 5
                        width: 60
                        anchors.verticalCenter: parent.verticalCenter
                        elide: Text.ElideRight
                        text: root.shortName(row.modelData.symbol)
                        style: Text.Raised
                        styleColor: ThemeValues.color("#00000060")
                    }
                    Words {
                        x: 72
                        width: 65
                        anchors.verticalCenter: parent.verticalCenter
                        horizontalAlignment: Text.AlignRight
                        text: row.quote ? root.amount(row.quote.regularMarketPrice) : ""
                        style: Text.Raised
                        styleColor: ThemeValues.color("#00000060")
                    }
                    Press {
                        anchors.fill: parent
                        onClicked: mouse => {
                            root.slideMs = mouse.modifiers & Qt.ShiftModifier ? 2500 : 250
                            root.change({ chosen: row.picked ? "" : row.modelData.symbol })
                        }
                        onDoubleClicked: Qt.openUrlExternally("https://finance.yahoo.com/quote/"
                            + encodeURIComponent(row.modelData.symbol))
                    }
                    Item {
                        x: 142
                        y: 5
                        width: 62
                        height: 20
                        BorderImage {
                            id: button
                            anchors.fill: parent
                            border { left: 5; right: 5; top: 1; bottom: 1 }
                            source: root.picture(row.change < 0 ? "btn_red" : "btn_green")
                        }
                        Rectangle {
                            visible: button.status !== Image.Ready
                            anchors.fill: parent
                            radius: 4
                            color: row.change < 0 ? "#b8342c" : "#3f9a34"
                        }
                        Words {
                            x: 5
                            anchors.verticalCenter: parent.verticalCenter
                            visible: row.quote !== null
                            text: row.change < 0 ? "−" : "+"
                        }
                        Words {
                            anchors.right: parent.right
                            anchors.rightMargin: 5
                            anchors.verticalCenter: parent.verticalCenter
                            text: row.quote === null ? "" : root.points ? Math.abs(row.change).toFixed(2)
                                : (Math.abs(row.change) / (row.quote.regularMarketPrice - row.change) * 100).toFixed(2) + "%"
                        }
                        Press {
                            anchors.fill: parent
                            onClicked: root.change({ points: !root.points })
                        }
                    }
                }
            }
        }

        // --- The lower part ---

        Item {
            x: 9
            y: root.panelTop
            width: 208
            height: root.panelHeight
            clip: true

            Image {
                id: panelPicture
                source: root.picture("carousel")
            }
            Rectangle {
                visible: panelPicture.status !== Image.Ready
                width: 208
                height: 116
                radius: 4
                color: "#13255c"
            }

            Item {
                visible: root.page === 0
                anchors.fill: parent

                Row {
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: 3
                    spacing: 1
                    Repeater {
                        model: ["1d", "1w", "1m", "3m", "6m", "1y", "2y"]
                        Rectangle {
                            id: span
                            required property string modelData
                            readonly property bool picked: root.range === modelData
                            width: 26
                            height: 15
                            radius: 9
                            color: picked ? "#ffffff" : "transparent"
                            Words {
                                anchors.centerIn: parent
                                text: span.modelData
                                font.pixelSize: 11
                                color: span.picked ? "#304873" : "#ffffff"
                            }
                            Press {
                                anchors.fill: parent
                                onClicked: root.change({ range: span.modelData })
                            }
                        }
                    }
                }
                Words {
                    y: 52
                    width: 208
                    horizontalAlignment: Text.AlignHCenter
                    text: root.chartState
                }
                Canvas {
                    id: graph
                    y: 20
                    width: 170
                    height: 78
                    visible: root.chart !== null
                    readonly property string shading: root.picture("chart_gradient")
                    readonly property var chart: root.chart
                    onShadingChanged: {
                        if (shading !== "") {
                            loadImage(shading)
                        }
                    }
                    onImageLoaded: requestPaint()
                    onChartChanged: requestPaint()

                    // The labels under the chart: [text, 0 to 1].
                    readonly property var labels: chart === null ? [] : labelled(chart.points)
                    readonly property var bounds: {
                        const prices = (chart?.points ?? [[0, 0]]).map(point => point[1])
                        const low = Math.min(...prices)
                        const high = Math.max(...prices)
                        return high > low ? [low, high] : [low - 1, high + 1]
                    }
                    function labelled(points) {
                        const months = root.range !== "1d" && root.range !== "1w" && root.range !== "1m"
                        const every = ({ "1d": 1, "1w": 1, "1m": 7, "1y": 2, "2y": 4 })[root.range] ?? 1
                        const offset = (chart.meta.gmtoffset ?? 0) * 1000
                        const out = []
                        let before = null
                        let skipped = 0
                        points.forEach((point, index) => {
                            const at = new Date(point[0] * 1000 + offset)
                            const mark = root.range === "1d" ? at.getUTCHours()
                                : months ? at.getUTCMonth() : at.getUTCDate()
                            if (before !== null && mark !== before && ++skipped >= every) {
                                skipped = 0
                                out.push([root.range === "1d" ? String((mark + 11) % 12 + 1)
                                    : months ? Qt.locale("en_US").standaloneMonthName(mark, Locale.ShortFormat)
                                    : String(mark), place(point, index)])
                            }
                            before = mark
                        })
                        return out
                    }
                    // The day's chart has the whole trading day's width.
                    function place(point, index) {
                        const day = chart.meta.currentTradingPeriod?.regular
                        if (root.range === "1d" && day && point[0] >= day.start && day.end > day.start) {
                            return Math.min(1, (point[0] - day.start) / (day.end - day.start))
                        }
                        return index / Math.max(1, chart.points.length - 1)
                    }
                    onPaint: {
                        const ctx = getContext("2d")
                        ctx.reset()
                        if (chart === null) {
                            return
                        }
                        ctx.lineWidth = 2
                        ctx.strokeStyle = "rgb(63, 78, 119)"
                        ctx.beginPath()
                        for (const label of labels) {
                            const x = Math.floor(label[1] * width) - 1
                            if (x >= 5) {
                                ctx.moveTo(x, height)
                                ctx.lineTo(x, 0)
                            }
                        }
                        ctx.moveTo(width - 1, 0)
                        ctx.lineTo(width - 1, height)
                        ctx.stroke()

                        const at = chart.points.map((point, index) => [place(point, index) * width,
                            height - (point[1] - bounds[0]) / (bounds[1] - bounds[0]) * height])
                        const trace = () => at.forEach((dot, index) =>
                            index === 0 ? ctx.moveTo(dot[0], dot[1]) : ctx.lineTo(dot[0], dot[1]))
                        ctx.save()
                        ctx.beginPath()
                        trace()
                        ctx.lineTo(at[at.length - 1][0], height)
                        ctx.lineTo(at[0][0], height)
                        ctx.closePath()
                        ctx.clip()
                        if (isImageLoaded(shading)) {
                            ctx.drawImage(shading, 0, 0, width, height)
                        } else {
                            ctx.fillStyle = Qt.rgba(1, 1, 1, 0.25)
                            ctx.fillRect(0, 0, width, height)
                        }
                        ctx.restore()
                        ctx.lineWidth = 2
                        ctx.strokeStyle = "#ffffff"
                        ctx.beginPath()
                        trace()
                        ctx.stroke()
                    }
                }
                Rectangle {
                    visible: root.chart !== null
                    y: 98
                    width: 208
                    height: 2
                    color: "#3f4e77"
                }
                Repeater {
                    model: root.chart !== null ? 4 : 0
                    Words {
                        required property int index
                        readonly property real step: (graph.bounds[1] - graph.bounds[0]) / 4
                        x: 170
                        y: 22 + index * 19
                        width: 38
                        horizontalAlignment: Text.AlignHCenter
                        text: (graph.bounds[1] - (graph.bounds[1] - graph.bounds[0]) * index / 3)
                            .toFixed(step < 0.02 ? 3 : step < 1 ? 2 : 0)
                        font.pixelSize: 10
                    }
                }
                Repeater {
                    model: root.chart !== null ? graph.labels : []
                    Words {
                        required property var modelData
                        x: Math.round(modelData[1] * 170 - width / 2)
                        y: 102
                        visible: x >= 4
                        text: modelData[0]
                        font.pixelSize: 9
                    }
                }
            }

            Item {
                visible: root.page === 1
                anchors.fill: parent
                Words {
                    y: 4
                    width: 208
                    horizontalAlignment: Text.AlignHCenter
                    elide: Text.ElideRight
                    text: root.quote?.longName ?? root.stocks.find(one => one.symbol === root.chosen)?.name ?? "Loading Details…"
                }
                Repeater {
                    model: [
                        [["Open:", root.amount(root.quote?.open)], ["High:", root.amount(root.quote?.regularMarketDayHigh)],
                         ["Low:", root.amount(root.quote?.regularMarketDayLow)], ["Vol:", root.volume(root.quote?.regularMarketVolume)],
                         ["P/E:", "—"]],
                        [["Mkt Cap:", "—"], ["52w High:", root.amount(root.quote?.fiftyTwoWeekHigh)],
                         ["52w Low:", root.amount(root.quote?.fiftyTwoWeekLow)], ["Avg Vol:", "—"], ["Yield:", "—"]]
                    ]
                    Repeater {
                        id: figures
                        required property var modelData
                        required property int index
                        model: modelData
                        Item {
                            id: figure
                            required property var modelData
                            required property int index
                            x: figures.index === 0 ? 11 : 105
                            y: 20 + index * 19
                            height: 19
                            Words {
                                anchors.verticalCenter: parent.verticalCenter
                                text: figure.modelData[0]
                                font.pixelSize: 10
                            }
                            Words {
                                x: figures.index === 0 ? 35 : 55
                                anchors.verticalCenter: parent.verticalCenter
                                text: figure.modelData[1]
                                font.pixelSize: 10
                                font.bold: false
                            }
                            Rectangle {
                                visible: figures.index === 0 && figure.index > 0
                                x: -11
                                width: 208
                                height: 1
                                color: "#3f4e77"
                            }
                        }
                    }
                }
            }

            ListView {
                id: headlines
                visible: root.page === 2
                anchors.fill: parent
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                model: visible ? root.news : []
                delegate: Item {
                    id: story
                    required property var modelData
                    required property int index
                    width: 208
                    height: 40
                    Rectangle {
                        visible: story.index > 0
                        width: 208
                        height: 1
                        color: "#3f4e77"
                    }
                    Words {
                        x: 8
                        y: 5
                        width: 181
                        elide: Text.ElideRight
                        text: story.modelData.title
                        font.pixelSize: 11
                    }
                    Words {
                        x: 8
                        y: 20
                        width: 181
                        elide: Text.ElideRight
                        text: story.modelData.publisher + "  " + Qt.formatDateTime(
                            new Date(story.modelData.providerPublishTime * 1000), "MM/dd/yy 'at' hh:mm AP")
                        color: "#848fa8"
                        font.pixelSize: 11
                        font.bold: false
                    }
                    Press {
                        anchors.fill: parent
                        onClicked: {
                            if (/^https?:/.test(story.modelData.link)) {
                                Qt.openUrlExternally(story.modelData.link)
                            }
                        }
                    }
                }
            }
        }

        Item {
            x: 9
            y: Math.round(root.panelTop + root.panelHeight)
            width: 208
            height: 30
            Image {
                source: root.picture("controls")
            }
            Words {
                id: when
                x: 33
                width: 144
                y: root.chosen !== "" ? 3 : 9
                horizontalAlignment: Text.AlignHCenter
                font.pixelSize: 9
                font.bold: false
                property bool other: false
                readonly property string time: Qt.formatTime(root.fetched, Qt.locale(), Locale.ShortFormat)
                text: isNaN(root.fetched.getTime()) ? (root.failed ? "No response from server" : "")
                    : root.marketsOpen && !root.failed ? "Quotes delayed by 20 minutes"
                    : other ? (root.failed ? "No response from server" : "Markets closed")
                    : "Quotes last updated at " + time
                Timer {
                    interval: 5000
                    running: root.shown
                    repeat: true
                    onTriggered: when.other = !when.other
                }
            }
            Row {
                visible: root.chosen !== ""
                anchors.horizontalCenter: parent.horizontalCenter
                y: 14
                spacing: 4
                Item {
                    width: 10
                    height: 14
                    Image {
                        anchors.centerIn: parent
                        source: root.picture("prev")
                    }
                    Press {
                        anchors.fill: parent
                        onClicked: root.page = (root.page + 2) % 3
                    }
                }
                Repeater {
                    model: 3
                    Item {
                        id: dot
                        required property int index
                        width: 7
                        height: 14
                        Image {
                            id: dotPicture
                            anchors.centerIn: parent
                            source: root.picture(root.page === dot.index ? "radio_selected" : "radio")
                        }
                        Rectangle {
                            visible: dotPicture.status !== Image.Ready
                            anchors.centerIn: parent
                            width: 5
                            height: 5
                            radius: 2.5
                            color: ThemeValues.color(root.page === dot.index ? "#ffffff" : "#ffffff60")
                        }
                        Press {
                            anchors.fill: parent
                            onClicked: root.page = dot.index
                        }
                    }
                }
                Item {
                    width: 10
                    height: 14
                    Image {
                        anchors.centerIn: parent
                        source: root.picture("next")
                    }
                    Press {
                        anchors.fill: parent
                        onClicked: root.page = (root.page + 1) % 3
                    }
                }
            }
            DashboardInfoButton {
                x: 189
                y: 8
                pictures: root.shared
                widgetHovered: root.hovered
                onClicked: {
                    root.notice = ""
                    root.marked = 0
                    root.flipped = true
                }
            }
        }

        back: [
            Rectangle {
                x: 5
                width: 216
                height: parent.height - 7
                radius: 4
                gradient: Gradient {
                    GradientStop { position: 0; color: "#5e5e60" }
                    GradientStop { position: 1; color: "#505052" }
                }
            },
            DashboardField {
                id: symbolField
                x: 23
                y: 14
                width: 158
                fontFamily: root.fontFamily
                onAccepted: root.add(text)
                onDismissed: text = ""
            },
            Item {
                x: 185
                y: 14
                width: 22
                height: 20
                Image {
                    id: plus
                    source: root.picture(plusPress.pressed ? "addbuttondown" : "addbutton")
                }
                Words {
                    visible: plus.status !== Image.Ready
                    anchors.centerIn: parent
                    text: "+"
                }
                MouseArea {
                    id: plusPress
                    anchors.fill: parent
                    onClicked: root.add(symbolField.text)
                }
            },
            Words {
                x: 23
                y: 38
                text: root.notice !== "" ? root.notice : "Quotes:"
                font.pixelSize: 10
            },
            Rectangle {
                x: 23
                y: 55
                width: 180
                height: parent.height - 55 - 76
                color: "#ffffff"
                clip: true
                ListView {
                    id: symbols
                    anchors.fill: parent
                    boundsBehavior: Flickable.StopAtBounds
                    model: root.stocks
                    delegate: Rectangle {
                        id: entry
                        required property var modelData
                        required property int index
                        readonly property bool picked: index === root.marked
                        width: 180
                        height: 17
                        color: picked ? "#3874d1" : index % 2 ? "#edf3fe" : "#ffffff"
                        DashboardText {
                            x: 4
                            width: 48
                            anchors.verticalCenter: parent.verticalCenter
                            elide: Text.ElideRight
                            text: entry.modelData.symbol
                            color: entry.picked ? "#ffffff" : "#000000"
                            font.pixelSize: 11
                        }
                        DashboardText {
                            x: 55
                            width: 121
                            anchors.verticalCenter: parent.verticalCenter
                            elide: Text.ElideRight
                            text: entry.modelData.name
                            color: entry.picked ? "#ffffff" : "#76797f"
                            font.pixelSize: 11
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: root.marked = entry.index
                        }
                    }
                }
            },
            DashboardDoneButton {
                x: 23
                y: parent.height - 15 - height
                text: "Remove"
                pictures: root.shared
                fontFamily: root.fontFamily
                onClicked: root.remove(root.marked)
            },
            DashboardDoneButton {
                x: 203 - width
                y: parent.height - 15 - height
                pictures: root.shared
                fontFamily: root.fontFamily
                onClicked: root.flipped = false
            }
        ]
    }

    // --- The back's list ---

    property int marked: 0
    property string notice: ""
    function add(typed) {
        const wanted = typed.trim()
        if (wanted === "") {
            return
        }
        notice = "Validating symbol"
        ask("symbol", "https://query1.finance.yahoo.com/v1/finance/search?newsCount=0&quotesCount=6&q="
            + encodeURIComponent(wanted), answer => {
            if (answer === null) {
                root.notice = "Failed to validate symbol"
                return
            }
            const found = (answer.quotes ?? []).filter(one => one.symbol)
            const one = found.find(one => one.symbol.toUpperCase() === wanted.toUpperCase()) ?? found[0]
            if (!one) {
                root.notice = "No results found"
                return
            }
            root.notice = ""
            symbolField.text = ""
            const known = root.stocks.findIndex(stock => stock.symbol === one.symbol)
            if (known >= 0) {
                root.marked = known
                return
            }
            root.marked = root.stocks.length
            root.change({ stocks: root.stocks.concat([{ symbol: one.symbol, name: one.longname ?? one.shortname ?? one.symbol }]) })
        })
    }
    function remove(index) {
        if (index < 0 || index >= stocks.length || stocks.length < 2) {
            return
        }
        const left = stocks.filter((_, place) => place !== index)
        const gone = stocks[index].symbol === chosen
        marked = Math.min(index, left.length - 1)
        change(gone ? { stocks: left, chosen: left[0].symbol } : { stocks: left })
    }
}
