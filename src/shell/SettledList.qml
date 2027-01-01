// The `values` of a model that changes one by one, as one list once they have
// come to rest: what is made from the list is then made once, and an entry
// that leaves and comes back in between was never gone.

import QtQuick

QtObject {
    id: settled

    // Anything with `values` that tells of their change, e.g.
    // DesktopEntries.applications.
    required property var source
    property int rest_ms: 100
    property var list: []

    function read() {
        list = [...source.values]
    }

    Component.onCompleted: read()

    property Timer rest: Timer {
        interval: settled.rest_ms
        onTriggered: settled.read()
    }
    property Connections changes: Connections {
        target: settled.source
        function onValuesChanged() {
            settled.rest.restart()
        }
    }
}
