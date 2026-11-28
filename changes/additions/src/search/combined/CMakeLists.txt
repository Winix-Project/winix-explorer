# SPDX-License-Identifier: GPL-2.0-or-later
add_library(kio_winixexplorersearch MODULE combinedsearchworker.cpp)
target_link_libraries(kio_winixexplorersearch PRIVATE Qt6::Core KF6::KIOCore KF6::I18n)
set_target_properties(kio_winixexplorersearch PROPERTIES
    PREFIX ""
    OUTPUT_NAME winixexplorersearch
    INSTALL_RPATH ""
    INSTALL_RPATH_USE_LINK_PATH FALSE
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/kf6/kio")
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    install(TARGETS kio_winixexplorersearch LIBRARY DESTINATION lib/winixexplorer/plugins/kf6/kio)
else()
    install(TARGETS kio_winixexplorersearch DESTINATION "${KDE_INSTALL_PLUGINDIR}/kf6/kio")
endif()
