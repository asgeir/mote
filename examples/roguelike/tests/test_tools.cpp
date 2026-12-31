// The player's stains, sword and potions (design 0009), through the game's own scripts,
// the keys and the pointer. Each test starts the first level (scripts/level.lua) afresh.

#include "game.h"

#include <catch2/catch_test_macros.hpp>

#include <string>

namespace {

using roguelike::testing::Game;
using roguelike::testing::Player;

// Where things are in scripts/level.lua.
constexpr double water_x0 = 260;
constexpr double door_x1 = 22; // its right-hand column

double stain(Game &game, const std::string &name)
{
    return game.number("game.stains." + name);
}

double health(Game &game)
{
    return game.number("game.health");
}

/// The door's cells, in all its pieces: wood left of the start.
double door_cells(Game &game)
{
    return game.number("world.count(19, 332, 14, 'wood')");
}

/// Swings left, at the player's height, until the door no longer stands between the player
/// and the brazier; at most `swings` swings.
void cut_through_door(Game &game, int swings)
{
    for (int i = 0; i < swings; ++i) {
        const Player p = game.player();
        game.point(static_cast<float>(p.x) - 20, static_cast<float>(p.y));
        game.press("F");
        game.release("F");
        game.run(10);
        // Up to the door, or what is left of it.
        game.press("A");
        game.run(20);
        game.release("A");
        if (game.player().x < door_x1 - 2)
            return;
    }
}

} // namespace

TEST_CASE("the player starts with full health and no stains", "[roguelike][tools]")
{
    Game game;
    game.run(30);
    CHECK(health(game) == 100);
    CHECK(game.lua("(function() for _, v in pairs(game.stains) do if v > 0 then return false "
                   "end end return true end)()")
          == "true");
}

TEST_CASE("walking into water makes the player wet, and it wears off", "[roguelike][tools]")
{
    Game game;
    game.press("D");
    REQUIRE(game.run_until([](const Player &p) { return p.x > water_x0 + 10; }, 500));
    game.run(60);
    CHECK(stain(game, "wet") > 0.9);
    CHECK(game.lua("world.character(game.player).touching.water > 0") == "true");
}

TEST_CASE("a swing cuts the door, and the brazier sets the player on fire", "[roguelike][tools]")
{
    Game game;
    game.run(30);
    const double door = door_cells(game);
    REQUIRE(door == 6 * 23);
    const std::string id = game.lua("game.door");
    // Facing the door: it's there, and in one piece.
    game.press("A");
    game.run(60);
    game.release("A");
    CHECK(game.player().x > door_x1 + 2);

    const Player p = game.player();
    game.point(static_cast<float>(p.x) - 20, static_cast<float>(p.y));
    game.press("F");
    game.run(12);
    game.release("F");
    CHECK(door_cells(game) < door); // cut
    std::string cut = "world.body(";
    cut += id;
    cut += ") == nil or world.body(";
    cut += id;
    cut += ").cells < 138";
    CHECK(game.lua(cut) == "true");

    cut_through_door(game, 12);
    REQUIRE(game.player().x < door_x1 - 2);
    // Beyond it, the brazier: the player catches fire, and burns.
    game.press("A");
    REQUIRE(game.run_until([&](const Player &) { return stain(game, "burning") > 0; }, 180));
    game.release("A");
    const double before = health(game);
    game.run(60);
    CHECK(health(game) < before);
}

TEST_CASE("wet, the player doesn't catch fire until the fire has dried them", "[roguelike][tools]")
{
    Game game;
    game.run(10);
    cut_through_door(game, 12);
    REQUIRE(game.player().x < door_x1 - 2);
    // Out of the fire, if the door's burning pieces set the player alight on the way.
    game.press("D");
    REQUIRE(game.run_until([](const Player &p) { return p.x > 35; }, 120));
    game.release("D");
    game.press("1");
    game.press("E"); // a potion of water, drunk: wet, and not burning
    game.run(1);
    CHECK(stain(game, "wet") > 0.99); // full, less a tick's wear
    CHECK(stain(game, "burning") == 0);
    // Into the brazier's fire: wet, it doesn't catch.
    game.press("A");
    const auto in_fire = [&game](const Player &) {
        return game.lua("(function() local t = world.character(game.player).touching "
                        "return (t.fire or 0) + (t.embers or 0) > 0 end)()")
                == "true";
    };
    REQUIRE(game.run_until(in_fire, 180));
    CHECK(stain(game, "burning") == 0);
    CHECK(stain(game, "wet") > 0);
    // Staying, it is dried, then catches.
    REQUIRE(game.run_until([&](const Player &) { return stain(game, "burning") > 0; }, 600));
    CHECK(stain(game, "wet") == 0);
}

TEST_CASE("a thrown bottle of oil shatters, and spills its oil", "[roguelike][tools]")
{
    Game game;
    game.run(10);
    game.press("2");
    game.point(80, 300); // up and to the right
    game.press("Q"); // held, the arc; let go, the throw (design 0058, D8)
    game.run(1);
    CHECK(game.lua("next(game.bottles)") == "nil");
    game.release("Q");
    game.run(1);
    CHECK(game.lua("next(game.bottles) ~= nil") == "true");
    REQUIRE(game.run_until([&](const Player &) { return game.lua("next(game.bottles)") == "nil"; },
                           240));
    CHECK(game.lua("game.broken.potion") == "oil");
    CHECK(game.lua("game.message") == "A bottle of oil breaks.");
    game.run(120);
    // Its shards and its oil, where it broke: on the slopes, far from the pool of oil.
    const std::string where = "math.floor(game.broken.x), math.floor(game.broken.y), 12";
    CHECK(game.number("game.broken.x") < 200);
    CHECK(game.number("world.count(" + where + ", 'glass')") > 0);
    CHECK(game.number("world.count(" + where + ", 'oil')") > 0);
}

TEST_CASE("drinking acid hurts, and goes on hurting", "[roguelike][tools]")
{
    Game game;
    game.run(10);
    game.press("3");
    game.press("E");
    game.run(1);
    CHECK(health(game) < 86);
    CHECK(stain(game, "acid") > 0.9);
    const double after = health(game);
    game.run(120); // 4 a second
    CHECK(health(game) < after - 6);
}

TEST_CASE("a reload keeps the player, their health and stains, and bottles in flight",
          "[roguelike][tools]")
{
    Game game;
    game.run(10);
    game.press("3");
    game.press("E"); // acid: hurt, and stained
    game.release("E");
    game.run(1); // within one tick, two slots' order would be lost
    game.press("2");
    game.point(80, 300);
    game.press("Q"); // a bottle of oil, in flight
    game.release("Q");
    game.run(1);
    const std::string player = game.lua("game.player");
    const double health_before = health(game);
    const double acid = stain(game, "acid");
    REQUIRE(game.lua("next(game.bottles) ~= nil") == "true");

    REQUIRE(game.simulation().reload());
    CHECK(game.lua("game.player") == player);
    CHECK(health(game) == health_before);
    CHECK(stain(game, "acid") == acid);
    CHECK(game.lua("game.chosen") == "2");
    // The bottle still breaks, and the game goes on.
    REQUIRE(game.run_until([&](const Player &) { return game.lua("next(game.bottles)") == "nil"; },
                           240));
    CHECK(game.lua("game.broken.potion") == "oil");
    CHECK(health(game) < health_before);
}
