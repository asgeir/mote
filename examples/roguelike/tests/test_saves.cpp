// The world's folder (design 0049, D8, D9): written at each change of place and at quit,
// and gone on with at the next start, through the game's own scripts.

#include "game.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

using roguelike::testing::Folder;
using roguelike::testing::Game;
using roguelike::testing::Player;
using roguelike::testing::Start;

namespace {

void down_the_stairs(Game &game)
{
    game.stairs_to_player();
    game.press("Down");
    game.release("Down");
    game.run(1);
    REQUIRE(game.lua("game.depth") == "1");
}

void key(Game &game, const char *name)
{
    game.press(name);
    game.release(name);
    game.run(1);
}

/// The files in the world's places folder, by name, sorted, as "a, b, c".
std::string places(const Folder &saves)
{
    std::vector<std::string> names;
    for (const auto &world : std::filesystem::directory_iterator(saves.path() / "worlds")) {
        for (const auto &file : std::filesystem::directory_iterator(world.path() / "places")) {
            names.push_back(file.path().filename().string());
        }
    }
    std::ranges::sort(names);
    std::string out;
    for (const std::string &name : names) {
        out += (out.empty() ? "" : ", ") + name;
    }
    return out;
}

} // namespace

TEST_CASE("quitting writes the world, and the next start goes on with the adventurer",
          "[roguelike][saves]")
{
    const Folder saves;
    std::string where;
    std::string health;
    {
        Game game(saves.path());
        CHECK(game.lua("game.run") == "1");
        down_the_stairs(game);
        game.lua("game.health = 61 game.gold = 77");
        game.run(60);
        where = game.lua("math.floor(world.character(game.player).x)");
        health = game.lua("game.health");
        game.simulation().quit();
    }
    // A file a place: the map, the settlement set out from, and the two floors (D8).
    CHECK(places(saves)
          == "dungeon 1 floor 0.1.world, dungeon 1 floor 1.1.world, map.2.world, "
             "settlement 1.1.world");
    Game game(saves.path(), Start::screens);
    CHECK(game.lua("keep.screen, #keep.worlds, keep.worlds[1].adventurer") == "worlds, 1, true");
    key(game, "E");
    CHECK(game.lua("keep.screen, game.at") == "nil, dungeon 1 floor 1");
    CHECK(game.lua("game.run, game.depth, game.gold") == "1, 1, 77");
    CHECK(game.lua("game.health") == health);
    CHECK(game.lua("math.floor(world.character(game.player).x)") == where);
    CHECK(game.lua("camera.follow == game.player, sight.follow == game.player") == "true, true");
    game.run(60);
    const Player p = game.player();
    CHECK(p.on_ground);
    // The first level is kept: up the stairs, it is read, not made.
    game.lua("local me = world.character(game.player) game.up = { x = me.feet_x, y = me.feet_y }");
    key(game, "W");
    CHECK(game.lua("game.depth") == "0");
}

TEST_CASE(
        "a death writes the world with no adventurer, and the next is a new one from a settlement",
        "[roguelike][saves]")
{
    const Folder saves;
    {
        Game game(saves.path());
        game.lua("game.health = 0");
        game.run(1);
        CHECK(game.lua("require('worlds').list()[1].adventurer") == "false");
        game.simulation().quit(); // writes nothing more: no adventurer
        CHECK(game.lua("require('worlds').list()[1].adventurer") == "false");
    }
    {
        Game game(saves.path(), Start::screens);
        key(game, "E"); // the world, with no adventurer: its settlements
        CHECK(game.lua("keep.screen") == "camps");
        key(game, "E"); // the new adventurer is in the first (design 0050, D2)
        CHECK(game.lua("keep.screen, game.at, game.run") == "nil, settlement 1, 2");
        game.simulation().quit();
    }
    Game game(saves.path(), Start::screens);
    key(game, "E");
    CHECK(game.lua("keep.screen, game.at, game.run") == "nil, settlement 1, 2");
}

TEST_CASE("a creature's timer, saved at a quit, is as near after the next start (design 0068)",
          "[roguelike][saves]")
{
    const Folder saves;
    std::string rat;
    {
        Game game(saves.path());
        game.run(600);
        rat = game.lua("require('monsters').spawn(game, 'rat', 360, 260)");
        REQUIRE(rat != "nil");
        game.lua("game.creatures[" + rat + "].bite_at = world.tick() + 60");
        game.simulation().quit(); // writes the floor, the rat with it
    }
    Game game(saves.path(), Start::screens);
    key(game, "E");
    REQUIRE(game.lua("game.at") == "dungeon 1 floor 0");
    // The tick is back where it was, so the rat bites within the minute it was due in.
    CHECK(game.number("world.tick()") >= 600);
    CHECK(game.lua("(function() for _, c in pairs(game.creatures) do if c.kind == 'rat' and "
                   "c.bite_at then return c.bite_at - world.tick() <= 60 end end end)()")
          == "true");
}

TEST_CASE("a bolt in the air when the game was quit hits when its world is read again",
          "[roguelike][saves]")
{
    // The spell is defined when it is cast; its world's file keeps the definitions what
    // is in flight needs (design 0075), so the next start, which never cast it, plays
    // its hit.
    const Folder saves;
    std::string bolt;
    {
        Game game(saves.path());
        bolt = game.lua("local m = require('magic') local _, id = m.cast(game, "
                        "game.tome.pages[1], game.player, 0, 100) return id");
        game.run(1);
        REQUIRE(game.lua("world.effect(" + bolt + ").projectiles") == "1");
        game.simulation().quit();
    }
    Game game(saves.path());
    REQUIRE(game.lua("world.effect(" + bolt + ") ~= nil") == "true");
    bool hit = false;
    for (int tick = 0; tick < 60 && !hit; ++tick) {
        game.run(1);
        for (const mote::EffectEvent &e : game.simulation().world().effect_events()) {
            hit = hit || e.name.ends_with(":hit");
        }
    }
    CHECK(hit);
}

TEST_CASE("a world that can't be opened says why on the worlds screen", "[roguelike][saves]")
{
    const Folder saves;
    {
        Game game(saves.path());
        game.simulation().quit();
    }
    const std::filesystem::path world =
            std::filesystem::directory_iterator(saves.path() / "worlds")->path();
    std::filesystem::remove(world / "map.data");
    Game game(saves.path(), Start::screens);
    key(game, "E");
    CHECK(game.lua("keep.screen") == "worlds");
    CHECK(game.lua("keep.open_failed").rfind("That world can't be opened: ", 0) == 0);
}

TEST_CASE("a place's file the index doesn't name is removed at the next start",
          "[roguelike][saves]")
{
    const Folder saves;
    {
        Game game(saves.path());
        game.simulation().quit();
    }
    // As if a write had stopped between the place's file and the index (D8).
    const std::filesystem::path folder =
            std::filesystem::directory_iterator(saves.path() / "worlds")->path() / "places";
    std::filesystem::copy_file(folder / "dungeon 1 floor 0.1.world",
                               folder / "dungeon 1 floor 0.2.world");
    Game game(saves.path(), Start::screens);
    key(game, "E");
    CHECK(game.lua("game.at") == "dungeon 1 floor 0");
    CHECK(places(saves) == "dungeon 1 floor 0.1.world, map.2.world, settlement 1.1.world");
}

TEST_CASE("several worlds are kept, each in its own folder, and one can be removed",
          "[roguelike][saves]")
{
    const Folder saves;
    {
        Game game(saves.path());
        game.simulation().quit();
    }
    Game game(saves.path(), Start::screens);
    CHECK(game.lua("#keep.worlds") == "1");
    const std::string first = game.lua("keep.worlds[1].name");
    key(game, "D"); // past the world kept, to a new one
    key(game, "E");
    CHECK(game.lua("keep.screen") == "camps");
    CHECK(game.lua("keep.world.index.name") != first);
    CHECK(game.lua("#require('worlds').list()") == "2");
    game.lua("keep.pending = { what = 'worlds' }");
    game.run(1);
    CHECK(game.lua("keep.screen, #keep.worlds") == "worlds, 2");
    game.lua("for _, w in ipairs(keep.worlds) do if w.name == '" + first
             + "' then keep.pending = { what = 'remove', folder = w.folder } end end");
    game.run(1);
    CHECK(game.lua("#keep.worlds") == "1");
    CHECK(game.lua("keep.worlds[1].name") != first);
}
