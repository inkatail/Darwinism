// Stickies: a note on paper in one of ten colours; the paper's back has the
// colours, the typeface and its size.

import QtQuick
import "ThemeValues.js" as ThemeValues

Item {
    id: root
    width: 225
    height: 206

    // { text, color, font, size }; size 0 fits the text to the note.
    property var widgetConfig: ({})
    property string themeDir: ""
    property string fontFamily: ""
    // [fonts].dashboard_note: a note's typeface and largest size, until it has its own.
    property var themeNoteFont: ({})
    property int flipMs: 700
    property bool hovered: false
    readonly property var closeInset: [11, 6]
    signal configChanged(var cfg)

    property bool flipped: false
    readonly property string pictures: themeDir !== "" ? "file://" + themeDir + "/images/dashboard/stickies/" : ""
    readonly property string shared: themeDir !== "" ? "file://" + themeDir + "/images/dashboard/shared/" : ""

    // Names are the pictures'; the plain colours stand in for them.
    readonly property var papers: [
        { name: "yellow", plain: "#fef08a" }, { name: "orange", plain: "#fed7aa" },
        { name: "green", plain: "#bbf7d0" }, { name: "green2", plain: "#a7e8b8" },
        { name: "blue2", plain: "#a5d8f0" }, { name: "blue", plain: "#bfdbfe" },
        { name: "purple1", plain: "#ddd6fe" }, { name: "pink", plain: "#fbcfe8" },
        { name: "white", plain: "#f7f7f7" }, { name: "grey", plain: "#e5e7eb" }
    ]
    // Files from earlier versions have the plain colour.
    readonly property var paper: papers.find(paper => paper.name === widgetConfig.color
                                                      || paper.plain === widgetConfig.color) ?? papers[0]
    readonly property string noteFont: widgetConfig.font ?? themeNoteFont.family ?? fontFamily
    readonly property int largestSize: themeNoteFont.size ?? 18
    onLargestSizeChanged: Qt.callLater(fitted.fit)
    readonly property int chosenSize: widgetConfig.size ?? 0

    function change(what) {
        configChanged(Object.assign({}, widgetConfig, { text: note.text }, what))
    }
    function takeKeys() {
        if (!flipped) {
            note.forceActiveFocus()
        }
    }

    DashboardFlip {
        anchors.fill: parent
        flipped: root.flipped
        duration: root.flipMs

        Image {
            id: front
            anchors.fill: parent
            source: root.pictures !== "" ? root.pictures + root.paper.name + ".png" : ""
        }
        Rectangle {
            visible: front.status !== Image.Ready
            anchors.fill: parent
            anchors.margins: 6
            color: root.paper.plain
            border.color: ThemeValues.color("#00000030")
        }

        Flickable {
            id: view
            x: 21
            y: 13
            width: 180
            height: 162
            contentHeight: note.contentHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            interactive: false

            TextEdit {
                id: note
                width: parent.width
                height: Math.max(view.height, contentHeight)
                color: "#000000"
                font.family: root.noteFont
                // The largest size from the theme's (18) down to 10 that fits.
                font.pixelSize: root.chosenSize > 0 ? root.chosenSize : fitted.size
                wrapMode: TextEdit.Wrap
                selectByMouse: true
                renderType: TextEdit.NativeRendering
                Component.onCompleted: text = root.widgetConfig.text ?? ""
                onTextChanged: {
                    if (text !== (root.widgetConfig.text ?? "")) {
                        saving.restart()
                    }
                }
                onCursorRectangleChanged: {
                    if (cursorRectangle.y < view.contentY) {
                        view.contentY = cursorRectangle.y
                    } else if (cursorRectangle.y + cursorRectangle.height > view.contentY + view.height) {
                        view.contentY = cursorRectangle.y + cursorRectangle.height - view.height
                    }
                }
                Keys.onEscapePressed: focus = false
            }
        }
        Text {
            id: fitted
            property int size: root.largestSize
            visible: false
            width: view.width
            text: note.text
            font.family: root.noteFont
            font.pixelSize: size
            wrapMode: Text.Wrap
            onTextChanged: fit()
            onFontChanged: Qt.callLater(fit)
            function fit() {
                let wanted = root.largestSize
                while (wanted > 10) {
                    metrics.font.pixelSize = wanted
                    if (metrics.contentHeight <= view.height) {
                        break
                    }
                    wanted--
                }
                size = wanted
            }
            Component.onCompleted: fit()
        }
        Text {
            id: metrics
            visible: false
            width: view.width
            text: note.text
            font.family: root.noteFont
            wrapMode: Text.Wrap
        }
        Timer {
            id: saving
            interval: 400
            onTriggered: root.change({})
        }

        DashboardInfoButton {
            x: 201
            y: 166
            pictures: root.shared
            tone: "black"
            widgetHovered: root.hovered
            onClicked: root.flipped = true
        }

        back: [
            Image {
                id: backPaper
                anchors.fill: parent
                source: root.pictures !== "" ? root.pictures + "backside.png" : ""
            },
            Rectangle {
                visible: backPaper.status !== Image.Ready
                anchors.fill: parent
                anchors.margins: 6
                color: "#2c2c30"
            },
            DashboardText {
                x: 20
                y: 11
                text: "Paper Color:"
                font.family: root.fontFamily
                font.pixelSize: 10
                font.bold: true
            },
            Repeater {
                model: root.papers
                Item {
                    id: swatch
                    required property var modelData
                    required property int index
                    x: 19 + (index % 5) * 39
                    y: index < 5 ? 28 : 60
                    width: 27
                    height: 24
                    Rectangle {
                        anchors.fill: parent
                        color: swatch.modelData.plain
                        visible: backPaper.status !== Image.Ready
                    }
                    Image {
                        visible: root.paper.name === swatch.modelData.name
                        width: 27
                        height: 24
                        source: root.pictures !== "" ? root.pictures + "check.png" : ""
                    }
                    MouseArea {
                        anchors.fill: parent
                        onClicked: root.change({ color: swatch.modelData.name })
                    }
                }
            },
            DashboardText {
                x: 20
                y: 95
                text: "Font:"
                font.family: root.fontFamily
                font.pixelSize: 10
                font.bold: true
            },
            DashboardDoneButton {
                x: parent.width - 19 - width
                y: 149
                pictures: root.shared
                fontFamily: root.fontFamily
                onClicked: root.flipped = false
            },
            DashboardPopup {
                x: 19
                y: 110
                width: 115
                fontFamily: root.fontFamily
                entries: ["American Typewriter", "Baskerville", "Futura", "Gill Sans", "Helvetica",
                          "Lucida Grande", "Marker Felt", "Optima"].map(name => ({ text: name, value: name }))
                value: root.noteFont
                onChosen: value => root.change({ font: value })
            },
            DashboardPopup {
                x: 145
                y: 110
                width: 60
                fontFamily: root.fontFamily
                entries: [{ text: "Auto", value: 0 }].concat([10, 11, 12, 13, 14, 16, 18]
                    .map(size => ({ text: String(size), value: size })))
                value: root.chosenSize
                onChosen: value => root.change({ size: value })
            }
        ]
    }
}
