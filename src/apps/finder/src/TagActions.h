#pragma once

#include <QPointF>
#include <QString>

class QMenu;
class QPainter;
class QWidget;

// What Finder's Preferences and its sidebar do to a tag.
namespace TagActions {
int colourOf(const QString &tag);
// Tags as Mavericks' Preferences and menus paint them: fill and edge.
void drawWell(QPainter &p, const QPointF &centre, qreal radius, int colour);
// The tag's new name, also on the files that have it. False, after an alert,
// if another tag has it already.
bool rename(QWidget *parent, const QString &from, const QString &to);
// Says how many items have the tag and asks first.
void askToDelete(QWidget *parent, const QString &tag);
void setColour(const QString &tag, int colour);
// No Color and the seven colours, in Finder's order; the tag's own is ticked.
void addColours(QMenu *menu, const QString &tag);
}
