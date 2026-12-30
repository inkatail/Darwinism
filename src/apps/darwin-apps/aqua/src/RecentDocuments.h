// The desktop's list of recently used documents (recently-used.xbel), which
// the Apple menu and the menus in the Dock show.
#pragma once

#include <QByteArray>
#include <QString>

namespace RecentDocuments {
// Notes that this program opened or saved a file.
void add(const QString &path);
// Takes this program off every document ("Clear Menu").
void clear();

// The list itself with a file added for a program, or a program taken out.
QByteArray added(const QByteArray &list, const QString &path, const QString &program, const QString &now);
QByteArray cleared(const QByteArray &list, const QString &program);
}
