// The question for an administrator's name and password, as a window with an
// empty title bar: a picture, who asks for what, the two fields and the
// buttons. For themes with [dialog.authentication] layout = "window"; the
// others get TouchIdDialog.qml. Both take the same requests (Authentication.qml).

import QtQuick
import QtQuick.Effects
import Quickshell
import Quickshell.Wayland
import "ThemeValues.js" as ThemeValues

PanelWindow {
    id: overlay

    required property var settings

    readonly property var theme: settings.theme
    readonly property var looks: theme.dialog ?? ({})
    readonly property var frame: theme.window
    readonly property string themeDirectory: settings.theme_directory
    readonly property var words: settings.config.authentication ?? ({})
    // x, y, width, height below the title bar. A longer text moves what is
    // below it down.
    readonly property var layout: Object.assign({
        size: [443, 217],
        icon: [20, 14, 64, 64],
        badge_place: [52, 46, 32, 32],
        text: [99, 14, 315, 64],
        name: [174, 97, 240, 22],
        password: [174, 127, 240, 22],
        buttons: [13, 12],
        button_padding: 20,
        button_min_width: 80,
        picture: "",
        shake_ms: 400,
        shake_by: 14,
        shake_swings: 3
    }, looks.authentication ?? ({}))
    readonly property color textColor: ThemeValues.color(looks.text_color ?? "#000000")
    readonly property real titleBarHeight: frame.titlebar.height
    readonly property real panelHeight: theme.panel?.height ?? 0

    IconSource {
        id: themeIcons
    }

    // { message, agreeButton, askerIcon, cancel, secret, isError, name,
    //   waitingForResponse, agreed(typed, name), cancelled() } or null.
    property var request: null
    // The password is being checked, or waits to be asked for.
    property bool checking: false
    property var given: null

    function open(newRequest) {
        given = null
        checking = false
        password.text = ""
        name.text = newRequest.name ?? ""
        request = newRequest
        box.place()
        focusing.restart()
    }

    function updateRequest(patch) {
        if (request === null) {
            return
        }
        request = Object.assign({}, request, patch)
        if (patch.isError) {
            wrong()
        }
        if (given !== null && !(request.waitingForResponse ?? false)) {
            const answer = given
            given = null
            request.agreed(answer.password, answer.name)
        }
    }

    // Nothing is emptied: what was typed is marked, to be typed over.
    function wrong() {
        checking = false
        given = null
        shake.restart()
        focusing.restart()
    }

    function agree() {
        if (request === null || checking) {
            return
        }
        checking = true
        if (request.waitingForResponse ?? false) {
            given = { password: password.text, name: name.text }
            return
        }
        // False: nobody of that name may allow this.
        if (request.agreed(password.text, name.text) === false) {
            wrong()
        }
    }

    function cancel() {
        const answered = request
        dismiss()
        answered?.cancelled?.()
    }

    function dismiss() {
        password.text = ""
        given = null
        checking = false
        request = null
    }

    Timer {
        id: focusing
        interval: 20
        onTriggered: {
            password.forceActiveFocus()
            password.selectAll()
        }
    }

    visible: request !== null && keepShown.canShow
    KeepShown {
        id: keepShown
        target: overlay
    }

    anchors {
        left: true
        right: true
        top: true
        bottom: true
    }
    exclusionMode: ExclusionMode.Ignore
    WlrLayershell.layer: WlrLayer.Overlay
    WlrLayershell.keyboardFocus: WlrKeyboardFocus.Exclusive
    color: "transparent"
    mask: Region {
        item: box
    }

    component Words: Text {
        color: overlay.textColor
        renderType: Text.NativeRendering
        font.hintingPreference: Font.PreferNoHinting
        font.family: overlay.theme.fonts.interface.family
        font.pixelSize: overlay.theme.fonts.interface.size
    }

    component Field: Item {
        id: fieldBox
        property var place: [0, 0, 0, 0]
        property alias input: input
        property string label: ""
        readonly property var fieldLooks: overlay.looks.authentication?.field ?? ({})
        x: place[0]
        y: place[1] + content.moreText
        width: place[2]
        height: place[3]
        opacity: overlay.checking ? 0.5 : 1

        Words {
            text: fieldBox.label
            anchors.right: parent.left
            anchors.rightMargin: 7
            y: input.y + input.baselineOffset - baselineOffset
        }
        Fill {
            anchors.fill: parent
            themeDirectory: overlay.themeDirectory
            fill: fieldBox.fieldLooks.fill ?? ({ color: "#ffffff", border: { width: 1, color: "#909090" } })
        }
        // From the field's own edge outwards.
        Repeater {
            model: input.activeFocus ? fieldBox.fieldLooks.focus_rings ?? [] : []
            Rectangle {
                required property int index
                required property string modelData
                anchors.fill: parent
                anchors.margins: -index
                color: "transparent"
                border.width: 1
                border.color: ThemeValues.color(modelData)
                radius: index
            }
        }
        TextInput {
            id: input
            x: 5
            width: parent.width - 2 * x
            y: 3
            clip: true
            enabled: !overlay.checking
            selectByMouse: true
            selectionColor: ThemeValues.color(overlay.looks.authentication?.selection_color ?? "#b4d5fe")
            selectedTextColor: overlay.textColor
            color: overlay.textColor
            renderType: TextInput.NativeRendering
            font.hintingPreference: Font.PreferNoHinting
            font.family: overlay.theme.fonts.interface.family
            font.pixelSize: overlay.layout.field_text_size ?? overlay.theme.fonts.interface.size - 1
            passwordMaskDelay: 0
            Keys.onReturnPressed: overlay.agree()
            Keys.onEnterPressed: overlay.agree()
            Keys.onEscapePressed: overlay.cancel()
        }
    }

    Item {
        id: box

        property real shakenBy: 0
        property real placedX: 0
        x: placedX + shakenBy
        width: overlay.layout.size[0]
        height: overlay.titleBarHeight + content.height

        function place() {
            placedX = Math.floor((overlay.width - width) / 2)
            y = Math.round(overlay.panelHeight + (overlay.height - overlay.panelHeight - height) * (overlay.looks.top_share ?? 0.5))
        }
        // The screen's size is known only once the window is up.
        Connections {
            target: overlay
            function onWidthChanged() { box.place() }
            function onHeightChanged() { box.place() }
        }

        NumberAnimation {
            id: shake
            property real t: 0
            target: shake
            property: "t"
            from: 0
            to: 1
            duration: overlay.layout.shake_ms
            onTChanged: box.shakenBy = t >= 1 ? 0
                : Math.round(overlay.layout.shake_by * Math.sin(2 * Math.PI * overlay.layout.shake_swings * t) * (t > 0.5 ? Math.exp(-0.8 * t) : 1))
        }

        RectangularShadow {
            visible: overlay.frame.shadow !== undefined
            anchors.fill: parent
            radius: overlay.frame.frame.corner_radius ?? 0
            color: ThemeValues.color(overlay.frame.shadow?.color)
            blur: overlay.frame.shadow?.blur_radius ?? 0
            offset: Qt.vector2d(overlay.frame.shadow?.offset[0] ?? 0, overlay.frame.shadow?.offset[1] ?? 0)
        }
        Rectangle {
            readonly property var rim: overlay.frame.frame.rim ?? []
            visible: rim.length === 3
            anchors.fill: parent
            anchors.margins: -1
            radius: (overlay.frame.frame.corner_radius ?? 0) + 1
            color: "transparent"
            border.width: 1
            border.color: ThemeValues.color(rim[0] ?? "#00000000")
        }

        Item {
            id: inside
            anchors.fill: parent
            layer.enabled: true
            layer.effect: MultiEffect {
                maskEnabled: true
                maskSource: cornerShape
            }
            Fill {
                anchors.fill: parent
                fill: ThemeValues.asFill(overlay.looks.background, "#f0f0f0")
                themeDirectory: overlay.themeDirectory
            }
            Fill {
                width: parent.width
                height: overlay.titleBarHeight
                fill: overlay.frame.titlebar.background
                themeDirectory: overlay.themeDirectory
            }
            Column {
                Repeater {
                    model: overlay.frame.titlebar.highlight ?? []
                    Rectangle {
                        required property string modelData
                        width: inside.width
                        height: 1
                        color: ThemeValues.color(modelData)
                    }
                }
            }
        }
        // The title bar moves the window.
        MouseArea {
            width: parent.width
            height: overlay.titleBarHeight
            property point from
            onPressed: event => from = Qt.point(event.x, event.y)
            onPositionChanged: event => {
                box.placedX = Math.max(40 - box.width, Math.min(overlay.width - 40, box.placedX + event.x - from.x))
                box.y = Math.max(overlay.panelHeight, Math.min(overlay.height - overlay.titleBarHeight, box.y + event.y - from.y))
            }
        }

        Item {
            id: content
            y: overlay.titleBarHeight
            width: parent.width
            readonly property real moreText: Math.max(0, message.height - overlay.layout.text[3])
            height: overlay.layout.size[1] + moreText

            Image {
                x: overlay.layout.icon[0]
                y: overlay.layout.icon[1]
                width: overlay.layout.icon[2]
                height: overlay.layout.icon[3]
                sourceSize: Qt.size(width, height)
                fillMode: Image.PreserveAspectFit
                source: overlay.layout.picture !== "" ? "file://" + overlay.themeDirectory + "/" + overlay.layout.picture
                                                      : themeIcons.find(overlay.words.icon ?? "dialog-password")
            }
            // Who asks.
            Image {
                x: overlay.layout.badge_place[0]
                y: overlay.layout.badge_place[1]
                width: overlay.layout.badge_place[2]
                height: overlay.layout.badge_place[3]
                sourceSize: Qt.size(width * Screen.devicePixelRatio, height * Screen.devicePixelRatio)
                source: (overlay.request?.askerIcon ?? "") === "" ? "" : themeIcons.find(overlay.request.askerIcon)
            }
            Words {
                id: message
                x: overlay.layout.text[0]
                y: overlay.layout.text[1]
                width: overlay.layout.text[2]
                wrapMode: Text.WordWrap
                text: overlay.request?.message ?? ""
                font.family: overlay.theme.fonts.dialog_title.family
                font.pixelSize: overlay.theme.fonts.dialog_title.size
                font.bold: overlay.theme.fonts.dialog_title.bold ?? false
                lineHeightMode: Text.FixedHeight
                lineHeight: overlay.looks.title_line_height ?? 17
            }
            Field {
                id: nameField
                place: overlay.layout.name
                label: overlay.words.name_label ?? "Name:"
                input.KeyNavigation.tab: password
                input.KeyNavigation.backtab: password
            }
            Field {
                id: passwordField
                place: overlay.layout.password
                label: overlay.words.password_label ?? "Password:"
                input.echoMode: (overlay.request?.secret ?? true) ? TextInput.Password : TextInput.Normal
                input.KeyNavigation.tab: name
                input.KeyNavigation.backtab: name
            }
            Row {
                x: content.width - overlay.layout.buttons[0] - width
                y: content.height - overlay.layout.buttons[1] - height

                PushButton {
                    looks: overlay.buttonLooks
                    fonts: overlay.theme.fonts
                    themeDirectory: overlay.themeDirectory
                    width: wantedWidth
                    text: overlay.request?.cancel ?? "Cancel"
                    onClicked: overlay.cancel()
                }
                PushButton {
                    looks: overlay.buttonLooks
                    fonts: overlay.theme.fonts
                    themeDirectory: overlay.themeDirectory
                    width: wantedWidth
                    isDefault: true
                    enabled: !overlay.checking
                    text: overlay.request?.agreeButton ?? "OK"
                    onClicked: overlay.agree()
                }
            }
        }

        Rectangle {
            id: cornerShape
            anchors.fill: parent
            visible: false
            layer.enabled: true
            radius: overlay.frame.frame.corner_radius ?? 0
        }
    }

    readonly property var buttonLooks: Object.assign({}, looks, {
        button_padding: layout.button_padding,
        button_min_width: layout.button_min_width
    })
    readonly property TextInput name: nameField.input
    readonly property TextInput password: passwordField.input
}
