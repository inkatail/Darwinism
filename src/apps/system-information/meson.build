# System Information, the port of OS X 10.9's SystemProfiler: Qt's ordinary
# widgets, laid out as Mavericks lays its report window out. It draws nothing
# itself: the session makes Qt programs follow the desktop's theme.

moc_sources = qt.compile_moc(
    headers: ['window.hpp'],
    dependencies: qt_widgets,
)

system_information_executable = executable(
    'darwinism-system-information',
    ['main.cpp', 'session.cpp', 'report.cpp', 'window.cpp', moc_sources],
    dependencies: [qt_widgets],
    # What the About panel calls this build, as the desktop's own version.
    cpp_args: ['-DDARWINISM_VERSION="' + meson.project_version() + '"'],
    install: true,
    install_dir: darwinism_bindir,
)

# The desktop's entry for this program, as every other program of the desktop
# has one: without it the menu bar has no name to set over the window but the
# one it makes out of the program's id.
install_data(
    'darwinism-system-information.desktop',
    install_dir: get_option('datadir') / 'applications',
)
