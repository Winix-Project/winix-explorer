enable_language(C)
include(FetchContent)
find_package(Qt6 6.6 REQUIRED COMPONENTS Svg)
find_package(Threads REQUIRED)
find_program(WINIXPREVIEW_ESBUILD NAMES esbuild REQUIRED)

FetchContent_Declare(winixpreview_quickjs
    URL https://codeload.github.com/quickjs-ng/quickjs/tar.gz/refs/tags/v0.18.0
    URL_HASH SHA256=28bcd89aa3683fd2a946537e5ce3f11cc46b5cbf3383c7561aaef3df5ff9f1dd
    DOWNLOAD_EXTRACT_TIMESTAMP FALSE
    SOURCE_SUBDIR winixpreview-unused)
FetchContent_Declare(winixpreview_webppt
    URL https://registry.npmjs.org/@web-ppt/core/-/core-0.8.0.tgz
    URL_HASH SHA256=9a9bd498b3fe478a27a5d16ca1b3e23107de78f68351797d968b5d193ee97373
    DOWNLOAD_EXTRACT_TIMESTAMP FALSE
    SOURCE_SUBDIR winixpreview-unused)
FetchContent_Declare(winixpreview_fflate
    URL https://registry.npmjs.org/fflate/-/fflate-0.8.3.tgz
    URL_HASH SHA256=38c2cd824402407b43153c782274aec2ea83ea688e4aa0b743c5f2c305857d92
    DOWNLOAD_EXTRACT_TIMESTAMP FALSE
    SOURCE_SUBDIR winixpreview-unused)
FetchContent_MakeAvailable(winixpreview_quickjs winixpreview_webppt winixpreview_fflate)

# Compile the language engine only. The QuickJS OS and standard-library modules
# expose filesystem and process APIs and are deliberately absent.
set(quickjs "${winixpreview_quickjs_SOURCE_DIR}")
add_library(winixpreview-quickjs STATIC
    "${quickjs}/quickjs.c" "${quickjs}/dtoa.c"
    "${quickjs}/libregexp.c" "${quickjs}/libunicode.c")
set_target_properties(winixpreview-quickjs PROPERTIES AUTOMOC OFF C_STANDARD 11)
target_include_directories(winixpreview-quickjs SYSTEM PUBLIC "${quickjs}")
target_compile_definitions(winixpreview-quickjs PRIVATE _GNU_SOURCE)
target_link_libraries(winixpreview-quickjs PRIVATE Threads::Threads ${CMAKE_DL_LIBS} m)

set(powerpoint_script "${CMAKE_CURRENT_SOURCE_DIR}/src/worker/powerpoint.js")
set(powerpoint_bundle "${CMAKE_CURRENT_BINARY_DIR}/powerpoint.js")
add_custom_command(OUTPUT "${powerpoint_bundle}"
    COMMAND "${WINIXPREVIEW_ESBUILD}" "${powerpoint_script}"
        --bundle --format=iife --platform=browser --target=es2022 --minify
        "--alias:@web-ppt/core=${winixpreview_webppt_SOURCE_DIR}/dist/core.js"
        "--alias:fflate=${winixpreview_fflate_SOURCE_DIR}/esm/browser.js"
        "--outfile=${powerpoint_bundle}"
    DEPENDS "${powerpoint_script}" "${winixpreview_webppt_SOURCE_DIR}/dist/core.js"
        "${winixpreview_fflate_SOURCE_DIR}/esm/browser.js"
    COMMENT "Bundling the in-worker PowerPoint renderer" VERBATIM)
set_source_files_properties("${powerpoint_bundle}" PROPERTIES QT_RESOURCE_ALIAS "powerpoint.js")
qt_add_resources(winixpreview-worker "powerpoint_engine"
    PREFIX "/winixpreview" FILES "${powerpoint_bundle}")
target_sources(winixpreview-worker PRIVATE src/worker/powerpoint.cpp src/worker/powerpointgraphics.cpp)
target_compile_definitions(winixpreview-worker PRIVATE WINIXPREVIEW_WITH_POWERPOINT=1)
target_link_libraries(winixpreview-worker PRIVATE winixpreview-quickjs Qt6::Svg)

install(FILES "${quickjs}/LICENSE" DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/winixpreview RENAME LICENSE-quickjs)
install(FILES "${winixpreview_webppt_SOURCE_DIR}/LICENSE" DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/winixpreview RENAME LICENSE-web-ppt)
install(FILES "${winixpreview_fflate_SOURCE_DIR}/LICENSE" DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/winixpreview RENAME LICENSE-fflate)
