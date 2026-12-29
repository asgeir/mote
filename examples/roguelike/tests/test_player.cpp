// The roguelike's player (design 0008), through its own scripts and the keys, in a
// mote::Simulation, without a window. Each test walks the first level from the start
// (scripts/level.lua) as far as it needs.

#include "game.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <string>

namespace {

using roguelike::testing::Game;
using roguelike::testing::Player;

// Where things are in scripts/level.lua.
constexpr double floor_y = 344;
constexpr double dry = floor_y - 3; // beyond the steps
constexpr double ledge = floor_y - 23;
constexpr double water_x0 = 260;
constexpr double water_x1 = 339;
constexpr double wall_x = 420;
constexpr double oil_x0 = 540;
/// From the player's centre of mass down to its feet, standing.
constexpr double to_feet = 8.5;

/// Walks right from the start to the water's edge, over the slopes, the steps and the sand.
void walk_to_water(Game &game)
{
    game.press("D");
    REQUIRE(game.run_until([](const Player &p) { return p.x > water_x0 - 5; }, 400));
}

/// Jumps the wall: Space until it leaves the ground, so that it jumps once.
void jump_wall(Game &game)
{
    REQUIRE(game.run_until([](const Player &p) { return p.x > wall_x - 10; }, 120));
    game.press("Space");
    REQUIRE(game.run_until([](const Player &p) { return !p.on_ground; }, 10));
    game.release("Space");
    REQUIRE(game.run_until([](const Player &p) { return p.x > wall_x + 15 && p.on_ground; }, 120));
}

/// Then into the water, and out of it, swimming; it stops on the far bank.
void swim_across(Game &game)
{
    walk_to_water(game);
    REQUIRE(game.run_until([](const Player &p) { return p.x > water_x1 - 5; }, 300));
    // Space held swims; held on landing, it jumps, so let go once out of the water.
    game.press("Space");
    REQUIRE(game.run_until([](const Player &p) { return p.x > water_x1 + 1 && p.submerged < 0.3; },
                           600));
    game.release("Space");
    game.release("D");
    REQUIRE(game.run_until(
            [](const Player &p) { return p.on_ground && std::abs(p.vx) < 1 && std::abs(p.vy) < 1; },
            180));
    REQUIRE(game.player().x < wall_x - 10);
    game.press("D");
}

} // namespace

TEST_CASE("the player starts standing on the floor", "[roguelike]")
{
    Game game;
    game.run(30);
    const Player p = game.player();
    CHECK(p.on_ground);
    CHECK(p.x > 29);
    CHECK(p.x < 31);
    CHECK(p.y + to_feet > floor_y - 1);
    CHECK(p.y + to_feet < floor_y + 1);
}

TEST_CASE("the player walks up the slopes, the steps and the sand pile", "[roguelike]")
{
    Game game;
    game.press("D");
    // Up the 30° slope, onto the ledge.
    REQUIRE(game.run_until([](const Player &p) { return p.x > 110; }, 200));
    CHECK(game.player().on_ground);
    CHECK(game.player().y + to_feet < ledge + 1);
    // Down the 45° one, up the steps and over the sand.
    double highest_on_sand = floor_y;
    REQUIRE(game.run_until(
            [&](const Player &p) {
                if (p.x > 225 && p.x < 245)
                    highest_on_sand = std::min(highest_on_sand, p.y + to_feet);
                return p.x > water_x0 - 5;
            },
            300));
    CHECK(highest_on_sand < dry - 4); // it went over the pile, not through it
}

TEST_CASE("the player floats in water, and swims out of it", "[roguelike]")
{
    Game game;
    walk_to_water(game);
    // Against the far bank, which is as high as the water: floating, not sunk.
    REQUIRE(game.run_until([](const Player &p) { return p.x > water_x1 - 5; }, 300));
    game.run(180);
    const Player floating = game.player();
    CHECK(floating.submerged > 0.5);
    CHECK(floating.y < floor_y + 10); // the bottom is 30 cells down
    CHECK(floating.x < water_x1);
    // Swimming up lifts it over the bank.
    game.press("Space");
    CHECK(game.run_until([](const Player &p) { return p.x > water_x1 + 10 && p.on_ground; }, 600));
}

TEST_CASE("the player swimming across the pool pushes a small wave, not a spout", "[roguelike]")
{
    // Design 0015: before it, the water rose 22 cells over a swimmer. In, the player
    // waits for their splash to settle, then swims across.
    Game game;
    walk_to_water(game);
    REQUIRE(game.run_until([](const Player &p) { return p.submerged > 0.5; }, 300));
    game.release("D");
    game.run(240);
    game.press("D");
    const std::string top = "(function() for y = 250, 341 do for x = 262, 337 do "
                            "if world.material_at(x, y) == 'water' then return 341 - y end "
                            "end end return 0 end)()";
    double highest = 0;
    REQUIRE(game.run_until(
            [&](const Player &p) {
                highest = std::max(highest, game.number(top));
                return p.x > water_x1 - 10;
            },
            300));
    INFO("the water rose " << highest << " cells");
    CHECK(highest <= 6);
}

TEST_CASE("Down dives in the pool, and the player floats up when it is let go", "[roguelike]")
{
    Game game;
    walk_to_water(game);
    game.release("D");
    REQUIRE(game.run_until([](const Player &p) { return p.submerged > 0.5; }, 300));
    game.run(180);
    const Player floating = game.player();
    REQUIRE(floating.y < floor_y + 10);
    // The bottom is 30 cells down; the player's middle is 8 cells over their feet.
    game.press("Down");
    CHECK(game.run_until([](const Player &p) { return p.y > floor_y + 15; }, 300));
    game.release("Down");
    CHECK(game.run_until([&](const Player &p) { return p.y < floating.y + 2; }, 1800));
}

TEST_CASE("a wall of 6 cells stops the player, and a jump clears it", "[roguelike]")
{
    Game game;
    swim_across(game);
    REQUIRE(game.run_until([](const Player &p) { return p.x > wall_x - 10; }, 120));
    game.run(120);
    CHECK(game.player().x < wall_x);
    CHECK(game.player().on_ground);
    jump_wall(game);
}

TEST_CASE("the player pushes the crate into the oil, where it floats, and sinks itself",
          "[roguelike]")
{
    Game game;
    const double crate = game.number("world.body_at(506, 335)");
    REQUIRE(crate > 0);
    const std::string where = "world.body(" + std::to_string(static_cast<int>(crate)) + ")";
    swim_across(game);
    jump_wall(game);
    // Pushed into the oil, the wooden crate floats. The player stops at the edge: stood on
    // it, they would take it down, wood (0.7) and flesh (0.9) being as dense as oil (0.8).
    REQUIRE(game.run_until([&](const Player &) { return game.number(where + ".x") > oil_x0; },
                           400));
    game.release("D");
    game.run(240);
    // Wood in oil floats with 7/8 of it under, so the crate's top, 6 cells above its
    // middle, stays above the oil's surface; sunk, it would go down past floor_y + 15, as
    // the player does below.
    const double surface = game.number(
            "(function() for y = 300, 400 do if world.material_at(560, y) == 'oil' then "
            "return y end end return 0 end)()");
    REQUIRE(surface > 0);
    INFO("the crate's middle is at " << game.number(where + ".y") << ", the oil's top at "
                                     << surface);
    CHECK(game.number(where + ".y") - 6 < surface);
    // The player, of flesh, sinks to the bottom.
    game.press("D");
    REQUIRE(game.run_until([](const Player &p) { return p.x > oil_x0 + 10; }, 400));
    REQUIRE(game.run_until([](const Player &p) { return p.y > floor_y + 15; }, 600));
    const Player sunk = game.player();
    CHECK(sunk.submerged > 0.9);
    // Swimming up, it rises.
    game.press("Space");
    CHECK(game.run_until([&](const Player &p) { return p.y < sunk.y - 10; }, 120));
}
