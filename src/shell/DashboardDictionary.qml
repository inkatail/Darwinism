// Dictionary: a bar with a search field; Return unrolls the paper under it.
// The tab with the letter on the paper's side lists the words that follow.
// The words are the Free Dictionary's (dictionaryapi.dev), the list is
// Wiktionary's.

import QtQuick
import "ThemeValues.js" as ThemeValues

DashboardWidget {
    id: root
    kind: "dictionary"
    closeInset: [15, 2]

    // { book: "Dictionary"|"Thesaurus", size: "small"|"medium"|"large", width, height }
    readonly property string book: widgetConfig.book ?? "Dictionary"
    readonly property string textSize: widgetConfig.size ?? "medium"
    readonly property real sizeFactor: ({ small: 0.8, medium: 1, large: 1.2 })[textSize] ?? 1
    readonly property int paperWidth: Math.max(381, widgetConfig.width ?? 381)
    readonly property int paperHeight: Math.max(228, widgetConfig.height ?? 228)

    property bool unrolled: false
    // 0 to 1, the paper's way out.
    property real shownPart: unrolled ? 1 : 0
    Behavior on shownPart {
        NumberAnimation { duration: 500; easing.type: Easing.InOutSine }
    }
    property int dragWidth: 0
    property int dragHeight: 0
    width: flipped ? 381 : dragWidth > 0 ? dragWidth : Math.round(381 + (paperWidth - 381) * shownPart)
    height: flipped ? 228 : dragHeight > 0 ? dragHeight : Math.round(49 + (paperHeight - 49) * shownPart)

    // [{ word, book, list }]: what was looked up, and where in it we are.
    property var past: []
    property int now: -1
    readonly property var current: now >= 0 ? past[now] : null
    property string definition: ""
    property var words: []

    function takeKeys() {
        if (!flipped) {
            field.input.forceActiveFocus()
        }
    }

    function lookUp(word, listed) {
        const wanted = word.trim()
        if (wanted === "") {
            return
        }
        if (current === null || current.word !== wanted || current.book !== book || current.list !== listed) {
            past = past.slice(0, now + 1).concat([{ word: wanted, book: book, list: listed }])
            now = past.length - 1
        }
        show()
    }
    function step(by) {
        if (now + by >= 0 && now + by < past.length) {
            now += by
            field.text = current.word
            if (current.book !== book) {
                change({ book: current.book })
            }
            show()
        }
    }

    function safe(text) {
        return String(text).replace(/&/g, "&amp;").replace(/</g, "&lt;")
    }
    function show() {
        unrolled = true
        view.contentY = 0
        const word = current.word
        if (current.list) {
            ask("words", "https://en.wiktionary.org/w/api.php?action=opensearch&limit=30&format=json&search="
                + encodeURIComponent(word), answer => root.words = answer?.[1] ?? [])
            return
        }
        definition = ""
        const thesaurus = current.book === "Thesaurus"
        ask("word", "https://api.dictionaryapi.dev/api/v2/entries/en/" + encodeURIComponent(word), answer => {
            const found = Array.isArray(answer) ? root.written(answer, thesaurus) : ""
            root.definition = found !== "" ? found : "“" + root.safe(word) + "” could not be found."
        })
    }
    function written(entries, thesaurus) {
        let out = ""
        for (const entry of entries) {
            let body = ""
            for (const meaning of entry.meanings ?? []) {
                if (thesaurus) {
                    const same = Array.from(new Set((meaning.synonyms ?? []).concat(
                        ...(meaning.definitions ?? []).map(one => one.synonyms ?? []))))
                    const unlike = Array.from(new Set((meaning.antonyms ?? []).concat(
                        ...(meaning.definitions ?? []).map(one => one.antonyms ?? []))))
                    if (same.length + unlike.length > 0) {
                        body += "<p><b>" + safe(meaning.partOfSpeech) + "</b><br>" + safe(same.join(", "))
                            + (unlike.length > 0 ? "<br><i>antonyms:</i> " + safe(unlike.join(", ")) : "") + "</p>"
                    }
                } else {
                    body += "<p><b>" + safe(meaning.partOfSpeech) + "</b>"
                    meaning.definitions.forEach((one, index) => {
                        body += "<br><b>" + (index + 1) + "</b> " + safe(one.definition)
                            + (one.example ? " <i>" + safe(one.example) + "</i>" : "")
                    })
                    body += "</p>"
                }
            }
            if (body !== "") {
                out += "<p><big><b>" + safe(entry.word) + "</b></big> " + safe(entry.phonetic ?? "") + "</p>" + body
                    + (entry.origin ? "<p><small>ORIGIN " + safe(entry.origin) + "</small></p>" : "")
            }
        }
        return out
    }

    function rollUp() {
        field.text = ""
        unrolled = false
        definition = ""
        words = []
    }

    component BackWords: DashboardText {
        font.family: root.fontFamily
        font.pixelSize: 10
        font.bold: true
    }

    DashboardFlip {
        anchors.fill: parent
        flipped: root.flipped
        duration: root.flipMs

        // The paper, under the bar.
        Item {
            y: 37
            width: root.width
            height: Math.max(0, root.height - 37)
            visible: root.shownPart > 0
            clip: true

            Rectangle {
                visible: corner.status !== Image.Ready
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 14
                anchors.bottomMargin: 12
                color: "#fffaf1"
            }
            Image {
                id: corner
                width: 42
                height: Math.min(151, parent.height - 40)
                fillMode: Image.Pad
                verticalAlignment: Image.AlignTop
                horizontalAlignment: Image.AlignLeft
                source: root.picture("paperBigTopLeft")
            }
            Image {
                x: 42
                width: parent.width - 75
                height: Math.min(151, parent.height - 40)
                fillMode: Image.TileHorizontally
                verticalAlignment: Image.AlignTop
                source: root.picture("paperBigTopMiddle")
            }
            Image {
                x: parent.width - 33
                width: 33
                height: Math.min(151, parent.height - 40)
                fillMode: Image.Pad
                verticalAlignment: Image.AlignTop
                horizontalAlignment: Image.AlignLeft
                source: root.picture("paperBigTopRight")
            }
            Image {
                y: 151
                width: 42
                height: Math.max(0, parent.height - 191)
                source: root.picture("paperBigLowerLeft")
            }
            Rectangle {
                visible: corner.status === Image.Ready
                x: 42
                y: 151
                width: parent.width - 75
                height: Math.max(0, parent.height - 191)
                color: "#fffaf1"
            }
            Image {
                x: parent.width - 33
                y: 151
                width: 33
                height: Math.max(0, parent.height - 191)
                source: root.picture("paperLowerRight")
            }
            Image {
                y: parent.height - 40
                source: root.picture("paperBigBottomLeft")
            }
            Image {
                x: 42
                y: parent.height - 40
                width: parent.width - 75
                source: root.picture("paperBottomMiddle")
            }
            Image {
                x: parent.width - 33
                y: parent.height - 40
                source: root.picture("paperBottomRight")
            }

            Item {
                visible: root.shownPart === 1
                anchors.fill: parent

                Flickable {
                    id: view
                    x: 45
                    width: parent.width - 85
                    height: parent.height - 38
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    contentHeight: root.current?.list ? list.height + 17 : meaning.height + 20

                    TextEdit {
                        id: meaning
                        visible: !root.current?.list
                        x: 7
                        y: 15
                        width: parent.width - 7
                        readOnly: true
                        selectByMouse: true
                        textFormat: TextEdit.RichText
                        wrapMode: TextEdit.Wrap
                        text: root.definition
                        color: "#000000"
                        font.family: "Times New Roman"
                        font.pixelSize: Math.round(14 * root.sizeFactor)
                        renderType: TextEdit.NativeRendering
                    }
                    Column {
                        id: list
                        visible: root.current?.list ?? false
                        x: 7
                        y: 17
                        width: parent.width - 8
                        Repeater {
                            model: list.visible ? root.words : []
                            Item {
                                id: row
                                required property string modelData
                                width: list.width
                                height: wordText.implicitHeight + 4
                                Rectangle {
                                    visible: over.containsMouse
                                    x: 2
                                    width: wordText.implicitWidth + 16
                                    height: wordText.implicitHeight + 1
                                    radius: 7
                                    color: "#cbcbcb"
                                }
                                DashboardText {
                                    id: wordText
                                    x: 10
                                    text: row.modelData
                                    color: "#000000"
                                    font.family: "Times New Roman"
                                    font.pixelSize: Math.round(15 * root.sizeFactor)
                                }
                                MouseArea {
                                    id: over
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    onClicked: {
                                        field.text = row.modelData
                                        root.lookUp(row.modelData, false)
                                    }
                                }
                            }
                        }
                    }
                }
                DashboardScrollbar {
                    x: parent.width - 38
                    y: 10
                    height: parent.height - 55
                    view: view
                    pictures: root.pictures
                    track: ["scrollerTrackTop", "scrollerTrackMiddle", "scrollerTrackBottom"]
                    thumb: ["scrollerNobTop", "scrollerNobMiddle", "scrollerNobBottom"]
                }

                // The tab with the word's letter: definition or list.
                Item {
                    x: 14
                    y: 36
                    width: 28
                    height: 64
                    Image {
                        source: root.picture(tabPress.pressed ? "thumb pressed" : "thumb")
                    }
                    DashboardText {
                        x: 1
                        y: 21
                        width: 19
                        horizontalAlignment: Text.AlignHCenter
                        text: root.current?.word.charAt(0).toUpperCase() ?? ""
                        color: "#56330e"
                        style: Text.Raised
                        styleColor: "#ffffff"
                        font.family: "Times New Roman"
                        font.pixelSize: 20
                    }
                    MouseArea {
                        id: tabPress
                        anchors.fill: parent
                        onClicked: root.lookUp(root.current.word, !root.current.list)
                    }
                }
                DashboardInfoButton {
                    x: 17
                    y: parent.height - 35
                    pictures: root.shared
                    tone: "black"
                    widgetHovered: root.hovered
                    onClicked: root.flipped = true
                }
                // The paper's edges are pulled to make it larger.
                component Edge: MouseArea {
                    property bool wide: false
                    preventStealing: true
                    cursorShape: wide ? Qt.SizeHorCursor : Qt.SizeVerCursor
                    onPressed: {
                        root.dragWidth = root.width
                        root.dragHeight = root.height
                    }
                    onPositionChanged: mouse => {
                        const at = mapToItem(root, mouse.x, mouse.y)
                        if (wide) {
                            root.dragWidth = Math.max(381, at.x + 11)
                        } else {
                            root.dragHeight = Math.max(228, at.y + 17)
                        }
                    }
                    onReleased: {
                        root.change({ width: root.dragWidth, height: root.dragHeight })
                        root.dragWidth = 0
                        root.dragHeight = 0
                    }
                }
                Edge {
                    x: 20
                    y: parent.height - 21
                    width: parent.width - 40
                    height: 4
                }
                Edge {
                    wide: true
                    x: parent.width - 15
                    y: 15
                    width: 4
                    height: parent.height - 45
                }
            }
        }

        Image {
            id: barLeft
            source: root.picture("topbarLeft")
        }
        Image {
            x: 38
            width: parent.width - 76
            source: root.picture("topbarMiddle")
        }
        Image {
            x: parent.width - 38
            source: root.picture("topbarRight")
        }
        Image {
            y: 20
            visible: root.shownPart > 0
            source: root.picture("topbarExtenderLeft")
        }
        Image {
            x: parent.width - 38
            y: 20
            visible: root.shownPart > 0
            source: root.picture("topbarExtenderRight")
        }
        Rectangle {
            visible: barLeft.status !== Image.Ready
            x: 14
            y: 3
            width: parent.width - 28
            height: 34
            radius: 17
            color: "#5a3220"
        }

        component Step: Item {
            id: arrow
            property string stem: ""
            property int by: 1
            readonly property bool useful: root.now + by >= 0 && root.now + by < root.past.length
            y: 6
            width: 14
            height: 27
            Image {
                anchors.verticalCenter: parent.verticalCenter
                x: 2
                source: root.picture(arrow.stem + (!arrow.useful ? "_d" : arrowPress.pressed ? "_p" : ""))
            }
            MouseArea {
                id: arrowPress
                anchors.fill: parent
                enabled: arrow.useful
                onPressed: root.step(arrow.by)
            }
        }
        Step {
            x: 21
            stem: "left"
            by: -1
        }
        Step {
            x: 35
            stem: "right"
            by: 1
        }
        BorderImage {
            x: 51
            y: 6
            width: 177
            height: 25
            border.left: 11
            border.right: 16
            source: root.picture("dictionary_popup")
        }
        DashboardText {
            x: 51
            y: 6
            width: 165
            height: 25
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            text: root.book
            style: Text.Raised
            styleColor: ThemeValues.color("#000000d9")
            font.family: "Baskerville"
            font.pixelSize: 18
        }
        DashboardField {
            id: field
            x: parent.width - 20 - width
            y: 8
            width: 126
            height: 21
            rounded: true
            fontFamily: root.fontFamily
            fontSize: 13
            onAccepted: {
                root.lookUp(text, false)
                input.selectAll()
            }
            onDismissed: root.rollUp()
            // While the paper is out, it follows the typing.
            onEdited: following.restart()
        }
        Timer {
            id: following
            interval: 600
            onTriggered: {
                if (root.unrolled) {
                    root.lookUp(field.text, false)
                }
            }
        }
        DashboardPopup {
            x: 51
            y: 6
            width: 177
            height: 25
            bare: true
            fontFamily: root.fontFamily
            entries: [{ text: "Dictionary", value: "Dictionary" }, { text: "Thesaurus", value: "Thesaurus" }]
            value: root.book
            onChosen: book => {
                root.change({ book: book })
                if (root.unrolled) {
                    Qt.callLater(root.lookUp, field.text, false)
                }
            }
        }

        back: [
            Image {
                id: backPicture
                x: 2
                source: root.picture("backside")
            },
            Rectangle {
                visible: backPicture.status !== Image.Ready
                width: 381
                height: 211
                radius: 14
                color: ThemeValues.color("#4d4d50")
            },
            BackWords {
                x: 32
                y: 32
                text: "Font size:"
            },
            BackWords {
                x: 32
                y: 77
                text: "Source:"
            },
            BackWords {
                x: 32
                y: 91
                width: 320
                text: "Free Dictionary API, Wiktionary"
                font.pixelSize: 14
                font.bold: false
            },
            DashboardDoneButton {
                x: parent.width - 24 - width
                y: parent.height - 42 - height
                pictures: root.shared
                fontFamily: root.fontFamily
                onClicked: root.flipped = false
            },
            DashboardPopup {
                x: 30
                y: 46
                width: 90
                fontFamily: root.fontFamily
                entries: [{ text: "Small", value: "small" }, { text: "Medium", value: "medium" }, { text: "Large", value: "large" }]
                value: root.textSize
                onChosen: size => root.change({ size: size })
            }
        ]
    }
}
