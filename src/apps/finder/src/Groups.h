#pragma once

#include <QFileInfo>
#include <QString>

// What Arrange By sorts files into: a heading for each group, as in Finder's
// list and icon views (docs/re/RE_SPEC_Finder.md, "Groups").
enum class GroupBy { None, Name, Kind, Application, LastOpened, Added, Modified, Created, Size, Tags };

struct FileGroup {
    int rank = 0; // where the group stands among the others
    QString title;
};

namespace Groups {
FileGroup of(const QFileInfo &file, GroupBy by);
// A document, picture, song and so on, as All My Files lists them.
bool isDocument(const QFileInfo &file);
// Names for the settings file.
QString id(GroupBy by);
GroupBy fromId(const QString &id, GroupBy fallback = GroupBy::None);
}
