// Minds (design 0017): the planner, the hierarchy of states, and goblins that gather and
// throw.

#include "game.h"

#include <catch2/catch_test_macros.hpp>

#include <string>

using roguelike::testing::Game;

namespace {

/// A monster of the kind on the first level, its feet on the floor at x, awake.
std::string awake(Game &game, const std::string &kind, int x)
{
    const std::string id = game.lua("require('monsters').spawn(game, '" + kind + "', "
                                    + std::to_string(x) + ", 344)");
    game.lua("game.creatures[" + id + "].state = 'awake'");
    return id;
}

/// The plan for the goblin's actions from these facts to the goal `kill`.
std::string plan(Game &game, const std::string &facts)
{
    return game.lua(
            "(function() local monsters, creatures = require('monsters'), require('creatures') "
            "local p = require('mind').plan("
            + facts
            + ", creatures.goals.kill.wants, monsters.kinds.goblin.mind.actions, "
              "creatures.actions) return p and table.concat(p, ',') or 'none' end)()");
}

/// A wall between the player, at 30, and a monster beyond x 46.
void wall(Game &game, const char *material = "stone")
{
    game.lua(std::string("world.fill_rect(42, 300, 46, 343, '") + material + "')");
}

} // namespace

TEST_CASE("the planner finds the cheapest plan, the same each time", "[roguelike][minds]")
{
    Game game;
    // Far, with a potion: a throw (1.5) costs less than going and biting (2).
    CHECK(plan(game, "{ sees_foe = true, knows_foe = true, holds_throwable = true }") == "throw");
    // Near, a bite (1) costs less than a throw.
    CHECK(plan(game,
               "{ sees_foe = true, knows_foe = true, near_foe = true, "
               "holds_throwable = true }")
          == "bite");
    // Nothing to throw: go, then bite.
    CHECK(plan(game, "{ sees_foe = true, knows_foe = true }") == "chase,bite");
    // Where the player was, not seen now: go there, expecting to see them.
    CHECK(plan(game, "{ knows_foe = true }") == "chase,bite");
    // Nothing known of the player: no plan reaches the goal.
    CHECK(plan(game, "{}") == "none");
}

TEST_CASE("an event goes up from the running state until something handles it",
          "[roguelike][minds]")
{
    Game game;
    // A made-up kind with one action, whose state handles "hurt" itself, and whose action
    // doesn't: hurt, it runs on; a goal changing, "awake" makes it plan again.
    const std::string result = game.lua(R"((function()
        local mind = require('mind')
        local runs = 0
        local actions = {
            work = { needs = {}, gives = { done = true }, cost = 1, start = 'busy',
                     states = { busy = { run = function() runs = runs + 1 end,
                                         on = { hurt = function() return nil end } } } },
        }
        local goals = {
            job = { wants = { done = true }, relevance = function(f) return f.other and 1 or 5 end },
            other = { wants = { done = true }, relevance = function(f) return f.other and 9 or 0 end },
        }
        local kind = { goals = { 'job', 'other' }, actions = { 'work' } }
        local m = {}
        mind.think(m, {}, {}, {}, kind, goals, actions)
        local first = m.goal .. '/' .. table.concat(m.path, '/')
        mind.think(m, {}, { 'hurt' }, {}, kind, goals, actions)
        local hurt = m.goal .. ' ' .. runs
        mind.think(m, { other = true }, {}, {}, kind, goals, actions)
        return first .. ', ' .. hurt .. ', ' .. m.goal
    end)())");
    CHECK(result == "job/awake/work/busy, job 2, other");
}

TEST_CASE("a goblin that sees a potion lying about, and no player, picks it up",
          "[roguelike][minds]")
{
    Game game;
    game.run(10);
    wall(game);
    const std::string goblin = awake(game, "goblin", 56);
    game.lua("require('items').spawn(game, { class = 'potion', kind = 'oil' }, 52, 344)");
    REQUIRE(game.run_until(
            [&](const auto &) { return game.lua("#game.creatures[" + goblin + "].pack") == "1"; },
            300));
    CHECK(game.lua("game.creatures[" + goblin + "].pack[1].kind") == "oil");
    CHECK(game.lua("next(game.bottles)") == "nil");
}

TEST_CASE("a goblin that sees the player throws a potion at them, and bites when near",
          "[roguelike][minds]")
{
    Game game;
    game.run(10);
    const std::string goblin = awake(game, "goblin", 56);
    game.lua("game.creatures[" + goblin + "].pack = { { class = 'potion', kind = 'water' } }");
    REQUIRE(game.run_until(
            [&](const auto &) { return game.lua("game.message") == "The goblin throws a potion!"; },
            120));
    CHECK(game.lua("#game.creatures[" + goblin + "].pack") == "0");
    CHECK(game.lua("next(game.bottles) ~= nil") == "true");
    // Nothing left to throw: it comes, and bites.
    REQUIRE(game.run_until([&](const auto &) { return game.number("game.health") < 100; }, 600));
    CHECK(game.lua("game.message") == "The goblin bites you.");
}

TEST_CASE("an aim cut short by a new plan is begun again, not finished at once",
          "[roguelike][minds]")
{
    Game game;
    // The aiming state alone, with a creature that sees its foe: it aims for
    // creatures.aim ticks, and a new plan, as after a hurt, aims again from the start.
    game.lua("aiming = require('creatures').actions.throw.states.aiming.run "
             "aimer = { plan = { 'throw' } } "
             "aim_state = { m = aimer, id = game.player, sees = true } aiming(aim_state)");
    game.run(10);
    game.lua("aimer.plan = { 'throw' } aiming(aim_state)");
    game.run(15); // past the first aim's end, not the second's
    CHECK(game.lua("aiming(aim_state)").empty()); // still aiming: it returns nothing
    game.run(10);
    CHECK(game.lua("aiming(aim_state)") == "throwing");
}

TEST_CASE("a goblin carries the amulet, and drops it when it dies", "[roguelike][minds]")
{
    Game game;
    game.run(10);
    wall(game);
    const std::string goblin = awake(game, "goblin", 56);
    game.lua("require('items').spawn(game, { class = 'amulet', kind = 'amulet', labelled = true }, "
             "52, 344)");
    REQUIRE(game.run_until(
            [&](const auto &) { return game.lua("#game.creatures[" + goblin + "].pack") == "1"; },
            300));
    CHECK(game.lua("next(game.amulets)") == "nil");
    game.lua("require('monsters').hurt(game, " + goblin + ", 100)");
    CHECK(game.lua("next(game.amulets) ~= nil") == "true");
}

TEST_CASE("a mind is plain data, and a reload keeps it", "[roguelike][minds]")
{
    Game game;
    game.run(10);
    const std::string goblin = awake(game, "goblin", 56);
    game.lua("game.creatures[" + goblin + "].pack = { { class = 'potion', kind = 'water' } }");
    REQUIRE(game.run_until(
            [&](const auto &) {
                return game.lua("(game.creatures[" + goblin + "].path or {})[3]") == "aiming";
            },
            60));
    const std::string mind = "(function() local m = game.creatures[" + goblin
            + "] return m.goal .. ' ' .. table.concat(m.plan, ',') .. ' ' .. "
              "table.concat(m.path, '/') end)()";
    const std::string before = game.lua(mind);
    CHECK(before == "kill throw awake/throw/aiming");
    REQUIRE(game.simulation().reload());
    CHECK(game.lua(mind) == before);
}
