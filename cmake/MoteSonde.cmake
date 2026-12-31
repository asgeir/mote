# Sonde for the dev build (design 0060): the release `version`, fetched as GitHub's archive
# of its tag and checked by `sha256`, and built with Mote; or an install of exactly that
# version, if CMAKE_PREFIX_PATH names one (FetchContent tries find_package first). Only
# there: CMake would otherwise also find one beside a bin directory on PATH, such as
# ~/.local/sonde for ~/.local/bin, which nobody chose.
#
# A function, so that the settings below are its own and don't reach Mote's targets.
function(mote_add_sonde version sha256)
    # What Mote uses (D4): the core, Sonde::Embedded, the sonde command with `sonde run`,
    # and sonde-bridge.
    set(SONDE_BUILD_GUI OFF)
    set(SONDE_BUILD_WIDGETS OFF)
    set(SONDE_BUILD_QUICK OFF)
    set(SONDE_BUILD_VIEWER OFF)
    set(SONDE_BUILD_INJECT OFF)
    set(SONDE_BUILD_EMBEDDED ON)
    set(SONDE_BUILD_CLI ON)
    set(SONDE_BUILD_BRIDGE ON)
    set(SONDE_BUILD_SCRIPTING ON) # sonde run (design 0059)
    set(SONDE_INSTALL_SHELL_FILES OFF)
    # Sonde's warnings are Sonde's to fix: the presets make warnings errors for every
    # target made while this is on.
    set(CMAKE_COMPILE_WARNING_AS_ERROR OFF)

    include(FetchContent)
    FetchContent_Declare(sonde
        URL https://github.com/asgeir/sonde/archive/refs/tags/v${version}.tar.gz
        URL_HASH SHA256=${sha256}
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        FIND_PACKAGE_ARGS ${version} EXACT NAMES Sonde COMPONENTS Embedded
            NO_SYSTEM_ENVIRONMENT_PATH NO_CMAKE_SYSTEM_PATH NO_CMAKE_INSTALL_PREFIX
            NO_CMAKE_PACKAGE_REGISTRY NO_CMAKE_SYSTEM_PACKAGE_REGISTRY)
    FetchContent_MakeAvailable(sonde)
    if(sonde_SOURCE_DIR)
        message(STATUS "Sonde ${version}: built from its release, into ${CMAKE_BINARY_DIR}/sonde")
    else()
        message(STATUS "Sonde ${version}: the install in ${sonde_DIR}")
    endif()
endfunction()
