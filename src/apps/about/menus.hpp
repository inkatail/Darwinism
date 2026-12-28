#pragma once

#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QString>
#include <QVariantMap>

#include <functional>

class QAction;
class AboutPanel;
class QDBusServiceWatcher;
class QEvent;
class QKeySequence;
class QMenu;
class QMenuBar;
class QQuickWindow;
class QWindow;
class DBusMenuExporter;
class CompositorSocket;
class Launcher;

// The menu belonging to System Information.app while its tabbed About This
// Mac window is key. The QML window stays a QQuickWindow; these QMenus are
// exported to the shell rather than shown in a second, hidden widget window.
class AboutMenus : public QObject
{
    Q_OBJECT

  public:
    AboutMenus(QQuickWindow* window, const QVariantMap& settings, const Launcher* launcher,
        bool export_menus = true, CompositorSocket* compositor = nullptr);
    ~AboutMenus() override;

    QMenuBar* menuBar() const { return bar; }
    void publishPanel(QWindow* panel);

    // PanelItems.qml folds the first exported menu only when its title is
    // byte-identical to activeApplicationName. Use the same lookup order:
    // user app_names, theme apps.names, then the original application's name.
    static QString applicationMenuName(const QVariantMap& settings, const QString& desktop_id);

  protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

  private:
    QAction* item(QMenu* menu, const QString& name, const QKeySequence& shortcut,
        std::function<void()> action = {});
    QString word(const char* key, const char* fallback) const;
    void buildMenus();
    void showInformationAbout();
    void ensureExporter();
    void publishMenus();
    void publishWindow(QWindow* target);
    void registerX11Menu(QWindow* target = nullptr);
    void raiseWindow();
    void raiseAllWindows();
    void showAllWindows();
    void hideApplication();
    void closeTarget();
    void minimizeTarget();
    void zoomTarget();
    void prepareCompositor();
    void zoomStorageWithCompositor();
    void configureStorageFrame(const QJsonObject& frame, quint64 generation);
    bool storageRequestIsCurrent(quint64 generation) const;
    bool panelIsKey() const;
    bool storageTabIsKey() const;
    void updateWindowActions();

    QQuickWindow* window;
    const Launcher* launcher;
    QVariantMap settings;
    QMenuBar* bar;
    DBusMenuExporter* exporter = nullptr;
    QDBusServiceWatcher* registrar_watch = nullptr;
    QString menu_path;
    bool export_menus;
    QSet<quintptr> x11_registered;
    QPointer<AboutPanel> information_panel;
    QPointer<QWindow> key_window;
    bool restore_panel_key = false;
    bool restore_key_valid = false;
    bool storage_zoomed = false;
    bool storage_zoom_pending = false;
    int storage_restore_height = 0;
    int storage_zoom_height = 0;
    int storage_view_id = -1;
    QJsonObject storage_restore_frame;
    QJsonObject storage_zoom_frame;
    QJsonObject storage_pending_restore_frame;
    QJsonObject storage_pending_zoom_frame;
    double storage_previous_zoom_height = 0;
    CompositorSocket* compositor = nullptr;
    bool compositor_slots_connected = false;
    QAction* minimize_action = nullptr;
    QAction* zoom_action = nullptr;
    quint64 storage_zoom_generation = 0;
    quint64 storage_pending_generation = 0;

  private slots:
    void storageTabChanged();
};
