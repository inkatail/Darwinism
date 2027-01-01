#pragma once

#include <QColor>
#include <QDateTime>
#include <QFileInfo>
#include <QIcon>
#include <QImage>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVector>

namespace FileUtil {
struct DesktopEntry {
    bool valid = false;
    QString name, icon, exec, type, url, workDir, wmClass;
    bool terminal = false;
    bool noDisplay = false;
};

bool isDesktopFile(const QString &path);
DesktopEntry desktopEntry(const QString &path);

QString displayName(const QFileInfo &fi);
// Finder's name for the folder new windows show: a path, or a token such as
// "recents:"; "computer:" is the same folder as "/" with another name.
QString defaultNewWindowPath();
QString newWindowLocation();
int searchScopePreference();
QString kind(const QFileInfo &fi);
QString mimeName(const QFileInfo &fi);
QIcon icon(const QFileInfo &fi);
QIcon themeIcon(const QString &name, const QString &fallback = QString());
QIcon appIcon(const QString &desktopPath);
QString sizeString(qint64 bytes);
QString dateString(const QDateTime &dt, int style = 0);
QString freeSpaceString(const QString &path);

QString rootDiskName();
QString hardDiskIcon();
QString hardDiskIconChoice();
QString applicationsPath();
QSet<QString> hiddenNames(const QString &dir);
bool isListedHidden(const QString &path);
void setListedHidden(const QStringList &paths, bool hidden);
QString trashFilesPath();
QString trashInfoPath();
bool isInTrash(const QString &path);
QString pathForLocation(const QString &location);
// "search:TEXT", TEXT percent-encoded: a window searching for it.
bool isSearchLocation(const QString &location);
QString searchLocationText(const QString &location);

bool launch(const QString &desktopPath, const QStringList &files = {});
bool isProgram(const QFileInfo &fi);
bool isScript(const QFileInfo &fi);
bool runProgram(const QString &path, bool inTerminal);
bool openTerminal(const QString &dir, const QStringList &command = {});
bool openTerminalTab(const QString &dir);
QStringList installedTerminals();
bool setDesktopPicture(const QString &path);
// A value of the desktop's config as the user has it now, and changing it.
QVariant userChoice(const QString &table, const QString &key);
bool setUserChoice(const QString &table, const QString &key, const QVariant &value);
bool isImage(const QString &path);
void setDefaultApp(const QString &desktopPath, const QString &forFile);

struct Prefs {
    bool showExtensions = false; // also those a file hides
    bool relativeDates = true;
    bool foldersFirst = false;
    bool iconPreview = true;
    bool calculateSizes = false;
    bool itemInfo = false;
    bool labelRight = false; // icon view: names beside the icons
    bool columnIcons = true;
    bool previewColumn = true;
    int gridSpacing = 50; // 0 to 100, how far apart icons are
    bool springLoading = true;
    int springDelay = 668;
};
Prefs &prefs();
void loadPrefs();
// The comment Get Info shows and changes.
QString comment(const QString &path);
void setComment(const QString &path, const QString &text);
// "Hide extension" of a file's Get Info window, kept with the file.
bool hidesExtension(const QFileInfo &fi);
void setHidesExtension(const QString &path, bool on);
// The whole new name for one typed where displayName() was shown: the
// extension it doesn't show stays. Typed along, it is shown from then on.
QString typedName(const QFileInfo &fi, const QString &typed);
void open(const QString &path);
// The picture the Go menu shows for a place: all-my-files, documents, desktop,
// downloads, home, library, computer, airdrop, network, applications, utilities.
QIcon goMenuIcon(const QString &place);

struct App {
    QString desktopPath, name;
    QIcon icon;
};
QVector<App> appsFor(const QString &path);

// The tags Finder knows, in the order its Preferences list them. "colour" is 0
// for a tag without one and 1 to 7 for Red to Gray; "color" is transparent then.
struct TagDef {
    QString name;
    QColor color;
    int colour = 0;
};
const QVector<TagDef> &tagDefs();
void setTagDefs(const QVector<TagDef> &defs);
QColor tagPaletteColor(int colour);
// The ring around a tag's dot.
QColor tagEdgeColor(const QColor &fill);
QString tagPaletteName(int colour);
QColor tagColor(const QString &name);
// The up to seven tags offered in Finder's menus.
QStringList favoriteTags();
void setFavoriteTags(const QStringList &names);
// Whether the sidebar lists a tag: always, never, or as one of the recent tags.
enum class TagInSidebar { Hidden, Shown, Recent };
TagInSidebar tagInSidebar(const QString &name);
void setTagInSidebar(const QString &name, TagInSidebar state);
// Gives the tag a new name everywhere it is remembered, but not on files.
void renameTag(const QString &from, const QString &to);
void removeTag(const QString &name);
QStringList filesTagged(const QString &root, const QString &name);
QStringList tags(const QString &path);
bool setTags(const QString &path, const QStringList &tags);

QString uniqueName(const QString &dir, const QString &fileName, bool asCopy);

void clearCaches();
}

class Thumbnails : public QObject {
    Q_OBJECT
public:
    static Thumbnails &instance();
    QImage get(const QString &path);
    // Up to 1024 pixels instead of 256; the small one until it is read.
    QImage large(const QString &path);
    void clear();

signals:
    void ready(const QString &path);

private:
    Thumbnails() = default;
    QHash<QString, QImage> m_cache;
    QHash<QString, QImage> m_large;
    QSet<QString> m_largePending;
    QSet<QString> m_pending;
    QSet<QString> m_failed;
};
