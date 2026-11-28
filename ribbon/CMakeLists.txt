# SPDX-License-Identifier: GPL-2.0-or-later
cmake_minimum_required(VERSION 3.16)
project(Ribbon VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(ECM 6.9 CONFIG REQUIRED)
list(APPEND CMAKE_MODULE_PATH "${ECM_MODULE_PATH}")
include(KDEInstallDirs6)
find_package(Qt6 6.4 CONFIG REQUIRED COMPONENTS Widgets)
find_package(KF6I18n 6.9 CONFIG REQUIRED)
find_package(KF6XmlGui 6.9 CONFIG REQUIRED)
find_package(KF6WidgetsAddons 6.9 CONFIG REQUIRED)
find_package(KF6CoreAddons 6.9 CONFIG REQUIRED)
find_package(KF6Config 6.9 CONFIG REQUIRED)
find_package(KF6ConfigWidgets 6.9 CONFIG REQUIRED)
find_package(KF6KIO 6.9 CONFIG REQUIRED)

add_library(ribbon MODULE
    src/ribbonplugin.cpp
    src/ribbonwindow.cpp
    src/ribboncustomization.cpp
    src/ribboncontext.cpp
    src/ribbontheme.cpp
    src/ribbonpages.cpp
    src/ribbonpage.cpp
    src/ribbonnavigation.cpp
    src/ribbonshare.cpp
    src/ribboncomputer.cpp
    assets/ribbon.qrc
)
set_target_properties(ribbon PROPERTIES PREFIX "")
target_include_directories(ribbon PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../changes/additions/src")
target_link_libraries(ribbon PRIVATE
    Qt6::Widgets KF6::I18n KF6::XmlGui KF6::WidgetsAddons KF6::CoreAddons KF6::KIOWidgets KF6::KIOFileWidgets KF6::ConfigCore KF6::ConfigWidgets
)
install(TARGETS ribbon DESTINATION "${KDE_INSTALL_QTPLUGINDIR}/winixexplorer" COMPONENT Ribbon)
