// Monsters (design 0013), through the game's own scripts and keys: they see, wake, come
// after the player and bite, are hurt by the sword and by their stains, and die. Awake,
// they think with the mind of design 0017: the old states are its goals and actions.

#include "game.h"

#include <catch2/catch_test_macros.hpp>

#include <string>

namespace {

using roguelike::testing::Game;

/// A monster of the kind on the first level, its feet on the floor at x: flat from 8 to
/// 59, where the ramp starts. Returns its id.
std::string spawn(Game &game, const std::string &kind, int x)
{
    return game.lua("require('monsters').spawn(game, '" + kind + "', " + std::to_string(x)
                    + ", 344)");
}

std::string state(Game &game, const std::string &id)
{
    return game.lua("game.creatures[" + id + "] and game.creatures[" + id + "].state");
}

/// The goal the monster pursues (design 0017): "kill" was design 0013's hunting.
std::string goal(Game &game, const std::string &id)
{
    return game.lua("game.creatures[" + id + "] and game.creatures[" + id + "].goal");
}

/// The action it runs: "bite" was design 0013's fighting.
std::string action(Game &game, const std::string &id)
{
    return game.lua("game.creatures[" + id + "] and game.creatures[" + id + "].path[2]");
}

double health(Game &game)
{
    return game.number("game.health");
}

/// Down to the floor, by bringing its stairs to the player, again and again.
void descend(Game &game, int depth)
{
    while (game.number("game.depth") < depth) {
        game.stairs_to_player();
        game.press("Down");
        game.release("Down");
        game.run(1);
    }
}

/// The floor's monsters, by kind and place, in order: to compare two runs.
constexpr const char *placed = R"((function()
    local out = {}
    for id, m in pairs(game.creatures) do
        local c = world.character(id)
        out[#out + 1] = m.kind .. "@" .. math.floor(c.x) .. "," .. math.floor(c.y)
    end
    table.sort(out)
    return table.concat(out, " ")
end)())";

/// Where the monster `id` is, for a failure's message.
std::string where(Game &game, const std::string &id)
{
    return game.lua("(function() local c = world.character(" + id
                    + ") return c and (math.floor(c.x) .. ',' .. math.floor(c.y)) end)()");
}

} // namespace

TEST_CASE("a monster wakes when it sees the player, and not through a wall",
          "[roguelike][monsters]")
{
    Game game;
    game.run(10);
    game.lua("world.fill_rect(42, 300, 46, 343, 'stone')");
    const std::string goblin = spawn(game, "goblin", 55);
    game.run(60);
    CHECK(state(game, goblin) == "asleep");
    game.lua("world.fill_rect(42, 300, 46, 343, 'air')");
    game.run(10);
    CHECK(state(game, goblin) != "asleep");
}

TEST_CASE("a goblin comes after the player, and bites", "[roguelike][monsters]")
{
    Game game;
    game.run(10);
    const std::string goblin = spawn(game, "goblin", 56);
    const double x = game.number("world.character(" + goblin + ").x");
    REQUIRE(game.run_until([&](const auto &) { return health(game) < 100; }, 600));
    CHECK(game.number("world.character(" + goblin + ").x") < x - 10);
    // Bitten, it plans again at its next think: to bite again, staying where it is.
    CHECK(game.run_until([&](const auto &) { return action(game, goblin) == "bite"; }, 8));
    CHECK(game.lua("game.message") == "The goblin bites you.");
    CHECK(health(game) == 92);
}

TEST_CASE("the sword kills a monster, which breaks into its cells", "[roguelike][monsters]")
{
    Game game;
    game.run(10);
    const std::string goblin = spawn(game, "goblin", 42);
    game.run(5);
    game.lua("game.creatures[" + goblin + "].health = 15");
    // Its cells as it dies: a figure's frames hold more or fewer (design 0043).
    game.lua("local creatures = require('creatures') local die = creatures.die "
             "creatures.die = function(g, id, m) dying = world.body(id).cells die(g, id, m) end");
    const double gx = game.number("world.character(" + goblin + ").x");
    game.point(static_cast<float>(gx), 336.0f);
    game.press("F");
    game.release("F");
    game.run(10);
    CHECK(game.lua("game.creatures[" + goblin + "]") == "nil");
    CHECK(game.lua("world.body(" + goblin + ")") == "nil");
    CHECK(game.lua("game.message") == "You kill the goblin.");
    // Its cells fly off, and land, every one: the loose cells of a goblin's figure's
    // materials in the world (design 0043).
    REQUIRE(game.run_until(
            [&](const auto &) { return game.simulation().world().particle_count() == 0; }, 600));
    CHECK(game.lua("(function() local n = 0 for y = 0, world.height() - 1 do "
                   "for x = 0, world.width() - 1 do local m = world.material_at(x, y) "
                   "if (m == 'goblin skin' or m == 'leather' or m == 'eye') "
                   "and world.body_at(x, y) == 0 then n = n + 1 end end end return n end)()")
          == game.lua("dying"));
}

TEST_CASE("a swing hurts a monster once", "[roguelike][monsters]")
{
    Game game;
    game.run(10);
    const std::string goblin = spawn(game, "goblin", 42);
    game.run(5);
    const double gx = game.number("world.character(" + goblin + ").x");
    game.point(static_cast<float>(gx), 336.0f);
    game.press("F");
    game.release("F");
    game.run(10);
    CHECK(game.lua("game.creatures[" + goblin + "].health") == "10");
    CHECK(state(game, goblin) != "asleep");
}

TEST_CASE("fire kills a rat; its stains are its own", "[roguelike][monsters]")
{
    Game game;
    game.run(10);
    game.lua("world.fill_rect(42, 300, 46, 343, 'stone')"); // out of the player's way
    const std::string rat = spawn(game, "rat", 54);
    game.run(5);
    // Fire round it, in the air: fire spawned on its cells would take them.
    game.lua("for y = 334, 343 do for x = 48, 60 do if world.material_at(x, y) == 'air' then "
             "world.spawn_circle(x, y, 0, 'fire') end end end");
    REQUIRE(game.run_until([&](const auto &) { return state(game, rat) == "nil"; }, 600));
    CHECK(game.lua("game.message") == "The rat dies.");
    CHECK(game.lua("game.stains.burning") == "0");
}

TEST_CASE("a hurt rat flees", "[roguelike][monsters]")
{
    Game game;
    game.run(10);
    const std::string rat = spawn(game, "rat", 56);
    game.lua("game.creatures[" + rat + "].health = 4");
    REQUIRE(game.run_until([&](const auto &) { return goal(game, rat) == "survive"; }, 120));
    const double x = game.number("world.character(" + rat + ").x");
    game.run(60);
    CHECK(game.number("world.character(" + rat + ").x") > x + 5);
}

TEST_CASE("an acid slime isn't hurt by acid, burns with it, and spills it when it dies",
          "[roguelike][monsters]")
{
    Game game;
    game.run(10);
    const std::string slime = spawn(game, "slime", 50);
    game.run(5);
    game.lua("world.spawn_circle(50, 336, 6, 'acid')");
    game.run(60);
    CHECK(game.lua("game.creatures[" + slime + "].health") == "25");
    REQUIRE(game.run_until(
            [&](const auto &) { return game.lua("game.message") == "The acid slime burns you."; },
            900));
    CHECK(game.number("game.stains.acid") > 0);
    game.lua("require('monsters').hurt(game, " + slime + ", 100, game.player)");
    CHECK(game.lua("game.message") == "You kill the acid slime.");
    game.run(5);
    CHECK(game.number("world.count(50, 336, 12, 'acid')") > 0);
}

TEST_CASE("a floor's monsters are the same for the same seed and depth", "[roguelike][monsters]")
{
    Game one;
    descend(one, 2);
    const std::string monsters = one.lua(placed);
    CHECK(!monsters.empty());
    // None near where the player arrives.
    CHECK(one.lua("(function() local s = game.floor.start for id in pairs(game.creatures) do "
                  "local c = world.character(id) if (c.x - s.x) ^ 2 + (c.y - s.y) ^ 2 < 90 ^ 2 "
                  "then return false end end return true end)()")
          == "true");
    // Asleep, every one; people (design 0018) are awake.
    CHECK(one.lua("(function() for _, m in pairs(game.creatures) do if m.side == 'monsters' "
                  "and m.state ~= 'asleep' "
                  "then return false end end return true end)()")
          == "true");
    Game two;
    descend(two, 2);
    CHECK(two.lua(placed) == monsters);
}

TEST_CASE("the first level has no monsters", "[roguelike][monsters]")
{
    Game game;
    game.run(10);
    CHECK(game.lua("next(game.creatures)") == "nil");
}

TEST_CASE("a reload keeps a monster's mind", "[roguelike][monsters]")
{
    Game game;
    game.run(10);
    const std::string goblin = spawn(game, "goblin", 56);
    REQUIRE(game.run_until([&](const auto &) { return goal(game, goblin) == "kill"; }, 60));
    const std::string plan = game.lua("table.concat(game.creatures[" + goblin + "].plan, ',')");
    REQUIRE(game.simulation().reload());
    CHECK(goal(game, goblin) == "kill");
    CHECK(game.lua("table.concat(game.creatures[" + goblin + "].plan, ',')") == plan);
    CHECK(game.lua("game.creatures[" + goblin + "].kind") == "goblin");
    REQUIRE(game.run_until([&](const auto &) { return health(game) < 100; }, 600));
}

TEST_CASE("a monster stops at a drop it couldn't climb, and goes down it to the player",
          "[roguelike][monsters]")
{
    Game game;
    game.run(10);
    // A pit 30 cells deep between the player, at 30, and a rat.
    game.lua("world.fill_rect(38, 344, 47, 373, 'air')");
    const std::string rat = spawn(game, "rat", 56);
    game.run(300);
    INFO("the rat at " << where(game, rat));
    CHECK(goal(game, rat) == "kill");
    CHECK(game.number("world.character(" + rat + ").x") > 47);
    CHECK(game.number("world.character(" + rat + ").y") < 344);
    // The pit widened under the player: they fall in, and the rat comes down after them.
    game.lua("world.fill_rect(24, 344, 37, 373, 'air')");
    CHECK(game.run_until(
            [&](const auto &) { return game.number("world.character(" + rat + ").y") > 360; },
            600));
}

TEST_CASE("a monster keeps out of a pool of lava too shallow to be a drop",
          "[roguelike][monsters][lava]")
{
    Game game;
    game.run(10);
    // A pool 3 cells deep between the player, at 30, and a rat: no drop, but lava (design
    // 0081, D4). Held lava, so it doesn't flow or set.
    game.lua("world.fill_rect(38, 344, 47, 346, 'held lava')");
    const std::string rat = spawn(game, "rat", 56);
    game.run(300);
    INFO("the rat at " << where(game, rat));
    CHECK(goal(game, rat) == "kill");
    CHECK(game.number("world.character(" + rat + ").x") > 47);
    CHECK(game.lua("game.creatures[" + rat + "] ~= nil") == "true");
}

TEST_CASE("a monster sees through its own body, and through no wall", "[roguelike][monsters]")
{
    Game game;
    game.run(10);
    const std::string goblin = spawn(game, "goblin", 56);
    game.run(2);
    const std::string sees = "require('monsters').sees(game, " + goblin + ", 160)";
    CHECK(game.lua(sees) == "true");
    game.lua("world.fill_rect(42, 300, 46, 343, 'stone')");
    CHECK(game.lua(sees) == "false");
}
