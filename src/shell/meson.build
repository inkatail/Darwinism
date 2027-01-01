# The shell: panel, dock and overlays. Its QML is read by Quickshell at run
# time, so it is installed as it is; only the native module is compiled.

subdir('native')

# The water around a widget that lands on the Dashboard, and the panel's glass.
# Without Qt's shader compiler the shell does without them.
qsb = find_program('qsb', 'qsb-qt6', dirs: [qt_quick.get_variable('libexecdir', default_value: ''),
    qt_quick.get_variable('bindir', default_value: '')], required: false)
if qsb.found()
    foreach shader : ['ripple.frag', 'suck-in.vert', 'suck-in.frag', 'sheet.vert', 'sheet.frag', 'panel-glass.vert', 'panel-glass.frag', 'panel-logo.frag', 'panel-ink.frag']
        custom_target(
            shader.replace('.', '-') + '-shader',
            input: 'shaders' / shader,
            output: shader + '.qsb',
            command: [qsb, '--qt6', '-o', '@OUTPUT@', '@INPUT@'],
            depend_files: 'shaders/panel-glass.glsl',
            install: true,
            install_dir: darwinism_datadir / 'shell' / 'shaders',
        )
    endforeach
endif

install_subdir(
    '.',
    install_dir: darwinism_datadir / 'shell',
    strip_directory: true,
    exclude_directories: ['native', 'shaders'],
    exclude_files: ['meson.build', 'AGENTS.md'],
)
