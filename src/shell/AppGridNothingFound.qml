// What the application grid says in the middle of a page's place when a
// search finds nothing. Theme: [fonts].app_grid_nothing_found and
// [app_grid.nothing_found].

import QtQuick
import QtQuick.Effects
import "ThemeValues.js" as ThemeValues

Text {
    id: words

    // [app_grid] of the theme, and its fonts.
    required property var looks
    required property var fonts

    readonly property var own: looks.nothing_found ?? ({})
    readonly property var face: fonts?.app_grid_nothing_found ?? fonts?.app_grid_label ?? ({})

    color: ThemeValues.color(own.color ?? looks.label_color ?? "#ffffff")
    font.family: face.family ?? ""
    font.pixelSize: face.size ?? 13
    font.bold: face.bold ?? false
    font.hintingPreference: Font.PreferNoHinting
    renderType: Text.NativeRendering

    layer.enabled: visible && own.shadow !== undefined
    layer.effect: MultiEffect {
        shadowEnabled: true
        shadowColor: ThemeValues.color(words.own.shadow?.color ?? "#000000")
        shadowVerticalOffset: words.own.shadow?.drop ?? 0
        blurMax: 16
        shadowBlur: Math.min(1, 2 * (words.own.shadow?.blur ?? 0) / blurMax)
    }
}
