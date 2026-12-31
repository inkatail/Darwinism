find_package(PkgConfig REQUIRED)
pkg_check_modules(VTERM REQUIRED IMPORTED_TARGET vterm)
find_package(Qt6 REQUIRED COMPONENTS PrintSupport)

add_executable(darwinism-terminal
    src/main.cpp
    src/Profiles.cpp
    src/TermView.cpp
    src/TermWindow.cpp
    src/Prefs.cpp)
target_link_libraries(darwinism-terminal PRIVATE PkgConfig::VTERM Qt6::PrintSupport util)
darwinism_app(darwinism-terminal)
install(FILES data/darwinism-terminal.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)

if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    add_executable(terminal-menu-tests
        tests/TermMenuTests.cpp
        src/Profiles.cpp
        src/TermView.cpp
        src/TermWindow.cpp
        src/Prefs.cpp)
    target_include_directories(terminal-menu-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_compile_definitions(terminal-menu-tests PRIVATE QT_NO_CAST_FROM_ASCII DARWINISM_APPS_VERSION="${PROJECT_VERSION}")
    target_link_libraries(terminal-menu-tests PRIVATE darwinism-aqua PkgConfig::VTERM Qt6::PrintSupport Qt6::Test util)
    add_test(NAME terminal-menus COMMAND terminal-menu-tests)
    set_tests_properties(terminal-menus PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;XDG_CONFIG_HOME=/tmp/darwinism-terminal-test/config;XDG_CACHE_HOME=/tmp/darwinism-terminal-test/cache")
endif()
