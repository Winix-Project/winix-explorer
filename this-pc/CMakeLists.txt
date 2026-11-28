# SPDX-License-Identifier: GPL-2.0-or-later
cmake_minimum_required(VERSION 3.16)
project(ThisPC VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

find_package(ECM 6.9 CONFIG REQUIRED)
list(APPEND CMAKE_MODULE_PATH "${ECM_MODULE_PATH}")
find_package(Qt6 6.4 CONFIG REQUIRED COMPONENTS DBus Widgets)
include(KDEInstallDirs6)
find_package(KF6Config 6.9 CONFIG REQUIRED)
find_package(KF6Bookmarks 6.9 CONFIG REQUIRED)
find_package(KF6CoreAddons 6.9 CONFIG REQUIRED)
find_package(KF6I18n 6.9 CONFIG REQUIRED)
find_package(KF6IconThemes 6.9 CONFIG REQUIRED)
find_package(KF6KIO 6.9 CONFIG REQUIRED)
find_package(KF6Solid 6.9 CONFIG REQUIRED)
find_package(KF6WidgetsAddons 6.9 CONFIG REQUIRED)

set(WINIXEXPLORER_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../work/source" CACHE PATH "Reconstructed WinixExplorer source directory")
if(NOT EXISTS "${WINIXEXPLORER_SOURCE_DIR}/src/plugins/thispcplugin.h")
    message(FATAL_ERROR "Set WINIXEXPLORER_SOURCE_DIR to the reconstructed WinixExplorer source directory")
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(THISPC_NETWORK_HELPER "${KDE_INSTALL_FULL_LIBEXECDIR}/winixexplorer-network-mount")
    install(PROGRAMS src/storage/networkmounthelper.py DESTINATION "${KDE_INSTALL_LIBEXECDIR}"
        RENAME winixexplorer-network-mount COMPONENT ThisPcNetworkDrives)
    find_path(CRYPTSETUP_INCLUDE_DIR libcryptsetup.h)
    find_library(CRYPTSETUP_LIBRARY NAMES cryptsetup)
    if(CRYPTSETUP_INCLUDE_DIR AND CRYPTSETUP_LIBRARY)
        set(THISPC_CRYPT_HELPER "${KDE_INSTALL_FULL_LIBEXECDIR}/winixexplorer-tcrypt")
        add_executable(winixexplorer-tcrypt src/storage/tcrypthelper.cpp)
        target_include_directories(winixexplorer-tcrypt PRIVATE "${CRYPTSETUP_INCLUDE_DIR}")
        target_link_libraries(winixexplorer-tcrypt PRIVATE Qt6::Core "${CRYPTSETUP_LIBRARY}")
        if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
            target_compile_options(winixexplorer-tcrypt PRIVATE -fstack-protector-strong)
            target_link_options(winixexplorer-tcrypt PRIVATE "LINKER:-z,relro,-z,now")
        endif()
        install(TARGETS winixexplorer-tcrypt RUNTIME DESTINATION "${KDE_INSTALL_LIBEXECDIR}" COMPONENT ThisPcEncryptedVolumes)
    endif()
endif()
configure_file(src/thispcconfig.h.in thispcconfig.h)

add_library(thispcstorage STATIC
    src/storage/driveletters.cpp
    src/storage/driveletterdevices.cpp
    src/storage/foldersettings.cpp
    src/storage/networklocations.cpp
    src/storage/networkmounts.cpp
    src/storage/registeredvolumes.cpp
    src/storage/encryptedvolumehelper.cpp
)
set_target_properties(thispcstorage PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(thispcstorage PUBLIC src PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(thispcstorage PUBLIC Qt6::DBus KF6::ConfigCore KF6::Bookmarks KF6::I18n KF6::KIOFileWidgets KF6::Solid)
target_compile_definitions(thispcstorage PRIVATE TRANSLATION_DOMAIN="winixexplorer")

add_library(thispc MODULE
    src/thispcplugin.cpp
    src/views/thispcview.cpp
    src/views/thispcviewmenus.cpp
    src/views/thispcviewvolumes.cpp
    src/views/thispcitemdelegate.cpp
    src/views/thispcentries.cpp
    src/views/thispcmodel.cpp
    src/views/thispcstorageactions.cpp
    src/views/thispcmenuactions.cpp
    src/views/registeredvolumeproperties.cpp
    src/views/networklocationactions.cpp
    src/views/unknownpartitionactions.cpp
    src/views/driveletterdialog.cpp
)
set_target_properties(thispc PROPERTIES PREFIX "")
target_include_directories(thispc PRIVATE src "${WINIXEXPLORER_SOURCE_DIR}/src")
target_link_libraries(thispc PRIVATE thispcstorage Qt6::Widgets KF6::CoreAddons KF6::IconThemes KF6::WidgetsAddons)
target_compile_definitions(thispc PRIVATE TRANSLATION_DOMAIN="winixexplorer")

add_library(thispcprotocol MODULE src/views/thispcprotocol.cpp)
set_target_properties(thispcprotocol PROPERTIES PREFIX "")
target_link_libraries(thispcprotocol PRIVATE KF6::CoreAddons)

install(TARGETS thispc DESTINATION "${KDE_INSTALL_QTPLUGINDIR}/winixexplorer" COMPONENT ThisPc)
install(TARGETS thispcprotocol DESTINATION "${KDE_INSTALL_QTPLUGINDIR}/kf6/kio" COMPONENT ThisPc)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6Test CONFIG REQUIRED)
    add_executable(driveletterstest tests/driveletterstest.cpp)
    target_link_libraries(driveletterstest PRIVATE thispcstorage Qt6::Test)
    add_test(NAME driveletterstest COMMAND driveletterstest)
    add_executable(thispcmodeltest tests/thispcmodeltest.cpp src/views/thispcmodel.cpp)
    target_include_directories(thispcmodeltest PRIVATE "${WINIXEXPLORER_SOURCE_DIR}/src")
    target_link_libraries(thispcmodeltest PRIVATE thispcstorage Qt6::Test Qt6::Widgets)
    target_compile_definitions(thispcmodeltest PRIVATE TRANSLATION_DOMAIN="winixexplorer")
    add_test(NAME thispcmodeltest COMMAND thispcmodeltest)
    add_executable(thispcmenuactionstest tests/thispcmenuactionstest.cpp src/views/thispcmenuactions.cpp src/views/networklocationactions.cpp src/views/driveletterdialog.cpp)
    target_include_directories(thispcmenuactionstest PRIVATE "${WINIXEXPLORER_SOURCE_DIR}/src")
    target_link_libraries(thispcmenuactionstest PRIVATE thispcstorage Qt6::Test Qt6::Widgets KF6::WidgetsAddons)
    target_compile_definitions(thispcmenuactionstest PRIVATE TRANSLATION_DOMAIN="winixexplorer")
    find_program(DBUS_RUN_SESSION_EXECUTABLE dbus-run-session)
    if(DBUS_RUN_SESSION_EXECUTABLE)
        add_test(NAME thispcmenuactionstest COMMAND "${DBUS_RUN_SESSION_EXECUTABLE}" -- $<TARGET_FILE:thispcmenuactionstest> -platform offscreen)
        add_executable(networklocationactionstest tests/networklocationactionstest.cpp src/views/thispcmenuactions.cpp src/views/networklocationactions.cpp)
        target_include_directories(networklocationactionstest PRIVATE "${WINIXEXPLORER_SOURCE_DIR}/src")
        target_link_libraries(networklocationactionstest PRIVATE thispcstorage Qt6::Test Qt6::Widgets KF6::WidgetsAddons)
        target_compile_definitions(networklocationactionstest PRIVATE TRANSLATION_DOMAIN="winixexplorer")
        add_test(NAME networklocationactionstest COMMAND "${DBUS_RUN_SESSION_EXECUTABLE}" -- $<TARGET_FILE:networklocationactionstest> -platform offscreen)
    endif()
    add_executable(networkmountstest tests/networkmountstest.cpp)
    target_link_libraries(networkmountstest PRIVATE thispcstorage Qt6::Test)
    add_test(NAME networkmountstest COMMAND networkmountstest)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        find_package(Python3 QUIET COMPONENTS Interpreter)
        if(Python3_Interpreter_FOUND)
            add_test(NAME networkmounthelpertest COMMAND "${Python3_EXECUTABLE}" -B
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/networkmounthelpertest.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/src/storage/networkmounthelper.py")
        endif()
    endif()
endif()
