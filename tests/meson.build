# The tests: the logic that needs no screen, one file per subject.
#
#   meson test -C build

test_sources = '..' / 'src'

cairo = dependency('cairo')

tests = {
    'minimize-geometry': {
        'sources': [test_sources / 'compositor/minimize/warp-geometry.cpp'],
        'include': test_sources / 'compositor/minimize',
        'dependencies': [],
    },
    'recent-documents': {
        'sources': [test_sources / 'apps/darwin-apps/aqua/src/RecentDocuments.cpp'],
        'include': test_sources / 'apps/darwin-apps/aqua/src',
        'dependencies': [qt_widgets],
    },
    'menu-keys': {
        'sources': [test_sources / 'compositor/menu-keys/key-combination.cpp'],
        'include': test_sources / 'compositor/menu-keys',
        'dependencies': [dependency('xkbcommon')],
    },
    'snap-keys': {
        'sources': [test_sources / 'compositor/snap-keys/snap-steps.cpp'],
        'include': test_sources / 'compositor/snap-keys',
        'dependencies': [],
    },
    'shared-edges': {
        'sources': [test_sources / 'compositor/shared-edges/seam-math.cpp'],
        'include': test_sources / 'compositor/shared-edges',
        'dependencies': [],
    },
    'shake-to-find': {
        'sources': [test_sources / 'compositor/shake-to-find/shake-detect.cpp'],
        'include': test_sources / 'compositor/shake-to-find',
        'dependencies': [],
    },
    'theme-file': {
        'sources': [
            test_sources / 'compositor/decoration/theme-file.cpp',
            test_sources / 'compositor/decoration/fill-painter.cpp',
        ],
        'include': test_sources / 'compositor/decoration',
        'dependencies': [tomlplusplus, cairo],
    },
    'keyboard': {
        'sources': [
            test_sources / 'apps/settings/command-text.cpp',
            test_sources / 'apps/settings/shortcut-keys.cpp',
            test_sources / 'apps/settings/keyboard-layouts.cpp',
        ],
        'include': test_sources / 'apps/settings',
        'dependencies': [qt_widgets],
    },
    'panel-modes': {
        'sources': [test_sources / 'apps/settings/panel-modes.cpp'],
        'include': test_sources / 'apps/settings',
        'dependencies': [],
    },
    'icon-theme-names': {
        'sources': [test_sources / 'apps/setups/icon-theme-names.cpp'],
        'include': test_sources / 'apps/setups',
        'dependencies': [qt_widgets],
    },
    'screen-layout': {
        'sources': [test_sources / 'apps/settings/screen-layout.cpp'],
        'include': test_sources / 'apps/settings',
        'dependencies': [],
    },
}

# The menu bar's battery and keyboard helpers of the shell's native module.
panel_services_headers = files(
    test_sources / 'shell/native/compositor-socket.hpp',
    test_sources / 'shell/native/energy-use.hpp',
    test_sources / 'shell/native/keyboard-layouts.hpp',
    test_sources / 'shell/native/window-programs.hpp',
)
qt_network = dependency('qt6', modules: ['Core', 'Network'])
test('panel-services', executable(
    'test-panel-services',
    [
        'test-panel-services.cpp',
        test_sources / 'shell/native/compositor-socket.cpp',
        test_sources / 'shell/native/energy-use.cpp',
        test_sources / 'shell/native/keyboard-layouts.cpp',
        test_sources / 'shell/native/window-programs.cpp',
        qt.compile_moc(headers: panel_services_headers, sources: 'test-panel-services.cpp',
            dependencies: [qt_test, qt_network]),
    ],
    include_directories: include_directories(test_sources / 'shell/native'),
    dependencies: [qt_test, qt_network],
))

# How a program's shortcuts are named for the menu bar: by role, in AppKit's
# modifier order (docs/mavericks-porting.md, "Menu shortcuts").
test(
    'menu-shortcuts',
    executable(
        'test-menu-shortcuts',
        [
            'test-menu-shortcuts.cpp',
            test_sources / 'apps/darwin-apps/aqua/src/DBusMenuExporter.cpp',
            qt.compile_moc(
                headers: files(test_sources / 'apps/darwin-apps/aqua/src/DBusMenuExporter.h'),
                sources: 'test-menu-shortcuts.cpp',
                dependencies: [qt_test, qt_widgets],
            ),
        ],
        include_directories: include_directories(test_sources / 'apps/darwin-apps/aqua/src'),
        dependencies: [qt_test, qt_widgets],
    ),
    env: {'QT_QPA_PLATFORM': 'offscreen'},
    timeout: 120,
)

foreach name, test_parts : tests
    test_file = 'test-' + name + '.cpp'
    executable_file = executable(
        'test-' + name,
        [test_file, test_parts['sources'], qt.compile_moc(sources: test_file, dependencies: qt_test)],
        include_directories: include_directories(test_parts['include']),
        dependencies: [qt_test, test_parts['dependencies']],
        # The shipped themes, for the theme file's test.
        cpp_args: ['-DTHEMES_DIR="' + (meson.project_source_root() / 'data' / 'themes') + '"'],
    )
    test(name, executable_file)
endforeach

node = find_program('node', required: false)
if node.found()
    test('app-grid-order', node, args: [files('test_app_grid_order.js', '../src/shell/AppGridOrder.js')])
    test('authentication-requests', node,
        args: [files('test_authentication_requests.js', '../src/shell/AuthenticationRequests.js')])
endif

python = find_program('python3')
foreach part : [1, 2, 3, 4]
    test(
        'session-config-' + part.to_string(),
        python,
        args: [files('test_session_config.py')],
        env: {
            # Every fourth test, so that they run side by side.
            'TEST_PART': '@0@/4'.format(part),
            'SESSION_SOURCE_DIR': meson.project_source_root() / 'src' / 'session',
            'SHELL_SOURCE_DIR': meson.project_source_root() / 'src' / 'shell',
            'CONFIG_SOURCE_DIR': meson.project_source_root() / 'data' / 'config',
            'THEMES_SOURCE_DIR': meson.project_source_root() / 'data' / 'themes',
            'THEME_DOCS_DIR': meson.project_source_root() / 'docs' / 'themes',
            'LOOKS_SOURCE_DIR': meson.project_source_root() / 'src' / 'apps' / 'theme-installer' / 'backend' / 'looks',
        },
        # Near meson's default limit on a slow machine.
        timeout: 180,
    )
endforeach

test(
    'about-theme',
    python,
    args: [files('test_about_theme.py')],
    env: {
        'ABOUT_THEME_BACKEND_DIR': meson.project_source_root() / 'src' / 'apps' / 'theme-installer' / 'backend',
    },
)

test('asking-program', python, args: [files('test_asking_program.py')])

test(
    'dev-tools',
    python,
    args: [files('test_dev_tools.py')],
    env: {
        'DEV_TOOLS_DIR': meson.project_source_root() / 'dev',
    },
)

# Written for pytest.
pytest = import('python').find_installation('python3', modules: ['pytest'], required: false)
if pytest.found()
    test('today-events', pytest, args: ['-m', 'pytest', '-q', '-p', 'no:cacheprovider', files('test_today_events.py')])
    test('search-contents', pytest, args: ['-m', 'pytest', '-q', '-p', 'no:cacheprovider', files('test_search_contents.py')])
endif

test(
    'app-store',
    python,
    args: [files('test_app_store.py')],
    env: {'APP_STORE_BACKEND_DIR': meson.project_source_root() / 'src' / 'apps' / 'app-store' / 'backend'},
    # It starts a web server per test and takes about half a minute; meson's
    # default is 30 seconds, and the sanitizer builds are slower still.
    timeout: 180,
)

test(
    'system-information',
    python,
    args: [files('test_system_information.py')],
    env: {
      'SYSTEM_INFORMATION_BINARY': system_information_executable.full_path(),
      'SYSTEM_INFORMATION_SOURCE_DIR': meson.project_source_root() / 'src' / 'apps' / 'system-information',
      'CONFIG_SOURCE_DIR': meson.project_source_root() / 'data' / 'config',
    },
    depends: system_information_executable,
    timeout: 120,
)

test(
    'system-information-window',
    system_information_window_test,
    timeout: 120,
)

settings_frame_test = executable(
    'test-settings-frame',
    ['test_settings_frame.cpp', qt.compile_moc(sources: 'test_settings_frame.cpp', dependencies: [qt_test, qt_widgets])],
    include_directories: include_directories('../src/apps/settings'),
    link_with: settings_parts,
    dependencies: [qt_test, qt_widgets, gio],
)

test(
    'settings-frame',
    settings_frame_test,
    env: {
        # The panes ask nothing of the desktop the tests run in.
        'DBUS_SESSION_BUS_ADDRESS': 'unix:path=/nonexistent',
        'DBUS_SYSTEM_BUS_ADDRESS': 'unix:path=/nonexistent',
        'WAYFIRE_SOCKET': '',
        'WAYLAND_DISPLAY': '',
    },
    timeout: 120,
)

confirm_sheet_test = executable(
    'test-confirm-sheet',
    ['test_confirm_sheet.cpp', qt.compile_moc(sources: 'test_confirm_sheet.cpp', dependencies: [qt_test, qt_widgets])],
    include_directories: include_directories('../src/apps/settings'),
    link_with: settings_parts,
    dependencies: [qt_test, qt_widgets, gio],
)

test(
    'confirm-sheet',
    confirm_sheet_test,
    env: {
        'DBUS_SESSION_BUS_ADDRESS': 'unix:path=/nonexistent',
        'DBUS_SYSTEM_BUS_ADDRESS': 'unix:path=/nonexistent',
        'WAYFIRE_SOCKET': '',
        'WAYLAND_DISPLAY': '',
    },
    timeout: 120,
)

# The mode-change decision: which dialog precedes applying a chosen mode.
display_modes_test = executable(
    'test-display-modes',
    ['test_display_modes.cpp', qt.compile_moc(sources: 'test_display_modes.cpp', dependencies: [qt_test, qt_widgets])],
    include_directories: include_directories('../src/apps/settings'),
    link_with: settings_parts,
    dependencies: [qt_test, qt_widgets, gio],
)

test(
    'display-modes',
    display_modes_test,
    env: {
        'DBUS_SESSION_BUS_ADDRESS': 'unix:path=/nonexistent',
        'DBUS_SYSTEM_BUS_ADDRESS': 'unix:path=/nonexistent',
        'WAYFIRE_SOCKET': '',
        'WAYLAND_DISPLAY': '',
    },
    timeout: 120,
)

# The five pictures a high-density screen's size is chosen with.
resolution_buttons_test = executable(
    'test-resolution-buttons',
    ['test_resolution_buttons.cpp', qt.compile_moc(sources: 'test_resolution_buttons.cpp', dependencies: [qt_test, qt_widgets])],
    include_directories: include_directories('../src/apps/settings'),
    link_with: settings_parts,
    dependencies: [qt_test, qt_widgets, gio],
)

test(
    'resolution-buttons',
    resolution_buttons_test,
    env: {
        'DBUS_SESSION_BUS_ADDRESS': 'unix:path=/nonexistent',
        'DBUS_SYSTEM_BUS_ADDRESS': 'unix:path=/nonexistent',
        'WAYFIRE_SOCKET': '',
        'WAYLAND_DISPLAY': '',
    },
    timeout: 120,
)

qmltestrunner = find_program('qmltestrunner', '/usr/lib/qt6/bin/qmltestrunner', required: false)
if qmltestrunner.found()
    # The dock's menus, their Option and Command forms, and its label.
    test(
        'dock-menus',
        qmltestrunner,
        args: ['-input', files('tst_dock_menus.qml')],
        env: {'QT_QPA_PLATFORM': 'offscreen'},
        timeout: 120,
    )
    # The programs' list, read once it has come to rest.
    test(
        'settled-list',
        qmltestrunner,
        args: ['-input', files('tst_settled_list.qml')],
        env: {'QT_QPA_PLATFORM': 'offscreen'},
        timeout: 120,
    )
    # The search's top hit, its sums, and how the kinds share the room.
    test(
        'search',
        qmltestrunner,
        args: ['-input', files('tst_search.qml')],
        env: {'QT_QPA_PLATFORM': 'offscreen'},
        timeout: 120,
    )
    # The shortcuts that light up a menu's title.
    test(
        'menu-key-lists',
        qmltestrunner,
        args: ['-input', files('tst_menu_keys.qml')],
        env: {'QT_QPA_PLATFORM': 'offscreen'},
        timeout: 120,
    )
    # The search of the menus in the Help menu.
    test(
        'menu-search',
        qmltestrunner,
        args: ['-input', files('tst_menu_search.qml')],
        env: {'QT_QPA_PLATFORM': 'offscreen'},
        timeout: 120,
    )
    # The one Quit in the application's menu.
    test(
        'quit-item',
        qmltestrunner,
        args: ['-input', files('tst_quit_item.qml')],
        env: {'QT_QPA_PLATFORM': 'offscreen'},
        timeout: 120,
    )
    # The sums, maps and cards of the Dashboard's widgets.
    test(
        'dashboard-widgets',
        qmltestrunner,
        args: ['-input', files('tst_dashboard_widgets.qml')],
        env: {'QT_QPA_PLATFORM': 'offscreen'},
        timeout: 120,
    )
    # The stacks at the ends of the overview's row of documents.
    test(
        'overview-documents',
        qmltestrunner,
        args: ['-input', files('tst_overview_documents.qml')],
        env: {'QT_QPA_PLATFORM': 'offscreen'},
        timeout: 120,
    )
    # Where Launchpad's icons and one program's windows stand.
    test(
        'overlay-places',
        qmltestrunner,
        args: ['-input', files('tst_overlay_places.qml')],
        env: {'QT_QPA_PLATFORM': 'offscreen'},
        timeout: 120,
    )
    test(
        'entry-names',
        qmltestrunner,
        args: ['-input', files('tst_entry_names.qml')],
        env: {'QT_QPA_PLATFORM': 'offscreen'},
        timeout: 120,
    )
    # How a notification's age is worded.
    test(
        'notification-times',
        qmltestrunner,
        args: ['-input', files('tst_notification_times.qml')],
        env: {'QT_QPA_PLATFORM': 'offscreen'},
        timeout: 120,
    )
    # What the user chose for each program's notifications, and Do Not Disturb.
    test(
        'notification-programs',
        qmltestrunner,
        args: ['-input', files('tst_notification_programs.qml')],
        env: {'QT_QPA_PLATFORM': 'offscreen'},
        timeout: 120,
    )
endif
