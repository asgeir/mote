// Items and identification (design 0012), through the game's own scripts and keys: the
// pack, picking up, what makes a kind known, the scrolls, and items on the floors.

#include "game.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <string>

namespace {

using Catch::Matchers::EndsWith;
using Catch::Matchers::StartsWith;
using roguelike::testing::Game;

void key(Game &game, const std::string &k)
{
    game.press(k);
    game.release(k);
    game.run(1);
}

/// Puts an unknown item of the class and kind in the slot.
void give(Game &game, int slot, const std::string &cls, const std::string &kind)
{
    game.lua("game.pack[" + std::to_string(slot) + "] = { class = '" + cls + "', kind = '" + kind
             + "' }");
}

/// Down to floor 1, by bringing its stairs to the player.
void descend(Game &game)
{
    game.stairs_to_player();
    key(game, "Down");
    REQUIRE(game.lua("game.depth") == "1");
}

/// The items on the floor, by kind and place, in order: to compare two runs.
constexpr const char *lying = R"((function()
    local out = {}
    for _, list in ipairs({ game.bottles, game.scrolls, game.torches, game.gear }) do
        for id, item in pairs(list) do
            local b = world.body(id)
            out[#out + 1] = item.class .. ":" .. item.kind .. "@" .. math.floor(b.x) .. "," .. math.floor(b.y)
        end
    end
    table.sort(out)
    return table.concat(out, " ")
end)())";

} // namespace

TEST_CASE("appearances are the run's: the same for a seed, different by kind and seed",
          "[roguelike][items]")
{
    Game game;
    const char *names = R"((function()
        local a = require("items").appearances(%s)
        return a.potion.water .. "/" .. a.potion.oil .. "/" .. a.potion.acid .. "/"
            .. a.potion.poison .. "/" .. a.scroll.fire .. "/" .. a.scroll.teleportation
            .. "/" .. a.scroll.identify
    end)())";
    const auto of = [&](int seed) {
        std::string code = names;
        code.replace(code.find("%s"), 2, std::to_string(seed));
        return game.lua(code);
    };
    CHECK(of(1) == of(1));
    CHECK(of(1) != of(2));
    CHECK(game.lua("(function() local seen, a = {}, require('items').appearances(1) "
                   "for _, t in pairs(a) do for _, v in pairs(t) do "
                   "if seen[v] then return false end seen[v] = true end end return true end)()")
          == "true");
    // In play, the run's appearances are kept, and name what is unknown.
    give(game, 5, "potion", "oil");
    CHECK_THAT(game.lua("require('items').name(game, game.pack[5])"), EndsWith(" potion"));
    CHECK(game.lua("require('items').name(game, game.pack[2])") == "a potion of oil");
}

TEST_CASE("G picks up the item nearest, within reach, into a free slot", "[roguelike][items]")
{
    Game game;
    game.run(30);
    game.lua("local me = world.character(game.player) "
             "require('items').spawn(game, { class = 'scroll', kind = 'fire' }, me.x + 60, me.y + "
             "8)");
    game.run(30);
    key(game, "G");
    CHECK(game.lua("game.message") == "There is nothing here to pick up.");
    game.lua("local me = world.character(game.player) "
             "require('items').spawn(game, { class = 'potion', kind = 'acid' }, me.x + 8, me.y + "
             "8)");
    game.run(30);
    key(game, "G");
    CHECK_THAT(game.lua("game.message"), StartsWith("You pick up a "));
    CHECK_THAT(game.lua("game.message"), EndsWith(" potion (5)."));
    CHECK(game.lua("game.pack[5].kind") == "acid");
    CHECK(game.lua("next(game.bottles)") == "nil");
    // A full pack refuses.
    for (int slot = 6; slot <= 9; ++slot)
        give(game, slot, "potion", "water");
    game.lua(
            "local me = world.character(game.player) "
            "require('items').spawn(game, { class = 'potion', kind = 'oil' }, me.x + 8, me.y + 8)");
    game.run(30);
    key(game, "G");
    CHECK(game.lua("game.message") == "Your pack is full.");
}

TEST_CASE("drinking an unknown potion makes its kind known; a labelled one doesn't",
          "[roguelike][items]")
{
    Game game;
    game.run(10);
    key(game, "1"); // the first level's labelled water
    key(game, "E");
    CHECK(game.lua("game.known['potion:water']") == "nil");
    give(game, 5, "potion", "water");
    const std::string unknown = game.lua("require('items').name(game, game.pack[5])");
    key(game, "5");
    key(game, "E");
    CHECK(game.lua("game.message") == "You drink " + unknown + ": water.");
    CHECK(game.lua("game.known['potion:water']") == "true");
    CHECK(game.lua("game.pack[5]") == "nil");
    give(game, 6, "potion", "water");
    CHECK(game.lua("require('items').name(game, game.pack[6])") == "a potion of water");
}

TEST_CASE("an unknown bottle that breaks makes its kind known", "[roguelike][items]")
{
    Game game;
    game.run(10);
    give(game, 5, "potion", "oil");
    const std::string unknown = game.lua("require('items').name(game, game.pack[5])");
    key(game, "5");
    game.point(80, 300);
    key(game, "Q");
    REQUIRE(game.run_until([&](const auto &) { return game.lua("next(game.bottles)") == "nil"; },
                           240));
    CHECK(game.lua("game.known['potion:oil']") == "true");
    std::string expected = unknown + " was oil.";
    expected[0] = 'A';
    CHECK(game.lua("game.message") == expected);
}

TEST_CASE("a scroll of fire sets fire around the reader", "[roguelike][items]")
{
    Game game;
    game.run(10);
    give(game, 5, "scroll", "fire");
    key(game, "5");
    key(game, "E");
    CHECK_THAT(game.lua("game.message"), EndsWith("Flames burst out around you!"));
    CHECK(game.lua("game.known['scroll:fire']") == "true");
    // The flames fly out for a few ticks first (design 0040).
    game.run(8);
    CHECK(game.number("local me = world.character(game.player) "
                      "return world.count(math.floor(me.x), math.floor(me.y), 20, 'fire')")
          > 10);
}

TEST_CASE("a scroll of fire bolts blasts a hole where the bolt hits", "[roguelike][items]")
{
    Game game;
    game.run(10);
    // Down into the floor, ahead of the reader; the game's on_effect still runs.
    game.lua("local me = world.character(game.player) "
             "game.pointer = { x = me.x + 20, y = me.y + 30 } "
             "local was = on_effect "
             "on_effect = function(e) if e.type == 'hit' then hit = e end was(e) end");
    give(game, 5, "scroll", "fire_bolt");
    key(game, "5");
    key(game, "E");
    CHECK_THAT(game.lua("game.message"), EndsWith("A bolt of fire flies from your hands!"));
    game.run(40);
    REQUIRE(game.lua("hit ~= nil") == "true");
    CHECK(game.lua("hit.name, hit.material") == "fire_bolt, stone");
    // The cell it hit, and those round it, are carved.
    CHECK(game.lua("world.material_at(math.floor(hit.x), math.floor(hit.y))") != "stone");
    CHECK(game.number("return world.count(math.floor(hit.x), math.floor(hit.y), 2, 'stone')") < 5);
}

TEST_CASE("a scroll of teleportation moves the reader to where the stairs can be reached",
          "[roguelike][items]")
{
    Game game;
    descend(game);
    game.run(30);
    const std::string before = game.lua("game.player");
    give(game, 5, "scroll", "teleportation");
    key(game, "5");
    key(game, "E");
    CHECK_THAT(game.lua("game.message"), EndsWith("You are somewhere else."));
    CHECK(game.lua("game.player") != before);
    CHECK(game.lua("world.body(" + before + ")") == "nil");
    // Where they were put is one of the floor's safe places: on it, or lifted clear of a
    // bump in its floor by at most a step, as a spawn in terrain is (design 0056).
    CHECK(game.lua(R"((function()
        local me = world.character(game.player)
        for _, p in ipairs(require("floor").safe_places(world.seed(), game.depth)) do
            local above = p.y - 8 - me.y
            if math.abs(p.x - me.x) < 1 and above > -1 and above < 4 + 1 then return true end
        end
        return false
    end)())")
          == "true");
    game.run(60);
    CHECK(game.lua("world.character(game.player).on_ground") == "true");
}

TEST_CASE("a scroll of identify makes an unknown kind in the pack known", "[roguelike][items]")
{
    Game game;
    game.run(10);
    give(game, 5, "potion", "acid");
    give(game, 6, "scroll", "identify");
    const std::string unknown = game.lua("require('items').name(game, game.pack[5])");
    key(game, "6");
    key(game, "E");
    CHECK(game.lua("game.known['potion:acid']") == "true");
    CHECK(game.lua("game.known['scroll:identify']") == "true");
    std::string said = unknown + " is a potion of acid.";
    said[0] = 'A';
    CHECK_THAT(game.lua("game.message"), EndsWith(said));
    // With nothing unknown left, it says so.
    give(game, 6, "scroll", "identify");
    key(game, "E");
    CHECK_THAT(game.lua("game.message"), EndsWith("but about nothing you carry."));
}

TEST_CASE("a floor's items lie at its marks, the same for the same seed and depth",
          "[roguelike][items]")
{
    Game one;
    descend(one);
    one.run(30);
    const std::string items = one.lua(lying);
    CHECK(one.number("#game.floor.items") > 0);
    // Every item lies at a mark, besides a shop's wares, which have a price.
    CHECK(one.lua("(function() local n = 0 for _, list in ipairs({ game.bottles, game.scrolls, "
                  "game.torches, game.gear }) do for _, i in pairs(list) do if not i.price then n "
                  "= n + 1 "
                  "end end end return n end)()")
          == one.lua("#game.floor.items"));
    Game two;
    descend(two);
    two.run(30);
    CHECK(two.lua(lying) == items);
}

TEST_CASE("a scroll in fire burns, and is gone from the floor's items", "[roguelike][items]")
{
    Game game;
    game.run(10);
    const std::string id = game.lua("return require('items').spawn(game, "
                                    "{ class = 'scroll', kind = 'fire' }, 50, 344)");
    REQUIRE(id != "0");
    game.run(20);
    game.lua("world.spawn_circle(50, 338, 4, 'fire')");
    REQUIRE(game.run_until(
            [&](const auto &) { return game.lua("world.body(" + id + ")") == "nil"; }, 600));
    game.run(10);
    CHECK(game.lua("game.scrolls[" + id + "]") == "nil");
}
