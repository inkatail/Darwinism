# System Information, the port of OS X 10.9's SystemProfiler: Qt's ordinary
# widgets, laid out as Mavericks lays its report window out. It draws nothing
# itself: the session makes Qt programs follow the desktop's theme.

moc_sources = qt.compile_moc(
    headers: ['window.hpp'],
    dependencies: qt_widgets,
)

executable(
    'darwinism-system-information',
    ['main.cpp', 'session.cpp', 'report.cpp', 'window.cpp', moc_sources],
    dependencies: [qt_widgets],
    install: true,
    install_dir: darwinism_bindir,
)
