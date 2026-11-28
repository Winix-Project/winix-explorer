# SPDX-License-Identifier: GPL-2.0-or-later
cmake_minimum_required(VERSION 3.16)
project(ExplorerExperience VERSION 0.3.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(ECM 6.9 CONFIG REQUIRED)
list(APPEND CMAKE_MODULE_PATH "${ECM_MODULE_PATH}")
include(KDEInstallDirs6)
include(ECMQtDeclareLoggingCategory)
find_package(Qt6 6.4 CONFIG REQUIRED COMPONENTS Concurrent Widgets)
find_package(KF6ColorScheme 6.9 CONFIG REQUIRED)
find_package(KF6Config 6.9 CONFIG REQUIRED)
find_package(KF6GuiAddons 6.9 CONFIG REQUIRED)
find_package(KF6I18n 6.9 CONFIG REQUIRED)
find_package(KF6KIO 6.9 CONFIG REQUIRED)
find_package(KF6WidgetsAddons 6.9 CONFIG REQUIRED)

add_subdirectory(colors)

add_library(explorer-experience MODULE
    src/checksumspane.cpp
    src/checksumcalculation.cpp
    src/explorerexperienceplugin.cpp
    src/scrollbarstyle.cpp
    src/windowtitlebar.cpp
    src/settingspage.cpp
    src/samefolderpaste.cpp
)
ki18n_wrap_ui(explorer-experience vendor/kio-checksums/checksumswidget.ui)
target_compile_definitions(explorer-experience PRIVATE TRANSLATION_DOMAIN="kio6")
qt_add_resources(explorer-experience explorer_experience_icons
    PREFIX "/winixexplorer/explorer-experience"
    BASE "assets/icons"
    FILES "assets/icons/folder.svg"
)
set_target_properties(explorer-experience PROPERTIES PREFIX "")
target_include_directories(explorer-experience PRIVATE
    "${CMAKE_CURRENT_BINARY_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/../changes/additions/src/plugins"
)
target_link_libraries(explorer-experience PRIVATE
    Qt6::Concurrent Qt6::Widgets ExperienceColors::Runtime
    KF6::ConfigCore
    KF6::ColorScheme KF6::GuiAddons KF6::I18n KF6::KIOCore KF6::KIOWidgets KF6::WidgetsAddons
)
install(TARGETS explorer-experience DESTINATION "${KDE_INSTALL_QTPLUGINDIR}/winixexplorer" COMPONENT ExplorerExperience)

add_library(explorer-experience-thumbnail MODULE
    vendor/kio-extras-thumbnail/thumbnail.cpp
    vendor/kio-extras-thumbnail/imagefilter.cpp
)
set_target_properties(explorer-experience-thumbnail PROPERTIES PREFIX "" OUTPUT_NAME "thumbnail")
target_compile_definitions(explorer-experience-thumbnail PRIVATE TRANSLATION_DOMAIN="kio6_thumbnail")
target_include_directories(explorer-experience-thumbnail PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(explorer-experience-thumbnail PRIVATE Qt6::Widgets KF6::KIOGui KF6::I18n)
ecm_qt_declare_logging_category(explorer-experience-thumbnail
    HEADER thumbnail-logsettings.h
    IDENTIFIER KIO_THUMBNAIL_LOG
    CATEGORY_NAME kf.kio.workers.thumbnail
)
qt_add_resources(explorer-experience-thumbnail explorer_experience_thumbnail_icons
    PREFIX "/winixexplorer/explorer-experience"
    BASE "assets/icons"
    FILES "assets/icons/folder.svg"
)
install(TARGETS explorer-experience-thumbnail
    DESTINATION "${KDE_INSTALL_QTPLUGINDIR}/winixexplorer/explorer-experience/kf6/kio"
    COMPONENT ExplorerExperience
)
install(FILES
    vendor/kio-extras-thumbnail/LICENSES/BSD-2-Clause.txt
    vendor/kio-extras-thumbnail/LICENSES/LGPL-2.0-or-later.txt
    ../changes/additions/assets/icons/licenses/GPL-3.0.txt
    ../changes/additions/assets/icons/licenses/Win11-AUTHORS.txt
    DESTINATION "${KDE_INSTALL_DATADIR}/winixexplorer/explorer-experience/licenses"
    COMPONENT ExplorerExperience
)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    add_executable(experience-checksum-test src/checksumcalculationtest.cpp src/checksumcalculation.cpp)
    target_link_libraries(experience-checksum-test PRIVATE Qt6::Concurrent Qt6::Test)
    add_test(NAME experience-checksums COMMAND experience-checksum-test)
    set_tests_properties(experience-checksums PROPERTIES TIMEOUT 10)
    add_executable(experience-color-test colors/runtime-test.cpp src/settingspage.cpp)
    target_include_directories(experience-color-test PRIVATE src)
    target_link_libraries(experience-color-test PRIVATE ExperienceColors::Runtime Qt6::Test KF6::I18n KF6::WidgetsAddons)
    add_test(NAME experience-colors COMMAND experience-color-test)
    add_executable(experience-scrollbar-test src/scrollbarstyletest.cpp src/scrollbarstyle.cpp)
    target_include_directories(experience-scrollbar-test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../changes/additions/src/plugins")
    target_link_libraries(experience-scrollbar-test PRIVATE ExperienceColors::Runtime Qt6::Test KF6::GuiAddons)
    add_test(NAME experience-scrollbars COMMAND experience-scrollbar-test)
    add_executable(experience-tab-test src/tabstyletest.cpp src/scrollbarstyle.cpp src/settingspage.cpp)
    target_include_directories(experience-tab-test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../changes/additions/src/plugins")
    target_link_libraries(experience-tab-test PRIVATE ExperienceColors::Runtime Qt6::Test KF6::GuiAddons KF6::I18n KF6::WidgetsAddons)
    add_test(NAME experience-tabs COMMAND experience-tab-test)
endif()
