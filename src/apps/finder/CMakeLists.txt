cmake_minimum_required(VERSION 3.16)
project(darwinism-finder VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets)
if(QT_VERSION_MAJOR EQUAL 5 AND Qt5Widgets_VERSION VERSION_LESS 5.15)
    message(FATAL_ERROR "Qt 5.15 or newer is required")
endif()

add_executable(darwinism-finder
    src/main.cpp
    src/Theme.cpp
    src/Glyphs.cpp
    src/FileUtil.cpp
    src/FolderReader.cpp
    src/Models.cpp
    resources/menus.qrc
    src/Groups.cpp
    src/OptionMenu.cpp
    src/Versions.cpp
    src/Burning.cpp
    src/ToolbarSheet.cpp
    src/FileOps.cpp
    src/Views.cpp
    src/Chrome.cpp
    src/Sidebar.cpp
    src/Dialogs.cpp
    src/InfoWindow.cpp
    src/FinderWindow.cpp
    src/Panels.cpp
    src/Preferences.cpp
    src/FilePanel.cpp
    src/CopyProgress.cpp
    src/DesktopMenu.cpp
    src/Volumes.cpp
    src/WindowOrigin.cpp
    src/SmartFolders.cpp
    src/AlbumArt.cpp
    src/Alert.cpp
    src/Convert.cpp
    src/TagActions.cpp
    src/Servers.cpp
    src/Services.cpp
    ../darwin-apps/aqua/src/OverlayScrollBar.cpp
    ../darwin-apps/aqua/src/OverlayScrollBar.h
    ../darwin-apps/aqua/src/PathParts.cpp
    ../darwin-apps/aqua/src/PathParts.h
    ../darwin-apps/aqua/src/SheetMotion.cpp
    ../darwin-apps/aqua/src/SheetMotion.h
)
target_compile_definitions(darwinism-finder PRIVATE
    DARWINISM_FINDER_VERSION="${PROJECT_VERSION}"
    QT_NO_CAST_FROM_ASCII
    QT_DISABLE_DEPRECATED_BEFORE=0x050F00)
target_include_directories(darwinism-finder PRIVATE ../darwin-apps/aqua/src)
target_link_libraries(darwinism-finder PRIVATE Qt${QT_VERSION_MAJOR}::Widgets)

find_package(Qt${QT_VERSION_MAJOR} QUIET COMPONENTS DBus)
if(TARGET Qt${QT_VERSION_MAJOR}::DBus)
    target_sources(darwinism-finder PRIVATE src/DBusService.cpp src/DBusMenuExporter.cpp src/FileChooserPortal.cpp)
    target_compile_definitions(darwinism-finder PRIVATE HAVE_DBUS)
    target_link_libraries(darwinism-finder PRIVATE Qt${QT_VERSION_MAJOR}::DBus)
endif()
if(QT_VERSION_MAJOR EQUAL 6 AND QT_VERSION VERSION_GREATER_EQUAL 6.4)
    find_package(Qt6 QUIET COMPONENTS Network)
endif()
if(TARGET Qt6::Network)
    target_sources(darwinism-finder PRIVATE src/LocalSend.cpp src/AirDropView.cpp)
    target_compile_definitions(darwinism-finder PRIVATE HAVE_AIRDROP)
    target_link_libraries(darwinism-finder PRIVATE Qt6::Network)
else()
    message(STATUS "AirDrop off: it needs Qt 6.4's network module")
endif()
if(QT_VERSION_MAJOR EQUAL 6)
    find_package(Qt6 QUIET COMPONENTS Multimedia)
endif()
if(QT_VERSION_MAJOR EQUAL 6 AND TARGET Qt6::Multimedia)
    target_sources(darwinism-finder PRIVATE src/MediaPreview.cpp)
    target_compile_definitions(darwinism-finder PRIVATE HAVE_MULTIMEDIA)
    target_link_libraries(darwinism-finder PRIVATE Qt6::Multimedia)
else()
    message(STATUS "Playing in previews off: install qt6-multimedia-dev to turn it on")
endif()

find_package(Qt${QT_VERSION_MAJOR} QUIET COMPONENTS GuiPrivate)
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(WAYLAND_CLIENT QUIET IMPORTED_TARGET wayland-client)
endif()
find_program(WAYLAND_SCANNER wayland-scanner)
if(TARGET Qt${QT_VERSION_MAJOR}::DBus AND TARGET Qt${QT_VERSION_MAJOR}::GuiPrivate AND WAYLAND_CLIENT_FOUND AND WAYLAND_SCANNER)
    set(APPMENU_XML ${CMAKE_CURRENT_SOURCE_DIR}/protocols/appmenu.xml)
    set(APPMENU_H ${CMAKE_CURRENT_BINARY_DIR}/wayland-appmenu-client-protocol.h)
    set(APPMENU_C ${CMAKE_CURRENT_BINARY_DIR}/wayland-appmenu-protocol.c)
    add_custom_command(OUTPUT ${APPMENU_H} COMMAND ${WAYLAND_SCANNER} client-header ${APPMENU_XML} ${APPMENU_H} DEPENDS ${APPMENU_XML})
    add_custom_command(OUTPUT ${APPMENU_C} COMMAND ${WAYLAND_SCANNER} private-code ${APPMENU_XML} ${APPMENU_C} DEPENDS ${APPMENU_XML})
    set(TOPLEVEL_XML ${CMAKE_CURRENT_SOURCE_DIR}/../darwin-apps/aqua/protocols/wlr-foreign-toplevel-management-unstable-v1.xml)
    set(TOPLEVEL_H ${CMAKE_CURRENT_BINARY_DIR}/wayland-wlr-foreign-toplevel-client-protocol.h)
    set(TOPLEVEL_C ${CMAKE_CURRENT_BINARY_DIR}/wayland-wlr-foreign-toplevel-protocol.c)
    add_custom_command(OUTPUT ${TOPLEVEL_H} COMMAND ${WAYLAND_SCANNER} client-header ${TOPLEVEL_XML} ${TOPLEVEL_H} DEPENDS ${TOPLEVEL_XML})
    add_custom_command(OUTPUT ${TOPLEVEL_C} COMMAND ${WAYLAND_SCANNER} private-code ${TOPLEVEL_XML} ${TOPLEVEL_C} DEPENDS ${TOPLEVEL_XML})
    enable_language(C)
    target_sources(darwinism-finder PRIVATE
        src/WaylandAppMenu.cpp ${APPMENU_H} ${APPMENU_C}
        ../darwin-apps/aqua/src/WaylandToplevels.cpp ${TOPLEVEL_H} ${TOPLEVEL_C})
    target_include_directories(darwinism-finder PRIVATE
        ${CMAKE_CURRENT_BINARY_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/../darwin-apps/aqua/src)
    target_compile_definitions(darwinism-finder PRIVATE HAVE_WAYLAND_APPMENU)
    target_link_libraries(darwinism-finder PRIVATE Qt${QT_VERSION_MAJOR}::GuiPrivate PkgConfig::WAYLAND_CLIENT)
else()
    message(STATUS "Wayland top-bar menus off: install qt6-base-private-dev, libwayland-dev and libwayland-bin to turn them on")
endif()
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(darwinism-finder PRIVATE -Wall -Wextra)
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(finder-computer-kind-tests tests/ComputerKindTests.cpp)
    target_include_directories(finder-computer-kind-tests PRIVATE src)
    target_link_libraries(finder-computer-kind-tests PRIVATE Qt${QT_VERSION_MAJOR}::Gui)
    add_test(NAME finder-computer-kind COMMAND finder-computer-kind-tests)

    # Finder's own objects without its main().
    add_executable(finder-models-tests tests/ModelsTests.cpp
        "$<FILTER:$<TARGET_OBJECTS:darwinism-finder>,EXCLUDE,/main\\.cpp>")
    target_include_directories(finder-models-tests PRIVATE src)
    target_link_libraries(finder-models-tests PRIVATE $<TARGET_PROPERTY:darwinism-finder,LINK_LIBRARIES>)
    add_test(NAME finder-models COMMAND finder-models-tests)
    set_tests_properties(finder-models PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()

include(GNUInstallDirs)
install(TARGETS darwinism-finder RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES data/darwinism-finder.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES data/darwinism-macintosh-hd.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
if(TARGET Qt${QT_VERSION_MAJOR}::DBus)
    configure_file(data/org.freedesktop.impl.portal.desktop.darwinism.service.in
                   ${CMAKE_CURRENT_BINARY_DIR}/org.freedesktop.impl.portal.desktop.darwinism.service @ONLY)
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/org.freedesktop.impl.portal.desktop.darwinism.service
            DESTINATION ${CMAKE_INSTALL_DATADIR}/dbus-1/services)
    configure_file(data/org.darwinism.Finder.service.in ${CMAKE_CURRENT_BINARY_DIR}/org.darwinism.Finder.service @ONLY)
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/org.darwinism.Finder.service DESTINATION ${CMAKE_INSTALL_DATADIR}/dbus-1/services)
    install(FILES data/darwinism.portal DESTINATION ${CMAKE_INSTALL_DATADIR}/xdg-desktop-portal/portals)
    install(PROGRAMS data/use-finder-panels.py DESTINATION ${CMAKE_INSTALL_BINDIR} RENAME darwinism-use-finder-panels)
endif()
install(CODE "execute_process(COMMAND update-desktop-database \"\$ENV{DESTDIR}${CMAKE_INSTALL_FULL_DATADIR}/applications\" ERROR_QUIET)")
