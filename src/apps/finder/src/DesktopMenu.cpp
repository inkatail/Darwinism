#include "DesktopMenu.h"
#include "Alert.h"

#include "Burning.h"
#include "FileOps.h"
#include "FileUtil.h"
#include "FinderWindow.h"
#include "OptionMenu.h"
#include "Panels.h"
#include "Sidebar.h"
#include "Theme.h"
#include "Volumes.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QClipboard>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QMap>
#include <QMenu>
#include <QMimeData>
#include <QPointer>
#include <QSettings>
#include <QStandardPaths>
#include <QTextStream>
#include <QUrl>

#include <unistd.h>

static QString desktopDir()
{
    return QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
}

DesktopMenu::DesktopMenu(WindowOpener openWindow, QObject *parent)
    : QObject(parent)
    , m_open(std::move(openWindow))
{
    auto open = [this](const QString &path) { return [this, path] { m_open(path); }; };
    auto openLocation = [this](QStandardPaths::StandardLocation l) {
        return [this, l] { m_open(QStandardPaths::writableLocation(l)); };
    };
    auto add = [](QMenu *m, const QString &text, const QKeySequence &key, std::function<void()> fn) {
        QAction *a = m->addAction(text);
        a->setShortcut(key);
        QObject::connect(a, &QAction::triggered, a, fn);
        return a;
    };
    using K = QKeySequence;
    // Finder keeps its whole menu bar without a window; what needs one is grey.
    auto grey = [this, add](QMenu *m, const QString &text, const char *shortcut = "") {
        QAction *a = add(m, text, QKeySequence(QString::fromLatin1(shortcut)), {});
        a->setEnabled(false);
        m_mavericksActions.append(a);
        return a;
    };
    auto line = [this](QMenu *m) { m_mavericksActions.append(m->addSeparator()); };
    auto key = [](const char *k) { return QKeySequence(QString::fromLatin1(k)); };

    QMenu *finder = menu(tr("Finder"));
    add(finder, tr("About Finder"), K(), [] { Panels::showAbout(nullptr); });
    QAction *simple = add(finder, tr("Return to Simple Finder"), K(), {});
    simple->setEnabled(false);
    m_extensionActions.append(simple);
    finder->addSeparator();
    add(finder, tr("Preferences…"), key("Ctrl+,"), [] { PreferencesDialog::showFor(nullptr); });
    finder->addSeparator();
    m_emptyTrash = add(finder, tr("Empty Trash"), key("Ctrl+Shift+Backspace"), [] { FileOps::emptyTrash(nullptr); });
    m_secureEmptyTrash = add(finder, tr("Secure Empty Trash…"), K(), [] { FileOps::secureEmptyTrash(nullptr); });
    finder->addSeparator();
    finder->addMenu(tr("Services"));
    finder->addSeparator();
    add(finder, tr("Hide Finder"), key("Ctrl+H"), [] { FinderWindow::hideApplication(); });
    m_hideOthers = add(finder, tr("Hide Others"), key("Ctrl+Alt+H"), [] { FinderWindow::hideOtherApplications(); });
    m_hideOthers->setEnabled(FinderWindow::canHideOtherApplications());
    m_showAll = add(finder, tr("Show All"), K(), [] { FinderWindow::showAllApplications(); });
    m_showAll->setEnabled(FinderWindow::canShowAllApplications());
    // Finder cannot be quit in Mavericks (configureMenuBar).
    m_extensionActions.append(finder->addSeparator());
    m_extensionActions.append(add(finder, tr("Quit Finder"), key("Ctrl+Q"), [] { QApplication::quit(); }));

    QMenu *file = menu(tr("File"));
    QAction *newWindow = add(file, tr("New Finder Window"), key("Ctrl+N"), [this] { m_open(FileUtil::newWindowLocation()); });
    add(file, tr("New Folder"), key("Ctrl+Shift+N"), [] { FileOps::newFolder(nullptr, desktopDir()); });
    grey(file, tr("New Folder with Selection"), "Ctrl+Meta+N");
    QAction *newSmartFolder = add(file, tr("New Smart Folder"), key("Ctrl+Alt+N"), [this] {
        if (FinderWindow *w = m_open(QDir::homePath()))
            w->beginSmartFolder();
    });
    m_newDocument = file->addMenu(tr("New Document"));
    m_extensionActions.append(m_newDocument->menuAction());
    add(file, tr("New Burn Folder"), QKeySequence(), [] { Burning::newBurnFolder(nullptr, desktopDir()); });
    grey(file, tr("New Tab"), "Ctrl+T");
    grey(file, tr("Open"), "Ctrl+O");
    grey(file, tr("Open With"));
    grey(file, tr("Print"), "Ctrl+P");
    grey(file, tr("Close Window"), "Ctrl+W");
    grey(file, tr("Close Tab"));
    line(file);
    grey(file, tr("Get Info"), "Ctrl+I");
    line(file);
    grey(file, tr("Compress"));
    line(file);
    grey(file, tr("Duplicate"), "Ctrl+D");
    grey(file, tr("Make Alias"), "Ctrl+L");
    grey(file, tr("Quick Look"), "Ctrl+Y");
    grey(file, tr("Show Original"), "Ctrl+R");
    grey(file, tr("Add to Sidebar"), "Ctrl+Meta+T");
    line(file);
    grey(file, tr("Move to Trash"), "Ctrl+Backspace");
    grey(file, tr("Eject"), "Ctrl+E");
    grey(file, tr("Burn to Disc…"));
    file->addSeparator();
    QAction *find = add(file, tr("Find"), key("Ctrl+F"), [this] {
        if (FinderWindow *w = m_open(QDir::homePath()))
            w->focusSearch();
    });
    line(file);
    grey(file, tr("Tags…"));

    QMenu *edit = menu(tr("Edit"));
    m_undo = add(edit, tr("Undo"), key("Ctrl+Z"), [this] {
        FileOps::undo(nullptr);
        refreshDynamic();
    });
    m_redo = add(edit, tr("Redo"), key("Ctrl+Shift+Z"), [this] {
        FileOps::redo(nullptr);
        refreshDynamic();
    });
    edit->addSeparator();
    grey(edit, tr("Cut"), "Ctrl+X");
    grey(edit, tr("Copy"), "Ctrl+C");
    m_paste = add(edit, tr("Paste Item"), key("Ctrl+V"), [] { FileOps::paste(nullptr, desktopDir()); });
    grey(edit, tr("Select All"), "Ctrl+A");
    line(edit);
    m_mavericksActions.append(add(edit, tr("Show Clipboard"), K(), [] { Panels::showClipboard(nullptr); }));

    QMenu *view = menu(tr("View"));
    grey(view, tr("as Icons"), "Ctrl+1");
    grey(view, tr("as List"), "Ctrl+2");
    grey(view, tr("as Columns"), "Ctrl+3");
    grey(view, tr("as Cover Flow"), "Ctrl+4");
    line(view);
    grey(view, tr("Clean Up"));
    grey(view, tr("Clean Up By"));
    grey(view, tr("Arrange By"));
    line(view);
    grey(view, tr("Show Tab Bar"), "Ctrl+Shift+T");
    grey(view, tr("Show Path Bar"), "Ctrl+Alt+P");
    grey(view, tr("Show Status Bar"), "Ctrl+/");
    grey(view, tr("Hide Sidebar"), "Ctrl+Alt+S");
    line(view);
    grey(view, tr("Hide Toolbar"), "Ctrl+Alt+T");
    grey(view, tr("Customize Toolbar…"));
    line(view);
    if (Theme::mavericks())
        DesktopViewOptions::setMenuItem(
            add(view, tr("Show View Options"), key("Ctrl+J"), [] { DesktopViewOptions::toggle(QStringLiteral("toggle")); }));
    else
        grey(view, tr("Show View Options"), "Ctrl+J");
    line(view);
    grey(view, tr("Enter Full Screen"), "Ctrl+Meta+F");
    QMenu *look = view->addMenu(tr("Appearance"));
    auto *group = new QActionGroup(look);
    const QPair<Theme::Mode, QString> looks[] = {{Theme::Auto, tr("Automatic")}, {Theme::Light, tr("Light")},
                                                 {Theme::Dark, tr("Dark")}};
    for (const auto &l : looks) {
        const Theme::Mode mode = l.first;
        QAction *a = add(look, l.second, K(), [mode] { Theme::instance().setMode(mode); });
        a->setCheckable(true);
        a->setChecked(Theme::instance().mode() == mode);
        group->addAction(a);
        connect(&Theme::instance(), &Theme::changed, a, [a, mode] { a->setChecked(Theme::instance().mode() == mode); });
    }
    m_extensionActions.append(look->menuAction());

    QMenu *go = menu(tr("Go"));
    grey(go, tr("Back"), "Ctrl+[");
    grey(go, tr("Forward"), "Ctrl+]");
    grey(go, tr("Enclosing Folder"), "Ctrl+Up");
    line(go);
    add(go, (Theme::mojave() ? tr("Recents") : tr("All My Files")), key("Ctrl+Shift+F"), [this] {
        if (FinderWindow *w = m_open(QDir::homePath()))
            w->navigate({FinderWindow::Location::Recents, QString(), QString(), 1});
    });
    add(go, tr("Documents"), key("Ctrl+Shift+O"), openLocation(QStandardPaths::DocumentsLocation));
    add(go, tr("Desktop"), key("Ctrl+Shift+D"), openLocation(QStandardPaths::DesktopLocation));
    add(go, tr("Downloads"), key("Ctrl+Alt+L"), openLocation(QStandardPaths::DownloadLocation));
    add(go, tr("Home"), key("Ctrl+Shift+H"), open(QDir::homePath()));
    QAction *library = add(go, tr("Library"), K(), openLocation(QStandardPaths::GenericDataLocation));
    OptionMenu::setWhen(library, OptionMenu::When::With);
    m_mavericksActions.append(library);
    add(go, tr("Computer"), key("Ctrl+Shift+C"), open(QStringLiteral("/")));
#ifdef HAVE_AIRDROP
    add(go, tr("AirDrop"), key("Ctrl+Shift+R"), open(QString::fromLatin1(Sidebar::AirDropToken)));
#else
    add(go, tr("AirDrop"), key("Ctrl+Shift+R"), {})->setEnabled(false);
#endif
    add(go, tr("Network"), key("Ctrl+Shift+K"), open(QStringLiteral("/run/user/%1/gvfs").arg(getuid())));
    add(go, tr("Applications"), key("Ctrl+Shift+A"), [this] { m_open(FileUtil::applicationsPath()); });
    add(go, tr("Utilities"), key("Ctrl+Shift+U"), {})->setEnabled(false);
    QAction *trash = add(go, tr("Trash"), K(), [this] {
        QDir().mkpath(FileUtil::trashFilesPath());
        m_open(FileUtil::trashFilesPath());
    });
    m_extensionActions.append(trash);
    go->addSeparator();
    m_recent = go->addMenu(tr("Recent Folders"));
    go->addSeparator();
    QAction *goToFolder = add(go, tr("Go to Folder…"), key("Ctrl+Shift+G"), [this] {
        bool ok = false;
        QString target = Alerts::getText(nullptr, tr("Go to Folder"), tr("Go to the folder:"), QDir::homePath(), &ok).trimmed();
        if (!ok || target.isEmpty())
            return;
        if (target.startsWith(QLatin1Char('~')))
            target = QDir::homePath() + target.mid(1);
        if (QDir::isRelativePath(target))
            target = QDir::home().filePath(target);
        if (QFileInfo(target).exists())
            m_open(QFileInfo(target).isDir() ? target : QFileInfo(target).absoluteFilePath());
        else
            Alerts::warning(nullptr, tr("The folder can’t be found."));
    });
    QAction *connectToServer = add(go, tr("Connect to Server…"), key("Ctrl+K"), [this] {
        auto *dlg = new ConnectDialog(nullptr);
        connect(dlg, &ConnectDialog::connected, this, [this](const QString &mount) { m_open(mount); });
        connect(dlg, &ConnectDialog::browsed, this, [this] { m_open(QStringLiteral("/run/user/%1/gvfs").arg(getuid())); });
        dlg->show();
    });

    // Finder.app's DockMenu, named by the Dock itself (docs/re/RE_SPEC_Dock_MenuBar.md).
    m_dockMenu = new QMenu;
    m_dockMenu->addActions({newWindow, newSmartFolder});
    add(m_dockMenu, tr("Find…"), K(), [find] { find->trigger(); });
    m_dockMenu->addSeparator();
    m_dockMenu->addActions({goToFolder, connectToServer});

    // The Go menu shows each place's picture in Mavericks.
    const QPair<QString, const char *> pictures[] = {
        {tr("All My Files"), "all-my-files"}, {tr("Documents"), "documents"}, {tr("Desktop"), "desktop"},
        {tr("Downloads"), "downloads"}, {tr("Home"), "home"}, {tr("Library"), "library"}, {tr("Computer"), "computer"},
        {tr("AirDrop"), "airdrop"}, {tr("Network"), "network"}, {tr("Applications"), "applications"},
        {tr("Utilities"), "utilities"}};
    if (Theme::mavericks())
        for (const auto &one : pictures)
            for (QAction *a : go->actions())
                if (a->text() == one.first)
                    a->setIcon(FileUtil::goMenuIcon(QString::fromLatin1(one.second)));

    QMenu *window = menu(tr("Window"));
    grey(window, tr("Minimize"), "Ctrl+M");
    grey(window, tr("Zoom"));
    line(window);
    add(window, tr("Bring All to Front"), K(), [] {
        for (FinderWindow *w : FinderWindow::windows()) {
            w->showNormal();
            w->raise();
        }
    });
    window->addSeparator();
    m_windows = window;

    QMenu *help = menu(tr("Help"));
    QAction *helpAction = add(help, tr("Help Center"), key("Ctrl+?"), [] { Panels::showHelp(nullptr); });
    helpAction->setShortcuts({key("Ctrl+?"), key("F1")});
    help->addSeparator();
    add(help, tr("What’s New in OS X Mavericks"), K(), {})->setEnabled(false);

    applyDesignGate();
    connect(&Theme::instance(), &Theme::changed, this, &DesktopMenu::applyDesignGate);
    refreshDynamic();
    m_poll.setInterval(1500);
    connect(&m_poll, &QTimer::timeout, this, [this] {
        refreshDynamic();
        syncHardDiskIcon();
    });
    m_poll.start();
}

DesktopMenu::~DesktopMenu()
{
    delete m_dockMenu;
    qDeleteAll(m_menus);
}

void DesktopMenu::applyDesignGate()
{
    const bool visible = !Theme::mavericks();
    for (QAction *action : m_extensionActions)
        if (action)
            action->setVisible(visible);
    for (QAction *action : m_mavericksActions)
        action->setVisible(!visible);
    m_menus.first()->menuAction()->setProperty("finderNoQuit", !visible);
}

QMenu *DesktopMenu::menu(const QString &title)
{
    auto *m = new QMenu(title);
    m_menus << m;
    return m;
}

void DesktopMenu::refreshDynamic()
{
    const QString undo = FileOps::undoTitle();
    if (m_undo) {
        m_undo->setEnabled(!undo.isEmpty());
        m_undo->setText(undo.isEmpty() ? tr("Undo") : undo);
    }
    const QString redo = FileOps::redoTitle();
    if (m_redo) {
        m_redo->setEnabled(!redo.isEmpty());
        m_redo->setText(redo.isEmpty() ? tr("Redo") : redo);
    }
    if (Theme::mavericks()) {
        const QString dots =
            QSettings().value(QStringLiteral("Advanced/WarnEmptyTrash"), true).toBool() ? QStringLiteral("…") : QString();
        const bool full = QDirIterator(FileUtil::trashFilesPath(), QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden |
                                                                       QDir::System).hasNext();
        m_emptyTrash->setText(tr("Empty Trash") + dots);
        m_emptyTrash->setEnabled(full);
        m_secureEmptyTrash->setText(tr("Secure Empty Trash") + dots);
        m_secureEmptyTrash->setEnabled(full);
        const QMimeData *held = QApplication::clipboard()->mimeData();
        const int files = held && held->hasUrls() ? held->urls().size() : 0;
        m_paste->setText(files == 0 ? tr("Paste") : files == 1 ? tr("Paste Item") : tr("Paste %1 Items").arg(files));
        m_paste->setEnabled(files > 0);
    }
    if (m_hideOthers)
        m_hideOthers->setEnabled(FinderWindow::canHideOtherApplications());
    if (m_showAll)
        m_showAll->setEnabled(FinderWindow::canShowAllApplications());

    const QStringList recent = QSettings().value(QStringLiteral("Go/RecentFolders")).toStringList();
    const QString recentKey = recent.join(QLatin1Char('\n'));
    if (recentKey != m_recentKey) {
        m_recentKey = recentKey;
        m_recent->clear();
        for (const QString &p : recent) {
            if (!QFileInfo(p).isDir())
                continue;
            const QFileInfo fi(p);
            QAction *a = m_recent->addAction(FileUtil::displayName(fi));
            connect(a, &QAction::triggered, this, [this, p] { m_open(p); });
        }
        m_recent->addSeparator();
        QAction *clear = m_recent->addAction(tr("Clear Menu"));
        connect(clear, &QAction::triggered, this, [this] {
            QSettings().remove(QStringLiteral("Go/RecentFolders"));
            refreshDynamic();
        });
    }

    QStringList titles;
    const QList<FinderWindow *> wins = FinderWindow::windows();
    for (FinderWindow *w : wins)
        titles << w->windowTitle();
    const QString windowsKey = titles.join(QLatin1Char('\n'));
    if (windowsKey != m_windowsKey) {
        m_windowsKey = windowsKey;
        const QList<QAction *> all = m_windows->actions();
        bool after = false;
        for (QAction *a : all) {
            if (after)
                delete a;
            else if (a->isSeparator())
                after = true;
        }
        for (FinderWindow *w : wins) {
            QPointer<FinderWindow> target(w);
            QAction *a = m_windows->addAction(w->windowTitle());
            connect(a, &QAction::triggered, this, [target] {
                if (target) {
                    target->showNormal();
                    target->raise();
                    target->activateWindow();
                }
            });
        }
    }

    const auto templates = FileOps::documentTemplates();
    QStringList names;
    for (const auto &t : templates)
        names << t.title;
    const QString templatesKey = names.join(QLatin1Char('\n'));
    if (m_newDocument && templatesKey != m_templatesKey) {
        m_templatesKey = templatesKey;
        m_newDocument->clear();
        for (int i = 0; i < templates.size(); ++i) {
            if (i == 2)
                m_newDocument->addSeparator();
            const FileOps::DocTemplate t = templates[i];
            QAction *a = m_newDocument->addAction(t.title);
            connect(a, &QAction::triggered, this, [t] { FileOps::newDocument(nullptr, desktopDir(), t); });
        }
    }
}

void DesktopMenu::syncHardDiskIcon()
{
    QSettings s;
    const bool show = s.value(QStringLiteral("General/ShowHardDisksOnDesktop"), true).toBool();
    const QString dir = desktopDir();
    if (dir.isEmpty() || dir == QDir::homePath())
        return;
    const QString path = QDir(dir).filePath(QStringLiteral("Macintosh HD.desktop"));
    const bool placed = s.value(QStringLiteral("General/HardDiskIconPlaced"), false).toBool();
    if (!show) {
        if (QFile::exists(path))
            QFile::remove(path);
        s.setValue(QStringLiteral("General/HardDiskIconPlaced"), false);
        return;
    }
    const QString name = FileUtil::rootDiskName();
    const QString icon = FileUtil::hardDiskIcon();
    if (placed && !QFile::exists(path))
        return;
    QFile f(path);
    if (f.exists() && f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        const QString text = QString::fromUtf8(f.readAll());
        if (text.contains(QStringLiteral("\nName=") + name + QLatin1Char('\n'))
            && text.contains(QStringLiteral("\nIcon=") + icon + QLatin1Char('\n')))
            return;
        f.close();
    }
    QDir().mkpath(dir);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text))
        return;
    QTextStream out(&f);
    out << "[Desktop Entry]\n"
        << "Type=Application\n"
        << "Name=" << name << "\n"
        << "Comment=" << QApplication::translate("Finder", "The startup disk") << "\n"
        << "Icon=" << icon << "\n"
        << "Exec=darwinism-finder /\n"
        << "Terminal=false\n"
        << "NoDisplay=true\n";
    f.close();
    QFile::setPermissions(path, QFile::permissions(path) | QFile::ExeOwner | QFile::ExeUser);
    s.setValue(QStringLiteral("General/HardDiskIconPlaced"), true);
}

static const char kVolumeKey[] = "X-Darwinism-Volume=";

static QString entryValue(QString v)
{
    return v.replace(QLatin1Char('\\'), QLatin1String("\\\\")).replace(QLatin1Char('\n'), QLatin1Char(' '));
}

static QString execArgument(const QString &path)
{
    QString quoted;
    for (const QChar c : path) {
        if (QStringLiteral("\"`$\\").contains(c))
            quoted += QLatin1Char('\\');
        quoted += c;
        if (c == QLatin1Char('%'))
            quoted += c;
    }
    return QLatin1Char('"') + quoted + QLatin1Char('"');
}

void DesktopMenu::syncVolumeIcons()
{
    const QString dir = desktopDir();
    if (dir.isEmpty() || dir == QDir::homePath() || !QFileInfo(dir).isDir())
        return;
    const QSettings s;
    const bool mavericks = Theme::mavericks() && !Theme::plain();
    auto on = [&](const char *key, bool byDefault) {
        return mavericks && s.value(QLatin1String("General/") + QLatin1String(key), byDefault).toBool();
    };
    const bool hard = on("ShowHardDisksOnDesktop", true), external = on("ShowExternalDisksOnDesktop", true),
               media = on("ShowRemovableMediaOnDesktop", true), servers = on("ShowServersOnDesktop", false);

    static bool watching = false;
    if ((hard || external || media) && !watching) {
        watching = true;
        connect(&Volumes::instance(), &Volumes::changed, qApp, &DesktopMenu::syncVolumeIcons);
    }
    static auto *serverPoll = new QTimer(qApp);
    if (serverPoll->interval() == 0) {
        serverPoll->setInterval(3000);
        connect(serverPoll, &QTimer::timeout, qApp, &DesktopMenu::syncVolumeIcons);
    }
    if (servers != serverPoll->isActive())
        servers ? serverPoll->start() : serverPoll->stop();

    struct Entry {
        QString name, icon;
    };
    QMap<QString, Entry> wanted;
    if (hard || external || media)
        for (const Volume &v : Volumes::instance().list()) {
            if (v.mountPoint.isEmpty())
                continue;
            if (v.isRemovableMedia() ? media : v.isExternalDisk() ? external : hard)
                wanted.insert(v.mountPoint, {v.name, v.phone ? QStringLiteral("phone")
                                                     : v.isRemovableMedia() || !v.image.isEmpty() ? QStringLiteral("media-optical")
                                                     : v.isExternalDisk() ? QStringLiteral("drive-removable-media")
                                                                          : FileUtil::hardDiskIcon()});
        }
    if (servers)
        for (const QString &mount : Sidebar::serverMounts())
            wanted.insert(mount, {Sidebar::serverName(mount), QStringLiteral("network-server")});

    auto text = [](const QString &mount, const Entry &e) {
        return QStringLiteral("[Desktop Entry]\nType=Application\nName=%1\nIcon=%2\nExec=darwinism-finder %3\n"
                              "Terminal=false\nNoDisplay=true\n%4%5\n")
            .arg(entryValue(e.name), entryValue(e.icon), entryValue(execArgument(mount)), QLatin1String(kVolumeKey), entryValue(mount));
    };
    // Only entries carrying the key above are ever changed or removed.
    const QDir desktop(dir);
    for (const QString &file : desktop.entryList({QStringLiteral("*.desktop")}, QDir::Files | QDir::NoSymLinks)) {
        QFile f(desktop.filePath(file));
        if (!f.open(QIODevice::ReadOnly))
            continue;
        const QString old = QString::fromUtf8(f.read(16384));
        f.close();
        const int at = old.indexOf(QLatin1Char('\n') + QLatin1String(kVolumeKey));
        if (at < 0)
            continue;
        bool kept = false;
        for (auto it = wanted.begin(); it != wanted.end(); ++it)
            if (old == text(it.key(), it.value())) {
                wanted.erase(it);
                kept = true;
                break;
            }
        if (!kept)
            f.remove();
    }
    for (auto it = wanted.cbegin(); it != wanted.cend(); ++it) {
        const QString base = QString(it->name).replace(QLatin1Char('/'), QLatin1Char('_'));
        QString path = desktop.filePath(base + QStringLiteral(".desktop"));
        for (int n = 2; QFileInfo::exists(path) || QFileInfo(path).isSymLink(); ++n)
            path = desktop.filePath(QStringLiteral("%1 %2.desktop").arg(base).arg(n));
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly | QIODevice::NewOnly))
            continue;
        f.write(text(it.key(), it.value()).toUtf8());
        f.close();
        QFile::setPermissions(path, QFile::permissions(path) | QFile::ExeOwner | QFile::ExeUser);
    }
}
