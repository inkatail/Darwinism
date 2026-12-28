# finds out what the machine is made of and starts the programs behind the
# window's buttons; its looks are qml/Main.qml.

qt_gui_private = dependency('qt6', modules: ['Gui'], private_headers: true, required: false)
wayland_client = dependency('wayland-client', required: false)
wayland_scanner = find_program('wayland-scanner', required: false)

qml_install_dir = darwinism_datadir / 'apps' / 'about' / 'qml'
qt_concurrent = dependency('qt6', modules: ['Concurrent'])
about_dependencies = [qt_quick, qt_widgets, qt_concurrent]
about_cpp_args = [
    '-DQML_DIRECTORY="' + (get_option('prefix') / qml_install_dir) + '"',
    '-DHAVE_DBUS',
    '-DDARWINISM_VERSION="' + meson.project_version() + '"',
]
about_menu_sources = [
    'menus.cpp',
    'launcher.cpp',
    'panel.cpp',
    '../darwin-apps/aqua/src/DBusMenuExporter.cpp',
    '../../shell/native/compositor-socket.cpp',
]
about_wayland_sources = []

# Publish the QML window's menus through the same compositor protocol as the
# Aqua apps. A hidden QMenuBar alone would not give the QQuickWindow a surface.
if qt_gui_private.found() and wayland_client.found() and wayland_scanner.found()
    add_languages('c', native: false)
    appmenu_xml = files('../darwin-apps/aqua/protocols/appmenu.xml')
    appmenu_header = custom_target(
        'about-appmenu-header',
        input: appmenu_xml,
        output: 'wayland-appmenu-client-protocol.h',
        command: [wayland_scanner, 'client-header', '@INPUT@', '@OUTPUT@'],
    )
    appmenu_code = custom_target(
        'about-appmenu-code',
        input: appmenu_xml,
        output: 'wayland-appmenu-protocol.c',
        command: [wayland_scanner, 'private-code', '@INPUT@', '@OUTPUT@'],
    )
    about_wayland_sources = [
        '../darwin-apps/aqua/src/WaylandAppMenu.cpp',
        appmenu_header,
        appmenu_code,
    ]
    about_menu_sources += about_wayland_sources
    about_dependencies += [qt_gui_private, wayland_client]
    about_cpp_args += '-DHAVE_WAYLAND_APPMENU'
endif

about_moc_headers = ['launcher.hpp', 'menus.hpp', 'panel.hpp', '../darwin-apps/aqua/src/DBusMenuExporter.h',
    '../../shell/native/compositor-socket.hpp']
moc_sources = qt.compile_moc(
    headers: about_moc_headers + ['machine.hpp', 'wellitem.hpp'],
    dependencies: about_dependencies,
)
about_menu_moc = qt.compile_moc(
    headers: about_moc_headers,
    dependencies: about_dependencies,
)

install_subdir('qml', install_dir: qml_install_dir, strip_directory: true)

executable(
    'darwinism-about',
    ['main.cpp', 'machine.cpp', 'storage_scanner.cpp', 'wellitem.cpp'] + about_menu_sources + [moc_sources],
    dependencies: about_dependencies,
    # Where the program finds its QML files, as installed.
    cpp_args: about_cpp_args,
    install: true,
    install_dir: darwinism_bindir,
)

about_menus_test = executable(
    'test-about-menus',
    ['../../../tests/test_about_menus.cpp'] + about_menu_sources + [about_menu_moc,
        qt.compile_moc(sources: '../../../tests/test_about_menus.cpp', dependencies: about_dependencies + [qt_test]),
    ],
    dependencies: about_dependencies + [qt_test],
    cpp_args: about_cpp_args,
)

test(
    'about-menus',
    about_menus_test,
    env: {'QT_QPA_PLATFORM': 'offscreen'},
    timeout: 120,
)

# The selected tab's well, pixel for pixel against the values CoreUI
# 10.9.5's DrawToolbarItemWell computes (RE_SPEC U2b).
about_well_test = executable(
    'test-about-well',
    ['../../../tests/test_about_well.cpp', 'wellitem.cpp',
        qt.compile_moc(headers: ['wellitem.hpp'], dependencies: about_dependencies),
        qt.compile_moc(sources: '../../../tests/test_about_well.cpp', dependencies: about_dependencies + [qt_test]),
    ],
    dependencies: about_dependencies + [qt_test],
    cpp_args: about_cpp_args,
)

test(
    'about-well',
    about_well_test,
    env: {'QT_QPA_PLATFORM': 'offscreen'},
    timeout: 120,
)

# The Storage category scanner against mocked directory trees (never the
# real root): extension classification, app-bundle and backup-directory
# whole-subtree counting, symlink and other-device skipping.
about_storage_test = executable(
    'test-about-storage',
    ['../../../tests/test_about_storage.cpp', 'storage_scanner.cpp', 'machine.cpp',
        qt.compile_moc(headers: ['machine.hpp'], dependencies: about_dependencies),
        qt.compile_moc(sources: '../../../tests/test_about_storage.cpp', dependencies: about_dependencies + [qt_test]),
    ],
    dependencies: about_dependencies + [qt_test],
    cpp_args: about_cpp_args,
)

test(
    'about-storage',
    about_storage_test,
    timeout: 120,
)

qmltestrunner = find_program('qmltestrunner', '/usr/lib/qt6/bin/qmltestrunner', required: false)
if qmltestrunner.found()
    test(
        'about-separator',
        qmltestrunner,
        args: ['-input', files('../../../tests/tst_about_separator.qml')],
        env: {'QT_QPA_PLATFORM': 'offscreen'},
        timeout: 120,
    )
    # Mavericks.qml loads with and without the tab_well_* keys; the
    # Darwinism.About import resolves to the shim under tests/wellshim.
    test(
        'about-well-load',
        qmltestrunner,
        args: ['-import', meson.current_source_dir() / '../../../tests/wellshim',
            '-input', files('../../../tests/tst_about_well_load.qml')],
        env: {'QT_QPA_PLATFORM': 'offscreen'},
        timeout: 120,
    )
endif
