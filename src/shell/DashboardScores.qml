// ESPN: a sport's headlines and scores, with both running through the ticker
// at the bottom. The back chooses the sport.

import QtQuick
import "ThemeValues.js" as ThemeValues

DashboardWidget {
    id: root
    kind: "espn"
    width: 341
    height: 215
    closeInset: [10, 7]

    // { sport: a name of `sports`, scores: whether the scores show }
    // `rows`: how the scores are laid out; `picture`: the background's.
    readonly property var sports: [
        { name: "Auto Racing", feed: "racing/f1", rows: "racing", picture: "racing" },
        { name: "Baseball", feed: "baseball/mlb", rows: "baseball", picture: "baseball" },
        { name: "Basketball", feed: "basketball/nba", rows: "teams", picture: "basketball" },
        { name: "Basketball - College", feed: "basketball/mens-college-basketball", rows: "teams", picture: "basketball" },
        { name: "Basketball - Women's", feed: "basketball/womens-college-basketball", rows: "teams", picture: "basketball" },
        { name: "Basketball - Women's Pro", feed: "basketball/wnba", rows: "teams", picture: "basketball" },
        { name: "Football", feed: "football/nfl", rows: "teams", picture: "football" },
        { name: "Football - College", feed: "football/college-football", rows: "teams", picture: "football" },
        { name: "Golf", feed: "golf/pga", rows: "golf", picture: "golf" },
        { name: "Hockey", feed: "hockey/nhl", rows: "teams", picture: "hockey" },
        { name: "Soccer - Europe", feed: "soccer/uefa.champions", rows: "soccer", picture: "soccer" },
        { name: "Soccer - International", feed: "soccer/fifa.world", rows: "soccer", picture: "soccer" },
        { name: "Soccer - UK", feed: "soccer/eng.1", rows: "soccer", picture: "soccer" },
        { name: "Soccer - US", feed: "soccer/usa.1", rows: "soccer", picture: "soccer" },
        { name: "Tennis", feed: "tennis/atp", rows: "tennis", picture: "tennis" }
    ]
    readonly property var sport: sports.find(one => one.name === widgetConfig.sport) ?? sports[1]
    readonly property bool scoresShown: widgetConfig.scores ?? false
    readonly property bool tall: ["baseball", "teams", "tennis"].includes(sport.rows)
    readonly property var headers: sport.rows === "golf" ? [["Rank", 10], ["Name", 62], ["Thru", 215], ["Score", 267]]
        : sport.rows === "racing" ? [["Rank", 10], ["Driver", 62]] : []

    // [{ title, link }], [{ first, second, state, when, link }]; null until they came.
    property var news: null
    property var scores: null
    property bool newsFailed: false
    property bool scoresFailed: false

    onSportChanged: {
        news = null
        scores = null
        Qt.callLater(fetchAll)
    }
    Timer {
        interval: 120000
        running: root.shown
        repeat: true
        triggeredOnStart: true
        onTriggered: root.fetchAll()
    }

    function safeLink(address) {
        return /^https?:\/\//.test(address ?? "") ? address : ""
    }
    function open(address) {
        if (address) {
            Qt.openUrlExternally(address)
        }
    }

    function fetchAll() {
        const base = "https://site.api.espn.com/apis/site/v2/sports/" + sport.feed
        ask("news", base + "/news?limit=20", answer => {
            root.newsFailed = answer === null
            if (answer !== null) {
                root.news = (answer.articles ?? []).filter(one => one.headline)
                    .map(one => ({ title: one.headline, link: root.safeLink(one.links?.web?.href) }))
            }
        })
        ask("scores", base + "/scoreboard", answer => {
            root.scoresFailed = answer === null
            if (answer !== null) {
                root.scores = root.scoresOf(answer.events ?? []).slice(0, 20)
            }
        })
    }

    function when(type, date) {
        if (type?.state === "pre") {
            const at = new Date(date)
            return at.toDateString() === new Date().toDateString()
                ? Qt.formatTime(at, Qt.locale("en_US"), Locale.ShortFormat) : Qt.formatDateTime(at, "ddd M/d")
        }
        return type?.shortDetail ?? type?.detail ?? ""
    }
    function scoresOf(events) {
        const out = []
        for (const event of events) {
            const link = safeLink(event.links?.[0]?.href)
            const games = (event.competitions ?? []).concat(...(event.groupings ?? []).map(one => one.competitions ?? []))
            if (sport.rows === "golf" || sport.rows === "racing") {
                // One contest: its players in their order.
                const last = games.filter(one => (one.competitors ?? []).length > 0).pop()
                for (const one of last?.competitors ?? []) {
                    const holes = one.linescores?.[one.linescores.length - 1]?.linescores?.length ?? 0
                    out.push({ first: [String(one.order ?? ""), one.athlete?.displayName ?? one.team?.displayName ?? "",
                                       event.status?.type?.state === "post" ? "F" : holes > 0 ? String(holes) : "",
                                       one.score ?? ""],
                               second: [], state: event.status?.type?.state ?? "", when: "", link: link })
                }
                continue
            }
            for (const game of games) {
                const type = (game.status ?? event.status)?.type
                // The visitors come first.
                const both = (game.competitors ?? []).slice().sort((one, other) =>
                    (one.homeAway === "away" ? 0 : 1) - (other.homeAway === "away" ? 0 : 1))
                if (both.length < 2) {
                    continue
                }
                const side = one => {
                    const name = one.team?.shortDisplayName ?? one.team?.displayName ?? one.athlete?.displayName ?? ""
                    if (type?.state === "pre") return [name, "", "", ""]
                    if (sport.rows === "tennis") return [name, (one.linescores ?? []).map(set => set.value).join("  "), "", ""]
                    return [name, one.score ?? "", String(one.hits ?? ""), String(one.errors ?? "")]
                }
                out.push({ first: side(both[0]), second: side(both[1]), state: type?.state ?? "",
                           when: when(type, game.date ?? event.date), link: safeLink(game.links?.[0]?.href) || link })
            }
        }
        return out
    }

    component Words: DashboardText {
        font.family: root.fontFamily
        font.pixelSize: 11
        font.bold: true
        color: "#ebebeb"
        style: Text.Raised
        styleColor: "#000000"
        elide: Text.ElideRight
    }
    component Points: Words {
        color: "#ffc600"
        font.pixelSize: 12
        font.weight: Font.Black
        horizontalAlignment: Text.AlignRight
    }

    DashboardFlip {
        anchors.fill: parent
        flipped: root.flipped
        duration: root.flipMs

        Image {
            id: ground
            source: root.picture("backgrounds/" + root.sport.picture)
        }
        Rectangle {
            visible: ground.status !== Image.Ready
            anchors.fill: parent
            anchors.margins: 9
            radius: 7
            color: "#17171a"
            border.color: "#8a8a8a"
            Words {
                x: 8
                y: 3
                text: "ESPN:"
                font.pixelSize: 14
                font.italic: true
            }
        }
        Image {
            visible: root.scoresShown
            x: 9
            y: 59
            source: root.picture("backgrounds/overlay_scores")
        }
        DashboardText {
            x: 76
            y: 8
            text: root.sport.name
            style: Text.Raised
            styleColor: "#404040"
            font.family: root.fontFamily
            font.pixelSize: 17
            MouseArea {
                anchors.fill: parent
                onClicked: root.open("https://www.espn.com/")
            }
        }

        Repeater {
            model: [["NEWS", 18, false], ["SCORES", 104, true]]
            Item {
                id: tab
                required property var modelData
                readonly property bool on: root.scoresShown === modelData[2]
                x: modelData[1]
                y: 34
                width: 78
                height: 19
                Image {
                    source: root.picture("buttons/button_white_" + (tab.on ? "on" : "off"))
                }
                DashboardText {
                    x: 1
                    width: 75
                    y: Math.round((19 - height) / 2)
                    horizontalAlignment: Text.AlignHCenter
                    text: tab.modelData[0]
                    color: tab.on && ground.status === Image.Ready ? "#595959" : "#cccccc"
                    font.family: root.fontFamily
                    font.pixelSize: 12
                    font.bold: true
                }
                MouseArea {
                    anchors.fill: parent
                    onPressed: root.change({ scores: tab.modelData[2] })
                }
            }
        }
        Repeater {
            model: root.scoresShown ? root.headers : []
            Words {
                required property var modelData
                visible: modelData[1] > 180
                x: modelData[1]
                y: 43
                text: modelData[0]
                color: "#f8f8f8"
                font.pixelSize: 10
            }
        }

        ListView {
            id: list
            readonly property var rows: root.scoresShown ? root.scores : root.news
            x: root.scoresShown ? 9 : 18
            y: 59
            width: root.scoresShown ? 303 : 294
            height: root.scoresShown ? 113 : 109
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            model: rows ?? []
            delegate: root.scoresShown ? game : headline
            onRowsChanged: contentY = 0
        }
        Component {
            id: headline
            Words {
                id: line
                required property var modelData
                width: 285
                height: 14
                text: modelData.title ?? ""
                font.underline: over.containsMouse
                MouseArea {
                    id: over
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.open(line.modelData.link)
                }
            }
        }
        Component {
            id: game
            Item {
                id: row
                required property var modelData
                readonly property var first: modelData.first ?? ["", "", "", ""]
                readonly property var second: modelData.second ?? []
                width: 303
                height: root.tall ? 38 : 19

                Image {
                    source: root.picture("dividers/divider_" + (root.sport.rows === "tennis" ? "tennissingles"
                        : root.sport.rows === "teams" ? root.sport.picture : root.sport.rows))
                }
                Image {
                    visible: over.containsMouse
                    opacity: 0.4
                    width: 303
                    source: root.picture(root.tall ? "selection_2row" : "selection_1row")
                }

                // Two teams, one above the other.
                Repeater {
                    model: root.tall ? [row.first, row.second] : []
                    Item {
                        id: side
                        required property var modelData
                        required property int index
                        y: 3 + index * 17
                        Words {
                            x: 10
                            width: root.sport.rows === "tennis" ? 130 : 185
                            text: side.modelData[0] ?? ""
                        }
                        Points {
                            x: root.sport.rows === "tennis" ? 140 : root.sport.rows === "baseball" ? 185 : 195
                            width: root.sport.rows === "tennis" ? 90 : root.sport.rows === "baseball" ? 16 : 32
                            text: side.modelData[1] ?? ""
                        }
                        Repeater {
                            model: root.sport.rows === "baseball" ? [2, 3] : []
                            Points {
                                required property int modelData
                                x: 185 + (modelData - 1) * 16
                                width: 16
                                text: side.modelData[modelData] ?? ""
                            }
                        }
                    }
                }
                // Football that is played with the feet: one line.
                Words {
                    visible: root.sport.rows === "soccer"
                    x: 6
                    y: 2
                    width: 109
                    horizontalAlignment: Text.AlignRight
                    text: row.first[0]
                }
                Points {
                    visible: root.sport.rows === "soccer"
                    x: 117
                    y: 1
                    width: 34
                    horizontalAlignment: Text.AlignHCenter
                    text: row.first[1] !== "" ? row.first[1] + " - " + row.second[1] : "–"
                }
                Words {
                    visible: root.sport.rows === "soccer"
                    x: 153
                    y: 2
                    width: 88
                    text: row.second[0] ?? ""
                }
                // Golfers and drivers.
                Repeater {
                    model: root.headers.length > 0 ? row.first : []
                    Words {
                        required property string modelData
                        required property int index
                        x: [10, 62, 215, 255][index]
                        y: 2
                        width: [40, 150, 34, 38][index]
                        text: modelData
                        color: index === 1 ? "#ebebeb" : "#ffc600"
                    }
                }
                Words {
                    visible: text !== ""
                    x: 243
                    y: root.tall ? Math.round(19 - height / 2) : 2
                    width: 56
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: root.tall ? Text.Wrap : Text.NoWrap
                    maximumLineCount: root.tall ? 2 : 1
                    text: row.modelData.when ?? ""
                    color: row.modelData.state === "in" ? "#6db605" : row.modelData.state === "post" ? "#f71120" : "#8a8a8a"
                    font.pixelSize: 10
                }
                MouseArea {
                    id: over
                    anchors.fill: parent
                    hoverEnabled: true
                    onClicked: root.open(row.modelData.link)
                }
            }
        }
        DashboardScrollbar {
            x: 314
            y: root.scoresShown && root.headers.length > 0 ? 59 : 53
            height: 168 - y
            view: list
            pictures: root.pictures
            track: ["scrollDk_track_vtop", "scrollDk_track_vmid", "scrollDk_track_vbottom"]
            thumb: ["scrolltrans_thumb_vtop", "scrolltrans_thumb_vmid", "scrolltrans_thumb_vbottom"]
        }
        // Said only once it is clear that nothing comes.
        Words {
            id: whyEmpty
            readonly property bool wanted: (list.rows?.length ?? 0) === 0
            property bool due: false
            onWantedChanged: due = false
            Timer {
                interval: 1000
                running: whyEmpty.wanted && !whyEmpty.due && (list.rows !== null || (root.scoresShown ? root.scoresFailed : root.newsFailed))
                onTriggered: whyEmpty.due = true
            }
            visible: wanted && due
            x: 18
            y: 100
            width: 306
            horizontalAlignment: Text.AlignHCenter
            font.pixelSize: 14
            color: "#ffffff"
            text: (root.scoresShown ? root.scoresFailed : root.newsFailed)
                ? "Unable to retrieve " + (root.scoresShown ? "scores" : "news")
                : "No current " + (root.scoresShown ? "scores" : "news")
        }

        // The ticker: a point every 35 ms, news in yellow, scores in red.
        Item {
            x: 12
            y: 177
            width: 316
            height: 24
            clip: true
            Row {
                id: ticker
                readonly property var items: (root.scores ?? []).filter(one => one.second.length > 0 && one.state !== "pre")
                    .map(one => ({ text: one.first[0] + " " + one.first[1] + "  " + one.second[0] + " " + one.second[1] + "  " + one.when,
                                   red: true, link: one.link }))
                    .concat((root.news ?? []).map(one => ({ text: one.title, red: false, link: one.link })))
                height: parent.height
                spacing: 20
                x: 316
                onItemsChanged: x = 316
                Repeater {
                    model: ticker.items
                    DashboardText {
                        id: item
                        required property var modelData
                        height: 24
                        verticalAlignment: Text.AlignVCenter
                        text: modelData.text.toUpperCase()
                        color: modelData.red ? "#ff203f" : "#ffeb3f"
                        font.family: "Matrix Ticker"
                        font.pixelSize: 9
                        MouseArea {
                            anchors.fill: parent
                            onClicked: root.open(item.modelData.link)
                        }
                    }
                }
                Timer {
                    interval: 35
                    repeat: true
                    running: root.shown && !root.flipped && ticker.items.length > 0
                    onTriggered: ticker.x = ticker.x < -ticker.width ? 316 : ticker.x - 1
                }
            }
        }
        DashboardInfoButton {
            x: 312
            y: 11
            pictures: root.shared
            tone: "black"
            widgetHovered: root.hovered
            onClicked: root.flipped = true
        }

        back: [
            Image {
                id: backPicture
                source: root.picture("backside")
            },
            Rectangle {
                visible: backPicture.status !== Image.Ready
                anchors.fill: parent
                anchors.margins: 9
                radius: 7
                color: ThemeValues.color("#4d4d50")
            },
            Image {
                x: 222
                y: 86
                source: root.picture("espn_logo")
                MouseArea {
                    anchors.fill: parent
                    onClicked: root.open("https://www.espn.com/")
                }
            },
            DashboardText {
                x: 23
                y: 75
                text: "Sport:"
                font.family: root.fontFamily
                font.pixelSize: 10
                font.bold: true
            },
            DashboardDoneButton {
                x: parent.width - 20 - width
                y: 169
                pictures: root.shared
                fontFamily: root.fontFamily
                onClicked: root.flipped = false
            },
            DashboardPopup {
                x: 20
                y: 89
                width: 180
                fontFamily: root.fontFamily
                entries: root.sports.map(one => ({ text: one.name, value: one.name }))
                value: root.sport.name
                onChosen: name => root.change({ sport: name })
            }
        ]
    }
}
