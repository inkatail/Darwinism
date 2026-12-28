# System Information, the port of OS X 10.9's SystemProfiler: Qt widgets with
# Mavericks' metrics and custom Aqua facets where QStyle differs. The session
# makes the remaining widgets follow the desktop's theme.

qt_printsupport = dependency('qt6', modules: ['PrintSupport'])
qt_text_to_speech = dependency('qt6', modules: ['TextToSpeech'], required: false)

system_information_dependencies = [qt_widgets, qt_printsupport]
system_information_cpp_args = ['-DDARWINISM_VERSION="' + meson.project_version() + '"']
system_information_common_sources = ['session.cpp', 'report.cpp', 'report_text.cpp', 'menu_style.cpp', 'window.cpp',
    '../about/panel.cpp']
system_information_sources = ['main.cpp'] + system_information_common_sources
system_information_test_sources = ['../../../tests/test_system_information_window.cpp'] + system_information_common_sources
if qt_text_to_speech.found()
    system_information_dependencies += qt_text_to_speech
    system_information_cpp_args += '-DHAVE_QT_TEXT_TO_SPEECH'
endif

system_information_dependencies += wayland_toplevels

moc_sources = qt.compile_moc(
    headers: ['window.hpp', '../about/panel.hpp'],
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
