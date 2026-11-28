cmake_minimum_required(VERSION 3.16)
project(WinixExplorerKdeNetwork VERSION 6.3.6 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

find_package(ECM 6.0 REQUIRED NO_MODULE)
list(PREPEND CMAKE_MODULE_PATH "${KIO_EXTRAS_SOURCE}/cmake" ${ECM_MODULE_PATH})
include(KDEInstallDirs)
include(ECMQtDeclareLoggingCategory)
include(CMakePushCheckState)
include(FeatureSummary)

find_package(Qt6 6.5 REQUIRED COMPONENTS DBus Network Widgets)
find_package(KF6 6.0 REQUIRED COMPONENTS Codecs Config CoreAddons DBusAddons DNSSD I18n KIO)
find_package(KDSoap-qt6 REQUIRED CONFIG)
find_package(Samba REQUIRED)

set(WITH_SHAREDMIMEINFO OFF)
configure_file("${KIO_EXTRAS_SOURCE}/config-runtime.h.cmake" config-runtime.h)
include_directories("${CMAKE_CURRENT_BINARY_DIR}")
add_subdirectory("${KIO_EXTRAS_SOURCE}/smb" smb)
set_target_properties(kio_smb PROPERTIES PREFIX "")

add_subdirectory("${PLASMA_DESKTOP_SOURCE}/knetattach" knetattach)
