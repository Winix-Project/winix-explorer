# SPDX-License-Identifier: GPL-3.0-or-later
execute_process(COMMAND "${BWRAP_EXECUTABLE}" --version
    RESULT_VARIABLE result OUTPUT_VARIABLE version ERROR_VARIABLE error
    OUTPUT_STRIP_TRAILING_WHITESPACE)
if(NOT result EQUAL 0 OR NOT version STREQUAL "bubblewrap 0.13.1")
    message(FATAL_ERROR "Unexpected private sandbox version: ${version} (${result}; ${error})")
endif()
message(STATUS "Private sandbox: ${version}")
