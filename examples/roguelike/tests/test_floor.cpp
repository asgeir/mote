// The dungeon's floors (design 0011), through the game's own scripts: their layout for
// many seeds, how they are made in the world, and the stairs down.

#include "game.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <string>

namespace {

using roguelike::testing::Game;
using roguelike::testing::Player;

/// A checksum of every cell's material, to tell two floors apart.
constexpr const char *checksum = R"((function()
    local names, n, sum = {}, 0, 0
    for y = 0, world.height() - 1 do
        for x = 0, world.width() - 1 do
            local m = world.material_at(x, y)
            if not names[m] then n = n + 1; names[m] = n end
            sum = (sum * 31 + names[m]) % 2147483647
        end
    end
    return sum
end)())";

} // namespace

TEST_CASE("every room template keeps the rules for exits", "[roguelike][floor]")
{
    Game game;
    CHECK(game.lua(R"((function()
        local floor, rooms = require("floor"), require("rooms")
        for i, t in ipairs(rooms) do
            local ok, why = floor.lint(t)
            if not ok then return "room " .. i .. ": " .. why end
        end
        return "ok"
    end)())")
          == "ok");
}

TEST_CASE("a room with a fountain must have a drain", "[roguelike][floor]")
{
    Game game;
    CHECK(game.lua(R"((function()
        local floor, rooms = require("floor"), require("rooms")
        for _, t in ipairs(rooms) do
            local has = false
            for _, row in ipairs(t) do has = has or row:find("F", 1, true) ~= nil end
            if has then
                local copy = {}
                for r, row in ipairs(t) do copy[r] = row:gsub("_", "#") end
                return select(2, floor.lint(copy))
            end
        end
    end)())")
          == "a fountain with no drain");
}

TEST_CASE("a drain takes liquid away, and stays", "[roguelike][floor]")
{
    Game game;
    game.run(10);
    // A box on the first level's floor, between the wall and the crate, with a grate.
    game.lua("world.fill_rect(440, 320, 441, 343, 'stone') "
             "world.fill_rect(470, 320, 471, 343, 'stone') "
             "world.fill_rect(442, 344, 469, 344, 'drain') "
             "world.fill_rect(442, 330, 469, 343, 'water')");
    const auto water = [&] { return game.number("world.count(456, 337, 20, 'water')"); };
    REQUIRE(water() > 350);
    game.run(900);
    CHECK(water() < 10);
    CHECK(game.number("world.count(456, 344, 14, 'drain')") == 28);
}

TEST_CASE("a fountain gives its budget, and no more, across a reload", "[roguelike][floor]")
{
    Game game;
    game.run(10);
    // A fountain high over the first level's pool, whose water falls away from it.
    game.lua("game.spring = { liquid = 'water', fountains = { { x = 300, y = 250 } } }");
    const auto pour = [&](int ticks) {
        for (int i = 0; i < ticks; ++i) {
            game.run(1);
            game.lua("require('floor').tick(game.spring)");
        }
    };
    const auto given = [&] { return game.number("game.spring.fountains[1].given"); };
    pour(4000);
    const double budget = game.number("require('floor').fountain_budget");
    CHECK(given() >= budget);
    CHECK(given() < budget + 6); // a circle of radius 1 is 5 cells
    REQUIRE(game.simulation().reload());
    const double before = given();
    pour(200);
    CHECK(given() == before);
}

TEST_CASE("every floor of 200 seeds and 5 depths reaches its stairs, with no dead end",
          "[roguelike][floor]")
{
    Game game;
    // floor.layout() tries again until floor.check() passes, and fails after 50 tries;
    // the check is run here once more, on what it returns.
    CHECK(game.lua(R"((function()
        local floor = require("floor")
        local most = 0
        for seed = 1, 200 do
            for depth = 1, 5 do
                local ok, layout = pcall(floor.layout, seed, depth)
                if not ok then return layout end
                local fine, why = floor.check(layout)
                if not fine then return seed .. "/" .. depth .. ": " .. why end
                most = math.max(most, layout.attempts)
            end
        end
        return "ok, in at most " .. most .. " tries"
    end)())")
                  .starts_with("ok"));
}

TEST_CASE("a floor is the same for the same seed and depth", "[roguelike][floor]")
{
    Game game;
    const auto make = [&](int depth, int seed) {
        game.lua("world.clear() require('floor').make(" + std::to_string(depth) + ", "
                 + std::to_string(seed) + ")");
        return game.lua(checksum);
    };
    const std::string first = make(2, 7);
    CHECK(make(2, 7) == first);
    CHECK(make(3, 7) != first);
    CHECK(make(2, 8) != first);
}

TEST_CASE("the stairs take the player down, with their health and stains", "[roguelike][floor]")
{
    Game game;
    game.run(10);
    game.press("3");
    game.press("E"); // acid
    game.release("E");
    game.run(1);
    const double health = game.number("game.health");
    // To the stairs: here the stairs come to the player, whose feet are 8 cells below
    // their middle.
    game.lua("local me = world.character(game.player) game.stairs = { x = me.x, y = me.y + 8 }");
    game.press("Down");
    game.release("Down");
    game.run(1);
    CHECK(game.lua("game.depth") == "1");
    CHECK(game.lua("game.message") == "You go down to floor 1.");
    CHECK(game.number("game.health") <= health);
    CHECK(game.number("game.health") > health - 2);
    CHECK(game.number("game.stains.acid") > 0.9);
    // On the floor's start, standing, and the floor goes on: its fountains pour.
    game.run(120);
    const Player p = game.player();
    CHECK(p.on_ground);
    CHECK(std::abs(p.x - game.number("game.floor.start.x")) < 8);
    // A character's y is its middle: 8 cells above its feet.
    CHECK(std::abs(p.y + 8 - game.number("game.floor.start.y")) < 4);
    CHECK(game.lua("world.body(" + game.lua("game.player") + ").character") == "true");
}

TEST_CASE("a reload on a floor keeps the floor", "[roguelike][floor]")
{
    Game game;
    game.lua("local me = world.character(game.player) game.stairs = { x = me.x, y = me.y + 8 }");
    game.press("S");
    game.release("S");
    game.run(30);
    const std::string stairs = game.lua("game.stairs.x, game.stairs.y");
    REQUIRE(game.simulation().reload());
    CHECK(game.lua("game.depth") == "1");
    CHECK(game.lua("game.stairs.x, game.stairs.y") == stairs);
    game.run(30);
}

TEST_CASE("dead on a floor, R starts again on the first level", "[roguelike][floor]")
{
    Game game;
    game.lua("local me = world.character(game.player) game.stairs = { x = me.x, y = me.y + 8 }");
    game.press("Down");
    game.release("Down");
    game.run(1);
    REQUIRE(game.lua("game.depth") == "1");
    game.lua("game.health = 0");
    game.run(1);
    game.press("R");
    game.release("R");
    game.run(1);
    CHECK(game.lua("game.depth") == "0");
    CHECK(game.number("game.health") == 100);
    CHECK(game.lua("world.character(game.player) ~= nil") == "true");
}
