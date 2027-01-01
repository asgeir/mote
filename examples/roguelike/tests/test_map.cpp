// The world's map and travel on it (design 0049, D2, D3, D5, D6, D7), through the game's
// own scripts.

#include "game.h"

#include <catch2/catch_test_macros.hpp>

#include <string>

using roguelike::testing::Game;
using roguelike::testing::Start;

namespace {

void key(Game &game, const char *name)
{
    game.press(name);
    game.release(name);
    game.run(1);
}

/// Puts the party on the map at the first tile whose east neighbour passes `test`, a Lua
/// expression of x and y (the neighbour's tile), and t (the map).
void stand_west_of(Game &game, const std::string &test)
{
    REQUIRE(game.lua("(function() local map = require('map') local t = keep.world.map "
                     "map.draw_tile(t, game.tile.x, game.tile.y) "
                     "for y = 0, map.height - 1 do for x = 0, map.width - 2 do "
                     "if map.minutes(t, x, y) and (function(x, y) return "
                     + test
                     + " end)(x + 1, y) then game.tile = { x = x, y = y } return true end "
                       "end end return false end)()")
            == "true");
}

} // namespace

TEST_CASE("a world's map is the same for its seed, with 3 dungeons, 3 to 5 camps, and a temple, "
          "a city and a tower at most",
          "[roguelike][map]")
{
    Game game(Start::screens);
    for (int seed = 1; seed <= 12; ++seed) {
        const std::string make = "local t = require('map').make(" + std::to_string(seed) + ") ";
        const std::string a =
                game.lua(make + "return table.concat(t.land) .. table.concat(t.road)");
        CHECK(a == game.lua(make + "return table.concat(t.land) .. table.concat(t.road)"));
        const std::string counts =
                game.lua(make
                         + "local d, c, temples, cities, towers = 0, 0, 0, 0, 0 "
                           "for _, p in ipairs(t.places) do "
                           "if p.kind == 'dungeon' then d = d + 1 "
                           "elseif p.kind == 'temple' then temples = temples + 1 "
                           "elseif p.kind == 'city' then cities = cities + 1 "
                           "elseif p.kind == 'tower' then towers = towers + 1 "
                           "else c = c + 1 end end "
                           "return d, c >= 3 and c <= 5, temples <= 1, cities <= 1, towers <= 1");
        CHECK(counts == "3, true, true, true, true");
    }
}

TEST_CASE("a step on the map takes the land's minutes, half on a road", "[roguelike][map]")
{
    Game game(Start::screens);
    key(game, "E"); // the settlements, then out from the first, and along its road
    game.road_out();
    for (const char *test :
         { "map.land(t, x, y) == '\"' and not map.road(t, x, y)",
           "map.land(t, x, y) == 'f' and not map.road(t, x, y)", "map.road(t, x, y)" }) {
        stand_west_of(game, test);
        const std::string expected =
                game.lua("keep.world.index.clock + require('map').minutes(keep.world.map, "
                         "game.tile.x + 1, game.tile.y)");
        const std::string x = game.lua("game.tile.x + 1");
        key(game, "D");
        CHECK(game.lua("game.tile.x") == x);
        CHECK(game.lua("keep.world.index.clock") == expected);
    }
    CHECK(game.lua("require('map').minutes(keep.world.map, game.tile.x, game.tile.y) ~= nil")
          == "true");
}

TEST_CASE("water and mountains stop the party, and take no time", "[roguelike][map]")
{
    Game game(Start::screens);
    key(game, "E");
    game.road_out();
    for (const char *test : { "map.land(t, x, y) == '~'", "map.land(t, x, y) == 'M'" }) {
        stand_west_of(game, test);
        const std::string before = game.lua("game.tile.x, keep.world.index.clock");
        key(game, "D");
        CHECK(game.lua("game.tile.x, keep.world.index.clock") == before);
    }
}

TEST_CASE("a minute passes every 3,600 ticks in a place", "[roguelike][map]")
{
    Game game;
    const double clock = game.number("keep.world.index.clock");
    game.lua("keep.world.index.ticks = 3590");
    game.run(9);
    CHECK(game.number("keep.world.index.clock") == clock);
    game.run(1);
    CHECK(game.number("keep.world.index.clock") == clock + 1);
}

TEST_CASE("a settlement gives its adventurer what it promises", "[roguelike][map]")
{
    Game game(Start::screens);
    // The world's settlements are its own: give the first each kind's gifts in turn.
    for (const char *land : { "forest", "marsh", "grass" }) {
        game.lua("for _, p in ipairs(keep.world.map.places) do if p.kind == 'settlement' then "
                 "p.land = '"
                 + std::string(land) + "' break end end keep.screen = 'camps' keep.choice = 1");
        key(game, "E");
        REQUIRE(game.lua("game.at") == "settlement 1");
        const std::string pack = game.lua(
                "(function() local out = {} for slot = 1, 9 do local i = game.pack[slot] "
                "if i then out[#out + 1] = i.kind end end return table.concat(out, ' ') end)()");
        const std::string gold = game.lua("game.gold");
        // Every adventurer's own potions first, then the camp's.
        if (std::string(land) == "forest") {
            CHECK(pack == "water oil acid poison torch torch");
        } else if (std::string(land) == "marsh") {
            CHECK(pack == "water oil acid poison oil oil");
        } else {
            CHECK(pack == "water oil acid poison");
            CHECK(gold == "80");
        }
    }
}

TEST_CASE("E on a dungeon's tile enters it, and up from its first level comes out there",
          "[roguelike][map]")
{
    Game game;
    const std::string mouth = game.lua(
            "(function() for _, p in ipairs(keep.world.map.places) do if p.kind == 'dungeon' "
            "and p.number == 1 then return p.x .. ',' .. p.y end end end)()");
    CHECK(game.lua("keep.world.index.found['dungeon 1']") == "true");
    game.lua("local me = world.character(game.player) game.up = { x = me.feet_x, y = me.feet_y }");
    key(game, "W");
    CHECK(game.lua("game.at, game.dungeon, game.player") == "map, nil, nil");
    CHECK(game.lua("game.tile.x .. ',' .. game.tile.y") == mouth);
    CHECK(game.lua("game.message") == "You come out of dungeon 1.");
    key(game, "E");
    CHECK(game.lua("game.at") == "dungeon 1 floor 0");
    CHECK(game.lua("world.character(game.player) ~= nil") == "true");
}
