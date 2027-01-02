# Unit tests of the engine, with Catch2 (design 0002, D6). They use the public API only,
# like the examples, and need no display.
find_package(Catch2 3 CONFIG REQUIRED)
include(Catch)

add_executable(mote-tests
    main.cpp
    test_back.cpp
    test_bodies.cpp
    test_chaos.cpp
    test_camera.cpp
    test_characters.cpp
    test_figures.cpp
    test_introspection.cpp
    test_light.cpp
    test_minimap.cpp
    test_materials.cpp
    test_medium.cpp
    test_saved.cpp
    test_saves.cpp
    test_maths.cpp
    test_scripts.cpp
    test_heat.cpp
    test_lava.cpp
    test_input.cpp
    test_sound.cpp
    test_surface.cpp
    test_coatings.cpp
    test_specks.cpp
    test_tools.cpp
    test_effects.cpp
    test_triggers.cpp
    test_version.cpp
    test_world.cpp
)
# Its own main, for the chaos test's options (design 0073, D5 and D6).
target_link_libraries(mote-tests PRIVATE mote::engine Catch2::Catch2)
target_compile_definitions(mote-tests PRIVATE MOTE_EXPECTED_VERSION="${PROJECT_VERSION}"
                                             MOTE_CHAOS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/chaos")
mote_set_warnings(mote-tests)
catch_discover_tests(mote-tests)

# The renderer's tests (design 0019, D10): a GPU device with no window. They reach into the
# engine's renderer, past its public API, so they are a program of their own.
find_package(SDL3 CONFIG REQUIRED)
add_executable(mote-gpu-tests gpu/test_renderer.cpp)
target_include_directories(mote-gpu-tests PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(mote-gpu-tests PRIVATE mote::engine SDL3::SDL3 Catch2::Catch2WithMain)
mote_set_warnings(mote-gpu-tests)
catch_discover_tests(mote-gpu-tests)

# What reading a save or a world's file checks (design 0069, D4): each test breaks one thing
# in a whole file, past the public API, so it is a program of its own.
add_executable(mote-file-tests files/test_checked.cpp)
target_include_directories(mote-file-tests PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(mote-file-tests PRIVATE mote::engine Catch2::Catch2WithMain)
mote_set_warnings(mote-file-tests)
catch_discover_tests(mote-file-tests)

# The fuzz target's corpus, read as a test everywhere (design 0069, D4); `cmake --preset
# fuzz` builds the target itself with libFuzzer, for fuzzing by hand.
add_executable(mote-fuzz-replay fuzz/read_save.cpp fuzz/fuzz_replay.cpp)
target_include_directories(mote-fuzz-replay PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(mote-fuzz-replay PRIVATE mote::engine)
mote_set_warnings(mote-fuzz-replay)
add_test(NAME "the fuzz corpus of saves and world files is read without harm"
         COMMAND mote-fuzz-replay ${CMAKE_CURRENT_SOURCE_DIR}/fuzz/corpus)
if(MOTE_FUZZ)
    add_executable(mote-fuzz-read-save fuzz/read_save.cpp)
    target_include_directories(mote-fuzz-read-save PRIVATE ${PROJECT_SOURCE_DIR}/src)
    target_link_libraries(mote-fuzz-read-save PRIVATE mote::engine)
    target_compile_options(mote-fuzz-read-save PRIVATE -fsanitize=fuzzer)
    target_link_options(mote-fuzz-read-save PRIVATE -fsanitize=fuzzer)
endif()

# The user's input as Sonde takes it (design 0065, D3). It reaches into the engine's
# introspection, past its public API, so it is a program of its own, built only with Sonde.
if(MOTE_WITH_SONDE)
    add_executable(mote-introspection-tests introspection/test_reported.cpp)
    target_include_directories(mote-introspection-tests PRIVATE ${PROJECT_SOURCE_DIR}/src)
    target_link_libraries(mote-introspection-tests
        PRIVATE mote::engine SDL3::SDL3 Catch2::Catch2WithMain)
    mote_set_warnings(mote-introspection-tests)
    catch_discover_tests(mote-introspection-tests)
endif()
