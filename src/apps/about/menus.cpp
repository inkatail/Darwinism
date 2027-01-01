#include "menus.hpp"

#include <QAction>
#include <QApplication>
#include <QDebug>
#include <QIcon>
#include <QJsonArray>
#include <QKeyEvent>
#include <QKeySequence>
#include <QMenu>
#include <QMenuBar>
#include <QPointer>
#include <QQuickWindow>
#include <QScreen>
#include <QTimer>
#include <QWindow>

#include <cmath>

#include "launcher.hpp"
#include "panel.hpp"
#include "../../shell/native/compositor-socket.hpp"

#ifdef HAVE_DBUS
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusServiceWatcher>

#include "../darwin-apps/aqua/src/DBusMenuExporter.h"
#ifdef HAVE_WAYLAND_APPMENU
#include "../darwin-apps/aqua/src/WaylandAppMenu.h"
#endif
#endif

namespace
{
QKeySequence keys(int extra, Qt::Key key)
{
    return QKeySequence(int(Qt::CTRL) | extra | int(key));
}

bool geometryNear(const QJsonValue& left, const QJsonValue& right)
{
    const QJsonObject a = left.toObject();
    const QJsonObject b = right.toObject();
    for (const char* key : {"x", "y", "width", "height"})
    {
        if (std::abs(a.value(QLatin1String(key)).toDouble() - b.value(QLatin1String(key)).toDouble()) > 1.0)
        {
            return false;
        }
    }
    return true;
}
}

AboutMenus::AboutMenus(QQuickWindow* window, const QVariantMap& settings, const Launcher* launcher,
    bool export_menus, CompositorSocket* compositor)
    : window(window), launcher(launcher), settings(settings), bar(new QMenuBar), export_menus(export_menus),
      compositor(compositor)
{
    buildMenus();
    key_window = window;
    window->installEventFilter(this);
    if (window->metaObject()->indexOfSignal("activeTabChanged()") >= 0)
    {
        connect(window, SIGNAL(activeTabChanged()), this, SLOT(storageTabChanged()));
    }
    connect(qApp, &QGuiApplication::focusWindowChanged, this, [this](QWindow* focus) {
        // Opening a menu can move focus to the shell. Remember the last key
        // window belonging to this application instead of treating that as a
        // reason to redirect Close to the window behind the panel.
        if (!restore_key_valid
            && (focus == this->window || (information_panel && focus == information_panel->windowHandle())))
        {
            key_window = focus;
        }
        updateWindowActions();
    });
    updateWindowActions();
    if (!export_menus)
    {
        return;
    }

#ifdef HAVE_DBUS
    menu_path = QStringLiteral("/org/darwinism/SystemInformation/Window1");
    // Create and publish the D-Bus object now. The compositor address is sent
    // only after the QML window has a native surface.
    publishMenus();
    connect(window, &QWindow::visibleChanged, this, [this](bool) { publishMenus(); });
    connect(window, &QWindow::visibilityChanged, this, [this](QWindow::Visibility) { publishMenus(); });
    connect(window, &QQuickWindow::sceneGraphInitialized, this, [this]() { publishMenus(); });
    // A surface can appear after the first visible notification. These are the
    // same bounded retries the shell uses when it asks for a window's menu.
    for (int delay : {0, 150, 400, 1000, 3000})
    {
        QTimer::singleShot(delay, this, [this]() { publishMenus(); });
    }
#endif
}

AboutMenus::~AboutMenus()
{
    delete bar;
}

QString AboutMenus::applicationMenuName(const QVariantMap& settings, const QString& desktop_id)
{
    const QVariantMap config = settings.value(QStringLiteral("config")).toMap();
    const QString chosen = config.value(QStringLiteral("app_names")).toMap().value(desktop_id).toString().trimmed();
    if (!chosen.isEmpty())
    {
        return chosen;
    }
    const QVariantMap theme = settings.value(QStringLiteral("theme")).toMap();
    const QString themed = theme.value(QStringLiteral("apps")).toMap()
                               .value(QStringLiteral("names")).toMap().value(desktop_id).toString().trimmed();
    if (!themed.isEmpty())
    {
        return themed;
    }
    return desktop_id == QLatin1String("darwinism-about-classic") ? QStringLiteral("About This Mac")
                                                                  : QStringLiteral("System Information");
}

QString AboutMenus::word(const char* key, const char* fallback) const
{
    const QVariantMap words = settings.value(QStringLiteral("config")).toMap()
                                  .value(QStringLiteral("system_information")).toMap()
                                  .value(QStringLiteral("words")).toMap();
    const QString said = words.value(QLatin1String(key)).toString();
    return said.isEmpty() ? QString::fromUtf8(fallback) : said;
}

QAction* AboutMenus::item(QMenu* menu, const QString& name, const QKeySequence& shortcut,
    std::function<void()> action)
{
    QAction* entry = menu->addAction(name);
    if (!shortcut.isEmpty())
    {
        entry->setShortcut(shortcut);
        entry->setShortcutContext(Qt::WindowShortcut);
    }
    if (action)
    {
        connect(entry, &QAction::triggered, this, [action]() { action(); });
    }
    else
    {
        entry->setEnabled(false);
    }
    return entry;
}

void AboutMenus::raiseWindow()
{
    if (window->windowState() == Qt::WindowMinimized)
    {
        window->showNormal();
    }
    else
    {
        window->show();
    }
    window->raise();
    window->requestActivate();
}

bool AboutMenus::panelIsKey() const
{
    // Actual application focus wins over the cached target. The cache is only
    // a fallback while a shell menu owns focus and no app window is key.
    QWindow* focus = QGuiApplication::focusWindow();
    if (focus == window)
    {
        return false;
    }
    if (information_panel && focus == information_panel->windowHandle())
    {
        return true;
    }
    return information_panel && key_window == information_panel->windowHandle();
}

void AboutMenus::closeTarget()
{
    // AppKit sends Close through the responder chain. For the standard About
    // panel that means the panel, not the tabbed window behind it.
    if (panelIsKey())
    {
        information_panel->close();
    }
    else
    {
        window->close();
    }
}

void AboutMenus::minimizeTarget()
{
    // The About panel has no miniaturize button or zoom state.
    if (!panelIsKey())
    {
        window->showMinimized();
    }
}

bool AboutMenus::storageTabIsKey() const
{
    return !panelIsKey() && window->property("mavericksStorageResizable").toBool();
}

void AboutMenus::storageTabChanged()
{
    ++storage_zoom_generation;
    storage_zoomed = false;
    storage_zoom_pending = false;
    storage_restore_height = 0;
    storage_zoom_height = 0;
    storage_restore_frame = {};
    storage_zoom_frame = {};
    storage_pending_restore_frame = {};
    storage_pending_zoom_frame = {};
    storage_previous_zoom_height = 0;
    updateWindowActions();
}

bool AboutMenus::storageRequestIsCurrent(quint64 generation) const
{
    return storage_zoom_pending && storage_pending_generation == generation
        && storage_zoom_generation == generation && storageTabIsKey();
}

void AboutMenus::zoomTarget()
{
    // AppKit zooms the resizable Storage window vertically; it does not make
    // the window full-screen. Wayfire ignores fixed width constraints for
    // showMaximized(), so ask it for a vertical-only configure instead.
    if (!storageTabIsKey() || (!storage_zoomed && window->height() >= window->maximumHeight()))
    {
        return;
    }
    if (compositor
        || (QGuiApplication::platformName().startsWith(QLatin1String("wayland"))
            && qEnvironmentVariableIsSet("WAYFIRE_SOCKET")))
    {
        zoomStorageWithCompositor();
        return;
    }

    // Offscreen and platforms where the client can resize its own window.
    const bool qml_zoom = window->metaObject()->indexOfProperty("mavericksStorageZoomHeight") >= 0;
    if (storage_zoomed && window->height() != storage_zoom_height)
    {
        storage_zoomed = false;
        storage_zoom_height = 0;
    }
    if (storage_zoomed)
    {
        const int restored_height = storage_restore_height > 0 ? storage_restore_height : window->minimumHeight();
        storage_zoomed = false;
        storage_zoom_height = 0;
        storage_restore_height = 0;
        if (qml_zoom)
        {
            window->setProperty("mavericksStorageZoomHeight", 0);
        }
        window->resize(window->width(), restored_height);
        return;
    }

    const QScreen* screen = window->screen();
    if (!screen)
    {
        return;
    }
    const int frame_height = qMax(0, window->frameGeometry().height() - window->height());
    const int available_height = qBound(window->minimumHeight(),
        screen->availableGeometry().height() - frame_height, window->maximumHeight());
    storage_restore_height = window->height();
    storage_zoom_height = available_height;
    storage_zoomed = true;
    if (qml_zoom)
    {
        window->setProperty("mavericksStorageZoomHeight", 0);
        window->setProperty("mavericksStorageZoomHeight", storage_zoom_height);
    }
    window->resize(window->width(), storage_zoom_height);
}

void AboutMenus::zoomStorageWithCompositor()
{
    if (storage_zoom_pending || !storageTabIsKey())
    {
        return;
    }
    const quint64 generation = ++storage_zoom_generation;
    storage_pending_generation = generation;
    storage_zoom_pending = true;
    if (!compositor)
    {
        compositor = new CompositorSocket(this);
        connect(compositor, &CompositorSocket::connected, this, [this]() {
            if (storage_zoom_pending)
            {
                storage_zoom_pending = false;
                zoomStorageWithCompositor();
            }
        });
        connect(compositor, &CompositorSocket::disconnected, this, [this]() {
            storage_zoom_pending = false;
        });
    }
    if (!compositor->isConnected())
    {
        if (!compositor->isConnecting())
        {
            compositor->open();
        }
        return;
    }

    QTimer::singleShot(2000, this, [this, generation]() {
        if (storage_zoom_pending && storage_pending_generation == generation)
        {
            storage_zoom_pending = false;
            qWarning() << "darwinism-about: timed out waiting for Storage zoom";
        }
    });
    compositor->request(QStringLiteral("window-rules/list-views"), {}, [this, generation](const QJsonObject& answer) {
        if (!storageRequestIsCurrent(generation))
        {
            return;
        }
        QJsonObject current;
        const QJsonArray views = answer.value(QStringLiteral("list")).toArray();
        for (const QJsonValue& value : views)
        {
            const QJsonObject candidate = value.toObject();
            if (candidate.value(QStringLiteral("pid")).toInt() == QCoreApplication::applicationPid()
                && candidate.value(QStringLiteral("app-id")).toString() == QGuiApplication::desktopFileName()
                && candidate.value(QStringLiteral("title")).toString() == window->title()
                && candidate.value(QStringLiteral("mapped")).toBool())
            {
                current = candidate;
                break;
            }
        }
        if (current.isEmpty())
        {
            storage_zoom_pending = false;
            return;
        }
        storage_view_id = current.value(QStringLiteral("id")).toInt();
        const bool restore = storage_zoomed
            && geometryNear(storage_zoom_frame.value(QStringLiteral("geometry")), current.value(QStringLiteral("geometry")));
        if (restore)
        {
            const QJsonObject frame = storage_restore_frame;
            storage_zoomed = false;
            storage_zoom_frame = {};
            storage_restore_frame = {};
            configureStorageFrame(frame, generation);
            return;
        }

        // A genuine manual resize creates a new restore point. Rounded
        // compositor coordinates within one pixel still count as the zoom.
        storage_zoomed = false;
        storage_zoom_frame = {};
        storage_restore_frame = current;
        compositor->request(QStringLiteral("window-rules/list-outputs"), {}, [this, current, generation](const QJsonObject& outputAnswer) {
            if (!storageRequestIsCurrent(generation))
            {
                return;
            }
            QJsonObject workarea;
            const int outputId = current.value(QStringLiteral("output-id")).toInt();
            const QJsonArray outputs = outputAnswer.value(QStringLiteral("list")).toArray();
            for (const QJsonValue& value : outputs)
            {
                const QJsonObject output = value.toObject();
                if (output.value(QStringLiteral("id")).toInt() == outputId)
                {
                    workarea = output.value(QStringLiteral("workarea")).toObject();
                    break;
                }
            }
            if (workarea.isEmpty())
            {
                storage_zoom_pending = false;
                return;
            }

            QJsonObject frame = current;
            QJsonObject geometry = current.value(QStringLiteral("geometry")).toObject();
            const QJsonObject oldGeometry = geometry;
            QJsonObject base = current.value(QStringLiteral("base-geometry")).toObject();
            const double decoration = qMax(0.0, oldGeometry.value(QStringLiteral("height")).toDouble()
                - base.value(QStringLiteral("height")).toDouble());
            geometry[QStringLiteral("x")] = workarea.value(QStringLiteral("x")).toDouble()
                + (workarea.value(QStringLiteral("width")).toDouble() - geometry.value(QStringLiteral("width")).toDouble()) / 2.0;
            geometry[QStringLiteral("y")] = workarea.value(QStringLiteral("y"));
            // No higher than the disks need.
            const double height = qMin(workarea.value(QStringLiteral("height")).toDouble(),
                window->maximumHeight() + decoration);
            geometry[QStringLiteral("height")] = height;
            base[QStringLiteral("height")] = height - decoration;
            frame[QStringLiteral("geometry")] = geometry;
            frame[QStringLiteral("base-geometry")] = base;
            storage_zoom_frame = frame;
            storage_zoomed = true;
            configureStorageFrame(frame, generation);
        });
    });
}

void AboutMenus::configureStorageFrame(const QJsonObject& frame, quint64 generation)
{
    if (!compositor || !storageRequestIsCurrent(generation) || storage_view_id < 0)
    {
        if (storage_pending_generation == generation)
        {
            storage_zoom_pending = false;
        }
        return;
    }
    const double contentHeight = frame.value(QStringLiteral("base-geometry")).toObject()
        .value(QStringLiteral("height")).toDouble();
    if (window->metaObject()->indexOfProperty("mavericksStorageZoomHeight") >= 0)
    {
        window->setProperty("mavericksStorageZoomHeight", 0);
        window->setProperty("mavericksStorageZoomHeight", contentHeight);
    }
    const QJsonObject data{
        {QStringLiteral("id"), storage_view_id},
        {QStringLiteral("geometry"), frame.value(QStringLiteral("geometry"))},
    };
    compositor->request(QStringLiteral("window-rules/configure-view"), data, [this, generation](const QJsonObject& answer) {
        if (storage_pending_generation == generation)
        {
            storage_zoom_pending = false;
        }
        if (answer.contains(QStringLiteral("error")))
        {
            qWarning() << "darwinism-about: compositor refused Storage zoom:" << answer;
        }
    });
}

void AboutMenus::hideApplication()
{
    // Hiding can transiently focus the other window while its native surface
    // is being destroyed. Remember the responder-chain target before that.
    restore_panel_key = panelIsKey();
    window->hide();
    if (information_panel)
    {
        information_panel->hide();
    }
}

void AboutMenus::raiseAllWindows()
{
    const bool panel_was_key = panelIsKey();
    if (information_panel && information_panel->isVisible())
    {
        information_panel->raise();
    }
    raiseWindow();
    if (panel_was_key && information_panel)
    {
        information_panel->raise();
        information_panel->activateWindow();
    }
}

void AboutMenus::showAllWindows()
{
    const bool restore_panel = restore_panel_key || panelIsKey();
    restore_panel_key = false;
    if (information_panel)
    {
        information_panel->show();
    }
    raiseAllWindows();
    if (restore_panel && information_panel)
    {
        // Ask once for the pre-Hide key window. Never reassert it with timers:
        // a later user focus choice must win, and panelIsKey() follows the
        // actual focus whenever one of our windows is active.
        information_panel->raise();
        information_panel->activateWindow();
    }
    updateWindowActions();
}

void AboutMenus::updateWindowActions()
{
    if (minimize_action)
    {
        minimize_action->setEnabled(!panelIsKey());
    }
    if (zoom_action)
    {
        zoom_action->setEnabled(storageTabIsKey());
    }
}

void AboutMenus::showInformationAbout()
{
    const QVariantMap information = settings.value(QStringLiteral("config")).toMap()
                                        .value(QStringLiteral("system_information")).toMap();
    const QString icon_name = information.value(QStringLiteral("icon")).toString();
    const QString version = word("about_version", "Version %1").arg(QApplication::applicationVersion());
    AboutPanel* panel = showAboutPanel(nullptr, applicationMenuName(settings, QStringLiteral("darwinism-about")),
        version,
        QIcon::fromTheme(icon_name, QIcon::fromTheme(QStringLiteral("com.apple.SystemProfiler"),
            QIcon::fromTheme(QStringLiteral("preferences-system")))),
        word("about_body", "OS X 10.9's System Profiler, as Darwinism draws it."));
    const QPointer<AboutPanel> guard(panel);
    const bool new_panel = information_panel != panel;
    restore_panel_key = false;
    information_panel = panel;
    if (new_panel)
    {
        panel->installEventFilter(this);
        for (QObject* child : panel->findChildren<QObject*>())
        {
            child->installEventFilter(this);
        }
        connect(panel, &QObject::destroyed, this, [this]() {
            key_window = window;
            restore_panel_key = false;
            updateWindowActions();
        });
    }
    panel->winId();
    key_window = panel->windowHandle();
    updateWindowActions();
    publishPanel(panel->windowHandle());
    for (int delay : {0, 150, 400})
    {
        QTimer::singleShot(delay, this, [this, guard]() {
            if (guard)
            {
                publishPanel(guard->windowHandle());
            }
        });
    }
}

void AboutMenus::buildMenus()
{
    const auto launch = [this](const QStringList& arguments) { launcher->run(arguments); };

    QMenu* application = bar->addMenu(applicationMenuName(settings, QStringLiteral("darwinism-about")));
    item(application, word("menu_about", "About System Information"), QKeySequence(),
        [this]() { showInformationAbout(); });
    application->addSeparator();
    QMenu* services = application->addMenu(word("menu_services", "Services"));
    services->addAction(word("menu_no_services", "No Services Apply"))->setEnabled(false);
    application->addSeparator();
    item(application, word("menu_hide", "Hide System Information"), keys(Qt::NoModifier, Qt::Key_H),
        [this]() { hideApplication(); });
    // Foreign-toplevel Hide Others is not available in this small QML app.
    item(application, word("menu_hide_others", "Hide Others"), keys(Qt::ALT, Qt::Key_H));
    item(application, word("menu_show_all", "Show All"), QKeySequence(), [this]() { showAllWindows(); });
    // The shell appends Quit after this separator. Do not export a second one.
    application->addSeparator();

    QMenu* file = bar->addMenu(word("menu_file", "File"));
    item(file, word("menu_show_report", "Show System Report"), keys(Qt::NoModifier, Qt::Key_N),
        [launch]() { launch({QStringLiteral("darwinism-system-information")}); });
    item(file, word("menu_open", "Open…"), keys(Qt::NoModifier, Qt::Key_O));
    QMenu* recent = file->addMenu(word("menu_open_recent", "Open Recent"));
    item(recent, word("menu_recent_clear", "Clear Menu"), QKeySequence());
    file->addSeparator();
    item(file, word("menu_close", "Close"), keys(Qt::NoModifier, Qt::Key_W), [this]() { closeTarget(); });
    item(file, word("menu_save", "Save…"), QKeySequence::Save);
    file->addSeparator();
    item(file, word("menu_refresh", "Refresh Information"), keys(Qt::NoModifier, Qt::Key_R));
    item(file, word("menu_show_less", "Show Less Information"), QKeySequence());
    file->addSeparator();
    item(file, word("menu_send_to_apple", "Send to Apple…"), QKeySequence());
    item(file, word("menu_speak_serial", "Speak Serial Number"), keys(Qt::NoModifier, Qt::Key_4));
    file->addSeparator();
    item(file, word("menu_print", "Print…"), QKeySequence::Print);

    QMenu* edit = bar->addMenu(word("menu_edit", "Edit"));
    item(edit, word("menu_cut", "Cut"), QKeySequence::Cut);
    item(edit, word("menu_copy", "Copy"), QKeySequence::Copy);
    item(edit, word("menu_paste", "Paste"), QKeySequence::Paste);
    item(edit, word("menu_delete", "Delete"), QKeySequence());
    item(edit, word("menu_select_all", "Select All"), QKeySequence::SelectAll);
    edit->addSeparator();
    QMenu* find = edit->addMenu(word("menu_find", "Find"));
    item(find, word("menu_find_find", "Find…"), keys(Qt::NoModifier, Qt::Key_F));
    item(find, word("menu_find_next", "Find Next"), keys(Qt::NoModifier, Qt::Key_G));
    item(find, word("menu_find_previous", "Find Previous"), keys(Qt::SHIFT, Qt::Key_G));
    item(find, word("menu_find_selection", "Use Selection for Find"), keys(Qt::NoModifier, Qt::Key_E));
    item(find, word("menu_find_jump", "Jump to Selection"), keys(Qt::NoModifier, Qt::Key_J));

    QMenu* window_menu = bar->addMenu(word("menu_window", "Window"));
    minimize_action = item(window_menu, word("menu_minimize", "Minimize"), keys(Qt::NoModifier, Qt::Key_M),
        [this]() { minimizeTarget(); });
    // Storage alone has a resizable height; every other tab and the small
    // About panel have a fixed size.
    zoom_action = item(window_menu, word("menu_zoom", "Zoom"), QKeySequence(),
        [this]() { zoomTarget(); });
    connect(window_menu, &QMenu::aboutToShow, this, [this]() { updateWindowActions(); });
    window_menu->addSeparator();
    item(window_menu, word("menu_about_mac", "About This Mac"), keys(Qt::NoModifier, Qt::Key_I),
        [this]() { restore_panel_key = false; raiseWindow(); });
    item(window_menu, word("menu_network_utility", "Network Utility"), QKeySequence());
    window_menu->addSeparator();
    item(window_menu, word("menu_bring_all", "Bring All to Front"), QKeySequence(), [this]() { raiseAllWindows(); });
    // SPInfoWindowController sets excludedFromWindowsMenu for this window, so
    // there is deliberately no dynamic entry naming the About window itself.

    QMenu* help = bar->addMenu(word("menu_help", "Help"));
    item(help, word("menu_help_page", "System Information Help"), keys(Qt::SHIFT, Qt::Key_Question));
}

bool AboutMenus::eventFilter(QObject* watched, QEvent* event)
{
    bool panel_event = false;
    if (information_panel)
    {
        for (QObject* current = watched; current; current = current->parent())
        {
            if (current == information_panel.data())
            {
                panel_event = true;
                break;
            }
        }
    }
    if ((watched != window && !panel_event) || event->type() != QEvent::KeyPress)
    {
        return false;
    }
    const auto* key = static_cast<QKeyEvent*>(event);
    const int modifiers = int(key->modifiers()
        & (Qt::ControlModifier | Qt::AltModifier | Qt::ShiftModifier | Qt::MetaModifier));
    const QKeySequence sequence(modifiers | int(key->key()));
    if (sequence == keys(Qt::NoModifier, Qt::Key_I))
    {
        restore_panel_key = false;
        raiseWindow();
    }
    else if (sequence == keys(Qt::NoModifier, Qt::Key_N))
    {
        launcher->run({QStringLiteral("darwinism-system-information")});
    }
    else if (sequence == keys(Qt::NoModifier, Qt::Key_W))
    {
        closeTarget();
    }
    else if (sequence == keys(Qt::NoModifier, Qt::Key_M))
    {
        minimizeTarget();
    }
    else if (sequence == keys(Qt::NoModifier, Qt::Key_H))
    {
        hideApplication();
    }
    else if (sequence == keys(Qt::NoModifier, Qt::Key_Q))
    {
        QApplication::closeAllWindows();
    }
    else
    {
        return false;
    }
    return true;
}

void AboutMenus::ensureExporter()
{
#ifdef HAVE_DBUS
    if (!export_menus || menu_path.isEmpty() || exporter)
    {
        return;
    }
    QList<QMenu*> menus;
    for (QAction* top : bar->actions())
    {
        if (top->menu())
        {
            menus.append(top->menu());
        }
    }
    exporter = new DBusMenuExporter(menus, this);
    exporter->publish(menu_path);
#endif
}

void AboutMenus::publishMenus()
{
    ensureExporter();
    if (window->isExposed())
    {
        publishWindow(window);
    }
}

void AboutMenus::publishPanel(QWindow* panel)
{
    if (!panel)
    {
        return;
    }
    ensureExporter();
    publishWindow(panel);
}

void AboutMenus::publishWindow(QWindow* target)
{
#ifdef HAVE_DBUS
    if (!export_menus || !exporter || !target)
    {
        return;
    }
#ifdef HAVE_WAYLAND_APPMENU
    if (QGuiApplication::platformName().startsWith(QLatin1String("wayland")))
    {
        if (!WaylandAppMenu::available())
        {
            return;
        }
        const QDBusConnection session = QDBusConnection::sessionBus();
        const QDBusConnection shell = WaylandAppMenu::shellBus();
        const QStringList published = exporter->property("publishedOn").toStringList();
        if (shell.name() != session.name() && !published.contains(shell.name()))
        {
            exporter->publish(menu_path, shell);
            exporter->setProperty("publishedOn", published + QStringList{shell.name()});
        }
        WaylandAppMenu::publish(target, shell.baseService(), menu_path);
        return;
    }
#endif
    registerX11Menu(target);
#endif
}

void AboutMenus::registerX11Menu(QWindow* target)
{
#ifdef HAVE_DBUS
    QWindow* chosen = target ? target : window;
    const quintptr id = quintptr(chosen->winId());
    if (x11_registered.contains(id) || !export_menus)
    {
        return;
    }
    const QString registrar = QStringLiteral("com.canonical.AppMenu.Registrar");
    const QDBusConnection bus = QDBusConnection::sessionBus();
    if (!registrar_watch)
    {
        registrar_watch = new QDBusServiceWatcher(registrar, bus, QDBusServiceWatcher::WatchForOwnerChange, this);
        connect(registrar_watch, &QDBusServiceWatcher::serviceOwnerChanged, this,
            [this](const QString&, const QString&, const QString& owner) {
                if (owner.isEmpty())
                {
                    x11_registered.clear();
                }
                else
                {
                    publishMenus();
                }
            });
    }
    if (!bus.interface() || !bus.interface()->isServiceRegistered(registrar))
    {
        return;
    }
    QDBusMessage call = QDBusMessage::createMethodCall(registrar, QStringLiteral("/com/canonical/AppMenu/Registrar"),
        registrar, QStringLiteral("RegisterWindow"));
    call << uint(id) << QVariant::fromValue(QDBusObjectPath(menu_path));
    auto* watcher = new QDBusPendingCallWatcher(bus.asyncCall(call), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, id]() {
        if (!watcher->isError())
        {
            x11_registered.insert(id);
        }
        watcher->deleteLater();
    });
#endif
}
