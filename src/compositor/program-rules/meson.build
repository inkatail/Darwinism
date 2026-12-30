# Which programs hang, and the desktops they are assigned to, for the dock.

# Wayfire looks for lib<name>.so, so the name must match the plugin's
# name in metadata/program-rules.xml.
shared_module(
    'program-rules',
    ['program-rules.cpp'],
    dependencies: [wayfire],
    cpp_args: wayfire_plugin_args,
    install: true,
    install_dir: wayfire_plugin_dir,
)
install_data('metadata/program-rules.xml', install_dir: wayfire_metadata_dir)
