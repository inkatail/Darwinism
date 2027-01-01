#pragma once

#include <QList>
#include <QObject>
#include <QTimer>
#include <functional>

class FinderWindow;
class QAction;
class QMenu;

class DesktopMenu : public QObject {
    Q_OBJECT
public:
    using WindowOpener = std::function<FinderWindow *(const QString &path)>;
    explicit DesktopMenu(WindowOpener openWindow, QObject *parent = nullptr);
    ~DesktopMenu() override;
    QList<QMenu *> menus() const { return m_menus; }
    // What the Dock lists for the Finder's icon, whether it has windows or not.
    QMenu *dockMenu() const { return m_dockMenu; }

    static void syncHardDiskIcon();
    // Puts the disks, discs and servers chosen in Preferences on the desktop.
    static void syncVolumeIcons();

private:
    void refreshDynamic();
    void applyDesignGate();
    QMenu *menu(const QString &title);

    WindowOpener m_open;
    QList<QMenu *> m_menus;
    QMenu *m_dockMenu = nullptr;
    QMenu *m_recent = nullptr;
    QMenu *m_windows = nullptr;
    QMenu *m_newDocument = nullptr;
    QAction *m_undo = nullptr;
    QAction *m_redo = nullptr;
    QAction *m_hideOthers = nullptr;
    QAction *m_showAll = nullptr;
    QList<QAction *> m_extensionActions;
    // What only Mavericks' menus have: everything a window would offer, greyed.
    QList<QAction *> m_mavericksActions;
    QAction *m_emptyTrash = nullptr;
    QAction *m_secureEmptyTrash = nullptr;
    QAction *m_paste = nullptr;
    QTimer m_poll;
    QString m_recentKey, m_windowsKey, m_templatesKey;
};
