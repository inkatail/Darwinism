add_library(darwinism-aqua STATIC
    src/AquaTheme.cpp
    src/AquaPaint.cpp
    src/AquaStyle.cpp
    src/OverlayScrollBar.cpp
    src/AquaWindow.cpp
    src/AquaWidgets.cpp
    src/SheetMotion.cpp
    src/AquaApp.cpp
    src/AquaPopUp.cpp
    src/AquaArt.cpp
    src/PathParts.cpp
    src/AquaFileDialog.cpp
    src/RecentDocuments.cpp
)
target_include_directories(darwinism-aqua PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(darwinism-aqua PUBLIC Qt6::Widgets Qt6::Network)
target_compile_definitions(darwinism-aqua PRIVATE QT_NO_CAST_FROM_ASCII)
if(TARGET Qt6::DBus)
    target_sources(darwinism-aqua PRIVATE src/DBusMenuExporter.cpp)
    target_compile_definitions(darwinism-aqua PUBLIC HAVE_DBUS)
    target_link_libraries(darwinism-aqua PUBLIC Qt6::DBus)
endif()
if(PkgConfig_FOUND)
    pkg_check_modules(WAYLAND_CLIENT QUIET IMPORTED_TARGET wayland-client)
endif()
find_program(WAYLAND_SCANNER wayland-scanner)
if(TARGET Qt6::DBus AND TARGET Qt6::GuiPrivate AND WAYLAND_CLIENT_FOUND AND WAYLAND_SCANNER)
    set(APPMENU_XML ${CMAKE_CURRENT_SOURCE_DIR}/protocols/appmenu.xml)
    set(APPMENU_H ${CMAKE_CURRENT_BINARY_DIR}/wayland-appmenu-client-protocol.h)
    set(APPMENU_C ${CMAKE_CURRENT_BINARY_DIR}/wayland-appmenu-protocol.c)
    add_custom_command(OUTPUT ${APPMENU_H} COMMAND ${WAYLAND_SCANNER} client-header ${APPMENU_XML} ${APPMENU_H} DEPENDS ${APPMENU_XML})
    add_custom_command(OUTPUT ${APPMENU_C} COMMAND ${WAYLAND_SCANNER} private-code ${APPMENU_XML} ${APPMENU_C} DEPENDS ${APPMENU_XML})
    enable_language(C)
    set(TOPLEVEL_XML ${CMAKE_CURRENT_SOURCE_DIR}/protocols/wlr-foreign-toplevel-management-unstable-v1.xml)
    set(TOPLEVEL_H ${CMAKE_CURRENT_BINARY_DIR}/wayland-wlr-foreign-toplevel-client-protocol.h)
    set(TOPLEVEL_C ${CMAKE_CURRENT_BINARY_DIR}/wayland-wlr-foreign-toplevel-protocol.c)
    add_custom_command(OUTPUT ${TOPLEVEL_H} COMMAND ${WAYLAND_SCANNER} client-header ${TOPLEVEL_XML} ${TOPLEVEL_H} DEPENDS ${TOPLEVEL_XML})
    add_custom_command(OUTPUT ${TOPLEVEL_C} COMMAND ${WAYLAND_SCANNER} private-code ${TOPLEVEL_XML} ${TOPLEVEL_C} DEPENDS ${TOPLEVEL_XML})
    target_sources(darwinism-aqua PRIVATE src/WaylandAppMenu.cpp ${APPMENU_H} ${APPMENU_C}
                   src/WaylandToplevels.cpp ${TOPLEVEL_H} ${TOPLEVEL_C})
    target_include_directories(darwinism-aqua PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
    target_compile_definitions(darwinism-aqua PUBLIC HAVE_WAYLAND_APPMENU)
    target_link_libraries(darwinism-aqua PUBLIC Qt6::GuiPrivate PkgConfig::WAYLAND_CLIENT)
else()
    message(STATUS "Wayland top-bar menus off: install qt6-base-private-dev, libwayland-dev and libwayland-bin")
endif()
set_target_properties(darwinism-aqua PROPERTIES POSITION_INDEPENDENT_CODE ON)

if(BUILD_TESTING)
    add_executable(aqua-overlay-scroll-bar-tests tests/OverlayScrollBarTests.cpp)
    target_link_libraries(aqua-overlay-scroll-bar-tests PRIVATE darwinism-aqua Qt6::Widgets)
    add_test(NAME aqua-overlay-scroll-bar COMMAND aqua-overlay-scroll-bar-tests)
    set_tests_properties(aqua-overlay-scroll-bar PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    add_executable(aqua-path-parts-tests tests/PathPartsTests.cpp)
    target_link_libraries(aqua-path-parts-tests PRIVATE darwinism-aqua Qt6::Widgets)
    add_test(NAME aqua-path-parts COMMAND aqua-path-parts-tests)
    set_tests_properties(aqua-path-parts PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    add_executable(aqua-sheet-motion-tests tests/SheetMotionTests.cpp)
    target_link_libraries(aqua-sheet-motion-tests PRIVATE darwinism-aqua Qt6::Widgets)
    add_test(NAME aqua-sheet-motion COMMAND aqua-sheet-motion-tests)
    set_tests_properties(aqua-sheet-motion PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()
