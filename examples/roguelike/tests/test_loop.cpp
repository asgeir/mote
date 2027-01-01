// The game loop (designs 0016 and 0049): kept floors, the stairs up, the amulet, the
// adventurers, and the way out to the map.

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

/// Takes the party on the map to dungeon `number`'s tile, as if it had travelled there,
/// and in by E.
void enter(Game &game, int number)
{
    game.lua("local map = require('map') map.draw_tile(keep.world.map, game.tile.x, game.tile.y) "
             "for _, p in ipairs(keep.world.map.places) do if p.kind == 'dungeon' and p.number == "
             + std::to_string(number) + " then game.tile = { x = p.x, y = p.y } end end");
    game.press("E");
    game.release("E");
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

TEST_CASE("carrying the amulet up to the first level is a deed, the run goes on, and the next "
          "adventurer finds the floors kept",
          "[roguelike][loop]")
{
    Game game;
    down(game);
    // A mark on floor 1, which a floor made again from the same seed wouldn't have.
    const char *const mark = "(function() local n = 0 for y = 100, 103 do for x = 400, 403 do "
                             "if world.material_at(x, y) == 'stone' then n = n + 1 end end end "
                             "return n end)()";
    REQUIRE(game.number(mark) < 16);
    game.lua("world.fill_rect(400, 100, 403, 103, 'stone')");
    game.lua("game.pack[9] = { class = 'amulet', kind = 'amulet', labelled = true, dungeon = 1 }");
    game.run(10);
    CHECK(game.lua("game.pack[9].counted") == "nil"); // not yet: on floor 1
    up(game);
    game.run(1);
    CHECK(game.lua("game.pack[9].counted") == "true");
    CHECK(game.lua("game.message")
          == "You have brought dungeon 1's amulet out! Tell a guild of it.");
    CHECK(game.lua("keep.world.index.won[1]") == "true");
    game.run(2);
    // A deed, not the end (design 0054, D2): the run goes on, and the amulet is kept.
    CHECK(game.lua("game.over") == "nil");
    CHECK(game.lua("game.pack[9].class") == "amulet");
    CHECK(game.lua("(function() local n = 0 for _, l in ipairs(keep.world.history) do "
                   "if l.kind == 'won' then n = n + 1 end end return n end)()")
          == "1"); // once, however long it is carried about
    game.lua("game.health = 0");
    game.run(2);
    // The world has no adventurer (design 0049, D8, D10).
    CHECK(game.lua("keep.world.index.adventurer") == "nil");

    game.press("R");
    game.release("R");
    game.run(1);
    CHECK(game.lua("keep.screen") == "camps");
    game.press("E");
    game.release("E");
    game.run(1);
    CHECK(game.lua("keep.screen") == "nil");
    CHECK(game.lua("game.at") == "settlement 1"); // where they set out (design 0050, D2)
    CHECK(game.lua("game.run") == "2");
    CHECK(game.lua("game.pack[9]") == "nil");
    // The dungeon is kept for the next adventurer: floor 1 is as the last one left it.
    game.road_out();
    enter(game, 1);
    REQUIRE(game.lua("game.at") == "dungeon 1 floor 0");
    down(game);
    CHECK(game.number(mark) == 16);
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

TEST_CASE("args.start, from --start, begins in dungeon 1, the temple or the first guild",
          "[roguelike][loop]")
{
    struct Case
    {
        const char *start;
        const char *read;
        const char *expected;
    };
    const std::array cases = { Case{ "dungeon", "game.at", "dungeon 1 floor 0" },
                               Case{ "temple", "game.at", "temple 1" },
                               Case{ "guild", "keep.board ~= nil", "true" } };
    for (const Case &c : cases) {
        INFO(c.start);
        const roguelike::testing::Folder saves;
        mote::Simulation simulation(roguelike::materials(), 10, 6, 1, MOTE_ROGUELIKE_SCRIPTS);
        simulation.set_saves_folder(saves.path());
        simulation.set_args({ { "start", c.start } });
        REQUIRE(simulation.start());
        CHECK(simulation.script_status().errors == 0);
        CHECK(simulation.lua(c.read) == c.expected);
        CHECK(simulation.lua("keep.screen == nil") == "true");
    }
}
