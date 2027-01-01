// Status item: opens and closes the list of past notifications.

import QtQuick
import ".."

StatusItem {
    id: item

    readonly property var banners: panel.shell?.notificationBanners ?? null
    readonly property bool quiet: banners?.doNotDisturb ?? false
    // Greyed while Do Not Disturb is on, if the theme has a picture for it.
    readonly property string quietIcon: "preferences-system-notifications-quiet"
    iconName: quiet && (statusLooks.icons ?? ({}))[quietIcon] !== undefined
        ? quietIcon : "preferences-system-notifications"
    // The greyed picture's grey is its own.
    pictureTinted: iconName !== quietIcon || lit

    // Lit only while the button is down, not for as long as the list is open.
    held: pressed && !withOption

    // Opened by a press held longer than this, the list goes as it is let go.
    readonly property int longPress: 500
    property bool openedByPress: false
    property real pressedSince: 0

    // With Option held, a press turns Do Not Disturb on or off instead.
    onActivated: {
        openedByPress = false
        if (withOption && banners !== null) {
            banners.switchQuiet(!banners.doNotDisturb)
        } else {
            openedByPress = !panel.shell.notificationListOpen
            pressedSince = Date.now()
            panel.shell.run("notification_list")
        }
    }
    onReleased: {
        if (openedByPress && Date.now() - pressedSince > longPress) {
            panel.shell.run("notification_list")
        }
        openedByPress = false
    }
}
