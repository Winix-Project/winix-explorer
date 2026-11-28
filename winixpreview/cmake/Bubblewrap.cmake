# SPDX-License-Identifier: GPL-3.0-or-later
# Build the unmodified, checksum-pinned source shipped with this source tree.
include(ExternalProject)
find_program(WINIXPREVIEW_MESON_EXECUTABLE NAMES meson REQUIRED)
find_program(WINIXPREVIEW_NINJA_EXECUTABLE NAMES ninja REQUIRED)
set(bubblewrap_archive "${CMAKE_CURRENT_LIST_DIR}/../vendor/bubblewrap/bubblewrap-0.13.1.tar.xz")
set(bubblewrap_build "${CMAKE_CURRENT_BINARY_DIR}/bubblewrap-build")
set(bubblewrap_executable "${CMAKE_CURRENT_BINARY_DIR}/winixpreview-bwrap")
ExternalProject_Add(winixpreview-bubblewrap
    URL "${bubblewrap_archive}"
    URL_HASH SHA256=0e85c8702248b8dd64144f594147553650cdd0e4c951690345faace79c217c4d
    DOWNLOAD_EXTRACT_TIMESTAMP FALSE
    BINARY_DIR "${bubblewrap_build}"
    CONFIGURE_COMMAND "${CMAKE_COMMAND}" -E env "CC=${CMAKE_C_COMPILER}"
        "${WINIXPREVIEW_MESON_EXECUTABLE}" setup <BINARY_DIR> <SOURCE_DIR>
        --buildtype=release --wrap-mode=nodownload -Db_pie=true
        -Dman=disabled -Dbash_completion=disabled -Dzsh_completion=disabled
        -Dselinux=enabled -Dtests=true
    BUILD_COMMAND "${WINIXPREVIEW_NINJA_EXECUTABLE}" -C <BINARY_DIR>
    INSTALL_COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${bubblewrap_build}/bwrap" "${bubblewrap_executable}"
    BUILD_BYPRODUCTS "${bubblewrap_build}/bwrap" "${bubblewrap_executable}")
install(PROGRAMS "${bubblewrap_executable}" DESTINATION "${CMAKE_INSTALL_LIBEXECDIR}/winixpreview")
install(FILES
    "${CMAKE_CURRENT_LIST_DIR}/../vendor/bubblewrap/COPYING"
    "${CMAKE_CURRENT_LIST_DIR}/../vendor/bubblewrap/COPYING.LIB"
    "${CMAKE_CURRENT_LIST_DIR}/../vendor/bubblewrap/LICENSE"
    "${CMAKE_CURRENT_LIST_DIR}/../vendor/bubblewrap/NOTICE"
    "${CMAKE_CURRENT_LIST_DIR}/../vendor/bubblewrap/source.json"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/doc/winixpreview/bubblewrap")
configure_file("${CMAKE_CURRENT_LIST_DIR}/../packaging/apparmor/winix-preview-bwrap.in"
    "${CMAKE_CURRENT_BINARY_DIR}/winix-preview-bwrap" @ONLY)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/winix-preview-bwrap"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/winixpreview/apparmor")
