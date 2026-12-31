// Light and sight in the game (design 0020): dark floors, torches, darkvision, the scrolls
// that show the floor, and creatures that see by light or darkvision.

#include "game.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>

#include <string>

namespace {

using roguelike::testing::Game;

void key(Game &game, const std::string &k)
{
    game.press(k);
    game.release(k);
    game.run(1);
}

/// Down to floor 1, by bringing its stairs to the player.
void descend(Game &game)
{
    game.stairs_to_player();
    key(game, "Down");
    REQUIRE(game.lua("game.depth") == "1");
}

/// The light's luminance at the cell `dx`, `dy` from the player's middle.
double light_near(Game &game, int dx, int dy)
{
    return game.number("(function() local me = world.character(game.player) return "
                       "world.light_at(math.floor(me.x) + "
                       + std::to_string(dx) + ", math.floor(me.y) + " + std::to_string(dy)
                       + ").luminance end)()");
}

/// The brightest the light is at the cell `dx`, `dy` from the player's middle over a
/// second: a torch flickers by its light's id and the tick (design 0021, D5), so one
/// reading depends on how many lights were made before it.
double brightest_near(Game &game, int dx, int dy)
{
    double best = 0;
    for (int tick = 0; tick < 60; ++tick) {
        best = std::max(best, light_near(game, dx, dy));
        game.run(1);
    }
    return best;
}

} // namespace

TEST_CASE("the first level is lit, the floors below are dark, and the player sees in both",
          "[roguelike][light]")
{
    Game game;
    game.run(10);
    // Overcast daylight (design 0021, D3), and out of view dimmed, not hidden (D7).
    CHECK(game.lua("local a = world.ambient() "
                   "return math.abs(a.r - 0.6) < 1e-6 and a.r == a.g and a.g == a.b")
          == "true");
    CHECK(game.lua("sight.outside") == "dimmed");
    CHECK(game.lua("sight.follow == game.player, sight.darkvision") == "true, 12");
    CHECK(game.number("sight.seen_count") > 1000);
    descend(game);
    game.run(5);
    CHECK(game.lua("local a = world.ambient() return a.r, a.g, a.b") == "0, 0, 0");
    CHECK(game.lua("sight.outside") == "remembered");
    CHECK(game.lua("sight.follow == game.player") == "true");
    // In the dark: what is near, by darkvision; not what is far.
    CHECK(game.lua("local me = world.character(game.player) "
                   "return sight:seen(math.floor(me.x) + 4, math.floor(me.y))")
          == "true");
    CHECK(game.lua("local me = world.character(game.player) "
                   "return sight:seen(math.floor(me.x) + 60, math.floor(me.y))")
          == "false");
}

TEST_CASE("a carried torch lights the player's way, and a thrown one where it lands",
          "[roguelike][light]")
{
    Game game;
    game.run(10);
    descend(game);
    game.run(5);
    CHECK(light_near(game, 0, -2) < 0.05);
    game.lua("game.pack[5] = { class = 'torch', kind = 'torch', labelled = true }");
    game.run(2);
    CHECK(game.lua("game.held_light ~= nil") == "true");
    CHECK(brightest_near(game, 0, -2) > 0.5);
    CHECK(game.lua("require('items').name(game, game.pack[5])") == "a torch");
    // Thrown: the player's light goes, and the torch's own lights where it is.
    key(game, "5");
    game.lua("local me = world.character(game.player) game.pointer = { x = me.x + 60, y = me.y }");
    key(game, "Q");
    game.run(120);
    CHECK(game.lua("game.held_light") == "nil");
    CHECK(game.lua("next(game.torches) ~= nil") == "true");
    CHECK(game.number("(function() local id = next(game.torches) local b = world.body(id) "
                      "return world.light_at(math.floor(b.x), math.floor(b.y) - 10).luminance "
                      "end)()")
          > 0.3);
    // Picked up again, it is carried: once it lies still, the player made beside it, where
    // they fit (design 0056).
    for (int i = 0; i < 600 && game.lua("world.body((next(game.torches))).awake") == "true"; ++i)
        game.run(1);
    REQUIRE(game.lua("world.body((next(game.torches))).awake") == "false");
    game.lua("local id = next(game.torches) local b = world.body(id) "
             "world.remove_body(game.player) game.player = world.spawn_character(math.floor(b.x) "
             "- 8, math.floor(b.y) + 2, "
             "require('creatures').player)");
    game.run(20);
    key(game, "G");
    CHECK(game.lua("game.message") == "You pick up a torch (5).");
    game.run(2);
    CHECK(game.lua("game.held_light ~= nil") == "true");
}

TEST_CASE("a potion of darkvision widens the player's darkvision, for a while",
          "[roguelike][light]")
{
    Game game;
    game.run(10);
    game.lua("game.pack[5] = { class = 'potion', kind = 'darkvision' }");
    key(game, "5");
    key(game, "E");
    game.run(1);
    CHECK(game.number("sight.darkvision") > 50);
    CHECK(game.number("game.stains.darkvision") > 0.99);
    // It wears off in a minute: a second takes a sixtieth.
    game.run(60);
    CHECK(game.number("game.stains.darkvision") < 0.99);
    CHECK(game.number("game.stains.darkvision") > 0.97);
    game.lua("game.stains.darkvision = 0.01");
    game.run(60);
    CHECK(game.number("sight.darkvision") == 12);
}

TEST_CASE("a scroll of magic mapping shows the floor, and one of clairvoyance the way down",
          "[roguelike][light]")
{
    Game game;
    game.run(10);
    descend(game);
    game.run(5);
    const double seen = game.number("sight.remembered_count");
    game.lua("game.pack[5] = { class = 'scroll', kind = 'magic_mapping' }");
    key(game, "5");
    key(game, "E");
    CHECK(game.lua("game.message").find("A map of the floor forms in your mind.")
          != std::string::npos);
    CHECK(game.number("sight.remembered_count") > seen * 5);
    CHECK(game.lua("game.known['scroll:magic_mapping']") == "true");

    Game other;
    other.run(10);
    descend(other);
    other.run(5);
    other.lua("game.pack[5] = { class = 'scroll', kind = 'clairvoyance' }");
    key(other, "5");
    key(other, "E");
    CHECK(other.lua("game.message").find("You see the way down.") != std::string::npos);
    other.run(2);
    CHECK(other.lua("sight:seen(math.floor(game.stairs.x), math.floor(game.stairs.y) - 8)")
          == "true");
    other.run(60 * 13);
    CHECK(other.lua("sight.viewpoints") == "0");
    CHECK(other.lua("sight:remembered(math.floor(game.stairs.x), math.floor(game.stairs.y) - 8)")
          == "true");
}

TEST_CASE("in the dark, a goblin sees the player and an adventurer doesn't; a torch shows them",
          "[roguelike][light]")
{
    Game game;
    game.run(10);
    descend(game);
    game.run(5);
    // A goblin and an adventurer 40 cells off, on the player's level, in the open.
    game.lua("local me = world.character(game.player) local creatures = require('creatures') "
             "goblin = creatures.spawn(game, 'goblin', me.x - 40, me.y + 8) "
             "adventurer = creatures.spawn(game, 'adventurer', me.x + 40, me.y + 8) "
             "world.fill_rect(math.floor(me.x) - 50, math.floor(me.y) - 30, math.floor(me.x) + 50, "
             "math.floor(me.y) + 7, 'air')");
    game.run(2);
    const std::string sees = "(function() local c = require('creatures') "
                             "return c.sees(game, goblin, game.player, 160), "
                             "c.sees(game, adventurer, game.player, 160) end)()";
    CHECK(game.lua(sees) == "true, false");
    game.lua("game.pack[5] = { class = 'torch', kind = 'torch', labelled = true }");
    game.run(2);
    CHECK(game.lua(sees) == "true, true");
}
