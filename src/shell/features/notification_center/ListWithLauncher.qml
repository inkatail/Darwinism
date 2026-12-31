// The Notification Center's "launcher": List.qml with a switch for banners and
// a button that opens a program of the user's choice above the notifications,
// as OS X 10.8 had its Twitter and Facebook buttons there.

import QtQuick

List {
    id: center

    ownLooks: launcher.listLooks
    above: Component {
        NotificationTop {
            width: center.width
            list: center
            extension: launcher.asExtension
            background: launcher
            open: center.open
        }
    }

    Launcher {
        id: launcher
        settings: center.settings
        userChoices: center.choices
        screen: center.screen
    }
}
