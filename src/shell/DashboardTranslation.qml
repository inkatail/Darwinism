// Translation: what is typed at the top is translated below two seconds after
// the last key; both boxes grow from three lines to six. The translations are
// MyMemory's.

import QtQuick
import "ThemeValues.js" as ThemeValues

DashboardWidget {
    id: root
    kind: "translation"
    width: 328
    closeInset: [8, 10]

    // { from, to }: codes of `languages`.
    readonly property var languages: [
        { name: "Chinese (Simplified)", code: "zh-CN" }, { name: "Chinese (Traditional)", code: "zh-TW" },
        { name: "Dutch", code: "nl" }, { name: "English", code: "en" }, { name: "French", code: "fr" },
        { name: "German", code: "de" }, { name: "Greek", code: "el" }, { name: "Italian", code: "it" },
        { name: "Japanese", code: "ja" }, { name: "Korean", code: "ko" }, { name: "Portuguese", code: "pt" },
        { name: "Russian", code: "ru" }, { name: "Spanish", code: "es" }
    ]
    // Languages the original doesn't have, for those who speak them.
    readonly property var offered: {
        const own = Qt.locale().name.split("_")[0]
        const known = languages.some(one => one.code.split("-")[0] === own) || own === "C"
        const all = known ? languages : languages.concat([{ name: own === "pl" ? "Polish" : Qt.locale().nativeLanguageName, code: own }])
        return all.slice().sort((one, other) => one.name.localeCompare(other.name))
    }
    readonly property string from: widgetConfig.from ?? "en"
    readonly property string to: widgetConfig.to ?? "fr"
    function nameOf(code) {
        return offered.find(one => one.code === code)?.name ?? code
    }

    property string notice: ""
    property string translation: ""

    readonly property int lines: Math.max(3, Math.min(6, Math.max(typed.lineCount, answer.lineCount)))
    readonly property int bodyHeight: (flipped ? 240 : 240 + (lines - 3) * 36) - 5
    height: flipped ? 240 : 240 + (lines - 3) * 36
    property bool settled: false
    Component.onCompleted: Qt.callLater(() => settled = true)
    Behavior on height {
        enabled: root.settled
        NumberAnimation { duration: 250; easing.type: Easing.InOutSine }
    }

    function takeKeys() {
        if (!flipped) {
            typed.forceActiveFocus()
        }
    }

    function translate() {
        waiting.stop()
        const text = typed.text.trim()
        if (text === "") {
            translation = ""
            notice = ""
            return
        }
        if (from === to) {
            translation = text
            return
        }
        notice = "Translating"
        ask("translation", "https://api.mymemory.translated.net/get?q=" + encodeURIComponent(text)
            + "&langpair=" + from + "%7C" + to, result => {
            const said = result?.responseData?.translatedText
            if (result?.responseStatus != 200 || !said) {
                root.notice = "Data unavailable."
                return
            }
            root.notice = ""
            root.translation = said
        })
    }
    onFromChanged: Qt.callLater(translate)
    onToChanged: Qt.callLater(translate)

    Timer {
        id: waiting
        interval: 2000
        onTriggered: root.translate()
    }

    function choose(from, to) {
        change({ from: from, to: to })
    }

    component Words: DashboardText {
        font.family: root.fontFamily
        font.pixelSize: 13
        font.bold: true
        style: Text.Raised
        styleColor: "#808080"
        elide: Text.ElideRight
    }

    DashboardFlip {
        anchors.fill: parent
        flipped: root.flipped
        duration: root.flipMs

        Item {
            id: body
            y: 5
            width: parent.width
            height: parent.height - 5
            readonly property real half: height / 2

            DashboardNine {
                id: ground
                anchors.fill: parent
                pictures: root.pictures
                sides: [16, 16]
                ends: [11, 21]
                plain: "#3f74c4"
                names: ["front_topleft", "front_top", "front_topright", "front_left", "front_center", "front_right",
                        "front_bottomleft", "front_bottom", "front_bottomright"]
            }
            Repeater {
                model: [[45, body.half - 56], [body.half + 30, body.half - 56]]
                DashboardNine {
                    required property var modelData
                    x: 14
                    y: modelData[0]
                    width: 300
                    height: modelData[1]
                    pictures: root.pictures
                    sides: [6, 6]
                    ends: [7, 7]
                    plain: "#eef2fa"
                    plainRadius: 3
                    names: ["textTopL", "textTop", "textTopR", "", "textCenter", "",
                            "textBottomL", "textbottom", "textBottomR"]
                }
            }
            // Both boxes' middle row is one picture, side to side.
            Repeater {
                model: [45, body.half + 30]
                Image {
                    required property var modelData
                    x: 14
                    y: modelData + 7
                    width: 300
                    height: body.half - 56 - 14
                    source: root.picture("textCenter")
                }
            }
            Repeater {
                model: ["globetextfield", "globebody"]
                Item {
                    required property string modelData
                    x: 32
                    y: 4
                    width: 256
                    height: body.height - 20
                    clip: true
                    Image {
                        width: 256
                        height: 256 * 381 / 258
                        source: root.picture(parent.modelData)
                    }
                }
            }

            Words {
                x: 9
                y: 16
                width: 98
                horizontalAlignment: Text.AlignRight
                text: "Translate from"
            }
            Words {
                x: 47
                y: body.half + 3
                width: 58
                horizontalAlignment: Text.AlignRight
                text: "To"
            }
            component Face: Item {
                id: face
                property string text: ""
                x: 112
                width: 199
                height: 25
                Image {
                    anchors.fill: parent
                    source: root.picture("popup_top")
                }
                Words {
                    x: 10
                    width: 170
                    anchors.verticalCenter: parent.verticalCenter
                    text: face.text
                }
            }
            Face {
                y: 9
                text: root.nameOf(root.from)
            }
            Face {
                y: body.half - 5
                text: root.nameOf(root.to)
            }

            TextEdit {
                id: typed
                x: 17
                y: 48
                width: 294
                height: body.half - 62
                clip: true
                wrapMode: TextEdit.Wrap
                font.family: root.fontFamily
                font.pixelSize: 15
                renderType: TextEdit.NativeRendering
                selectByMouse: true
                property string kept: ""
                onTextChanged: {
                    // Six lines are the most either box takes.
                    if (lineCount > 6 && text.length > kept.length) {
                        const place = cursorPosition - (text.length - kept.length)
                        text = kept
                        cursorPosition = Math.max(0, Math.min(length, place))
                        return
                    }
                    kept = text
                    waiting.restart()
                }
                Keys.onEscapePressed: focus = false
            }
            TextEdit {
                id: answer
                x: 17
                y: body.half + 33
                width: 294
                height: body.half - 62
                clip: true
                readOnly: true
                wrapMode: TextEdit.Wrap
                text: root.translation
                font.family: root.fontFamily
                font.pixelSize: 15
                renderType: TextEdit.NativeRendering
                selectByMouse: true
            }

            Words {
                x: 10
                y: body.height - 15 - height
                width: 298
                horizontalAlignment: Text.AlignHCenter
                text: root.notice
                font.pixelSize: 10
            }

            Item {
                x: 14
                y: body.half - 2
                width: 32
                height: 25
                Image {
                    id: swap
                    source: root.picture(swapPress.pressed ? "translator_swap_ON" : "translator_swap_OFF")
                }
                Words {
                    visible: swap.status !== Image.Ready
                    anchors.centerIn: parent
                    text: "⇅"
                }
                MouseArea {
                    id: swapPress
                    anchors.fill: parent
                    onClicked: {
                        const said = root.translation
                        root.choose(root.to, root.from)
                        if (said !== "") {
                            typed.text = said
                        }
                    }
                }
            }
            DashboardInfoButton {
                x: 298
                y: body.height - 26
                pictures: root.shared
                widgetHovered: root.hovered
                onClicked: root.flipped = true
            }

            DashboardPopup {
                x: 112
                y: body.half - 5
                width: 199
                height: 25
                bare: ground.drawn
                fontFamily: root.fontFamily
                entries: root.offered.filter(one => one.code !== root.from)
                    .map(one => ({ text: one.name, value: one.code }))
                value: root.to
                onChosen: code => root.choose(root.from, code)
            }
            DashboardPopup {
                x: 112
                y: 9
                width: 199
                height: 25
                bare: ground.drawn
                fontFamily: root.fontFamily
                entries: root.offered.map(one => ({ text: one.name, value: one.code }))
                value: root.from
                onChosen: code => root.choose(code, code === root.to ? root.from : root.to)
            }
        }

        back: [
            Image {
                id: backPicture
                source: root.picture("backside")
            },
            Rectangle {
                visible: backPicture.status !== Image.Ready
                width: 328
                height: 215
                radius: 8
                color: ThemeValues.color("#4d4d50")
            },
            Words {
                x: 53
                y: 82
                width: 221
                horizontalAlignment: Text.AlignHCenter
                text: "Translations by MyMemory"
                styleColor: "#303030"
            },
            DashboardDoneButton {
                x: parent.width - 18 - width
                y: 170
                pictures: root.shared
                fontFamily: root.fontFamily
                onClicked: root.flipped = false
            }
        ]
    }
}
