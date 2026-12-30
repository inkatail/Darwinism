#pragma once

#include <QObject>

class QAction;
class QMenu;

// Menu entries that turn into another one while Option (Alt) is held.
namespace OptionMenu {
// What `action` turns into; null for none.
void setAlternate(QAction *action, QAction *alternate);
QAction *alternateOf(const QAction *action);
// An entry that is only there while Option is held, as Library in the Go menu,
// or only while it is not, as a submenu that gives way to another.
enum class When { Always, With, Without };
void setWhen(QAction *action, When when);
When whenOf(const QAction *action);
// Swaps the entries of a menu this program shows itself. Call it once the
// menu is filled; the alternates must not be in it.
void follow(QMenu *menu);
}
