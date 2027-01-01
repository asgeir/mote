# The roguelike (milestone 4, design 0008). Its content (the materials) is a library, so
# the game and its tests share it; its tests run its scripts through mote::Simulation.
add_library(roguelike-content STATIC materials.cpp)
target_include_directories(roguelike-content PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(roguelike-content PUBLIC mote::engine)
mote_set_warnings(roguelike-content)

add_executable(mote-roguelike main.cpp)
target_link_libraries(mote-roguelike PRIVATE roguelike-content)
# Its scripts run from the source folder, so an edit takes effect at F5, with no build
# (design 0006, D9). --scripts DIR runs others.
target_compile_definitions(mote-roguelike
    PRIVATE MOTE_ROGUELIKE_SCRIPTS="${CMAKE_CURRENT_SOURCE_DIR}/scripts"
)
mote_set_warnings(mote-roguelike)

if(MOTE_BUILD_TESTS)
    find_package(Catch2 3 CONFIG REQUIRED)
    include(Catch)
    add_executable(roguelike-tests tests/test_floor.cpp tests/test_history.cpp tests/test_items.cpp tests/test_light.cpp tests/test_loop.cpp tests/test_map.cpp tests/test_minds.cpp
                                   tests/test_monsters.cpp tests/test_people.cpp tests/test_player.cpp tests/test_saves.cpp tests/test_settlements.cpp tests/test_retiring.cpp tests/test_equipment.cpp tests/test_temple.cpp tests/test_city.cpp tests/test_tower.cpp tests/test_magic.cpp tests/test_aiming.cpp
                                   tests/test_tools.cpp)
    target_link_libraries(roguelike-tests PRIVATE roguelike-content Catch2::Catch2WithMain)
    target_compile_definitions(roguelike-tests
        PRIVATE MOTE_ROGUELIKE_SCRIPTS="${CMAKE_CURRENT_SOURCE_DIR}/scripts"
    )
    mote_set_warnings(roguelike-tests)
    catch_discover_tests(roguelike-tests)
endif()
