# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.16)
project(WinixExplorerWinixPreview LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(ECM 6.9 CONFIG REQUIRED)
list(APPEND CMAKE_MODULE_PATH "${ECM_MODULE_PATH}")
find_package(Qt6 6.4 CONFIG REQUIRED COMPONENTS Widgets)
include(KDEInstallDirs6)
find_package(KF6Config 6.9 CONFIG REQUIRED)
find_package(KF6CoreAddons 6.9 CONFIG REQUIRED)
find_package(KF6KIO 6.9 CONFIG REQUIRED)
find_package(WinixPreview 0.1 CONFIG REQUIRED)

add_library(winixpreview MODULE winixpreviewplugin.cpp assets/settings.qrc)
set_target_properties(winixpreview PROPERTIES PREFIX "")
target_include_directories(winixpreview PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../../../changes/additions/src/plugins")
target_link_libraries(winixpreview PRIVATE
    Qt6::Widgets KF6::ConfigCore KF6::CoreAddons KF6::KIOWidgets WinixPreview::Widgets
)
install(TARGETS winixpreview DESTINATION "${KDE_INSTALL_QTPLUGINDIR}/winixexplorer")
