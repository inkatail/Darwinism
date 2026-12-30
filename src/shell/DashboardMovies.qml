// Movies: posters rolling by; a click on one unrolls the list of films with
// what is known about each. The films are the iTunes Store's most popular:
// no open source has cinemas and their showtimes.

import QtQuick
import "ThemeValues.js" as ThemeValues

DashboardWidget {
    id: root
    kind: "movies"
    width: 500
    closeInset: [8, 5]

    // { country }
    readonly property var countries: [
        { text: "Australia", value: "au" }, { text: "Canada", value: "ca" }, { text: "France", value: "fr" },
        { text: "Germany", value: "de" }, { text: "Japan", value: "jp" }, { text: "Poland", value: "pl" },
        { text: "United Kingdom", value: "gb" }, { text: "United States", value: "us" }
    ]
    readonly property string country: {
        const own = (Qt.locale().name.split("_")[1] ?? "us").toLowerCase()
        return widgetConfig.country ?? (countries.some(one => one.value === own) ? own : "us")
    }

    // [{ title, poster, story, director, genre, released, link, trailer }]
    property var films: []
    property bool failed: false
    property int picked: 0
    readonly property var film: films[picked] ?? null
    property string playing: ""

    // The four steps of unrolling, 400 ms each: the posters fade, the widget
    // grows, the list's ground slides down, the list fades in.
    property real posters: 1
    property real grown: 0
    property real slid: 0
    property real listed: 0
    property bool unrolled: false
    property int stepMs: 400
    property int playerHeight: playing !== "" && player.item && player.item.pictureHeight > 204
        ? player.item.pictureHeight + 214 : 418
    height: flipped ? 246 : Math.round(246 + (playerHeight - 246) * grown)
    Behavior on playerHeight {
        NumberAnimation { duration: 300; easing.type: Easing.InOutSine }
    }

    component Step: NumberAnimation {
        target: root
        duration: root.stepMs
        easing.type: Easing.InOutSine
    }
    SequentialAnimation {
        id: unrolling
        Step { property: "posters"; to: 0 }
        Step { property: "grown"; to: 1 }
        Step { property: "slid"; to: 1 }
        Step { property: "listed"; to: 1 }
    }
    SequentialAnimation {
        id: rollingUp
        Step { property: "listed"; to: 0 }
        Step { property: "slid"; to: 0 }
        Step { property: "grown"; to: 0 }
        Step { property: "posters"; to: 1 }
    }
    function unroll(out, slowly) {
        if (unrolling.running || rollingUp.running || out === unrolled) {
            return
        }
        stepMs = slowly ? 2800 : 400
        playing = ""
        unrolled = out
        out ? unrolling.start() : rollingUp.start()
    }

    onCountryChanged: Qt.callLater(fetchFilms)
    Timer {
        interval: root.failed ? 60000 : 3600000 * 6
        running: root.shown
        repeat: true
        triggeredOnStart: true
        onTriggered: root.fetchFilms()
    }
    onShownChanged: {
        if (!shown) {
            playing = ""
        }
    }
    function fetchFilms() {
        ask("films", "https://itunes.apple.com/" + country + "/rss/topmovies/limit=25/json", answer => {
            const entries = [].concat(answer?.feed?.entry ?? [])
            root.failed = entries.length === 0
            if (root.failed) {
                return
            }
            const secure = address => /^https:\/\//.test(address ?? "") ? address : ""
            root.films = entries.map(one => {
                const links = [].concat(one.link ?? [])
                const pictures = one["im:image"] ?? []
                return {
                    title: one["im:name"]?.label ?? "",
                    poster: secure(pictures[pictures.length - 1]?.label).replace(/\/\d+x\d+bb\./, "/272x390bb."),
                    story: one.summary?.label ?? "",
                    director: one["im:artist"]?.label ?? "",
                    genre: one.category?.attributes?.label ?? "",
                    released: one["im:releaseDate"]?.attributes?.label ?? "",
                    link: secure(links.find(link => link.attributes?.rel === "alternate")?.attributes?.href),
                    trailer: secure(links.find(link => link.attributes?.rel === "enclosure")?.attributes?.href)
                }
            })
            root.picked = Math.min(root.picked, root.films.length - 1)
        })
    }

    component Words: DashboardText {
        font.family: root.fontFamily
        font.bold: true
    }

    DashboardFlip {
        anchors.fill: parent
        flipped: root.flipped
        duration: root.flipMs

        DashboardNine {
            anchors.fill: parent
            pictures: root.pictures
            sides: [17, 17]
            ends: [14, 23]
            plain: "#111112"
            names: ["Corner_TopLeft", "Stretch_Top", "Corner_TopRight", "Left", "", "Right",
                    "Corner_BottomLeft", "Stretch_Bottom", "Corner_BottomRight"]
        }
        Image {
            x: 17
            y: 14
            width: parent.width - 34
            height: parent.height - 37
            fillMode: Image.Tile
            verticalAlignment: Image.AlignTop
            source: root.picture("Center")
        }

        // --- The posters ---

        Item {
            x: 30
            y: 18
            width: 442
            height: 197
            clip: true
            visible: root.posters > 0
            opacity: root.posters

            Row {
                id: roll
                readonly property var withPosters: root.films.filter(film => film.poster !== "")
                readonly property bool rolls: withPosters.length >= 5
                readonly property real turn: withPosters.length * 154
                Repeater {
                    // Twice over, so that the last is followed by the first.
                    model: roll.rolls ? roll.withPosters.concat(roll.withPosters.slice(0, 4)) : roll.withPosters
                    Item {
                        id: poster
                        required property var modelData
                        width: 154
                        height: 197
                        Rectangle {
                            y: 1
                            width: 138
                            height: 195
                            color: "#222224"
                            border.color: "#7e8894"
                            Image {
                                anchors.fill: parent
                                anchors.margins: 1
                                asynchronous: true
                                source: poster.modelData.poster
                            }
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: mouse => {
                                root.picked = root.films.findIndex(film => film.title === poster.modelData.title)
                                root.unroll(true, (mouse.modifiers & Qt.ShiftModifier) !== 0)
                            }
                        }
                    }
                }
                Timer {
                    interval: 29
                    repeat: true
                    running: root.shown && !root.unrolled && !root.flipped && roll.rolls
                    onTriggered: roll.x = roll.x <= -roll.turn ? 0 : roll.x - 1
                }
            }
        }
        Words {
            visible: root.films.length === 0 && root.failed
            x: 20
            y: 73
            width: 460
            horizontalAlignment: Text.AlignHCenter
            text: "No movie data available"
            font.pixelSize: 15
        }

        // --- The list ---

        Item {
            x: 7
            y: 2
            width: parent.width - 14
            height: parent.height - 2
            visible: root.slid > 0

            Rectangle {
                x: 3
                y: 7
                width: 480
                height: 170 * root.slid
                color: "#343436"
            }
            Item {
                anchors.fill: parent
                opacity: root.listed

                Words {
                    x: 11
                    y: 10
                    text: "Movies"
                    color: "#c8c8c8"
                    font.pixelSize: 16
                }
                Words {
                    x: parent.width - 18 - width
                    y: 12
                    text: "Today"
                    color: "#c6c6c6"
                    font.pixelSize: 12
                }
                // A click between them rolls it up again.
                MouseArea {
                    x: 140
                    y: 7
                    width: 241
                    height: 26
                    onClicked: mouse => root.unroll(false, (mouse.modifiers & Qt.ShiftModifier) !== 0)
                    Words {
                        anchors.centerIn: parent
                        text: "▴"
                        color: "#8a8a8a"
                        font.pixelSize: 12
                    }
                }

                Rectangle {
                    x: 3
                    y: 35
                    width: 480
                    height: 142
                    color: "#eeeeee"
                    clip: true
                    Image {
                        y: 8
                        width: 480
                        height: 120
                        fillMode: Image.Tile
                        verticalAlignment: Image.AlignTop
                        source: root.picture("marqueedivider")
                    }
                    ListView {
                        id: titles
                        x: 0
                        y: 10
                        width: 230
                        height: 120
                        clip: true
                        boundsBehavior: Flickable.StopAtBounds
                        model: root.films
                        currentIndex: root.picked
                        delegate: Item {
                            id: row
                            required property var modelData
                            required property int index
                            readonly property bool chosen: index === root.picked
                            width: 230
                            height: 20
                            Image {
                                visible: row.chosen
                                width: parent.width
                                height: 20
                                fillMode: Image.TileHorizontally
                                source: root.picture("selectorshort")
                            }
                            Rectangle {
                                visible: row.chosen && root.pictures === ""
                                anchors.fill: parent
                                color: "#4a80d0"
                            }
                            Words {
                                x: 10
                                width: 210
                                anchors.verticalCenter: parent.verticalCenter
                                elide: Text.ElideRight
                                text: row.modelData.title
                                color: row.chosen ? "#ffffff" : "#141414"
                                font.pixelSize: 11
                            }
                            MouseArea {
                                anchors.fill: parent
                                onClicked: root.picked = row.index
                            }
                        }
                    }
                    DashboardScrollbar {
                        x: 226
                        y: 10
                        height: 120
                        view: titles
                        pictures: root.pictures !== "" ? root.pictures + "_scroll/" : ""
                        thumb: ["browser_top", "browser_mid", "browser_btm"]
                        thumbEnd: 4
                    }
                    Rectangle {
                        x: 243
                        y: 8
                        width: 2
                        height: 122
                        color: "#cccccc"
                    }
                    Words {
                        x: 255
                        y: 60
                        width: 215
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.Wrap
                        text: "Theaters and showtimes are not available."
                        color: "#727272"
                        font.pixelSize: 11
                    }
                }

                // --- What is known about the film ---

                Rectangle {
                    x: 18
                    y: 190
                    width: 136
                    height: 195
                    color: "#222224"
                    border.color: "#7e8894"
                    Image {
                        anchors.fill: parent
                        anchors.margins: 1
                        asynchronous: true
                        source: root.film?.poster ?? ""
                    }
                }
                Repeater {
                    model: [["Trailer", 225, (root.film?.trailer ?? "") !== ""], ["Open Store", 265, (root.film?.link ?? "") !== ""]]
                    Item {
                        id: go
                        required property var modelData
                        x: 160
                        y: modelData[1]
                        width: 82
                        height: 14
                        opacity: modelData[2] ? 1 : 0.3
                        Words {
                            anchors.right: parent.right
                            anchors.rightMargin: 17
                            text: go.modelData[0]
                            color: "#b2b2b2"
                            font.pixelSize: 11
                            font.underline: goPress.containsMouse
                        }
                        Image {
                            x: 70
                            y: 1
                            source: root.picture("gotoarrow")
                        }
                        MouseArea {
                            id: goPress
                            anchors.fill: parent
                            enabled: go.modelData[2]
                            hoverEnabled: true
                            onClicked: go.modelData[0] === "Trailer" ? root.playing = root.film.trailer
                                                                     : Qt.openUrlExternally(root.film.link)
                        }
                    }
                }
                Flickable {
                    id: facts
                    x: 252
                    y: 183
                    width: 214
                    height: 200
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    contentHeight: about.height
                    Column {
                        id: about
                        width: 206
                        spacing: 3
                        topPadding: 6
                        Words {
                            width: parent.width
                            wrapMode: Text.Wrap
                            text: root.film?.title ?? ""
                            font.pixelSize: 17
                        }
                        Repeater {
                            model: [["Release date:", root.film?.released], ["Directors:", root.film?.director], ["Genre:", root.film?.genre]]
                                .filter(line => line[1])
                            Item {
                                id: fact
                                required property var modelData
                                width: about.width
                                height: value.height
                                Words {
                                    width: 76
                                    horizontalAlignment: Text.AlignRight
                                    text: fact.modelData[0]
                                    color: "#898989"
                                    font.pixelSize: 11
                                    font.bold: false
                                }
                                Words {
                                    id: value
                                    x: 85
                                    width: parent.width - 85
                                    wrapMode: Text.Wrap
                                    text: fact.modelData[1]
                                    font.pixelSize: 11
                                    font.bold: false
                                }
                            }
                        }
                        Words {
                            width: parent.width
                            topPadding: 7
                            wrapMode: Text.Wrap
                            textFormat: Text.PlainText
                            text: root.film?.story ?? ""
                            font.pixelSize: 11
                            font.bold: false
                        }
                    }
                }
                DashboardScrollbar {
                    x: parent.width - 21
                    y: 184
                    height: 180
                    view: facts
                    pictures: root.pictures !== "" ? root.pictures + "_scroll/" : ""
                    thumb: ["marquee_top", "marquee_mid", "marquee_btm"]
                    thumbEnd: 4
                }
                DashboardInfoButton {
                    x: parent.width - 20
                    y: parent.height - 36
                    pictures: root.shared
                    widgetHovered: root.hovered
                    onClicked: root.flipped = true
                }
            }
            Loader {
                id: player
                // Under the lists.
                y: 176
                width: parent.width
                height: parent.height - y
                active: root.playing !== ""
                source: active ? "DashboardTrailer.qml" : ""
                onLoaded: {
                    item.pictures = root.pictures
                    item.address = root.playing
                }
                Connections {
                    target: player.item
                    ignoreUnknownSignals: true
                    function onClosed() {
                        root.playing = ""
                    }
                }
                onStatusChanged: {
                    if (status === Loader.Error) {
                        Qt.openUrlExternally(root.playing)
                        root.playing = ""
                    }
                }
            }
        }

        back: [
            Image {
                id: backPicture
                source: root.picture("backside")
            },
            Rectangle {
                visible: backPicture.status !== Image.Ready
                width: 484
                height: 172
                x: 8
                radius: 8
                color: ThemeValues.color("#4d4d50")
            },
            Words {
                x: 40
                y: 70
                width: 180
                wrapMode: Text.Wrap
                text: "Movies from the iTunes Store"
                font.pixelSize: 13
            },
            Words {
                x: 250
                y: 65
                text: "Country:"
                font.pixelSize: 10
            },
            DashboardDoneButton {
                x: parent.width - 21 - width
                y: 139
                pictures: root.shared
                fontFamily: root.fontFamily
                onClicked: root.flipped = false
            },
            DashboardPopup {
                x: 250
                y: 80
                width: 150
                fontFamily: root.fontFamily
                entries: root.countries
                value: root.country
                onChosen: value => root.change({ country: value })
            }
        ]
    }
}
