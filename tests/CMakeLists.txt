# Unit tests of the engine, with Catch2 (design 0002, D6). They use the public API only,
# like the examples, and need no display.
find_package(Catch2 3 CONFIG REQUIRED)
include(Catch)

add_executable(mote-tests
    test_bodies.cpp
    test_characters.cpp
    test_introspection.cpp
    test_materials.cpp
    test_saved.cpp
    test_scripts.cpp
    test_tools.cpp
    test_version.cpp
    test_world.cpp
)
target_link_libraries(mote-tests PRIVATE mote::engine Catch2::Catch2WithMain)
target_compile_definitions(mote-tests PRIVATE MOTE_EXPECTED_VERSION="${PROJECT_VERSION}")
mote_set_warnings(mote-tests)
catch_discover_tests(mote-tests)
