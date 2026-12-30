// The live part of a page a Web Clip shows: pictures of it, drawn by
// darwinism-web-clip, since Qt WebEngine cannot run within the shell.

import QtQuick
import Quickshell.Io

Item {
    id: page

    property string address: ""
    property real scrollX: 0
    property real scrollY: 0
    // While a part is chosen the page follows the pointer; its place is told.
    property bool choosing: false
    // Why there is no page.
    property string failed: ""
    signal moved(real x, real y)

    clip: true

    function reload() {
        tell({ reload: true })
    }
    function tell(order) {
        if (painter.running) {
            painter.write(JSON.stringify(order) + "\n")
        }
    }
    function describe() {
        tell({ address: address, width: Math.round(width), height: Math.round(height), x: scrollX, y: scrollY })
    }
    function go(x, y) {
        tell({ go: [x, y] })
    }
    onAddressChanged: settle.restart()
    onWidthChanged: settle.restart()
    onHeightChanged: settle.restart()
    Timer {
        id: settle
        interval: 50
        onTriggered: page.describe()
    }

    Process {
        id: painter
        running: page.address !== ""
        stdinEnabled: true
        command: ["darwinism-web-clip"]
        onStarted: page.describe()
        onExited: page.failed = "The page cannot be shown: darwinism-web-clip, which needs Qt WebEngine, is missing or has stopped."
        stdout: SplitParser {
            onRead: line => {
                let told = null
                try {
                    told = JSON.parse(line)
                } catch (error) {
                    return
                }
                if (told.frame !== undefined) {
                    picture.next("file://" + told.frame)
                } else if (told.moved !== undefined) {
                    page.moved(told.moved[0], told.moved[1])
                } else if (told.open !== undefined) {
                    Qt.openUrlExternally(told.open)
                } else if (told.failed !== undefined) {
                    page.failed = told.failed
                }
            }
        }
    }

    // The next picture is read under the one shown, so nothing flickers.
    Item {
        id: picture
        anchors.fill: parent
        property bool second: false
        function next(source) {
            (second ? one : two).source = source
        }
        component Frame: Image {
            cache: false
            asynchronous: true
        }
        Frame {
            id: one
            visible: !picture.second
            onStatusChanged: if (status === Image.Ready) picture.second = false
        }
        Frame {
            id: two
            visible: picture.second
            onStatusChanged: if (status === Image.Ready) picture.second = true
        }
    }

    MouseArea {
        anchors.fill: parent
        cursorShape: page.choosing ? Qt.OpenHandCursor : Qt.ArrowCursor
        preventStealing: page.choosing
        property point from
        property point start
        onPressed: mouse => {
            from = Qt.point(mouse.x, mouse.y)
            start = Qt.point(page.scrollX, page.scrollY)
        }
        onPositionChanged: mouse => {
            if (page.choosing) {
                page.go(start.x - mouse.x + from.x, start.y - mouse.y + from.y)
            }
        }
        onClicked: mouse => {
            if (!page.choosing) {
                page.tell({ click: [mouse.x, mouse.y] })
            }
        }
        onWheel: wheel => {
            if (page.choosing) {
                page.go(page.scrollX - wheel.angleDelta.x / 2, page.scrollY - wheel.angleDelta.y / 2)
            } else {
                wheel.accepted = false
            }
        }
    }
}
