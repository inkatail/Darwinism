#pragma once

#include <QRectF>

class QWidget;

// Where the tape opens in the original: 20 pt right of the main window,
// lower edges in line (docs/re/RE_SPEC_Calculator.md, "Paper tape").
QRectF tapeFrameNextTo(const QRectF &mainFrame, const QSizeF &tapeSize);

// Where Large Type opens in the original: centred on the screen's visible
// frame, whatever the main window's position (RE_SPEC_Calculator.md,
// "Large Type").
QRectF largeTypeFrameCenteredOn(const QRectF &available, const QSizeF &size);

// Wayland does not let a client place its own windows, so the tape is put in
// place through the compositor's IPC socket, which knows where both windows
// are. Anywhere else, or on any failure, this does nothing and the
// compositor's own placement stands.
void placeTapeNextToMainWindow(QWidget *tape, QWidget *mainWindow);

// Same for Large Type: the compositor defaults to centring a transient window
// on its parent, but the original centres it on the screen. `frame` is the
// wanted frame in global coordinates.
void placeLargeTypeCentered(QWidget *largeType, const QRectF &frame);
