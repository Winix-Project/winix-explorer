cmake_minimum_required(VERSION 3.25)
project(WinixPreview VERSION 0.1.0 LANGUAGES C CXX)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_INSTALL_RPATH "$ORIGIN;$ORIGIN/../${CMAKE_INSTALL_LIBDIR}")
option(BUILD_TESTING "Build protocol and integration tests" ON)
option(WINIXPREVIEW_WITH_MAGICK "Use ImageMagick 7 for additional image formats" ON)
option(WINIXPREVIEW_WITH_GHOSTSCRIPT "Build optional in-sandbox EPS rendering" ON)
option(WINIXPREVIEW_WITH_DOCBOSS "Build in-sandbox Word document rendering" ON)
option(WINIXPREVIEW_WITH_CALAMINE "Build in-sandbox Excel workbook previews" ON)
option(WINIXPREVIEW_WITH_POWERPOINT "Build in-sandbox PowerPoint slide rendering" ON)
option(WINIXPREVIEW_WITH_KIO "Build SMB and SFTP support in the preview widget" ON)
set(WINIXPREVIEW_PRIVATE_FFMPEG_DIR "" CACHE PATH "Private packaged FFmpeg runtime (worker only)")

include(cmake/Bubblewrap.cmake)

find_package(Qt6 6.6 REQUIRED COMPONENTS Core Concurrent Gui Widgets Multimedia)
find_package(KF6WidgetsAddons 6.2 REQUIRED)
find_path(POPPLER_INCLUDE_DIR poppler-qt6.h PATH_SUFFIXES poppler/qt6 REQUIRED)
find_library(POPPLER_LIBRARY NAMES poppler-qt6 libpoppler-qt6.so.3 REQUIRED)
find_path(ARCHIVE_INCLUDE_DIR archive.h REQUIRED)
find_library(ARCHIVE_LIBRARY NAMES libarchive.so.13 archive REQUIRED)
find_path(SECCOMP_INCLUDE_DIR seccomp.h REQUIRED)
find_library(SECCOMP_LIBRARY NAMES libseccomp.so.2 seccomp REQUIRED)
find_path(SYNTAX_INCLUDE_DIR KSyntaxHighlighting/Repository PATH_SUFFIXES KF6/KSyntaxHighlighting REQUIRED)
find_library(SYNTAX_LIBRARY NAMES KF6SyntaxHighlighting libKF6SyntaxHighlighting.so.6 REQUIRED)
find_path(AV_INCLUDE_DIR libavformat/avformat.h PATH_SUFFIXES ffmpeg ${CMAKE_LIBRARY_ARCHITECTURE} REQUIRED)
find_library(AVFORMAT_LIBRARY NAMES libavformat.so.61 avformat REQUIRED)
find_library(AVCODEC_LIBRARY NAMES libavcodec.so.61 avcodec REQUIRED)
find_library(AVUTIL_LIBRARY NAMES libavutil.so.59 avutil REQUIRED)
find_library(SWSCALE_LIBRARY NAMES libswscale.so.8 swscale REQUIRED)
find_library(SWRESAMPLE_LIBRARY NAMES libswresample.so.5 swresample REQUIRED)
if(WINIXPREVIEW_WITH_GHOSTSCRIPT)
    find_path(GHOSTSCRIPT_INCLUDE_DIR iapi.h PATH_SUFFIXES ghostscript)
    if(NOT GHOSTSCRIPT_INCLUDE_DIR)
        message(STATUS "Ghostscript development headers were not found. EPS preview will be disabled.")
    endif()
endif()
if(WINIXPREVIEW_WITH_MAGICK)
    # The distribution's pkg-config file supplies the matching quantum depth,
    # HDRI definition, include directories and library (Q16 on Debian, Q16HDRI
    # on Fedora). Mixing these definitions changes ImageMagick's public ABI.
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(MAGICK REQUIRED IMPORTED_TARGET MagickWand>=7)
endif()

add_library(winixpreview-core SHARED
    src/markdownmodel.cpp
    src/core/protocol.cpp src/core/session.cpp src/core/options.cpp src/core/settings.cpp
    include/winixpreview/protocol.h include/winixpreview/session.h
    include/winixpreview/options.h include/winixpreview/settings.h)
add_library(WinixPreview::Core ALIAS winixpreview-core)
add_dependencies(winixpreview-core winixpreview-bubblewrap)
target_link_libraries(winixpreview-core PUBLIC Qt6::Core Qt6::Gui PRIVATE Qt6::Concurrent)
target_include_directories(winixpreview-core PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include> $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_compile_definitions(winixpreview-core PRIVATE
    WINIXPREVIEW_LIBEXECDIR="${CMAKE_INSTALL_FULL_LIBEXECDIR}/winixpreview")
set_target_properties(winixpreview-core PROPERTIES EXPORT_NAME Core VERSION ${PROJECT_VERSION} SOVERSION 0)

add_executable(winixpreview-worker
    src/markdownmodel.cpp
    src/worker/main.cpp src/worker/backend.cpp src/worker/backends.cpp src/worker/rendering.cpp
    src/worker/media.cpp src/worker/playback.cpp src/worker/books.cpp src/worker/magick.cpp src/core/protocol.cpp src/core/options.cpp
    src/worker/text.cpp src/worker/image.cpp src/worker/eps.cpp src/worker/pdf.cpp src/worker/markdown.cpp
    src/worker/archive.cpp src/worker/font.cpp src/worker/hex.cpp)
target_link_libraries(winixpreview-worker PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets
    ${POPPLER_LIBRARY} ${ARCHIVE_LIBRARY} ${SECCOMP_LIBRARY} ${SYNTAX_LIBRARY}
    ${AVFORMAT_LIBRARY} ${AVCODEC_LIBRARY} ${AVUTIL_LIBRARY} ${SWSCALE_LIBRARY} ${SWRESAMPLE_LIBRARY})
target_include_directories(winixpreview-worker PRIVATE include)
if(WINIXPREVIEW_PRIVATE_FFMPEG_DIR)
    # DT_RPATH also resolves the private libraries' dependencies. Never export
    # LD_LIBRARY_PATH to the GUI, Qt multimedia plugins, or launched programs.
    set_target_properties(winixpreview-worker PROPERTIES
        INSTALL_RPATH "${WINIXPREVIEW_PRIVATE_FFMPEG_DIR};${CMAKE_INSTALL_FULL_LIBDIR}")
    target_link_options(winixpreview-worker PRIVATE "LINKER:--disable-new-dtags")
endif()
target_include_directories(winixpreview-worker SYSTEM PRIVATE ${POPPLER_INCLUDE_DIR} ${ARCHIVE_INCLUDE_DIR}
    ${SECCOMP_INCLUDE_DIR} ${SYNTAX_INCLUDE_DIR} ${AV_INCLUDE_DIR})
target_compile_definitions(winixpreview-worker PRIVATE WINIXPREVIEW_WITH_MAGICK=$<BOOL:${WINIXPREVIEW_WITH_MAGICK}>)
if(WINIXPREVIEW_WITH_POWERPOINT)
    include(cmake/PowerPoint.cmake)
endif()
if(WINIXPREVIEW_WITH_DOCBOSS)
    find_program(DOCBOSS_CARGO_EXECUTABLE NAMES cargo REQUIRED)
    find_program(DOCBOSS_PATCH_EXECUTABLE NAMES patch REQUIRED)
    find_package(Fontconfig REQUIRED)
    find_package(Threads REQUIRED)
    include(FetchContent)
    set(docboss_source "${CMAKE_CURRENT_SOURCE_DIR}/src/worker/docboss-rust")
    set(docboss_target "${CMAKE_CURRENT_BINARY_DIR}/docboss")
    set(docboss_archive "${docboss_target}/release/libwinixpreview_docboss.a")
    set(docboss_patch "${docboss_source}/font-coverage.patch")
    set(docboss_revision 373b563b7a60d97f875a733da5635d0d15c4839e)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${docboss_patch}")
    file(SHA256 "${docboss_patch}" docboss_patch_hash)
    FetchContent_Declare(docboss
        URL "https://codeload.github.com/4thel00z/docboss/tar.gz/${docboss_revision}"
        URL_HASH SHA256=d155a618e0e1df5b15c7a55053afd3e1150adaa6b2164e0d2f5d201b200cfa3f
        DOWNLOAD_EXTRACT_TIMESTAMP FALSE)
    FetchContent_MakeAvailable(docboss)
    set(docboss_upstream "${docboss_target}/source-${docboss_revision}-${docboss_patch_hash}")
    if(NOT EXISTS "${docboss_upstream}/.patched")
        file(COPY "${docboss_SOURCE_DIR}/" DESTINATION "${docboss_upstream}" PATTERN ".git" EXCLUDE)
        execute_process(COMMAND "${DOCBOSS_PATCH_EXECUTABLE}" --batch --forward -p1 -i "${docboss_patch}"
            WORKING_DIRECTORY "${docboss_upstream}" COMMAND_ERROR_IS_FATAL ANY)
        file(TOUCH "${docboss_upstream}/.patched")
    endif()
    if(NOT WINIXPREVIEW_WITH_CALAMINE)
        configure_file("${docboss_source}/Cargo.toml.in" "${docboss_target}/Cargo.toml" @ONLY)
        configure_file("${docboss_source}/Cargo.lock" "${docboss_target}/Cargo.lock" COPYONLY)
        add_custom_command(OUTPUT "${docboss_archive}"
            COMMAND "${DOCBOSS_CARGO_EXECUTABLE}" build --release --locked
                --manifest-path "${docboss_target}/Cargo.toml" --target-dir "${docboss_target}"
            DEPENDS "${docboss_target}/Cargo.toml" "${docboss_target}/Cargo.lock" "${docboss_source}/lib.rs"
            COMMENT "Building the DocBoss Word renderer"
            VERBATIM)
        add_custom_target(winixpreview-docboss-build DEPENDS "${docboss_archive}")
        add_dependencies(winixpreview-worker winixpreview-docboss-build)
        target_link_libraries(winixpreview-worker PRIVATE "${docboss_archive}")
    endif()
    target_sources(winixpreview-worker PRIVATE src/worker/docboss.cpp src/worker/docboss-fonts.cpp)
    target_compile_definitions(winixpreview-worker PRIVATE WINIXPREVIEW_WITH_DOCBOSS=1)
    target_link_libraries(winixpreview-worker PRIVATE Fontconfig::Fontconfig Threads::Threads ${CMAKE_DL_LIBS} m)
    install(FILES "${docboss_source}/LICENSE-docboss" DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/winixpreview)
endif()
if(WINIXPREVIEW_WITH_CALAMINE)
    include(cmake/Calamine.cmake)
endif()
if(WINIXPREVIEW_WITH_GHOSTSCRIPT AND GHOSTSCRIPT_INCLUDE_DIR)
    target_include_directories(winixpreview-worker SYSTEM PRIVATE ${GHOSTSCRIPT_INCLUDE_DIR})
    target_compile_definitions(winixpreview-worker PRIVATE WINIXPREVIEW_WITH_GHOSTSCRIPT=1)
endif()
if(WINIXPREVIEW_WITH_MAGICK)
    target_link_libraries(winixpreview-worker PRIVATE PkgConfig::MAGICK)
endif()

add_library(winixpreview-widgets SHARED
    src/widgets/markdownview.cpp src/widgets/markdownview.h
    src/widgets/previewwidget.cpp src/widgets/pageview.cpp src/widgets/settingsdialog.cpp src/widgets/settingswidget.cpp src/widgets/playbackview.cpp
    src/widgets/spreadsheetview.cpp src/widgets/spreadsheetview.h src/widgets/textview.cpp src/widgets/textview.h
    include/winixpreview/previewwidget.h include/winixpreview/settingswidget.h src/widgets/pageview.h)
add_library(WinixPreview::Widgets ALIAS winixpreview-widgets)
target_link_libraries(winixpreview-widgets PUBLIC winixpreview-core Qt6::Widgets PRIVATE ${SYNTAX_LIBRARY} KF6::WidgetsAddons Qt6::Multimedia)
target_include_directories(winixpreview-widgets PRIVATE ${SYNTAX_INCLUDE_DIR})
set_target_properties(winixpreview-widgets PROPERTIES EXPORT_NAME Widgets VERSION ${PROJECT_VERSION} SOVERSION 0)
if(WINIXPREVIEW_WITH_KIO)
    find_package(Qt6 REQUIRED COMPONENTS DBus)
    find_package(KF6KIO 6.2 REQUIRED)
    target_sources(winixpreview-widgets PRIVATE src/widgets/remotepreview.cpp src/widgets/remotepreview.h)
    target_link_libraries(winixpreview-widgets PRIVATE KF6::KIOCore Qt6::DBus)
endif()
target_compile_definitions(winixpreview-widgets PRIVATE WINIXPREVIEW_WITH_KIO=$<BOOL:${WINIXPREVIEW_WITH_KIO}>)

find_package(ExperienceColors QUIET CONFIG)
add_executable(winixpreview src/app/main.cpp)
if(ExperienceColors_FOUND)
    target_link_libraries(winixpreview PRIVATE ExperienceColors::Runtime)
    target_compile_definitions(winixpreview PRIVATE WINIXPREVIEW_EXPERIENCE_COLORS=1)
endif()
target_link_libraries(winixpreview PRIVATE winixpreview-widgets)
target_compile_definitions(winixpreview PRIVATE WINIXPREVIEW_WITH_KIO=$<BOOL:${WINIXPREVIEW_WITH_KIO}>)
add_executable(winixpreview-inspect src/app/inspect.cpp)
target_link_libraries(winixpreview-inspect PRIVATE winixpreview-core)

foreach(target winixpreview-core winixpreview-worker winixpreview-widgets winixpreview winixpreview-inspect)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wconversion)
endforeach()

install(TARGETS winixpreview-core winixpreview-widgets EXPORT WinixPreviewTargets
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(TARGETS winixpreview winixpreview-inspect RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(TARGETS winixpreview-worker RUNTIME DESTINATION ${CMAKE_INSTALL_LIBEXECDIR}/winixpreview)
install(DIRECTORY include/winixpreview DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(EXPORT WinixPreviewTargets NAMESPACE WinixPreview:: DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/WinixPreview)
configure_package_config_file(cmake/WinixPreviewConfig.cmake.in ${CMAKE_CURRENT_BINARY_DIR}/WinixPreviewConfig.cmake
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/WinixPreview)
write_basic_package_version_file(${CMAKE_CURRENT_BINARY_DIR}/WinixPreviewConfigVersion.cmake
    VERSION ${PROJECT_VERSION} COMPATIBILITY SameMajorVersion)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/WinixPreviewConfig.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/WinixPreviewConfigVersion.cmake DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/WinixPreview)
install(FILES integrations/org.winix.Preview.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/winixpreview)

if(BUILD_TESTING)
    enable_testing()
    add_test(NAME bubblewrap-version COMMAND "${CMAKE_COMMAND}"
        "-DBWRAP_EXECUTABLE=${bubblewrap_executable}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/CheckBubblewrapVersion.cmake")
    find_package(Qt6 REQUIRED COMPONENTS Test)
    add_executable(protocol-test tests/protocol_test.cpp)
    target_link_libraries(protocol-test PRIVATE winixpreview-core Qt6::Test)
    add_test(NAME protocol COMMAND protocol-test)
    add_executable(settings-test tests/settings_test.cpp)
    target_link_libraries(settings-test PRIVATE winixpreview-core Qt6::Test)
    add_test(NAME settings COMMAND settings-test)
    add_executable(markdown-model-test tests/markdown_model_test.cpp)
    target_link_libraries(markdown-model-test PRIVATE winixpreview-core Qt6::Test)
    add_test(NAME markdown-model COMMAND markdown-model-test)
    add_executable(widget-test tests/widget_test.cpp)
    target_link_libraries(widget-test PRIVATE winixpreview-widgets Qt6::Test KF6::WidgetsAddons)
    add_test(NAME widget COMMAND widget-test)
    set_tests_properties(widget PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    add_test(NAME widget-hidpi125 COMMAND widget-test)
    set_tests_properties(widget-hidpi125 PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_SCALE_FACTOR=1.25")
    add_test(NAME widget-hidpi200 COMMAND widget-test)
    set_tests_properties(widget-hidpi200 PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_SCALE_FACTOR=2")
    set_tests_properties(widget widget-hidpi125 widget-hidpi200 PROPERTIES TIMEOUT 45)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    add_test(NAME integration COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/integration.py
        $<TARGET_FILE:winixpreview-inspect>)
endif()
