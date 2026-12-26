# System Information, the port of OS X 10.9's SystemProfiler: Qt widgets with
# Mavericks' metrics and custom Aqua facets where QStyle differs. The session
# makes the remaining widgets follow the desktop's theme.

qt_printsupport = dependency('qt6', modules: ['PrintSupport'])
qt_text_to_speech = dependency('qt6', modules: ['TextToSpeech'], required: false)
qt_gui_private = dependency('qt6', modules: ['Gui'], private_headers: true, required: false)
wayland_client = dependency('wayland-client', required: false)
wayland_scanner = find_program('wayland-scanner', required: false)

system_information_dependencies = [qt_widgets, qt_printsupport]
system_information_cpp_args = ['-DDARWINISM_VERSION="' + meson.project_version() + '"']
system_information_common_sources = ['session.cpp', 'report.cpp', 'report_text.cpp', 'menu_style.cpp', 'window.cpp']
system_information_menu_resources = qt.compile_resources(sources: 'menu_assets.qrc')
system_information_sources = ['main.cpp'] + system_information_common_sources + system_information_menu_resources
system_information_test_sources = ['../../../tests/test_system_information_window.cpp'] + system_information_common_sources + system_information_menu_resources
if qt_text_to_speech.found()
    system_information_dependencies += qt_text_to_speech
    system_information_cpp_args += '-DHAVE_QT_TEXT_TO_SPEECH'
endif

# Hide Others and Show All use the same foreign-toplevel protocol as the
# desktop's Aqua applications. Keep the local Show All fallback on systems
# without the private Qt headers or Wayland development files.
if qt_gui_private.found() and wayland_client.found() and wayland_scanner.found()
    add_languages('c', native: false)
    toplevel_xml = files('../darwin-apps/aqua/protocols/wlr-foreign-toplevel-management-unstable-v1.xml')
    toplevel_header = custom_target(
        'system-information-toplevel-header',
        input: toplevel_xml,
        output: 'wayland-wlr-foreign-toplevel-client-protocol.h',
        command: [wayland_scanner, 'client-header', '@INPUT@', '@OUTPUT@'],
    )
    toplevel_code = custom_target(
        'system-information-toplevel-code',
        input: toplevel_xml,
        output: 'wayland-wlr-foreign-toplevel-protocol.c',
        command: [wayland_scanner, 'private-code', '@INPUT@', '@OUTPUT@'],
    )
    wayland_sources = [
        '../darwin-apps/aqua/src/WaylandToplevels.cpp',
        toplevel_header,
        toplevel_code,
    ]
    system_information_sources += wayland_sources
    system_information_test_sources += wayland_sources
    system_information_dependencies += [qt_gui_private, wayland_client]
    system_information_cpp_args += '-DHAVE_WAYLAND_TOPLEVELS'
endif

moc_sources = qt.compile_moc(
    headers: ['window.hpp'],
    dependencies: qt_widgets,
)

system_information_executable = executable(
    'darwinism-system-information',
    system_information_sources + [moc_sources],
    dependencies: system_information_dependencies,
    # What the About panel calls this build, as the desktop's own version.
    cpp_args: system_information_cpp_args,
    install: true,
    install_dir: darwinism_bindir,
)

system_information_window_test = executable(
    'test-system-information-window',
    system_information_test_sources + [moc_sources],
    dependencies: system_information_dependencies + [qt_test],
    cpp_args: system_information_cpp_args,
)

# The desktop's entry for this program, as every other program of the desktop
# has one: without it the menu bar has no name to set over the window but the
# one it makes out of the program's id.
install_data(
    'darwinism-system-information.desktop',
    install_dir: get_option('datadir') / 'applications',
)
