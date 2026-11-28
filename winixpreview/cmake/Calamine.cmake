get_filename_component(calamine_cargo_hint "${DOCBOSS_CARGO_EXECUTABLE}" DIRECTORY)
find_program(CALAMINE_CARGO_EXECUTABLE NAMES cargo HINTS "${calamine_cargo_hint}" REQUIRED)
find_program(CALAMINE_PATCH_EXECUTABLE NAMES patch REQUIRED)
find_package(Threads REQUIRED)
include(FetchContent)

set(calamine_source "${CMAKE_CURRENT_SOURCE_DIR}/src/worker/calamine-rust")
set(calamine_target "${CMAKE_CURRENT_BINARY_DIR}/calamine")
set(calamine_archive "${calamine_target}/release/libwinixpreview_office.a")
set(calamine_patch "${calamine_source}/sheet-direction.patch")
set(calamine_version 0.38.0)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${calamine_patch}")
file(SHA256 "${calamine_patch}" calamine_patch_hash)
FetchContent_Declare(calamine
    URL "https://static.crates.io/crates/calamine/calamine-${calamine_version}.crate"
    DOWNLOAD_NAME "calamine-${calamine_version}.tar.gz"
    URL_HASH SHA256=f431b67cba6122a1f7d26b7adafc71bbdf07026095fe811f5efc025d8748e1d8
    DOWNLOAD_EXTRACT_TIMESTAMP FALSE)
FetchContent_MakeAvailable(calamine)
set(calamine_upstream "${calamine_target}/source-${calamine_version}-${calamine_patch_hash}")
if(NOT EXISTS "${calamine_upstream}/.patched")
    file(COPY "${calamine_SOURCE_DIR}/" DESTINATION "${calamine_upstream}")
    execute_process(COMMAND "${CALAMINE_PATCH_EXECUTABLE}" --batch --forward -p1 -i "${calamine_patch}"
        WORKING_DIRECTORY "${calamine_upstream}" COMMAND_ERROR_IS_FATAL ANY)
    file(TOUCH "${calamine_upstream}/.patched")
endif()

# Both Rust backends must link through one archive so they share one Rust runtime.
set(docboss_dependencies "")
set(docboss_module "")
set(office_lock "${calamine_source}/Cargo.lock")
set(office_sources "${calamine_source}/lib.rs")
if(WINIXPREVIEW_WITH_DOCBOSS)
    foreach(crate core font layout render)
        string(APPEND docboss_dependencies "docboss-${crate} = { path = \"${docboss_upstream}/crates/docboss-${crate}\" }\n")
    endforeach()
    set(docboss_module "#[path = \"${docboss_source}/lib.rs\"]\nmod docboss_backend;")
    set(office_lock "${calamine_source}/Cargo-docboss.lock")
    list(APPEND office_sources "${docboss_source}/lib.rs")
endif()
configure_file("${calamine_source}/lib.rs.in" "${calamine_target}/lib.rs" @ONLY)
configure_file("${calamine_source}/Cargo.toml.in" "${calamine_target}/Cargo.toml" @ONLY)
configure_file("${office_lock}" "${calamine_target}/Cargo.lock" COPYONLY)
add_custom_command(OUTPUT "${calamine_archive}"
    COMMAND "${CALAMINE_CARGO_EXECUTABLE}" build --release --locked
        --manifest-path "${calamine_target}/Cargo.toml" --target-dir "${calamine_target}"
    DEPENDS "${calamine_target}/Cargo.toml" "${calamine_target}/Cargo.lock" "${calamine_target}/lib.rs" ${office_sources}
    COMMENT "Building the Rust Office backends" VERBATIM)
add_custom_target(winixpreview-calamine-build DEPENDS "${calamine_archive}")
add_dependencies(winixpreview-worker winixpreview-calamine-build)
target_sources(winixpreview-worker PRIVATE src/worker/spreadsheet.cpp)
target_compile_definitions(winixpreview-worker PRIVATE WINIXPREVIEW_WITH_CALAMINE=1)
target_link_libraries(winixpreview-worker PRIVATE "${calamine_archive}" Threads::Threads ${CMAKE_DL_LIBS} m)
install(FILES "${calamine_source}/LICENSE-calamine" DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/winixpreview)
