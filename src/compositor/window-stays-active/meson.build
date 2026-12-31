# Keeps the active window looking active while the desktop has the keyboard.

# Wayfire looks for lib<name>.so, so the name must match the plugin's
# name in metadata/window-stays-active.xml.
shared_module(
    'window-stays-active',
    ['window-stays-active.cpp'],
    dependencies: [wayfire],
    cpp_args: wayfire_plugin_args,
    install: true,
    install_dir: wayfire_plugin_dir,
)
install_data('metadata/window-stays-active.xml', install_dir: wayfire_metadata_dir)
