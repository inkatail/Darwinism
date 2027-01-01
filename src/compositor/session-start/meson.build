# The desktop's first appearance, growing out of the login window.

# Wayfire looks for lib<name>.so, so the name must match the plugin's
# name in metadata/session-start.xml.
shared_module(
    'session-start',
    ['session-start.cpp', '../glow/glow.cpp'],
    dependencies: [wayfire],
    cpp_args: wayfire_plugin_args,
    install: true,
    install_dir: wayfire_plugin_dir,
)
install_data('metadata/session-start.xml', install_dir: wayfire_metadata_dir)
