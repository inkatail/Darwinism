import QtQuick

// SPInfoSeparator from System Information.app (10.9). Its bounds are often
// several pixels tall, but drawRect: paints only a one-pixel line at the top
// (or at the left for a vertical separator). The outer thirds fade from
// transparent to calibrated white 0.6 at alpha 0.5; the middle is solid. That
// grey is 0.667 on the screen (gamma 1.8 to sRGB).
Item {
    id: separator

    readonly property bool vertical: height > width
    readonly property real third: (vertical ? height : width) / 3
    readonly property color solid: Qt.rgba(0.667, 0.667, 0.667, 0.5)
    readonly property color clear: Qt.rgba(0.667, 0.667, 0.667, 0.0)

    Rectangle {
        objectName: "leading"
        x: 0
        y: 0
        width: separator.vertical ? 1 : separator.third
        height: separator.vertical ? separator.third : 1
        gradient: Gradient {
            orientation: separator.vertical ? Gradient.Vertical : Gradient.Horizontal
            GradientStop { position: 0; color: separator.clear }
            GradientStop { position: 1; color: separator.solid }
        }
    }

    Rectangle {
        objectName: "middle"
        x: separator.vertical ? 0 : separator.third
        y: separator.vertical ? separator.third : 0
        width: separator.vertical ? 1 : Math.max(0, separator.width - 2 * separator.third)
        height: separator.vertical ? Math.max(0, separator.height - 2 * separator.third) : 1
        color: separator.solid
    }

    Rectangle {
        objectName: "trailing"
        x: separator.vertical ? 0 : separator.width - separator.third
        y: separator.vertical ? separator.height - separator.third : 0
        width: separator.vertical ? 1 : separator.third
        height: separator.vertical ? separator.third : 1
        gradient: Gradient {
            orientation: separator.vertical ? Gradient.Vertical : Gradient.Horizontal
            GradientStop { position: 0; color: separator.solid }
            GradientStop { position: 1; color: separator.clear }
        }
    }
}
