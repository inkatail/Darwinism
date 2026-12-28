import QtQuick

// Stands in for the C++ ToolbarWellItem (src/apps/about/wellitem.hpp) so
// qmltestrunner can load Mavericks.qml, which imports Darwinism.About 1.0;
// the binary registers the real type, whose pixels tests/test_about_well.cpp
// checks. Only the property names matter here.
Item {
    property color edgeEnd
    property color edgeMid
    property color innerEnd
    property color innerMid
    property color middleEnd
    property color middleMid
}
