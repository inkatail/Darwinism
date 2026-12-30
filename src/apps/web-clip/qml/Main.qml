// The page a Web Clip shows a part of. "program" is the program itself.

import QtQuick
import QtWebEngine

Item {
    id: page

    property string address: ""
    property real scrollX: 0
    property real scrollY: 0

    function reload() {
        view.reload()
    }
    function go(x, y) {
        const deepest = Math.max(0, view.contentsSize.height - view.height)
        scrollX = Math.round(Math.max(0, Math.min(view.width - page.width, x)))
        scrollY = Math.round(Math.max(0, Math.min(deepest, y)))
        scroll()
        program.say("moved", [scrollX, scrollY])
    }
    function scroll() {
        view.runJavaScript("window.scrollTo(0, " + Math.round(scrollY) + ")")
    }
    function openOutside(url) {
        if (/^https?:/.test(url.toString())) {
            program.say("open", url.toString())
        }
    }

    WebEngineView {
        id: view
        // As wide as a window, so that a site doesn't take it for a phone.
        width: Math.max(1024, page.width)
        height: page.height
        x: -page.scrollX
        url: page.address
        audioMuted: true
        settings.showScrollBars: false
        settings.playbackRequiresUserGesture: true
        onLoadingChanged: info => {
            if (info.status === WebEngineView.LoadSucceededStatus) {
                page.scroll()
            }
            program.wake()
        }
        // A link opens in the browser, the clip stays what it is.
        onNavigationRequested: request => {
            if (request.navigationType === WebEngineNavigationRequest.LinkClickedNavigation && request.isMainFrame) {
                request.reject()
                page.openOutside(request.url)
            }
        }
        onNewWindowRequested: request => page.openOutside(request.requestedUrl)
        onPermissionRequested: permission => permission.deny()
    }
}
