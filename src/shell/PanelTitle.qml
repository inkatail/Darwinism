// A panel title that opens a menu when pressed: a menu name, an
// application's name, a logo or a status icon. The panel owns the single
// menu window and knows which title is open; while one is, hovering
// another title switches to its menu.

import QtQuick
import QtQuick.Effects
import "ThemeValues.js" as ThemeValues

Item {
    id: title

    required property var panel
    // Its y tells where the panel's top edge is from here.
    required property var itemRow

    // Text and/or a theme picture, with another picture while lit.
    property string text: ""
    property bool bold: false
    property string picture: ""
    property string openPicture: ""
    // A full address used instead of `picture` (icon theme, tray icon), and one
    // for while it is lit; with the latter neither is tinted.
    property string litPictureSource: ""
    property string pictureSource: ""
    property real pictureHeight: 0
    // Use only the picture's shape, painted in the text colour.
    property bool pictureTinted: false
    // Gap between text and picture; the text comes first unless `pictureFirst`.
    property real textGap: 0
    property bool pictureFirst: false
    readonly property real textLeft: pictureFirst && showsText && showsPicture ? pictureWidth + textGap : 0

    // The menu's items, in the form MenuBox.qml describes.
    property var menuItems: []
    // Entries that are not in the menu, but whose shortcuts light the title.
    property var hiddenItems: []
    // True when a top-level DBusMenu item advertises children-display: "submenu"
    // before its children are populated via AboutToShow.
    property bool hasLazyMenu: false
    // Or a panel of its own, shown where the menu would be, in the menu's
    // box: an item that sets its implicitWidth and implicitHeight. It opens,
    // closes and is switched to by hovering like a menu (docs/extensions.md).
    property Component popover: null
    readonly property bool opensMenu: menuItems.length > 0 || hasLazyMenu || popover !== null
    // One of the program's own menus, which the search in its Help menu covers.
    property bool ofProgram: false
    signal opening()
    signal chosen(int id)
    // Value from 0 to 1.
    signal slid(int id, real value)
    signal slideEnded(int id)
    // The item's name in the config, if Command may drag it to another place;
    // and how far it has been dragged.
    property string moveName: ""
    property real dragged: 0
    // Far enough from the bar that letting go takes it away.
    property bool draggedOff: false
    opacity: draggedOff ? 0 : 1
    transform: Translate { x: title.dragged }
    z: dragged !== 0 ? 1 : 0
    // The keys held at the last press.
    property int pressModifiers: Qt.NoModifier
    // Pressed without a menu to open.
    signal activated()
    // Let go over it.
    signal released()
    // Up is positive.
    signal scrolled(real notches)

    readonly property bool open: panel.openTitle === title
    readonly property bool hovered: titleMouse.containsMouse
    // The button is down on it, and would still count if let go here.
    readonly property bool pressed: titleMouse.pressed && titleMouse.containsMouse && !titleMouse.moving
    // Set by a title that opened something other than a menu.
    property bool held: false
    // Its menu, open or still fading out, or something else it opened.
    readonly property bool lit: (panel.shownTitle === title && panel.menuShowing) || held
        || (panel.flashedTitle ?? null) === title

    // Each box reaches half a spacing beyond the title, so neighbours touch.
    property real boxOverhang: itemRow.spacing / 2
    // How far the highlight alone reaches beyond it: left, right.
    property var litOverhang: [boxOverhang, boxOverhang]

    // Something drawn in place of a picture, as a component.
    property Component drawing: null
    // Characters of the text that keep their room but are not drawn.
    property string hiddenPart: ""
    readonly property string drawnText: {
        if (hiddenPart === "") {
            return text
        }
        const plain = text.replace(/&/g, "&amp;").replace(/</g, "&lt;")
        return plain.split(hiddenPart).join("<font color=\"#00000000\">" + hiddenPart + "</font>")
    }

    readonly property bool showsPicture: picture !== "" || pictureSource !== ""
    readonly property bool showsText: text !== ""
    // Whole pixels, so that every title after it stays on the pixel grid.
    // By the glyphs' advance: Text's own width also counts what the last one
    // sticks out past it.
    readonly property real textWidth: showsText ? Math.ceil(labelMetrics.advanceWidth) : 0
    TextMetrics {
        id: labelMetrics
        font: label.font
        text: title.text
    }
    readonly property real pictureWidth: drawing !== null ? (drawn.item?.width ?? 0) : (showsPicture ? image.width : 0)
    width: textWidth + (showsText && showsPicture ? textGap : 0) + pictureWidth
    height: itemRow.height

    // Colours other than the panel's text colour while it is not lit.
    property var textInk: undefined
    property var pictureInk: undefined
    // How strong the light under a tinted picture is, half a point and a whole
    // point down; undefined for none.
    property var pictureEmboss: undefined
    readonly property var litInk: panel.looks.title_highlight_text_color ?? panel.looks.text_color
    readonly property color inkColor: ThemeValues.color(lit ? litInk : (textInk ?? panel.looks.text_color))
    readonly property color pictureInkColor: ThemeValues.color(lit ? litInk : (pictureInk ?? panel.looks.text_color))

    Fill {
        visible: title.lit && title.panel.looks.title_highlight !== undefined
        fill: title.panel.looks.title_highlight ?? ({})
        themeDirectory: title.panel.themeDirectory
        x: -title.litOverhang[0]
        width: title.width + title.litOverhang[0] + title.litOverhang[1]
        y: -title.itemRow.y
        height: title.panel.height
    }

    Text {
        id: labelEmboss
        visible: title.showsText && title.panel.looks.title_emboss_color !== undefined
        x: title.textLeft
        anchors.verticalCenter: parent.verticalCenter
        anchors.verticalCenterOffset: 1 + label.anchors.verticalCenterOffset
        text: title.drawnText
        textFormat: title.hiddenPart !== "" ? Text.StyledText : Text.PlainText
        color: ThemeValues.color(title.panel.looks.title_emboss_color ?? "#00000000")
        font.family: title.panel.font.family
        font.pixelSize: title.panel.font.size
        font.bold: title.bold
        renderType: Text.NativeRendering
        font.hintingPreference: Font.PreferNoHinting
    }

    Text {
        id: label
        visible: title.showsText
        x: title.textLeft
        anchors.verticalCenter: parent.verticalCenter
        anchors.verticalCenterOffset: title.panel.looks.title_offset ?? 0
        text: title.drawnText
        textFormat: title.hiddenPart !== "" ? Text.StyledText : Text.PlainText
        color: title.inkColor
        font.family: title.panel.font.family
        font.pixelSize: title.panel.font.size
        font.bold: title.bold
        // 10.9.5 draws the menu bar title with the native rasteriser and no
        // hinting — Lucida Grande's outlines are made for Mac's unhinted
        // rendering. Qt's default distance-field rendering bloats and
        // distorts bold glyphs at these sizes, and FreeType's auto-hinter
        // reshapes them.
        renderType: Text.NativeRendering
        font.hintingPreference: Font.PreferNoHinting
    }

    Loader {
        id: drawn
        active: title.drawing !== null
        sourceComponent: title.drawing
        anchors.verticalCenter: parent.verticalCenter
    }

    Image {
        id: image
        visible: title.showsPicture
        x: title.pictureFirst ? 0 : title.width - width
        anchors.verticalCenter: parent.verticalCenter
        source: {
            if (title.pictureSource !== "") {
                return title.lit && title.litPictureSource !== "" ? title.litPictureSource : title.pictureSource
            }
            if (title.picture === "") {
                return ""
            }
            const name = (title.lit && title.openPicture !== "") ? title.openPicture : title.picture
            return "file://" + title.panel.themeDirectory + "/" + name
        }
        // A picture from elsewhere is sized as a square, so an icon theme can pick
        // the right drawing; the theme's own pictures keep their size.
        readonly property bool sized: title.pictureSource !== "" && title.pictureHeight > 0
        readonly property real dpr: title.panel?.screen?.devicePixelRatio ?? 1
        height: sized ? title.pictureHeight : implicitHeight
        width: sized ? title.pictureHeight : implicitWidth
        sourceSize: sized ? Qt.size(title.pictureHeight, title.pictureHeight) : undefined
        smooth: true
        mipmap: true

        // Whitened, then colourised, so soft edges keep their alpha. (A mask would
        // make every pixel fully in or out and leave jagged edges.)
        layer.enabled: title.pictureTinted && title.litPictureSource === ""
        layer.textureSize: Qt.size(Math.max(1, Math.ceil(width * dpr)), Math.max(1, Math.ceil(height * dpr)))
        layer.effect: title.pictureEmboss !== undefined && !title.lit && !engravingFails ? engraved : tinted
        property bool engravingFails: false
        Component {
            id: tinted
            MultiEffect {
                brightness: 1.0
                colorization: 1.0
                colorizationColor: title.pictureInkColor
            }
        }
        Component {
            id: engraved
            ShaderEffect {
                readonly property color ink: title.pictureInkColor
                readonly property vector2d emboss: Qt.vector2d(title.pictureEmboss?.[0] ?? 0, title.pictureEmboss?.[1] ?? 0)
                readonly property real point: 1 / Math.max(1, height)
                fragmentShader: "shaders/panel-ink.frag.qsb"
                // Built without Qt's shader compiler.
                onStatusChanged: {
                    if (status === ShaderEffect.Error) {
                        Qt.callLater(() => image.engravingFails = true)
                    }
                }
            }
        }
    }

    MouseArea {
        id: titleMouse
        x: -title.boxOverhang
        width: title.width + 2 * title.boxOverhang
        y: -title.itemRow.y
        height: title.panel.height
        hoverEnabled: true

        onPressed: mouse => {
            title.pressModifiers = mouse.modifiers
            pressedAt = mapToItem(title.itemRow, mouse.x, 0).x
            moving = false
            const act = () => {
                if (title.moveName !== "" && (title.pressModifiers & Qt.MetaModifier) !== 0) {
                    moving = pressed
                } else if (title.opensMenu) {
                    title.panel.toggleMenu(title)
                } else {
                    title.activated()
                }
            }
            if (title.panel.pressWith !== undefined) {
                title.panel.pressWith(title, act)
            } else {
                act()
            }
        }
        onEntered: {
            if (title.panel.openTitle !== null && !title.open && title.opensMenu) {
                title.pressModifiers = Qt.NoModifier
                title.panel.openMenu(title)
            }
        }
        // The pointer stays here while pressed, even over the menu.
        onPositionChanged: mouse => {
            if (moving) {
                title.dragged = mapToItem(title.itemRow, mouse.x, 0).x - pressedAt
                title.draggedOff = Math.abs(mouse.y - height / 2) > 1.5 * height
            } else if (pressed) {
                title.panel.dragTo?.(mapToItem(null, mouse.x, mouse.y))
            }
        }
        onReleased: mouse => {
            if (moving) {
                moving = false
                if (title.draggedOff) {
                    title.panel.removeItem?.(title)
                } else {
                    title.panel.dropItem?.(title)
                }
                title.draggedOff = false
            } else {
                title.panel.releaseAt?.(mapToItem(null, mouse.x, mouse.y))
                if (containsMouse) {
                    title.released()
                }
            }
        }
        onCanceled: {
            moving = false
            title.dragged = 0
            title.draggedOff = false
        }
        property bool moving: false
        property real pressedAt: 0
        // One notch of an ordinary wheel is 120 of Qt's units.
        onWheel: wheel => title.scrolled(wheel.angleDelta.y / 120)
    }

    // The panel's list of titles, for moving between menus by key.
    Component.onCompleted: panel.registerTitle?.(title)
    Component.onDestruction: panel.forgetTitle?.(title)
}
