// The login window of OS X 10.9, for SDDM. Measures and motions are in
// docs/re/RE_SPEC_LoginWindow.md. Its pictures and typeface come from the
// user's own installer: Settings copies them into pictures/ next to this file
// ("Use This Look on Login Screen"). Without them it draws plain shapes.

import QtQuick
import QtQuick.Effects
import SddmComponents 2.0

Item {
    id: root
    width: 1280
    height: 800

    readonly property TextInput password: passwordField.input
    readonly property TextInput typedName: nameField.input
    readonly property string clockFormat: config.clockFormat ? String(config.clockFormat) : "HH:mm"
    readonly property string fontFamily: face.status === FontLoader.Ready ? face.name
        : (config.fontFamily ? String(config.fontFamily) : "Sans")
    FontLoader {
        id: face
        source: "pictures/LucidaGrandeUI.ttf"
    }

    function picture(name) {
        return Qt.resolvedUrl("pictures/" + name + ".png")
    }

    // --- People and sessions ---

    property int sessionIndex: Math.max(0, sessionModel.lastIndex)
    readonly property int people: userModel.count
    // Nobody listed: the name is typed.
    readonly property bool typesName: people === 0
    // The chosen one, or -1 while the list is shown.
    property int chosen: people === 1 ? 0 : -1
    readonly property bool asking: chosen >= 0 || typesName
    // The one marked with the keyboard, or -1.
    property int marked: -1
    property bool checking: false

    function person(index, role) {
        return userModel.data(userModel.index(index, 0), Qt.UserRole + role) ?? ""
    }
    function sessionName(index) {
        const place = sessionModel.index(index, 0)
        return sessionModel.data(place, Qt.UserRole + 4) || sessionModel.data(place, Qt.DisplayRole) || "Session"
    }

    function choose(index) {
        marked = index
        chosen = index
        password.text = ""
        password.forceActiveFocus()
    }
    function goBack() {
        if (people > 1) {
            chosen = -1
            password.text = ""
            keys.forceActiveFocus()
        }
    }
    function logIn() {
        if (checking || (typesName && typedName.text === "")) {
            return
        }
        checking = true
        sddm.login(typesName ? typedName.text : person(chosen, 1), password.text, sessionIndex)
    }

    Connections {
        target: sddm
        function onLoginFailed() {
            root.checking = false
            shake.restart()
        }
    }

    Component.onCompleted: {
        if (typesName) {
            typedName.forceActiveFocus()
        } else if (chosen >= 0) {
            password.forceActiveFocus()
        } else {
            keys.forceActiveFocus()
        }
    }

    // Letters jump to a name, arrows move the mark, Return picks.
    Item {
        id: keys
        focus: true
        property string letters: ""
        Timer {
            id: lettersEnd
            interval: 1000
            onTriggered: keys.letters = ""
        }
        Keys.onPressed: event => {
            if (root.asking) {
                return
            }
            event.accepted = true
            if (event.key === Qt.Key_Right || event.key === Qt.Key_Tab) {
                root.mark(root.marked + 1)
            } else if (event.key === Qt.Key_Left || event.key === Qt.Key_Backtab) {
                root.mark(root.marked < 0 ? 0 : root.marked - 1)
            } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                if (root.marked >= 0) {
                    root.choose(root.marked)
                }
            } else if (event.text !== "" && event.text >= " ") {
                letters += event.text.toLowerCase()
                lettersEnd.restart()
                for (let index = 0; index < root.people; index++) {
                    if (String(root.person(index, 2) || root.person(index, 1)).toLowerCase().startsWith(letters)) {
                        root.mark(index)
                        break
                    }
                }
            } else {
                event.accepted = false
            }
        }
    }
    function mark(index) {
        marked = Math.max(0, Math.min(people - 1, index))
        strip.showItem(marked)
    }

    // --- Backdrop: the glow that is also behind the desktops ---

    Canvas {
        anchors.fill: parent
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            const glow = ctx.createRadialGradient(0, 0, 0, 0, 0, 1)
            glow.addColorStop(0, "#51525b")
            glow.addColorStop(1, "#2d2d32")
            ctx.translate(width * 0.5, height * 0.4)
            ctx.scale(width * 0.7, height * 0.9)
            ctx.fillStyle = glow
            ctx.fillRect(-1, -1, 2, 2)
        }
    }

    component Words: Text {
        color: "#ffffff"
        font.family: root.fontFamily
        font.pixelSize: 13
        font.hintingPreference: Font.PreferNoHinting
        renderType: Text.NativeRendering
        style: Text.Raised
        styleColor: "#cc000000"
        horizontalAlignment: Text.AlignHCenter
    }

    Image {
        id: apple
        x: Math.round((root.width - width) / 2) + 1
        y: Math.ceil(root.height / 2 - 184 - height / 2)
        source: root.picture("apple_s1")
    }

    // --- The people ---

    Item {
        id: strip
        readonly property int itemWidth: 178
        readonly property int most: [8, 6, 4].find(count => root.width > count * itemWidth + 112) ?? 4
        readonly property int items: Math.max(1, root.people)
        readonly property bool overflows: items > most
        property int first: 0
        readonly property real rowStart: overflows ? -first * itemWidth : Math.round((width - items * itemWidth) / 2)

        width: most * itemWidth
        height: 160
        x: Math.round((root.width - width) / 2)
        y: Math.round(root.height / 2) - 41
        clip: overflows

        function showItem(index) {
            if (index < first) {
                first = index
            } else if (index >= first + most) {
                first = index - most + 1
            }
        }
        function shift(step) {
            first = Math.max(0, Math.min(items - most, first + step * most))
        }

        // From the list (0) to the one chosen (1).
        property real focused: root.asking ? 1 : 0
        property int centred: 0
        readonly property int chosen: root.typesName ? 0 : root.chosen
        onChosenChanged: {
            if (chosen >= 0) {
                centred = chosen
            }
        }
        Component.onCompleted: centred = Math.max(0, chosen)
        Behavior on focused {
            NumberAnimation { duration: 500; easing.type: Easing.InOutSine }
        }
        property real shownStart: rowStart
        Behavior on shownStart {
            enabled: strip.overflows
            NumberAnimation { duration: 250; easing.type: Easing.InOutSine }
        }
        readonly property real offset: shownStart
            + focused * ((width - itemWidth) / 2 - centred * itemWidth - shownStart)

        Image {
            visible: !root.asking && root.marked >= 0 && strip.focused === 0
            x: Math.round(strip.shownStart + root.marked * strip.itemWidth + (strip.itemWidth - width) / 2)
            source: root.picture((itemsRow.itemAt(root.marked)?.nameLines ?? 1) > 1
                                 ? "avatarSelection-2lines" : "avatarSelection-1line")
        }

        Repeater {
            id: itemsRow
            model: strip.items

            Item {
                id: item
                required property int index
                readonly property bool isChosen: root.asking && index === strip.centred
                readonly property alias nameLines: name.lineCount
                x: Math.round(strip.offset + index * strip.itemWidth)
                y: 14
                width: strip.itemWidth
                height: 146
                opacity: index === strip.centred ? 1 : 1 - strip.focused
                visible: opacity > 0

                Item {
                    x: 45
                    y: 1
                    width: 88
                    height: 88

                    Image {
                        id: portrait
                        anchors.fill: parent
                        visible: false
                        sourceSize: Qt.size(176, 176)
                        fillMode: Image.PreserveAspectCrop
                        // SDDM's own stand-in is a see-through silhouette.
                        readonly property string chosenPicture: root.typesName ? "" : root.person(item.index, 4)
                        source: chosenPicture === "" || chosenPicture.endsWith("/faces/.face.icon")
                                ? root.picture("OtherUser") : chosenPicture
                    }
                    Item {
                        id: round
                        anchors.fill: parent
                        visible: false
                        layer.enabled: true
                        Rectangle {
                            anchors.fill: parent
                            anchors.margins: 2
                            radius: width / 2
                        }
                    }
                    MultiEffect {
                        anchors.fill: parent
                        visible: portrait.status === Image.Ready
                        source: portrait
                        maskEnabled: true
                        maskSource: round
                        maskThresholdMin: 0.5
                        maskSpreadAtMin: 1.0
                    }
                    Rectangle {
                        visible: portrait.status !== Image.Ready
                        anchors.fill: parent
                        anchors.margins: 2
                        radius: width / 2
                        color: "#d8d8d8"
                        Text {
                            anchors.centerIn: parent
                            text: name.text.charAt(0).toUpperCase()
                            color: "#808080"
                            font.family: root.fontFamily
                            font.pixelSize: 40
                        }
                    }
                    Image {
                        anchors.fill: parent
                        source: root.picture("avatarOverlay")
                    }
                    Rectangle {
                        visible: press.pressed && press.containsMouse
                        anchors.fill: parent
                        anchors.margins: 2
                        radius: width / 2
                        color: "#54000000"
                    }
                }

                Words {
                    id: name
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: 95
                    width: Math.min(140, implicitWidth)
                    text: root.typesName ? "" : root.person(item.index, 2) || root.person(item.index, 1)
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                }
                // The way back to the list.
                Image {
                    visible: item.isChosen && root.people > 1 && strip.focused === 1
                    x: name.x - width - 2
                    y: name.y - 1
                    source: root.picture(exitPress.pressed ? "exitPressed" : "exit")
                    Text {
                        visible: parent.status !== Image.Ready
                        anchors.right: parent.right
                        text: "‹"
                        color: "#ffffff"
                        font.pixelSize: 16
                    }
                    MouseArea {
                        id: exitPress
                        anchors.centerIn: parent
                        width: 24
                        height: 24
                        onClicked: root.goBack()
                    }
                }
                MouseArea {
                    id: press
                    x: 43
                    width: 92
                    height: 92
                    enabled: !root.asking
                    onClicked: root.choose(item.index)
                }
            }
        }
    }

    // More people than fit: an arrow and a shadow at each end.
    Repeater {
        model: strip.overflows && !root.asking ? [-1, 1] : []
        Item {
            id: end
            required property int modelData
            readonly property string side: modelData < 0 ? "Left" : "Right"
            readonly property bool more: modelData < 0 ? strip.first > 0 : strip.first < strip.items - strip.most
            visible: more
            x: modelData < 0 ? strip.x : strip.x + strip.width
            y: strip.y
            Image {
                x: end.modelData < 0 ? 0 : -width
                y: 14
                source: root.picture("magicPocketShadow" + end.side)
            }
            Image {
                x: end.modelData < 0 ? -width - 8 : 8
                y: 74 - height / 2
                width: 24
                height: 25
                source: root.picture("shift" + end.side + (endPress.pressed ? "Pressed" : ""))
                Text {
                    visible: parent.status !== Image.Ready
                    anchors.centerIn: parent
                    text: end.modelData < 0 ? "‹" : "›"
                    color: "#ffffff"
                    font.pixelSize: 24
                }
                MouseArea {
                    id: endPress
                    anchors.fill: parent
                    onClicked: strip.shift(end.modelData)
                }
            }
        }
    }

    // --- Name and password ---

    component Field: Item {
        id: field
        property alias input: entry
        property string placeholder: ""
        property real taken: 0
        // Dimmed and without its ring while the password is checked.
        property bool waits: false
        onWaitsChanged: entry.cursorVisible = focused
        readonly property bool focused: entry.activeFocus && !waits
        width: 162
        height: 27

        // The focus ring, weaker outwards.
        Repeater {
            model: field.focused ? ["#d9599bd7", "#8c599bd7", "#3d599bd7"] : []
            Rectangle {
                required property int index
                required property string modelData
                anchors.fill: parent
                anchors.margins: -1 - index
                color: "transparent"
                radius: 2 + index
                border.color: modelData
                border.width: 1
            }
        }
        Rectangle {
            anchors.fill: parent
            radius: 2
            gradient: Gradient {
                GradientStop { position: 0.07; color: "#f1f1f1" }
                GradientStop { position: 0.44; color: "#ffffff" }
            }
        }
        Rectangle {
            anchors.fill: parent
            radius: 2
            color: "transparent"
            border.color: field.focused ? "#78599bd7" : "#60000000"
            border.width: field.focused ? 2 : 1
        }
        Text {
            visible: entry.text === ""
            anchors.left: entry.left
            anchors.verticalCenter: entry.verticalCenter
            text: field.placeholder
            color: "#808080"
            font: entry.font
            renderType: Text.NativeRendering
        }
        TextInput {
            id: entry
            x: 4
            width: field.width - 8 - field.taken
            height: 18
            anchors.verticalCenter: parent.verticalCenter
            verticalAlignment: TextInput.AlignVCenter
            clip: true
            readOnly: field.waits
            color: field.waits ? "#808080" : "#000000"
            selectionColor: "#b5d5ff"
            selectedTextColor: "#000000"
            font.family: root.fontFamily
            font.pixelSize: 12
            font.hintingPreference: Font.PreferNoHinting
            renderType: TextInput.NativeRendering
        }
    }

    Item {
        id: panel
        property real away: 0
        x: Math.round((root.width - 162) / 2) + away
        // Lower by a line for a name in two.
        y: Math.round(root.height / 2) + 104
            + (!root.typesName && (itemsRow.itemAt(strip.centred)?.nameLines ?? 1) > 1 ? 17 : 0)
        width: 162
        height: 27
        opacity: strip.focused
        visible: root.asking

        // AppKit's shake for a wrong password: 14 to each side three times in
        // 0.4 s, less in the second half.
        SequentialAnimation {
            id: shake
            NumberAnimation {
                id: shakeRun
                target: panel
                property: "shaken"
                from: 0
                to: 1
                duration: 400
            }
            ScriptAction {
                script: {
                    panel.shaken = 0
                    password.text = ""
                    password.forceActiveFocus()
                }
            }
        }
        property real shaken: 0
        onShakenChanged: away = shaken >= 1 ? 0
            : 14 * Math.sin(6 * Math.PI * shaken) * (shaken < 0.5 ? 1 : Math.exp(-0.8 * shaken))

        Field {
            id: nameField
            y: -38
            visible: root.typesName
            placeholder: "Name"
            waits: root.checking
            input.onAccepted: password.forceActiveFocus()
            input.KeyNavigation.tab: password
        }
        Field {
            id: passwordField
            placeholder: "Password"
            taken: 20
            input.echoMode: TextInput.Password
            input.passwordCharacter: "•"
            input.passwordMaskDelay: 0
            waits: root.checking
            input.onAccepted: root.logIn()
            Keys.onEscapePressed: root.goBack()

            Image {
                visible: password.text !== "" && !root.checking
                opacity: goPress.pressed ? 1 : 0.5
                x: parent.width - width - 7
                y: 6
                width: 16
                height: 17
                source: root.picture(goPress.pressed ? "goPressed_s4" : "go_s4")
                Text {
                    visible: parent.status !== Image.Ready
                    anchors.centerIn: parent
                    text: "→"
                    color: "#606060"
                }
                MouseArea {
                    id: goPress
                    anchors.fill: parent
                    onClicked: root.logIn()
                }
            }
            Image {
                visible: root.checking
                width: 16
                height: 16
                x: parent.width - width - 7
                y: 6
                source: root.picture("spinner")
                mipmap: true
                Timer {
                    running: root.checking
                    interval: 1000 / 24
                    repeat: true
                    onTriggered: parent.rotation = (parent.rotation + 30) % 360
                }
            }
        }
    }

    // --- Sleep, Restart, Shut Down ---

    Repeater {
        model: [
            { name: "sleep", title: "Sleep", enabled: sddm.canSuspend, act: () => sddm.suspend() },
            { name: "restart", title: "Restart", enabled: sddm.canReboot, act: () => sddm.reboot() },
            { name: "shutDown", title: "Shut Down", enabled: sddm.canPowerOff, act: () => sddm.powerOff() }
        ]
        Item {
            id: button
            required property var modelData
            required property int index
            readonly property bool held: buttonPress.pressed && buttonPress.containsMouse
            readonly property bool usable: modelData.enabled && !root.checking
            // 34 wide and 64 apart, the row's middle in the screen's.
            x: Math.round(root.width / 2 + (index - 1) * 98 - 17)
            y: root.height - 37 - 60
            width: 34
            height: 60

            Image {
                id: buttonPicture
                x: 1
                source: root.picture(button.modelData.name + (button.held ? "Pressed_s1" : "_s1"))
                opacity: button.usable ? 1 : 0.75
            }
            Rectangle {
                visible: buttonPicture.status !== Image.Ready
                width: 34
                height: 34
                radius: 17
                color: "transparent"
                border.color: "#8cffffff"
                border.width: 3
            }
            Text {
                id: buttonTitle
                anchors.horizontalCenter: parent.horizontalCenter
                y: 56 - baselineOffset
                text: button.modelData.title
                color: button.held ? "#f0f0f0" : "#ffffff"
                opacity: button.held ? 1 : button.usable ? 0.55 : 0.35
                font.family: root.fontFamily
                font.pixelSize: 13
                font.hintingPreference: Font.PreferNoHinting
                renderType: Text.NativeRendering
                style: button.held ? Text.Normal : Text.Raised
                styleColor: "#66000000"
            }
            MouseArea {
                id: buttonPress
                x: Math.min(0, buttonTitle.x)
                width: Math.max(34, buttonTitle.width)
                height: parent.height
                enabled: button.usable
                onClicked: button.modelData.act()
            }
        }
    }

    // --- Top right: the clock, and SDDM's session, which 10.9 has nothing like ---

    component Status: Text {
        color: "#ffffff"
        opacity: 0.55
        font.family: root.fontFamily
        font.pixelSize: 14
        font.hintingPreference: Font.PreferNoHinting
        renderType: Text.NativeRendering
        style: Text.Raised
        styleColor: "#66000000"
    }
    Row {
        anchors.right: parent.right
        anchors.rightMargin: 21
        y: 20 - clock.baselineOffset
        spacing: 8
        Status {
            visible: sessionModel.count > 1
            text: root.sessionName(root.sessionIndex)
            MouseArea {
                anchors.fill: parent
                onClicked: root.sessionIndex = (root.sessionIndex + 1) % sessionModel.count
            }
        }
        Status {
            id: clock
            text: Qt.formatDateTime(new Date(), root.clockFormat)
            Timer {
                interval: 1000
                running: true
                repeat: true
                onTriggered: clock.text = Qt.formatDateTime(new Date(), root.clockFormat)
            }
        }
    }
}
