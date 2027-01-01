// The lost city in the jungle (design 0071): its rooms and layout, crossed and crossed
// back (D2, D3); its place on the map (D1); its vines (D5); its sanctum, tablet and chief
// (D6); and what is kept of it (D7).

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

/// The player made again at (x, y), as the tests of design 0051 do.
void put_player(Game &game, const std::string &x, const std::string &y)
{
    game.lua("world.remove_body(game.player) game.player = world.spawn_character(" + x + ", " + y
             + ", require('creatures').player)");
    game.run(20);
}

} // namespace

TEST_CASE("the city's rooms keep the exits' rules, and join every way its path goes",
          "[roguelike][city]")
{
    Game game(Start::screens);
    // Each way in and out the path across can ask of a room: it starts in the left column,
    // at the floor's wall, and its last room, of the sanctum's set, is in the right column.
    const std::string missing = game.lua(R"((function()
        local floor, rooms = require('floor'), require('city_rooms')
        for set, list in pairs({ rooms = rooms, ends = rooms.ends }) do
            for i, t in ipairs(list) do
                local ok, why = floor.lint(t)
                if not ok then return set .. ' ' .. i .. ': ' .. why end
            end
        end
        local out = {}
        local ways = { rooms = { 'SR', 'SB', 'LR', 'LT', 'LB', 'TR', 'TB', 'BR', 'BT' },
                       ends = { 'LR', 'TR', 'BR' } }
        for set, list in pairs({ rooms = rooms, ends = rooms.ends }) do
            for _, way in ipairs(ways[set]) do
                local from, to = way:sub(1, 1), way:sub(2, 2)
                local walls = set == 'ends' and { 'right' }
                    or (from == 'S' and { 'left' } or { 'none', 'left' })
                for _, wall in ipairs(walls) do
                    if not (wall == 'left' and from == 'L') then
                        local closed = { left = wall == 'left', right = wall == 'right',
                                         hole = from ~= 'B' and to ~= 'B' }
                        local any = false
                        for _, t in ipairs(list) do
                            any = any or floor.joins(t, closed, from, to, 8, true)
                        end
                        if not any then out[#out + 1] = set .. ' ' .. way .. ' at ' .. wall end
                    end
                end
            end
        end
        return table.concat(out, ', ')
    end)())");
    CHECK(missing.empty());
}

TEST_CASE("every city of 200 seeds crosses from its edge to its sanctum, and back, with no dead "
          "end, and some with more than one way down",
          "[roguelike][city]")
{
    Game game(Start::screens);
    const std::string result = game.lua(R"((function()
        local floor, city = require('floor'), require('city')
        local most, loops = 0, 0
        for seed = 1, 200 do
            local ok, layout = pcall(city.layout, seed * 104729)
            if not ok then return layout end
            local fine, why = floor.check(layout)
            if not fine then return 'seed ' .. seed .. ': ' .. why end
            local first, last = layout.path[1], layout.path[#layout.path]
            if first.rx ~= 1 or first.ry ~= 1 or last.rx ~= city.shape.across then
                return 'seed ' .. seed .. ': the path does not cross'
            end
            for y = 1, city.shape.down - 1 do
                for x = 1, city.shape.across do
                    local room = layout.grid[y][x]
                    if not room.from and not room.closed.hole then loops = loops + 1 end
                end
            end
            most = math.max(most, layout.attempts)
        end
        return 'ok, at most ' .. most .. ' attempts, ' .. loops .. ' holes off the path'
    end)())");
    INFO(result);
    REQUIRE(result.starts_with("ok"));
    CHECK(result.find(", 0 holes") == std::string::npos);
}

TEST_CASE("a world's map has at most one city, on jungle far from the dungeons, reached from a "
          "settlement",
          "[roguelike][city]")
{
    Game game(Start::screens);
    const std::string result = game.lua(R"((function()
        local map = require('map')
        local with = 0
        for seed = 1, 20 do
            local t = map.make(seed * 7919)
            local cities, dungeons, settlements = {}, {}, {}
            for _, p in ipairs(t.places) do
                if p.kind == 'city' then cities[#cities + 1] = p end
                if p.kind == 'dungeon' then dungeons[#dungeons + 1] = p end
                if p.kind == 'settlement' then settlements[#settlements + 1] = p end
            end
            if #cities > 1 then return 'seed ' .. seed .. ': ' .. #cities .. ' cities' end
            local p = cities[1]
            if p then
                with = with + 1
                if map.land(t, p.x, p.y) ~= 'j' then
                    return 'seed ' .. seed .. ' on ' .. map.land(t, p.x, p.y)
                end
                for _, d in ipairs(dungeons) do
                    if math.abs(d.x - p.x) + math.abs(d.y - p.y) < 24 then
                        return 'seed ' .. seed .. ': near ' .. d.name
                    end
                end
                local reached = false
                for _, s in ipairs(settlements) do
                    reached = reached or map.travel(t, s.x, s.y)[map.index(p.x, p.y)] ~= nil
                end
                if not reached then return 'seed ' .. seed .. ': not reached on foot' end
                -- A map made before design 0071 gets the same city when it is opened.
                for i, q in ipairs(t.places) do
                    if q == p then table.remove(t.places, i) break end
                end
                map.settle(t)
                local again
                for _, q in ipairs(t.places) do
                    if q.kind == 'city' then again = q end
                end
                if not again or again.x ~= p.x or again.y ~= p.y then
                    return 'seed ' .. seed .. ': another city when settled again'
                end
            end
        end
        return 'ok, ' .. with .. ' of 20'
    end)())");
    INFO(result);
    REQUIRE(result.starts_with("ok"));
    CHECK(result != "ok, 0 of 20");
}

TEST_CASE("a place's rune, given other places, is one none of them teaches while any is left",
          "[roguelike][city]")
{
    Game game(Start::screens);
    // In the worlds where the temple's rune is dungeon 1's, the temple's given dungeon 1's
    // is another.
    const std::string result = game.lua(R"((function()
        local magic = require('magic')
        local clashes = 0
        for seed = 1, 200 do
            local dungeon = magic.place_rune(seed, 101)
            if magic.place_rune(seed, 201) == dungeon then
                clashes = clashes + 1
                local r = magic.place_rune(seed, 201, { 101 })
                if r == dungeon then return 'seed ' .. seed .. ': ' .. r .. ' again' end
            end
        end
        return clashes > 0 and 'ok' or 'no clash to avoid'
    end)())");
    CHECK(result == "ok");
    // With every rune taught elsewhere, it is drawn as it would be without them.
    CHECK(game.lua("local magic = require('magic') local all = {} "
                   "for k = 1, 60 do all[#all + 1] = k end "
                   "return magic.place_rune(7, 301, all) == magic.place_rune(7, 301)")
          == "true");
}

TEST_CASE("vines burn beside fire, and a swing cuts them and no other terrain", "[roguelike][city]")
{
    Game game;
    game.lua("for id in pairs(game.creatures) do world.remove_body(id) end game.creatures = {} "
             "world.fill_rect(300, 160, 460, 260, 'air') world.fill_rect(300, 261, 460, 270, "
             "'stone') world.remove_body(game.player) game.player = "
             "world.spawn_character(320, 252, require('creatures').player)");
    game.run(20);
    // A curtain of strands a cell apart at the swing's reach, in front of a brick wall.
    game.lua("for x = 326, 332, 2 do world.fill_rect(x, 230, x, 250, 'vine') end "
             "world.fill_rect(334, 230, 340, 250, 'brick')");
    const int vines = std::stoi(game.lua("world.count('vine')"));
    const int brick = std::stoi(game.lua("world.count(337, 240, 6, 'brick')"));
    game.point("world.character(game.player).x + 60", "world.character(game.player).y - 1");
    key(game, "F");
    game.run(20);
    const int left = std::stoi(game.lua("world.count('vine')"));
    INFO(vines << " vine cells, " << left << " after the swing");
    CHECK(left < vines);
    CHECK(std::stoi(game.lua("world.count(337, 240, 6, 'brick')")) == brick);

    // Fire at the curtain's foot: it burns up the strands.
    game.lua("world.fill_rect(300, 160, 460, 260, 'air') "
             "for x = 400, 406, 2 do world.fill_rect(x, 200, x, 250, 'vine') end "
             "world.fill_rect(398, 251, 408, 255, 'fire')");
    const int curtain = std::stoi(game.lua("world.count(403, 225, 30, 'vine')"));
    game.run(120);
    const int burnt = std::stoi(game.lua("world.count(403, 225, 30, 'vine')"));
    INFO(curtain << " vine cells, " << burnt << " after two seconds by fire");
    CHECK(burnt < curtain / 2);
}

TEST_CASE("the city: in at its edge, a deed once at its sanctum, its tablet, its chief, and out "
          "the way the player came",
          "[roguelike][city]")
{
    Game game;
    REQUIRE(game.lua("quick_city()") == "true");
    CHECK(game.lua("game.at") == "city 1");
    CHECK(game.lua("world.width() .. ' x ' .. world.height()") == "1472 x 384");
    CHECK(game.lua("keep.world.index.found['the lost city']") == "true");
    CHECK(game.lua("world.count('vine') > 0 and world.count('brick') > 0") == "true");
    // The chief asleep in the sanctum, as a dungeon's of threat 3, named for the city.
    const std::string chief =
            game.lua("for _, c in pairs(game.creatures) do if c.kind == 'chief' then "
                     "return c.health .. ', ' .. c.place end end");
    CHECK(chief == "90, the lost city");

    SECTION("the sanctum, its tablet, and the way out")
    {
        game.lua(
                "for id in pairs(game.creatures) do world.remove_body(id) end game.creatures = {}");
        put_player(game, "game.sanctum.x", "game.sanctum.y - 3"); // on the plinth
        CHECK(game.lua("keep.world.index.cities[1].found[game.run]") == "true");
        CHECK(game.lua("keep.world.history[#keep.world.history].kind .. ' ' .. "
                       "keep.world.history[#keep.world.history].worth")
              == "sanctum 150");
        // Once for each adventurer.
        const std::string deeds = game.lua("#keep.world.history");
        put_player(game, "game.sanctum.x", "game.sanctum.y - 3"); // on the plinth
        CHECK(game.lua("#keep.world.history") == deeds);
        // The tablet beside it teaches its rune.
        const std::string rune = game.lua("select(2, next(game.tablets)).rune");
        put_player(game, "math.floor(world.body((next(game.tablets))).x) - 8",
                   "math.floor(world.body((next(game.tablets))).y) + 2");
        key(game, "E");
        CHECK(game.lua("game.runes['" + rune + "']") == "true");

        put_player(game, "game.up.x", "game.up.y");
        key(game, "W");
        CHECK(game.lua("game.at") == "map");
        CHECK(game.lua("game.city") == "nil");
        key(game, "E"); // back in, as it was left
        CHECK(game.lua("game.at") == "city 1");
        CHECK(game.lua("next(game.creatures)") == "nil");
    }

    SECTION("the chief slain is a deed of the city's")
    {
        game.lua("for id, c in pairs(game.creatures) do if c.kind == 'chief' then "
                 "require('creatures').hurt(game, id, 1000, game.player) end end");
        game.run(2);
        CHECK(game.lua("keep.world.history[#keep.world.history].said")
              == "slew the goblin chief of the lost city");
    }
}
