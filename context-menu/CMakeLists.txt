# SPDX-License-Identifier: GPL-2.0-or-later
cmake_minimum_required(VERSION 3.16)
project(WinixExplorerContextMenu VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(ECM 6.9 CONFIG REQUIRED)
list(APPEND CMAKE_MODULE_PATH "${ECM_MODULE_PATH}")
include(KDEInstallDirs6)
find_package(Qt6 6.8 CONFIG REQUIRED COMPONENTS Widgets)
find_package(KF6I18n 6.9 CONFIG REQUIRED)
find_package(KF6KIO 6.9 CONFIG REQUIRED)
find_program(MSGFMT_EXECUTABLE msgfmt REQUIRED)

add_library(context-menu MODULE
    src/contextmenuplugin.cpp
    src/menureview.cpp
    src/menustyle.cpp
    src/officetemplates.cpp
)
set_target_properties(context-menu PROPERTIES PREFIX "")
target_include_directories(context-menu PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../changes/additions/src/plugins")
target_link_libraries(context-menu PRIVATE Qt6::Widgets KF6::I18n KF6::KIOFileWidgets)
qt_add_resources(context-menu context_menu_rules
    PREFIX "/winixexplorer/context-menu"
    BASE src
    FILES
        src/windows-commands.json
        src/icons/application-vnd.ms-excel.svg
        src/icons/application-vnd.ms-powerpoint.svg
        src/icons/application-vnd.ms-word.svg
        src/templates/blank.docx
        src/templates/blank.pptx
        src/templates/blank.xlsx
)
install(TARGETS context-menu DESTINATION "${KDE_INSTALL_QTPLUGINDIR}/winixexplorer" COMPONENT ContextMenu)

file(GLOB menu_catalogs CONFIGURE_DEPENDS "po/*/winixexplorer-context-menu.po")
foreach(catalog IN LISTS menu_catalogs)
    get_filename_component(language_dir "${catalog}" DIRECTORY)
    get_filename_component(language "${language_dir}" NAME)
    set(locale_dir "${CMAKE_CURRENT_BINARY_DIR}/locale/${language}/LC_MESSAGES")
    set(compiled_catalog "${locale_dir}/winixexplorer-context-menu.mo")
    add_custom_command(OUTPUT "${compiled_catalog}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${locale_dir}"
        COMMAND "${MSGFMT_EXECUTABLE}" --check -o "${compiled_catalog}" "${catalog}"
        DEPENDS "${catalog}" VERBATIM)
    add_custom_target(menu_translation_${language} ALL DEPENDS "${compiled_catalog}")
    install(FILES "${compiled_catalog}"
        DESTINATION "${KDE_INSTALL_LOCALEDIR}/${language}/LC_MESSAGES" COMPONENT ContextMenu)
endforeach()
