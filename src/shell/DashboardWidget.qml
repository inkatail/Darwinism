// What every widget has: its settings, the theme's pictures for it, and the
// ways to change the one and to ask the network.

import QtQuick

Item {
    id: widget

    property var widgetConfig: ({})
    property string themeDir: ""
    property string fontFamily: ""
    property int flipMs: 700
    property bool hovered: false
    // Whether the Dashboard shows, which is when a widget keeps itself current.
    property bool shown: true
    property var closeInset: [8, 5]
    property bool flipped: false
    signal configChanged(var cfg)

    // Its folder in images/dashboard/.
    property string kind: ""
    readonly property string pictures: themeDir !== "" ? "file://" + themeDir + "/images/dashboard/" + kind + "/" : ""
    readonly property string shared: themeDir !== "" ? "file://" + themeDir + "/images/dashboard/shared/" : ""

    function picture(name) {
        return pictures !== "" ? pictures + encodeURIComponent(name).replace(/%2F/g, "/") + ".png" : ""
    }

    function change(what) {
        configChanged(Object.assign({}, widgetConfig, what))
    }

    // Calls `answered` with the answer, read as JSON, or with null. A second
    // question of the same `name` drops the first.
    property var questions: ({})
    function ask(name, address, answered) {
        questions[name]?.abort()
        const request = new XMLHttpRequest()
        questions[name] = request
        request.onreadystatechange = () => {
            if (request.readyState !== XMLHttpRequest.DONE || widget.questions[name] !== request) {
                return
            }
            delete widget.questions[name]
            let answer = null
            try {
                answer = request.status === 200 ? JSON.parse(request.responseText) : null
            } catch (e) {
                console.warn("Dashboard: " + widget.kind + ": " + e)
            }
            answered(answer)
        }
        request.open("GET", address)
        request.send()
    }
    Component.onDestruction: {
        for (const name of Object.keys(questions)) {
            const request = questions[name]
            delete questions[name]
            request.abort()
        }
    }
}
