// A look at a search result beside the box: a picture, the beginning of a
// text, or the file's icon with its name, size and date.
// Looks: [search.preview], docs/themes/overlays.md.

import QtQuick
import QtQuick.Shapes
import Quickshell
import Quickshell.Io
import "ThemeValues.js" as ThemeValues

Item {
    id: preview

    required property var looks
    required property var theme
    // The file shown, "" for none, with its large icon.
    property string path: ""
    property string icon: ""
    // The height, from this item's top, that the pointer points from.
    property real pointAt: height / 2

    readonly property bool isPicture: /\.(png|jpe?g|gif|webp|bmp|svg|tiff?|avif|heic)$/i.test(path)
    readonly property var textName: /\.(txt|md|csv|log|json|xml|html?|css|js|py|c|cpp|h|hpp|sh|toml|ini|tex|rst|qml)$/i
    readonly property bool isText: textName.test(path)
    readonly property string address: "file://" + path.split("/").map(encodeURIComponent).join("/")
    property string beginning: ""
    property real bytes: -1
    property date changed

    readonly property real most: looks.size ?? 320
    readonly property real padding: looks.padding ?? 8
    readonly property real arrow: looks.pointer_height ?? 12
    readonly property color paper: ThemeValues.color(looks.background ?? "#ffffff")

    onPathChanged: {
        beginning = ""
        bytes = -1
        about.running = false
        head.running = false
        if (path !== "") {
            // Asked of the path: what is bound to it may still be about the file before.
            about.command = ["stat", "-L", "-c", "%s %Y", "--", path]
            about.running = true
            if (textName.test(path)) {
                head.command = ["head", "-c", "6000", "--", path]
                head.running = true
            }
        }
    }
    Process {
        id: about
        stdout: StdioCollector {
            onStreamFinished: {
                const parts = text.trim().split(" ")
                if (parts.length === 2) {
                    preview.bytes = Number(parts[0])
                    preview.changed = new Date(Number(parts[1]) * 1000)
                }
            }
        }
    }
    Process {
        id: head
        stdout: StdioCollector {
            onStreamFinished: preview.beginning = text
        }
    }

    // The picture itself, or the thumbnail another program has made of it.
    Image {
        id: whole
        asynchronous: true
        visible: false
        source: preview.path === "" ? ""
            : preview.isPicture ? preview.address
            : preview.isText ? ""
            : "file://" + Quickshell.env("HOME") + "/.cache/thumbnails/large/" + Qt.md5(preview.address) + ".png"
        sourceSize: preview.isPicture ? Qt.size(preview.most * 2, preview.most * 2) : undefined
        fillMode: Image.PreserveAspectFit
    }
    readonly property bool hasPicture: whole.status === Image.Ready
    readonly property real scaleDown: hasPicture
        ? Math.min(1, most / Math.max(whole.implicitWidth, whole.implicitHeight)) : 1
    readonly property size inner: hasPicture
        ? Qt.size(Math.round(whole.implicitWidth * scaleDown), Math.round(whole.implicitHeight * scaleDown))
        : isText ? Qt.size(Math.round(most * 0.8), most)
        : Qt.size(most, 144)

    width: inner.width + 2 * padding + arrow
    height: inner.height + 2 * padding

    Rectangle {
        id: sheet
        width: parent.width - preview.arrow
        height: parent.height
        radius: preview.looks.corner_radius ?? 5
        color: preview.paper
        border.width: preview.looks.border_color !== undefined ? 1 : 0
        border.color: ThemeValues.color(preview.looks.border_color ?? "#00000000")
    }
    Shape {
        x: sheet.width - 1
        y: Math.max(sheet.radius, Math.min(parent.height - sheet.radius - 2 * preview.arrow,
                                           preview.pointAt - preview.arrow))
        width: preview.arrow
        height: 2 * preview.arrow
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeWidth: -1
            fillColor: preview.paper
            startX: 0
            startY: 0
            PathLine { x: preview.arrow; y: preview.arrow }
            PathLine { x: 0; y: 2 * preview.arrow }
        }
    }

    Item {
        x: preview.padding
        y: preview.padding
        width: preview.inner.width
        height: preview.inner.height
        clip: true

        Image {
            anchors.fill: parent
            visible: preview.hasPicture
            source: preview.hasPicture ? whole.source : ""
            sourceSize: whole.sourceSize
            fillMode: Image.PreserveAspectFit
        }
        Text {
            anchors.fill: parent
            visible: preview.isText
            text: preview.beginning
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            font.family: "monospace"
            font.pixelSize: 9
            color: ThemeValues.color(preview.looks.text_color ?? "#000000")
            renderType: Text.NativeRendering
        }
        Row {
            visible: !preview.hasPicture && !preview.isText
            anchors.fill: parent
            spacing: 16
            Image {
                width: 128
                height: 128
                anchors.verticalCenter: parent.verticalCenter
                sourceSize: Qt.size(256, 256)
                source: preview.icon
            }
            Column {
                width: parent.width - 144
                anchors.verticalCenter: parent.verticalCenter
                spacing: 4
                component Line: Text {
                    width: parent.width
                    wrapMode: Text.Wrap
                    maximumLineCount: 3
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
                    font.family: preview.theme.fonts.menu.family
                    font.pixelSize: 12
                    color: ThemeValues.color(preview.looks.text_color ?? "#000000")
                    renderType: Text.NativeRendering
                    font.hintingPreference: Font.PreferNoHinting
                }
                Line {
                    text: preview.path.replace(/\/$/, "").split("/").pop()
                    font.bold: true
                }
                Line {
                    visible: preview.bytes >= 0 && !preview.path.endsWith("/")
                    text: Qt.locale().formattedDataSize(Math.max(0, preview.bytes), 1, Locale.DataSizeSIFormat)
                }
                Line {
                    visible: preview.bytes >= 0
                    text: Qt.formatDateTime(preview.changed, Qt.locale().dateTimeFormat(Locale.ShortFormat))
                }
            }
        }
    }
}
