#pragma once

#include <QMargins>
#include <QPoint>
#include <QRect>

// Tells the compositor that the next window to open comes out of an icon of the
// window that has the keyboard; `icon` is in that window's coordinates. The
// theme decides whether that is seen ([animation.window_open] from_icon_ms).
void opensFromIcon(const QRect &icon);

// Asks for a place for the next window: its lower left corner, counted from
// the screen's, without the shadow drawn around it. All of it is kept on the
// screen.
void opensAt(const QPoint &corner, const QMargins &shadow);

// Where ViewOptionsWindow.nib has the window.
inline constexpr QPoint ViewOptionsCorner{736, 310};
