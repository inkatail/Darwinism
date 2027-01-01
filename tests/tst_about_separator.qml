import QtQuick
import QtTest
import "../src/apps/about/qml" as About

TestCase {
    id: testCase
    name: "AboutSeparator"
    when: windowShown
    visible: true
    width: 220
    height: 120

    About.InfoSeparator {
        id: horizontal
        width: 90
        height: 7
    }

    About.InfoSeparator {
        id: vertical
        x: 100
        width: 7
        height: 90
    }

    function childrenOf(item) {
        return [findChild(item, "leading"), findChild(item, "middle"), findChild(item, "trailing")]
    }

    function test_horizontalMatchesDrawRect() {
        verify(!horizontal.vertical)
        compare(horizontal.third, 30)
        const parts = childrenOf(horizontal)
        compare(parts[0].x, 0)
        compare(parts[0].y, 0)
        compare(parts[0].width, 30)
        compare(parts[0].height, 1)
        compare(parts[1].x, 30)
        compare(parts[1].width, 30)
        compare(parts[1].height, 1)
        compare(parts[2].x, 60)
        compare(parts[2].width, 30)
        compare(parts[2].height, 1)
        compare(parts[0].gradient.orientation, Gradient.Horizontal)
        compare(parts[0].gradient.stops[0].color, horizontal.clear)
        compare(parts[0].gradient.stops[1].color, horizontal.solid)
        compare(parts[1].color, horizontal.solid)
        compare(parts[2].gradient.orientation, Gradient.Horizontal)
        compare(parts[2].gradient.stops[0].color, horizontal.solid)
        compare(parts[2].gradient.stops[1].color, horizontal.clear)
        compare(horizontal.solid, Qt.rgba(0.667, 0.667, 0.667, 0.5))
        compare(horizontal.clear, Qt.rgba(0.667, 0.667, 0.667, 0.0))
    }

    function test_verticalMatchesDrawRect() {
        verify(vertical.vertical)
        compare(vertical.third, 30)
        const parts = childrenOf(vertical)
        compare(parts[0].x, 0)
        compare(parts[0].y, 0)
        compare(parts[0].width, 1)
        compare(parts[0].height, 30)
        compare(parts[1].y, 30)
        compare(parts[1].width, 1)
        compare(parts[1].height, 30)
        compare(parts[2].y, 60)
        compare(parts[2].width, 1)
        compare(parts[2].height, 30)
        compare(parts[0].gradient.orientation, Gradient.Vertical)
        compare(parts[2].gradient.orientation, Gradient.Vertical)
    }
}
