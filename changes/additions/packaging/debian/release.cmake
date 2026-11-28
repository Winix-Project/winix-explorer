# SPDX-License-Identifier: GPL-2.0-or-later
# AppStream's first release is the shared version/date authority.
set(winix_release_metadata "${CMAKE_SOURCE_DIR}/packaging/debian/org.winix.Explorer.metainfo.xml")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${winix_release_metadata}")
file(READ "${winix_release_metadata}" winix_release_xml)
string(REGEX MATCH "<release[ \t\r\n][^>]*>" winix_current_release "${winix_release_xml}")
if(NOT winix_current_release)
    message(FATAL_ERROR "Winix AppStream metadata has no current release")
endif()
string(REGEX MATCH "version=\"([0-9]+[.][0-9]+[.][0-9]+)\"" winix_release_match "${winix_current_release}")
if(NOT winix_release_match)
    message(FATAL_ERROR "Winix release version must be MAJOR.MINOR.PATCH")
endif()
set(WINIXEXPLORER_RELEASE_VERSION "${CMAKE_MATCH_1}")
