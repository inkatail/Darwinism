// The search of the panel's menus, which the Help menu shows at its top
// (MenuSearchBar.qml, MenuSearchResults.qml). Theme: [menu.search]; words and
// the titles of the menus that have it: [panel.menu_search].

import QtQuick
import "MenuSearch.js" as MenuSearch

Item {
    id: search

    required property var looks
    required property var words

    // The program's menus: { title, label, items }.
    property var menus: []
    property string text: ""
    readonly property bool searching: text.trim() !== ""
    readonly property var results:
        searching ? MenuSearch.found(MenuSearch.entries(menus), text, looks.most_results ?? 10) : []

    // The marked result, -1 for none.
    property int marked: -1
    readonly property var markedResult: results[marked] ?? null
    onResultsChanged: marked = -1

    // Returns whether there are results to move through.
    function moveMark(by) {
        if (results.length === 0) {
            return false
        }
        marked = by > 0 ? Math.min(results.length - 1, marked + 1)
                        : Math.max(-1, (marked < 0 ? results.length : marked) - 1)
        return true
    }

    // What was typed is still there if the menu is opened again soon.
    property bool shown: false
    onShownChanged: marked = -1
    Timer {
        interval: search.looks.forget_ms ?? 480000
        running: !search.shown && search.text !== ""
        onTriggered: search.text = ""
    }
}
