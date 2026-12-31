// Aiming from the hands (design 0058): the attacks on the mouse's buttons and the pad's
// triggers, which aim is used, where every attack starts, the arrow that shows the aim, and
// a held throw's arc.

#include "game.h"

#include <mote/world.h>

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

using roguelike::testing::Game;

namespace {

void key(Game &game, const char *name)
{
    game.press(name);
    game.release(name);
    game.run(1);
}

/// The player in a clear room of stone on the first level's ground, out of the way of its
/// door and brazier, with nothing else about: the floor's top at y 261.
void clear_room(Game &game)
{
    game.lua("for id in pairs(game.creatures) do world.remove_body(id) end game.creatures = {} "
             "world.fill_rect(300, 160, 460, 260, 'air') world.fill_rect(300, 261, 460, 270, "
             "'stone') world.remove_body(game.player) game.player = "
             "world.spawn_character(320, 252, require('creatures').player)");
    game.run(20);
}

/// The specks of the aim now.
std::vector<mote::World::SpeckAt> aim_specks(Game &game)
{
    const mote::World &world = game.simulation().world();
    const mote::ParticleId aim = world.materials().particle("aim");
    std::vector<mote::World::SpeckAt> out;
    for (const mote::World::SpeckAt &s : world.specks()) {
        if (s.particle == aim)
            out.push_back(s);
    }
    return out;
}

} // namespace

TEST_CASE("the mouse's left button swings and its right button casts; on a pad, the triggers "
          "swing and cast, the right shoulder throws, and the left shoulder jumps",
          "[roguelike][aiming]")
{
    Game game;
    clear_room(game);
    const auto bound = [&](const char *action, const char *binding) {
        return game.lua(std::string("(function() for _, b in ipairs(input.bindings('") + action
                        + "')) do if b == '" + binding
                        + "' then return true end end "
                          "return false end)()");
    };
    CHECK(bound("swing", "mouse:left") == "true");
    CHECK(bound("cast", "mouse:right") == "true");
    CHECK(bound("swing", "pad:right_trigger") == "true");
    CHECK(bound("cast", "pad:left_trigger") == "true");
    CHECK(bound("throw", "pad:right_shoulder") == "true");
    CHECK(bound("jump", "pad:left_shoulder") == "true");
    CHECK(bound("next", "pad:dpad_right") == "true");
    CHECK(bound("previous", "pad:dpad_left") == "true");
    CHECK(bound("walk", "pad:dpad_right") == "false"); // the stick walks

    // The left button: a swing, cut on its "hit" frame.
    mote::Input &input = game.simulation().input();
    input.mouse(1, true);
    input.mouse(1, false);
    bool swung = false;
    for (int i = 0; i < 30 && !swung; ++i) {
        game.run(1);
        swung = game.lua("game.swing ~= nil") == "true";
    }
    CHECK(swung);
    // The right button: the open page, a bolt of fire.
    input.mouse(3, true);
    input.mouse(3, false);
    game.run(1);
    CHECK(game.number("game.mana") < 100);
}

TEST_CASE("the aim is the stick while it is pushed, else the mouse if it moved since, else the "
          "way the player faces",
          "[roguelike][aiming]")
{
    Game game;
    clear_room(game);
    mote::Input &input = game.simulation().input();
    game.run(1);
    CHECK(game.lua("keep.aiming") == "nil"); // nothing aims: the player faces

    game.point("400", "250");
    game.run(1);
    CHECK(game.lua("keep.aiming") == "mouse");

    input.pad_added(1, "pad");
    input.pad_axis(1, "right_x", -1);
    game.run(1);
    CHECK(game.lua("keep.aiming") == "stick");
    // Let go: the mouse, lying still over the window, doesn't take the aim back.
    input.pad_axis(1, "right_x", 0);
    game.run(1);
    CHECK(game.lua("keep.aiming") == "nil");
    // Moved, it does.
    game.point("410", "240");
    game.run(1);
    CHECK(game.lua("keep.aiming") == "mouse");
    // Off the window, nothing aims.
    input.point(std::nullopt);
    game.run(1);
    CHECK(game.lua("keep.aiming") == "nil");
}

TEST_CASE("an attack starts at the hand: from the torso, the arm's reach along the aim, before "
          "a wall, and for a throw clear of the thrower",
          "[roguelike][aiming]")
{
    Game game;
    clear_room(game);
    const auto hand = [&](const std::string &angle, const std::string &size) {
        return game.lua("(function() local x, y = require('creatures').hand(game, game.player, "
                        + angle + ", " + size
                        + ") local me = world.character(game.player) "
                          "return string.format('%.1f, %.1f', x - me.x, y - me.y) end)()");
    };
    // To the right, 7 cells from the torso's middle, a cell above the capsule's.
    CHECK(hand("0", "nil") == "7.0, -1.0");
    // Up, a potion clear of the head: the capsule's top 8 above its middle, the bottle's
    // half height 2, and a cell between.
    CHECK(hand("-math.pi / 2", "{ w = 3, h = 4 }") == "0.0, -11.0");
    // A wall 4 cells to the right: the hand stops before it.
    game.lua("local me = world.character(game.player) "
             "world.fill_rect(math.floor(me.x) + 4, 200, math.floor(me.x) + 6, 260, 'stone')");
    const std::string near = hand("0", "nil");
    INFO("before the wall: " << near);
    CHECK(std::stod(near.substr(0, near.find(','))) < 4);
}

TEST_CASE("a potion thrown straight up starts above the thrower's head, and doesn't break on "
          "them",
          "[roguelike][aiming]")
{
    Game game;
    clear_room(game);
    game.point("world.character(game.player).x", "world.character(game.player).y - 80");
    game.lua("game.pack[1] = { class = 'potion', kind = 'water' } game.chosen = 1");
    key(game, "Q");
    const std::string bottle = game.lua("(next(game.bottles))");
    REQUIRE(bottle != "nil");
    const double above =
            game.number("world.character(game.player).y - world.body(" + bottle + ").y");
    INFO("the bottle's middle is " << above << " cells above the player's");
    CHECK(above > 8);
    game.run(5);
    std::string rising = "game.bottles[" + bottle + "] ~= nil and world.body(";
    rising += bottle + ").vy < 0";
    CHECK(game.lua(rising) == "true"); // still whole, and rising
}

TEST_CASE("an arrow at the hand shows the aim while something aims, and nothing when nothing "
          "does",
          "[roguelike][aiming]")
{
    Game game;
    clear_room(game);
    game.run(1);
    CHECK(aim_specks(game).empty());
    game.point("world.character(game.player).x + 60", "world.character(game.player).y - 1");
    game.run(1);
    const std::vector<mote::World::SpeckAt> arrow = aim_specks(game);
    CHECK(arrow.size() == 9); // a shaft of 5, and a head of 2 each side
    const double me_x = game.number("world.character(game.player).x");
    for (const mote::World::SpeckAt &s : arrow) {
        CHECK(s.x > me_x + 5); // from the hand, to the right
        CHECK(s.x < me_x + 13);
    }
    // A tick later, the arrow is made anew, not added to.
    game.run(1);
    CHECK(aim_specks(game).size() == 9);
}

TEST_CASE("held, a throw shows its arc; let go, the thing lands where the arc ends",
          "[roguelike][aiming]")
{
    Game game;
    clear_room(game);
    game.lua("game.pack[1] = { class = 'potion', kind = 'water' } game.chosen = 1");
    game.point("world.character(game.player).x + 60", "world.character(game.player).y - 1");
    game.press("Q");
    game.run(1);
    const std::vector<mote::World::SpeckAt> shown = aim_specks(game);
    REQUIRE(shown.size() > 9); // the arrow, and the arc
    CHECK(game.lua("next(game.bottles)") == "nil"); // not thrown yet
    // The arc's end: its speck furthest along.
    float end_x = 0;
    float end_y = 0;
    for (const mote::World::SpeckAt &s : shown) {
        if (s.x > end_x) {
            end_x = s.x;
            end_y = s.y;
        }
    }
    game.release("Q");
    game.run(1);
    REQUIRE(game.lua("next(game.bottles) ~= nil") == "true");
    REQUIRE(game.run_until([&](const auto &) { return game.lua("game.broken ~= nil") == "true"; },
                           240));
    const double x = game.number("game.broken.x");
    const double y = game.number("game.broken.y");
    INFO("the arc ended at " << end_x << ", " << end_y << "; the bottle broke at " << x << ", "
                             << y);
    // Within a few cells: the arc shows a speck every 3 ticks, and stops at the cell the
    // bottle's middle meets, where the bottle breaks on its edge.
    CHECK(std::fabs(x - end_x) < 8);
    CHECK(std::fabs(y - end_y) < 8);
}
