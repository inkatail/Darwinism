#pragma once

#include <QImage>
#include <QRectF>
#include <QString>

class QPainter;
class QWidget;
namespace Aqua {
class Window;
}

// The metal look of the Calculator's windows and keys
// (docs/re/RE_SPEC_Calculator.md, "Metal window and key art"). The pictures
// come from the theme. Without them everything falls back to the plain Aqua
// window and buttons.
namespace Metal {
// Height of the lighter part below the title bar, unless an opaque view that
// is nearly as wide as the window begins higher up.
constexpr int kContentBorder = 75;
constexpr int kTitleHeight = 22;

bool available();
// Picture "calculator/<name>.png" at the scale of the painter's device.
QImage picture(const QString &name, qreal scale);
// Draws a picture in nine parts. The corners keep their size, the rest is
// stretched. The margins are in points.
void drawNinePart(QPainter &p, const QRectF &target, const QImage &picture, qreal left, qreal top, qreal right,
                  qreal bottom);

// Paints a part of the window. `windowTop` is the y of the window's upper
// edge, title bar included, in the painter's coordinates.
void drawWindow(QPainter &p, const QRectF &area, qreal windowTop, bool active, int contentBorder = kContentBorder);
// Continues the metal under the title.
void setTitleBar(Aqua::Window *window, int contentBorder = kContentBorder);
}
