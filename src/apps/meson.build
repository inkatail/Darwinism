# The desktop's own programs. Each is installed into PREFIX/lib/darwinism/bin,
# which the session puts on the PATH; those with a Qt Quick interface read
# their QML from PREFIX/share/darwinism/apps/NAME/qml.

darwinism_bindir = darwinism_libdir / 'bin'

# Hide Others and Show All, by the same foreign-toplevel protocol as the
# desktop's Aqua applications. Not found without the private Qt headers or
# Wayland's development files; the programs then grey those items.
wayland_toplevels = dependency('', required: false)
qt_gui_private = dependency('qt6', modules: ['Gui'], private_headers: true, required: false)
wayland_client = dependency('wayland-client', required: false)
wayland_scanner = find_program('wayland-scanner', required: false)
if qt_gui_private.found() and wayland_client.found() and wayland_scanner.found()
    add_languages('c', native: false)
    toplevel_xml = files('darwin-apps/aqua/protocols/wlr-foreign-toplevel-management-unstable-v1.xml')
    wayland_toplevels = declare_dependency(
        link_with: static_library(
            'wayland-toplevels',
            [
                'darwin-apps/aqua/src/WaylandToplevels.cpp',
                custom_target(
                    'toplevel-header',
                    input: toplevel_xml,
                    output: 'wayland-wlr-foreign-toplevel-client-protocol.h',
                    command: [wayland_scanner, 'client-header', '@INPUT@', '@OUTPUT@'],
                ),
                custom_target(
                    'toplevel-code',
                    input: toplevel_xml,
                    output: 'wayland-wlr-foreign-toplevel-protocol.c',
                    command: [wayland_scanner, 'private-code', '@INPUT@', '@OUTPUT@'],
                ),
            ],
            dependencies: [qt_gui_private, wayland_client],
        ),
        compile_args: '-DHAVE_WAYLAND_TOPLEVELS',
    )
endif

subdir('theme-installer')
subdir('settings')
subdir('system-information')
subdir('setups')
subdir('about')
subdir('app-store')
subdir('installer')
subdir('web-clip')
