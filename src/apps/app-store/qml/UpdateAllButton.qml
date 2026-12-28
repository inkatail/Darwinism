// UPDATE ALL, at the top of the Updates page: puts every listed app in the queue.

import QtQuick
import "../../../shell" as Shell

Item {
    id: button

    required property var looks
    required property var apps

    implicitWidth: label.implicitWidth + 2 * looks.value("button_padding")
    implicitHeight: looks.value("small_button_height")

    Shell.Fill {
        anchors.fill: parent
        themeDirectory: button.looks.themeDirectory
        fill: {
            const kind = button.looks.value("button_update") !== undefined ? "button_update" : "button"
            return button.looks.value(kind + (area.pressed && area.containsMouse ? "_pressed" : ""))
        }
    }

    StoreText {
        id: label
        anchors.centerIn: parent
        looks: button.looks
        kind: "button"
        color: button.looks.color("button_text_color")
        text: button.looks.word("update_all")
    }

    MouseArea {
        id: area
        anchors.fill: parent
        onClicked: {
            const names = button.apps.map(app => app.name)
            store.updateAll(names)
        }
    }
}
