# darwinism-web-clip: the page behind the Dashboard's Web Clip. Not built
# without Qt WebEngine; the widget then says so.

qt_web_engine = dependency('qt6', modules: ['WebEngineQuick'], required: false)
if qt_web_engine.found()
    web_clip_qml_dir = darwinism_datadir / 'apps' / 'web-clip' / 'qml'
    install_subdir('qml', install_dir: web_clip_qml_dir, strip_directory: true)
    executable(
        'darwinism-web-clip',
        ['main.cpp', qt.compile_moc(sources: 'main.cpp', dependencies: [qt_quick, qt_web_engine])],
        dependencies: [qt_quick, qt_web_engine],
        cpp_args: ['-DQML_DIRECTORY="' + (get_option('prefix') / web_clip_qml_dir) + '"'],
        install: true,
        install_dir: darwinism_bindir,
    )
endif
