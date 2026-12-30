#pragma once

#include <QStringList>

class QMenu;
class QWidget;

// What the Services menu of Mavericks offers for files in the Finder: the
// workflows in /System/Library/Services that take files.
namespace Services {
// The Services menu of the Finder menu: the services for the files under the
// headings of their kinds, or that there are none, and the preferences.
void fillMenu(QMenu *menu, QWidget *window, const QStringList &paths);
// A shortcut menu has them at its end, in a submenu from five on (AppKit's
// NSServicesMinimumItemCountForContextSubmenu).
void addToShortcutMenu(QMenu *menu, QWidget *window, const QStringList &paths);
}
