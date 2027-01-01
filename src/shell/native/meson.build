# The shell's native QML module, "Shell.Native": the few things the shell
# needs that QML cannot do by itself.

# Private headers: icon-files.cpp uses Qt's internal icon lookup.
qt_native = dependency('qt6', modules: ['Core', 'DBus', 'Gui', 'Network', 'Qml', 'Quick'],
    private_headers: true)

moc_sources = qt.compile_moc(
    headers: [
        'active-window.hpp',
        'application-menu.hpp',
        'bluetooth-agent.hpp',
        'compositor-socket.hpp',
        'desktop-aside.hpp',
        'desktops.hpp',
        'energy-use.hpp',
        'file-kind.hpp',
        'file-moment.hpp',
        'folder-contents.hpp',
        'folder-watch.hpp',
        'held-keys.hpp',
        'menu-keys.hpp',
        'program-rules.hpp',
        'icon-files.hpp',
        'keyboard-layouts.hpp',
        'launcher-badges.hpp',
        'lid-watch.hpp',
        'main-screen.hpp',
        'menu-registrar.hpp',
        'overview-gesture.hpp',
        'plugin.hpp',
        'recent-items.hpp',
        'running-apps.hpp',
        'screen-mirroring.hpp',
        'session-watch.hpp',
        'shortcut-pause.hpp',
        'sound-pack.hpp',
        'window-attention.hpp',
        'window-pictures.hpp',
        'window-programs.hpp',
    ],
    dependencies: qt_native,
)

module_dir = darwinism_libdir / 'qml' / 'Shell' / 'Native'

shared_module(
    'shellnative',
    [
        'active-window.cpp',
        'application-menu.cpp',
        'bluetooth-agent.cpp',
        'compositor-socket.cpp',
        'desktop-aside.cpp',
        'desktops.cpp',
        'energy-use.cpp',
        'file-kind.cpp',
        'file-moment.cpp',
        'folder-contents.cpp',
        'folder-watch.cpp',
        'held-keys.cpp',
        'menu-keys.cpp',
        'program-rules.cpp',
        'icon-files.cpp',
        'keyboard-layouts.cpp',
        'launcher-badges.cpp',
        'lid-watch.cpp',
        'main-screen.cpp',
        'menu-registrar.cpp',
        'overview-gesture.cpp',
        'plugin.cpp',
        'recent-items.cpp',
        'running-apps.cpp',
        'screen-mirroring.cpp',
        'session-watch.cpp',
        'shortcut-pause.cpp',
        'sound-pack.cpp',
        'window-attention.cpp',
        'window-picture-provider.cpp',
        'window-pictures.cpp',
        'window-programs.cpp',
        moc_sources,
    ],
    dependencies: [qt_native, librsvg],
    install: true,
    install_dir: module_dir,
)

install_data('qmldir', install_dir: module_dir)
