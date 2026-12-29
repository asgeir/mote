// The game loop (design 0016): kept floors, the stairs up, the amulet, and runs.

#include "game.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cmath>
#include <string>

using roguelike::testing::Game;
using roguelike::testing::Player;

namespace {

/// Puts the player at `where` (a Lua expression for { x, y }, their feet's middle), as if
/// they had walked there, and lets them settle.
void stand_at(Game &game, const std::string &where)
{
    game.lua("local at = " + where
             + " world.remove_body(game.player) "
               "game.player = world.spawn_character(at.x, at.y, "
               "{ material = 'flesh', width = 6, height = 16, step = 4 })");
    game.run(20);
}

void down(Game &game)
{
    stand_at(game, "game.stairs");
    game.press("Down");
    game.release("Down");
    game.run(1);
}

void up(Game &game)
{
    stand_at(game, "game.up");
    game.press("W");
    game.release("W");
    game.run(1);
}

/// The world's cells of stone and wood, counted: a floor's fingerprint.
const char *const fingerprint = "world.count(0, 0, 2000, 'stone') .. '/' .. world.count(0, 0, "
                                "2000, 'wood')";

} // namespace

TEST_CASE("going down and back up finds the first level as it was left", "[roguelike][loop]")
{
    Game game;
    game.lua("world.fill_rect(400, 100, 403, 103, 'stone')");
    const std::string door = game.lua("game.door");
    const std::string crate = game.lua("world.body_at(506, 336)");
    REQUIRE(crate != "0");
    const std::string where = game.lua("world.body(" + crate + ").x");
    down(game);
    REQUIRE(game.lua("game.depth") == "1");
    CHECK(game.lua("world.material_at(401, 101)") != "stone");
    game.run(60);
    up(game);
    REQUIRE(game.lua("game.depth") == "0");
    CHECK(game.lua("game.message") == "You go up to the first level.");
    CHECK(game.lua("world.material_at(401, 101)") == "stone");
    CHECK(game.lua("game.door") == door);
    CHECK(game.lua("world.body(game.door) ~= nil") == "true");
    // Within a cell: Box2D's contacts start afresh at a load, and it settles a little.
    CHECK(std::abs(game.number("world.body(" + crate + ").x") - std::stod(where)) < 0.5);
    // Out at the stairs down, standing.
    game.run(30);
    const Player p = game.player();
    CHECK(p.on_ground);
    CHECK(std::abs(p.x - game.number("game.stairs.x")) < 8);
}

TEST_CASE("a floor left and come back to has its cells, items and monsters", "[roguelike][loop]")
{
    Game game;
    down(game);
    game.run(30);
    game.lua("world.fill_rect(40, 40, 43, 43, 'stone')");
    const std::string monsters =
            game.lua("(function() local ids = {} for id in sorted_pairs(game.creatures) do "
                     "ids[#ids + 1] = id end return table.concat(ids, ',') end)()");
    const std::string items =
            game.lua("(function() local n = 0 for _ in pairs(game.bottles) do n = n + 1 end "
                     "for _ in pairs(game.scrolls) do n = n + 1 end return n end)()");
    const std::string print = game.lua(fingerprint);
    up(game);
    REQUIRE(game.lua("game.depth") == "0");
    game.run(60);
    down(game);
    REQUIRE(game.lua("game.depth") == "1");
    CHECK(game.lua("game.message") == "You go down to floor 1.");
    CHECK(game.lua("world.material_at(41, 41)") == "stone");
    CHECK(game.lua(fingerprint) == print);
    CHECK(game.lua("(function() local ids = {} for id in sorted_pairs(game.creatures) do "
                   "ids[#ids + 1] = id end return table.concat(ids, ',') end)()")
          == monsters);
    CHECK(game.lua("(function() for id in pairs(game.creatures) do "
                   "if not world.character(id) then return false end end return true end)()")
          == "true");
    CHECK(game.lua("(function() local n = 0 for _ in pairs(game.bottles) do n = n + 1 end "
                   "for _ in pairs(game.scrolls) do n = n + 1 end return n end)()")
          == items);
    // Out at the way up, where the floor starts.
    const Player p = game.player();
    CHECK(std::abs(p.x - game.number("game.floor.start.x")) < 8);
}

TEST_CASE("the deepest floor has the amulet where its stairs would be, and no stairs down",
          "[roguelike][loop]")
{
    Game game;
    for (int depth = 1; depth <= 5; ++depth) {
        down(game);
        REQUIRE(game.lua("game.depth") == std::to_string(depth));
    }
    CHECK(game.lua("game.stairs == nil") == "true");
    CHECK(game.lua("game.up ~= nil") == "true");
    game.run(60);
    const std::string id = game.lua("(next(game.amulets))");
    REQUIRE(id != "nil");
    CHECK(std::abs(game.number("world.body(" + id + ").x") - game.number("game.floor.amulet.x"))
          < 8);

    // Picked up, used and thrown as any item; using it keeps it.
    stand_at(game, "game.floor.amulet");
    game.run(30);
    game.press("G");
    game.release("G");
    game.run(1); // the tick that takes the press (design 0045, D4)
    CHECK(game.lua("game.message") == "You pick up the amulet (5).");
    CHECK(game.lua("(next(game.amulets))") == "nil");
    game.press("5");
    game.press("E");
    game.release("E");
    game.run(1);
    CHECK(game.lua("game.pack[5].class") == "amulet");
    game.press("Q");
    game.release("Q");
    game.run(60);
    CHECK(game.lua("game.pack[5]") == "nil");
    CHECK(game.lua("next(game.amulets) ~= nil") == "true");
}

TEST_CASE("carrying the amulet up to the first level wins the run, and R starts a new dungeon",
          "[roguelike][loop]")
{
    Game game;
    down(game);
    const std::string first_floor = game.lua(fingerprint);
    CHECK(game.lua("game.won") == "nil");
    game.lua("game.pack[9] = { class = 'amulet', kind = 'amulet', labelled = true }");
    game.run(10);
    CHECK(game.lua("game.won") == "nil"); // not yet: on floor 1
    up(game);
    game.run(1);
    CHECK(game.number("game.won") > 0);
    CHECK(game.lua("game.message") == "You have brought the amulet out of the dungeon!");

    game.press("R");
    game.release("R");
    game.run(1);
    CHECK(game.lua("game.run") == "2");
    CHECK(game.lua("game.depth") == "0");
    CHECK(game.lua("game.won") == "nil");
    CHECK(game.lua("game.pack[9]") == "nil");
    // None of the last run's floors: floor 1 is made anew, and is another floor.
    CHECK(game.lua("world.load('floor 1')") == "false");
    down(game);
    CHECK(game.lua(fingerprint) != first_floor);
}

TEST_CASE("the first run of a seed is the same dungeon each time", "[roguelike][loop]")
{
    std::array<std::string, 2> prints;
    for (std::string &print : prints) {
        Game game;
        down(game);
        print = game.lua(fingerprint) + " " + game.lua("game.floor.start.x, game.floor.start.y");
    }
    CHECK(prints[0] == prints[1]);
}

TEST_CASE("a reload keeps the floors left behind", "[roguelike][loop]")
{
    Game game;
    game.lua("world.fill_rect(400, 100, 403, 103, 'stone')");
    down(game);
    REQUIRE(game.simulation().reload());
    up(game);
    REQUIRE(game.lua("game.depth") == "0");
    CHECK(game.lua("world.material_at(401, 101)") == "stone");
}
