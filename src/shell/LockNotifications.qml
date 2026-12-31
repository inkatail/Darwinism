// The notifications that came while the screen is locked, one banner for each
// program (docs/re/RE_SPEC_NotificationCenter.md). They cannot be answered
// there; unlocked, they are in the notification list.

import QtQuick
import "NotificationPrograms.js" as NotificationPrograms
import "ThemeValues.js" as ThemeValues

Column {
    id: lockNotifications

    required property var banners

    readonly property var looks: banners.looks
    readonly property var margin: looks.background_margins ?? [0, 0, 0, 0]

    anchors.right: parent.right
    anchors.rightMargin: looks.edge_gap ?? 8
    y: (banners.theme.panel?.height ?? 0) + (looks.top_gap ?? 8)
    width: looks.width ?? 320
    spacing: looks.gap ?? 8

    IconSource {
        id: themeIcons
    }

    component BannerText: Text {
        property string role: "banner_text"
        x: lockNotifications.looks.text_left ?? 48
        width: parent.width - x - (lockNotifications.looks.text_right ?? 12)
        elide: Text.ElideRight
        textFormat: Text.PlainText
        font.family: lockNotifications.banners.theme.fonts[role].family
        font.pixelSize: lockNotifications.banners.theme.fonts[role].size
        font.bold: lockNotifications.banners.theme.fonts[role].bold ?? false
        font.hintingPreference: Font.PreferNoHinting
        renderType: Text.NativeRendering
    }

    Repeater {
        model: NotificationPrograms.lockBanners(lockNotifications.banners.sinceLocked,
                                                lockNotifications.banners.programOf,
                                                lockNotifications.banners.wishesOf)

        Item {
            id: banner
            required property var modelData
            readonly property var notification: modelData.notification
            readonly property int textLines: body.text === "" ? 0 : Math.min(body.lineCount, 2)

            width: lockNotifications.width
            height: (lockNotifications.looks.heights ?? [44, 60, 76])[textLines]

            Fill {
                x: -lockNotifications.margin[3]
                y: -lockNotifications.margin[0]
                width: parent.width + lockNotifications.margin[1] + lockNotifications.margin[3]
                height: parent.height + lockNotifications.margin[0] + lockNotifications.margin[2]
                themeDirectory: lockNotifications.banners.themeDirectory
                fill: (lockNotifications.looks.backgrounds ?? [])[banner.textLines] ?? ({ color: "#f4f4f4" })
            }

            Image {
                readonly property var inset: lockNotifications.looks.icon_inset ?? [8, 6]
                // A sender's picture is as private as its words.
                readonly property string sent: banner.modelData.hidden
                    ? "" : lockNotifications.banners.pictureOf(banner.notification)
                readonly property string named: lockNotifications.banners.iconOf(banner.notification)
                x: inset[0]
                y: inset[1]
                width: lockNotifications.looks.icon_size ?? 32
                height: width
                sourceSize: Qt.size(width, height)
                source: sent !== "" ? sent : (named !== "" ? themeIcons.find(named) : "")
            }

            BannerText {
                role: "banner_title"
                y: (lockNotifications.looks.title_baseline_row ?? 20) - baselineOffset
                text: banner.modelData.hidden ? banner.notification.appName : banner.notification.summary
                color: ThemeValues.color(lockNotifications.looks.title_color ?? "#000000")
            }

            BannerText {
                id: body
                y: (lockNotifications.looks.text_baseline_row ?? 36) - baselineOffset
                wrapMode: Text.WordWrap
                maximumLineCount: 2
                lineHeightMode: Text.FixedHeight
                lineHeight: lockNotifications.looks.text_line_height ?? 14
                color: ThemeValues.color(lockNotifications.looks.text_color ?? "#000000")
                text: {
                    const words = lockNotifications.banners.wishes
                    if (!banner.modelData.hidden) {
                        return banner.notification.body
                    }
                    return banner.modelData.count === 1 ? words.lock_one ?? "1 new notification"
                        : (words.lock_many ?? "%1 new notifications").replace("%1", banner.modelData.count)
                }
            }
        }
    }
}
