# SPDX-License-Identifier: GPL-2.0-or-later
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
add_library(experience-colors STATIC runtime.cpp)
set_target_properties(experience-colors PROPERTIES POSITION_INDEPENDENT_CODE ON EXPORT_NAME Runtime)
add_library(ExperienceColors::Runtime ALIAS experience-colors)
target_include_directories(experience-colors PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/../../changes/additions/src/plugins>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/winixexplorer>)
target_link_libraries(experience-colors PUBLIC Qt6::Widgets KF6::ConfigCore KF6::ColorScheme)
qt_add_resources(color_resources experience_colors.qrc)
target_sources(experience-colors PRIVATE ${color_resources})

install(TARGETS experience-colors EXPORT ExperienceColorsTargets ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR} COMPONENT ExplorerExperience)
install(FILES runtime.h ../../changes/additions/src/plugins/experiencecolors.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/winixexplorer COMPONENT ExplorerExperience)
install(EXPORT ExperienceColorsTargets NAMESPACE ExperienceColors:: DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/ExperienceColors COMPONENT ExplorerExperience)
configure_package_config_file(ExperienceColorsConfig.cmake.in "${CMAKE_CURRENT_BINARY_DIR}/ExperienceColorsConfig.cmake" INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/ExperienceColors)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/ExperienceColorsConfig.cmake" DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/ExperienceColors COMPONENT ExplorerExperience)
