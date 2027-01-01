# Mote: the engine library (src/, include/mote/), its tests and the example games.
# Layout, platforms and dependencies: docs/design/0002-layout-build-and-dependencies.md.
cmake_minimum_required(VERSION 3.28)

# Dependencies come from vcpkg in manifest mode (design 0002, D3): the vcpkg in
# $VCPKG_ROOT, or else the one tools/bootstrap_vcpkg.py puts in .cache/vcpkg.
if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
    if(DEFINED ENV{VCPKG_ROOT})
        set(_mote_vcpkg "$ENV{VCPKG_ROOT}")
    else()
        set(_mote_vcpkg "${CMAKE_CURRENT_SOURCE_DIR}/.cache/vcpkg")
    endif()
    if(NOT EXISTS "${_mote_vcpkg}/scripts/buildsystems/vcpkg.cmake")
        message(FATAL_ERROR
            "Mote gets its dependencies from vcpkg, and there is none in ${_mote_vcpkg}. "
            "Run `mise run bootstrap` (or `python3 tools/bootstrap_vcpkg.py`), or set "
            "VCPKG_ROOT to a vcpkg checkout; see docs/guide/developing.md.")
    endif()
    set(CMAKE_TOOLCHAIN_FILE "${_mote_vcpkg}/scripts/buildsystems/vcpkg.cmake")
endif()

project(Mote VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(MOTE_WITH_SONDE "Build with Sonde::Embedded, for agents to inspect the running engine (design 0002, D4)" OFF)
option(MOTE_BUILD_TESTS "Build the unit tests" ON)
option(MOTE_BUILD_EXAMPLES "Build the example games" ON)
option(MOTE_FUZZ "Build the fuzz targets, with libFuzzer: the fuzz preset (design 0069)" OFF)

include(cmake/MoteWarnings.cmake)
include(cmake/MoteShaders.cmake)
include(cmake/MoteSonde.cmake)

add_subdirectory(third_party/core-math)
add_subdirectory(src)

if(MOTE_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

if(MOTE_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()
