# Tells the shell when a shortcut of the front program's menu is pressed.

# Wayfire looks for lib<name>.so, so the name must match the plugin's
# name in metadata/menu-keys.xml.
shared_module(
    'menu-keys',
    ['menu-keys.cpp', 'key-combination.cpp'],
    dependencies: [wayfire, dependency('xkbcommon')],
    cpp_args: wayfire_plugin_args,
    install: true,
    install_dir: wayfire_plugin_dir,
)
install_data('metadata/menu-keys.xml', install_dir: wayfire_metadata_dir)
