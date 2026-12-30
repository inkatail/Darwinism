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

    // With Option held, a press turns Do Not Disturb on or off instead.
    onActivated: {
        if ((pressModifiers & Qt.AltModifier) && banners !== null) {
            banners.doNotDisturb = !banners.doNotDisturb
        } else {
            panel.shell.run("notification_list")
        }
    }
}
