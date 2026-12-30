// The panel as glass over the desktop's picture (panel.glass, docs/themes/panel.md),
// and the logo as a part of it. OS X 10.9's window server draws its menu bar this
// way (docs/re/RE_SPEC_MenuBar_Glass.md): only the desktop's
// picture shows through, never a window.

import QtQuick

Item {
    id: glass

    required property var panel
    // The desktop's own fill, and the screen's size.
    property var desktopFill: ({})
    property size screenSize: Qt.size(width, height)
    property bool active: true
    readonly property var looks: panel.looks.glass ?? ({})
    // Without Qt's shader compiler at build time there is nothing to draw with.
    readonly property bool works: bar.status !== ShaderEffect.Error

    // The desktop behind the panel, one pixel for two points: that leaves it as
    // soft as the original's.
    Item {
        id: strip
        readonly property real share: 2
        width: Math.max(1, Math.ceil(glass.width / share))
        height: Math.max(1, Math.ceil(glass.height / share))
        visible: false
        clip: true
        layer.enabled: true
        layer.smooth: true
        layer.textureSize: Qt.size(width, height)
        Rectangle {
            anchors.fill: parent
            color: "black"
        }
        Fill {
            width: glass.screenSize.width / strip.share
            height: glass.screenSize.height / strip.share
            fill: glass.desktopFill
            themeDirectory: glass.panel.themeDirectory
        }
    }

    component Glass: ShaderEffect {
        property var desktop: strip
        property vector4d looked: Qt.vector4d(0, 0, 1, 1)
        readonly property var looks: glass.looks
        readonly property var logoLooks: glass.active ? looks.logo ?? ({}) : Object.assign({}, looks.logo, looks.logo?.inactive)
        function pair(values, fallback) {
            return Qt.vector2d(values?.[0] ?? fallback, values?.[1] ?? fallback)
        }
        readonly property vector2d white: pair(looks.white, 0.5)
        readonly property vector2d ramp: pair(looks.ramp, 0)
        readonly property vector2d ink: pair(logoLooks.ink, 0)
        readonly property vector2d inkRamp: pair(logoLooks.ramp, 0)
        readonly property vector2d shine: pair(logoLooks.shine, 0)
        readonly property real rampPower: looks.ramp_power ?? 1
        readonly property real topLine: looks.top_line ?? 0
        readonly property real bottomLine: (glass.active ? undefined : looks.inactive?.bottom_line) ?? looks.bottom_line ?? 1
        readonly property real grey: glass.active ? 0 : (looks.inactive?.grey ?? 0)
        readonly property real bezel: logoLooks.bezel ?? 0
        readonly property real rows: Math.max(1, Math.round(height * Screen.devicePixelRatio))
        // The logo program's active (1) or inactive (0) branch.
        readonly property real logoActive: glass.active ? 1.0 : 0.0
        vertexShader: "shaders/panel-glass.vert.qsb"
        supportsAtlasTextures: false
    }

    Glass {
        id: bar
        anchors.fill: parent
        fragmentShader: "shaders/panel-glass.frag.qsb"
    }

    // Drawn by the logo's title in place of its picture.
    readonly property Component logo: looks.logo?.mask === undefined || !works ? null : logoDrawing
    Component {
        id: logoDrawing
        Item {
            // The room it takes, as its picture would.
            width: glass.looks.logo.width ?? picture.implicitWidth / 2
            height: picture.implicitHeight
            Glass {
                // The part of the panel whose colour the ink takes, from the
                // logo's left edge.
                readonly property var around: looks.logo.around ?? [0, width]
                readonly property real start: glass.panel.looks.edge_padding ?? 0
                looked: Qt.vector4d((start + around[0]) / glass.width, 0, (start + around[1]) / glass.width, 1)
                width: picture.implicitWidth / 2
                height: picture.implicitHeight
                property var mask: Image {
                    id: picture
                    source: "file://" + glass.panel.themeDirectory + "/" + glass.looks.logo.mask
                }
                fragmentShader: "shaders/panel-logo.frag.qsb"
            }
        }
    }
}
