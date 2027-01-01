#pragma once

#include "Alert.h"
#include "Groups.h"

#include <QDialog>
#include <QObject>

class QLineEdit;
class QAction;
class QListWidget;

class PrefsNotifier : public QObject {
    Q_OBJECT
public:
    static PrefsNotifier &instance();
    void notify() { emit changed(); }

signals:
    void changed();
    void menuBarModeChanged();
};

class PreferencesDialog : public MacDialog {
    Q_OBJECT
public:
    explicit PreferencesDialog(QWidget *parent);
    static void showFor(QWidget *parent);

private:
    // Mavericks' own four panes (Preferences.cpp); other looks get the plain ones.
    void buildMavericks();
};

class ViewOptions : public MacDialog {
    Q_OBJECT
public:
    enum Mode { Icons, List, Columns, CoverFlow };
    ViewOptions(Mode mode, const QString &folderName, int sortColumn, int iconSize, QWidget *parent,
                const QString &modeKey = QString(), GroupBy groupBy = GroupBy::None,
                const QString &columnScope = QString());

signals:
    void sortChanged(int column, Qt::SortOrder order);
    void iconSizeChanged(int px);
    void useAsDefaultsRequested();
    // The folder's settings name another background.
    void backgroundChanged();
    void groupChanged(GroupBy by);

private:
    // ViewOptions.nib's, as far as the views go.
    void buildMavericks(Mode mode, int sortColumn, int iconSize, const QString &modeKey, GroupBy groupBy,
                        const QString &columnScope);
};

// View Options for the files on the desktop.
class DesktopViewOptions : public MacDialog {
    Q_OBJECT
public:
    // "show" opens it, "hide" closes it, and anything else does the other of both.
    static void toggle(const QString &wanted);
    // The menu's item for it, which says what it would do.
    static void setMenuItem(QAction *item);

private:
    DesktopViewOptions();
    static void tell(bool open);
};

class AquaButton;
class AquaPopup;

class ConnectDialog : public MacDialog {
    Q_OBJECT
public:
    explicit ConnectDialog(QWidget *parent);

signals:
    void connected(const QString &mountPath);
    void browsed();

private:
    void connectNow();
    void listRecent();
    QLineEdit *m_address;
    QListWidget *m_favorites;
    AquaPopup *m_recent;
    AquaButton *m_add, *m_remove, *m_connect;
};

namespace Panels {
void showAbout(QWidget *parent);
void showHelp(QWidget *parent);
void showClipboard(QWidget *parent);
bool editTags(QWidget *parent, const QStringList &paths);
}
