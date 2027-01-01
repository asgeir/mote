// People in the dungeon (design 0018): sides and grudges, a lost adventurer who follows,
// shops, and followers on the stairs.

#include "game.h"

#include <catch2/catch_test_macros.hpp>

#include <string>

using roguelike::testing::Game;

namespace {

/// A creature of `kind` on the first level, its feet on the floor at x. Returns its id.
std::string spawn(Game &game, const std::string &kind, int x)
{
    return game.lua("require('creatures').spawn(game, '" + kind + "', " + std::to_string(x)
                    + ", 344)");
}

std::string field(Game &game, const std::string &id, const std::string &name)
{
    return game.lua("game.creatures[" + id + "] and game.creatures[" + id + "]." + name);
}

void key(Game &game, const char *k)
{
    game.press(k);
    game.release(k);
    game.run(1);
}

/// Puts the player at `where` (a Lua expression for { x, y }, their feet's middle), and
/// lets them settle.
void stand_at(Game &game, const std::string &where)
{
    game.lua("local at = " + where
             + " world.remove_body(game.player) "
               "game.player = world.spawn_character(math.floor(at.x), math.floor(at.y), "
               "require('creatures').player)");
    game.run(20);
}

/// Down the stairs, from beside them.
void down(Game &game)
{
    stand_at(game, "game.stairs");
    key(game, "Down");
}

/// Down to the first floor that has a shop.
void to_a_shop(Game &game)
{
    game.run(10);
    for (int depth = 1; depth <= 4; ++depth) {
        down(game);
        if (game.lua("game.floor.shop ~= nil") == "true")
            return;
    }
}

/// The first of the shop's items still lying in it: its id.
constexpr const char *ware = R"((function()
    local ids = {}
    for id, item in pairs(game.bottles) do if item.owner then ids[#ids + 1] = id end end
    for id, item in pairs(game.scrolls) do if item.owner then ids[#ids + 1] = id end end
    table.sort(ids)
    return ids[1]
end)())";

} // namespace

TEST_CASE("T asks a lost adventurer to follow, then to wait", "[roguelike][people]")
{
    Game game;
    game.run(10);
    const std::string adventurer = spawn(game, "adventurer", 42);
    game.run(5);
    key(game, "T");
    CHECK(game.lua("game.message") == "The adventurer: \"I'll come with you.\"");
    CHECK(field(game, adventurer, "leader") == "player");
    CHECK(field(game, adventurer, "side") == "player");
    key(game, "T");
    CHECK(game.lua("game.message") == "The adventurer: \"I'll wait here.\"");
    CHECK(field(game, adventurer, "waiting") == "true");
}

TEST_CASE("T with no one near says so", "[roguelike][people]")
{
    Game game;
    game.run(10);
    key(game, "T");
    CHECK(game.lua("game.message") == "There is no one here to talk to.");
}

TEST_CASE("a follower keeps up with the player", "[roguelike][people]")
{
    Game game;
    game.run(10);
    const std::string adventurer = spawn(game, "adventurer", 58);
    game.lua("game.creatures[" + adventurer + "].leader = 'player'");
    REQUIRE(game.run_until(
            [&](const auto &) { return field(game, adventurer, "goal") == "follow"; }, 60));
    CHECK(game.run_until(
            [&](const auto &) {
                return game.number("math.abs(world.character(" + adventurer
                                   + ").x - world.character(game.player).x)")
                        <= 24;
            },
            300));
}

TEST_CASE("a monster leaves a waiting adventurer be, and goes after a follower",
          "[roguelike][people]")
{
    Game game;
    game.run(10);
    game.lua("world.fill_rect(42, 300, 46, 343, 'stone')"); // the player out of it
    const std::string adventurer = spawn(game, "adventurer", 52);
    const std::string rat = spawn(game, "rat", 58);
    game.lua("game.creatures[" + rat + "].state = 'awake'");
    game.run(60);
    CHECK(field(game, rat, "foe") == "nil");
    CHECK(field(game, adventurer, "health") == "40");
    // Following, it is on the player's side: the rat's foe, and the rat its.
    game.lua("game.creatures[" + adventurer + "].leader = 'player' game.creatures[" + adventurer
             + "].side = 'player'");
    REQUIRE(game.run_until([&](const auto &) { return field(game, rat, "foe") == adventurer; },
                           60));
    CHECK(game.run_until(
            [&](const auto &) {
                return field(game, rat, "health") != "10"
                        || field(game, adventurer, "health") != "40";
            },
            600));
}

TEST_CASE("a follower the player strikes turns on them", "[roguelike][people]")
{
    Game game;
    game.run(10);
    const std::string adventurer = spawn(game, "adventurer", 42);
    game.run(5);
    key(game, "T");
    REQUIRE(field(game, adventurer, "leader") == "player");
    const double ax = game.number("world.character(" + adventurer + ").x");
    game.point(static_cast<float>(ax), 336.0f);
    key(game, "F");
    game.run(10);
    CHECK(field(game, adventurer, "grudges.player") == "true");
    CHECK(field(game, adventurer, "leader") == "nil");
    CHECK(field(game, adventurer, "side") == "people");
    REQUIRE(game.run_until([&](const auto &) { return game.number("game.health") < 100; }, 600));
    CHECK(game.lua("game.message") == "The adventurer hits you.");
    key(game, "T");
    CHECK(game.lua("game.message") == "\"Get away from me!\"");
}

TEST_CASE("a bottle thrown at someone angers them", "[roguelike][people]")
{
    Game game;
    game.run(10);
    const std::string adventurer = spawn(game, "adventurer", 70);
    game.run(5);
    const double ax = game.number("world.character(" + adventurer + ").x");
    game.point(static_cast<float>(ax), 330.0f);
    key(game, "Q"); // slot 1: a potion of water
    REQUIRE(game.run_until(
            [&](const auto &) { return game.lua("next(game.bottles) == nil") == "true"; }, 120));
    CHECK(field(game, adventurer, "grudges.player") == "true");
}

TEST_CASE("a shop is on some floors, the same for the same seed, and never the last",
          "[roguelike][people]")
{
    Game game;
    CHECK(game.lua(R"((function()
        local floor = require("floor")
        local shops = 0
        for seed = 1, 20 do
            for depth = 1, 5 do
                local a, b = floor.layout(seed, depth), floor.layout(seed, depth)
                if (a.shop == nil) ~= (b.shop == nil) then return "not the same" end
                if a.shop then
                    if depth == 5 then return "a shop on the last floor" end
                    if a.shop.rx ~= b.shop.rx or a.shop.ry ~= b.shop.ry then return "moved" end
                    if not floor.check(a) then return "no way through" end
                    shops = shops + 1
                end
            end
        end
        return shops > 10 and shops < 70 and "ok" or ("shops: " .. shops)
    end)())")
          == "ok");
}

TEST_CASE("picking up a shop's item quotes it, and T pays for it", "[roguelike][people]")
{
    Game game;
    to_a_shop(game);
    REQUIRE(game.lua("game.floor.shop ~= nil") == "true");
    const std::string item = game.lua(ware);
    REQUIRE(item != "nil");
    const std::string price =
            game.lua("(game.bottles[" + item + "] or game.scrolls[" + item + "]).price");
    stand_at(game, "world.body(" + item + ")");
    key(game, "G");
    CHECK(game.lua("game.message").find("For you, " + price + " gold.") != std::string::npos);
    const std::string keeper = game.lua("game.floor.shop.keeper");
    CHECK(game.lua("require('people').owed(game, " + keeper + ")") == price);
    stand_at(game, "game.floor.shop.post");
    // By the shopkeeper, within the door, is still inside: no thief.
    CHECK(game.lua("require('people').inside(game.floor.shop, world.character(game.player))")
          == "true");
    CHECK(field(game, keeper, "grudges.player") == "nil");
    // Too little gold: it says so, and nothing is paid.
    game.lua("game.gold = " + price + " - 1");
    key(game, "T");
    CHECK(game.lua("game.message")
          == "The shopkeeper: \"You owe " + price + " gold, and have " + game.lua("game.gold")
                  + ".\"");
    game.lua("game.gold = 100");
    key(game, "T");
    CHECK(game.lua("game.message") == "The shopkeeper: \"" + price + " gold. Thank you.\"");
    CHECK(game.number("game.gold") == 100 - std::stod(price));
    CHECK(game.lua("require('people').owed(game, " + keeper + ")") == "0");
}

TEST_CASE("the shopkeeper blocks the door while the player owes, and turns on a thief",
          "[roguelike][people]")
{
    Game game;
    to_a_shop(game);
    REQUIRE(game.lua("game.floor.shop ~= nil") == "true");
    const std::string keeper = game.lua("game.floor.shop.keeper");
    const std::string item = game.lua(ware);
    stand_at(game, "world.body(" + item + ")");
    key(game, "G");
    REQUIRE(game.run_until(
            [&](const auto &) {
                return game.number("math.abs(world.character(" + keeper
                                   + ").x - game.floor.shop.door.x)")
                        <= 3;
            },
            300));
    CHECK(field(game, keeper, "goal") == "guard");
    // Out past it, seen: a thief.
    stand_at(game,
             "{ x = game.floor.shop.door.x + (game.floor.shop.door.x < "
             "game.floor.shop.x0 and -24 or 24), y = game.floor.shop.post.y }");
    CHECK(field(game, keeper, "grudges.player") == "true");
    CHECK(game.lua("game.message") == "\"Thief!\" The shopkeeper comes after you.");
}

TEST_CASE("the shopkeeper buys what the player puts down in the shop, for half",
          "[roguelike][people]")
{
    Game game;
    to_a_shop(game);
    REQUIRE(game.lua("game.floor.shop ~= nil") == "true");
    stand_at(game, "game.floor.shop.post");
    game.lua("local s = game.floor.shop require('items').spawn(game, { class = 'potion', kind = "
             "'acid' }, (s.x0 + s.x1) / 2, game.floor.shop.post.y)");
    game.run(20);
    key(game, "T");
    CHECK(game.lua("game.message") == "The shopkeeper: \"15 gold for that.\"");
    CHECK(game.number("game.gold") == 65);
}

TEST_CASE("a follower near the player comes down the stairs; one waiting stays",
          "[roguelike][people]")
{
    Game game;
    game.run(10);
    const std::string near = spawn(game, "adventurer", 40);
    const std::string far = spawn(game, "adventurer", 120);
    game.lua("for _, id in ipairs({ " + near + ", " + far
             + " }) do game.creatures[id].leader = 'player' game.creatures[id].side = 'player' end "
               "game.creatures["
             + far + "].waiting = true");
    // The stairs to the player, so the near one is still near.
    game.stairs_to_player();
    key(game, "Down");
    REQUIRE(game.lua("game.depth") == "1");
    CHECK(game.lua("(function() local n = 0 for _, c in pairs(game.creatures) do if c.kind == "
                   "'adventurer' and c.leader == 'player' then n = n + 1 end end return n end)()")
          == "1");
    // The floor left keeps the one waiting, and not the one who came (design 0049, D8).
    const std::string kept = "keep.world.index.places['dungeon 1 floor 0'].kept.creatures[";
    CHECK(game.lua(kept + far + "].waiting") == "true");
    CHECK(game.lua(kept + near + "]") == "nil");
}

TEST_CASE("a follower who comes down the stairs is forgotten by those left behind",
          "[roguelike][people]")
{
    Game game;
    game.run(10);
    const std::string near = spawn(game, "adventurer", 40);
    const std::string far = spawn(game, "adventurer", 120);
    game.lua("local n, f = game.creatures[" + near + "], game.creatures[" + far
             + "] n.leader, n.side = 'player', 'player' f.leader, f.side, f.waiting = 'player', "
               "'player', true f.grudges["
             + near + "] = true f.foe = " + near);
    game.stairs_to_player();
    key(game, "Down");
    REQUIRE(game.lua("game.depth") == "1");
    // The one left behind holds nothing against an id that is gone (design 0018, D9).
    const std::string kept =
            "keep.world.index.places['dungeon 1 floor 0'].kept.creatures[" + far + "]";
    REQUIRE(game.lua(kept + ".waiting") == "true");
    std::string grudge = kept;
    grudge += ".grudges[" + near + "]";
    CHECK(game.lua(grudge) == "nil");
    CHECK(game.lua(kept + ".foe") == "nil");
}

TEST_CASE("a creature whose body goes without dying is forgotten: grudges, foe and leader",
          "[roguelike][people]")
{
    Game game;
    game.run(10);
    const std::string gone = spawn(game, "adventurer", 60);
    const std::string goblin = spawn(game, "goblin", 100);
    const std::string follower = spawn(game, "adventurer", 140);
    game.lua("local g, f = game.creatures[" + goblin + "], game.creatures[" + follower
             + "] g.grudges[" + gone + "] = true g.foe = " + gone + " f.leader = " + gone
             + " f.waiting = true");
    // Taken without creatures.forget, as a body that burns or dissolves away is: the game
    // hears of it in on_body_gone (design 0076).
    game.lua("world.remove_body(" + gone + ")");
    game.run(1);
    CHECK(field(game, gone, "kind") == "nil");
    CHECK(field(game, goblin, "grudges[" + gone + "]") == "nil");
    CHECK(field(game, goblin, "foe") == "nil");
    CHECK(field(game, follower, "leader") == "nil");
    CHECK(field(game, follower, "waiting") == "nil");
}

TEST_CASE("a creature sees past another character, not past a body", "[roguelike][people]")
{
    Game game;
    game.run(10);
    const std::string goblin = spawn(game, "goblin", 58);
    spawn(game, "adventurer", 44); // between the goblin and the player, at 30
    game.run(5);
    CHECK(game.lua("require('monsters').sees(game, " + goblin + ", 160)") == "true");
    game.lua("world.spawn_box(48, 320, 4, 24, 'wood')");
    game.run(2);
    CHECK(game.lua("require('monsters').sees(game, " + goblin + ", 160)") == "false");
}

TEST_CASE("a follower behind the player jumps over them to fight", "[roguelike][people]")
{
    Game game;
    game.run(10);
    // The player at 40, the adventurer behind them at 30, clear of the door (17 to 23).
    stand_at(game, "{ x = 40, y = 344 }");
    const std::string adventurer = spawn(game, "adventurer", 30);
    game.lua("game.creatures[" + adventurer + "].leader = 'player' game.creatures[" + adventurer
             + "].side = 'player'");
    const std::string goblin = spawn(game, "goblin", 56);
    game.lua("game.creatures[" + goblin + "].state = 'awake'");
    CHECK(game.run_until(
            [&](const auto &) {
                return game.lua("(function() local c = game.creatures[" + goblin
                                + "] return c == nil or c.health < 30 end)()")
                        == "true";
            },
            900));
    CHECK(game.number("world.character(" + adventurer + ").x") > 40);
}
