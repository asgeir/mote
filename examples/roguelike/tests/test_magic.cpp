// Magic (design 0057): the tome every adventurer carries, mana and what a spell costs,
// casting and turning the page, the tablets that teach runes, writing the tome, copying a
// scroll into it, the runes in a dead adventurer's tome, and the goblin shaman.

#include "game.h"

#include <catch2/catch_test_macros.hpp>

#include <string>

using roguelike::testing::Folder;
using roguelike::testing::Game;
using roguelike::testing::Start;

namespace {

void key(Game &game, const char *name)
{
    game.press(name);
    game.release(name);
    game.run(1);
}

/// The player in a clear room of stone, on the first level's ground, out of the way of
/// its door and brazier, with nothing else about.
void clear_room(Game &game)
{
    game.lua("for id in pairs(game.creatures) do world.remove_body(id) end game.creatures = {} "
             "world.fill_rect(300, 200, 420, 260, 'air') world.fill_rect(300, 261, 420, 270, "
             "'stone') world.remove_body(game.player) game.player = "
             "world.spawn_character(310, 252, require('creatures').player)");
    game.run(20);
}

/// The party to the map tile of the place of `kind` numbered `number`, and E.
void enter(Game &game, const std::string &kind, int number)
{
    game.lua("local map = require('map') map.draw_tile(keep.world.map, game.tile.x, game.tile.y) "
             "for _, p in ipairs(keep.world.map.places) do if p.kind == '"
             + kind + "' and p.number == " + std::to_string(number)
             + " then game.tile = { x = p.x, y = p.y } end end");
    key(game, "E");
}

/// Down the stairs of the floor the player is on.
void down(Game &game)
{
    game.lua("local at = game.stairs world.remove_body(game.player) "
             "game.player = world.spawn_character(at.x, at.y, require('creatures').player)");
    game.run(20);
    key(game, "S");
}

} // namespace

TEST_CASE("an adventurer sets out with a tome holding a bolt of fire, and full mana",
          "[roguelike][magic]")
{
    Game game;
    CHECK(game.lua("require('magic').name(game.tome.pages[1])") == "a bolt of fire");
    CHECK(game.lua("game.tome.open, #game.tome.pages, game.tome.pages[2]") == "1, 5, false");
    CHECK(game.lua("table.concat(require('magic').known(game.runes), ' ')") == "bolt fire");
    CHECK(game.lua("game.mana") == "100");
    // The tome is not in the pack.
    CHECK(game.lua("(function() for _, i in pairs(game.pack) do if i.class == 'tome' then "
                   "return true end end return false end)()")
          == "false");
}

TEST_CASE("a spell costs its form and element, half again for each modifier, and a quarter "
          "again for each piece of iron worn",
          "[roguelike][magic]")
{
    Game game;
    const auto cost = [&](const std::string &spell, const std::string &worn) {
        return game.lua("local m = require('magic') return m.cost(" + spell + ", " + worn + ")");
    };
    CHECK(cost("m.spell('bolt', 'fire')", "{}") == "25");
    CHECK(cost("m.spell('burst', 'fire')", "{}") == "40");
    CHECK(cost("m.spell('bolt', 'fire', { 'further' })", "{}") == "38"); // 37.5
    CHECK(cost("m.spell('bolt', 'fire', { 'further', 'twice' })", "{}") == "56"); // 56.25
    // The starting sword is iron; mail with it, two pieces.
    CHECK(cost("m.spell('bolt', 'fire')", "game.worn") == "31"); // 31.25
    CHECK(cost("m.spell('bolt', 'fire')",
               "{ weapon = game.worn.weapon, armour = { material = 'iron' } }")
          == "39"); // 39.06
    CHECK(cost("m.spell('bolt', 'fire')", "{ cloak = { material = 'cloth' } }") == "25");
}

TEST_CASE("C casts the open page toward the pointer, and X turns to the next written page",
          "[roguelike][magic]")
{
    Game game;
    clear_room(game);
    game.point("400", "246");
    // What the spell's effect tells the game, and who it says played it (design 0062, D1).
    game.lua("heard = {} local hook = on_effect "
             "on_effect = function(e) heard[#heard + 1] = e.type .. ' by ' .. e.by hook(e) end");
    key(game, "C");
    CHECK(game.number("game.mana") < 100 - 31 + 1);
    // The bolt flies right, and sets fire on its way; on bare stone it soon burns out.
    bool fire = false;
    for (int i = 0; i < 40 && !fire; ++i) {
        game.run(1);
        fire = game.number("world.count(390, 250, 30, 'fire')") > 0;
    }
    CHECK(fire);
    game.run(60);
    // The spell ended, played by the player.
    CHECK(game.lua("heard[#heard]") == "end by " + game.lua("game.player"));
    const std::string heard = game.lua("#heard");

    // Not enough mana: nothing cast, and the game says so.
    game.lua("game.mana = 10");
    key(game, "C");
    CHECK(game.lua("game.message") == "Not enough mana: a bolt of fire costs 31.");
    game.run(10);
    CHECK(game.lua("#heard") == heard); // no effect played

    // Mana fills again, full in 20 seconds.
    game.lua("game.mana = 0");
    game.run(600);
    CHECK(game.number("game.mana") > 49);
    CHECK(game.number("game.mana") < 51);

    // X turns past the empty pages.
    game.lua("game.tome.pages[4] = require('magic').spell('burst', 'fire')");
    key(game, "X");
    CHECK(game.lua("game.tome.open") == "4");
    key(game, "X");
    CHECK(game.lua("game.tome.open") == "1");
}

TEST_CASE("a spell's bolt hurts the creature it hits, by its element, and the creature knows "
          "who cast it",
          "[roguelike][magic]")
{
    Game game;
    clear_room(game);
    const std::string rat = game.lua("require('monsters').spawn(game, 'rat', 360, 260)");
    REQUIRE(rat != "nil");
    game.lua("game.creatures[" + rat + "].health = 100 game.creatures[" + rat
             + "].state = 'awake'");
    game.run(5);
    game.lua("local r = world.character(" + rat + ") game.mana = 100");
    game.point("world.character(" + rat + ").x", "world.character(" + rat + ").y");
    key(game, "C");
    bool hit = false;
    for (int i = 0; i < 40 && !hit; ++i) {
        game.run(1);
        hit = game.number("game.creatures[" + rat + "].health") < 100;
    }
    CHECK(hit);
    // 4 for the bolt of fire, and what burning takes after: well short of the whole rat.
    CHECK(game.number("game.creatures[" + rat + "].health") > 90);
    CHECK(game.lua("game.creatures[" + rat
                   + "].grudges[require('creatures').key(game, game.player)]")
          == "true");
}

TEST_CASE("a scroll of fire bolts' bolt starts where a spell's does, and hits a rat on the floor "
          "ahead",
          "[roguelike][magic]")
{
    Game game;
    clear_room(game);
    const std::string rat = game.lua("require('monsters').spawn(game, 'rat', 360, 260)");
    REQUIRE(rat != "nil");
    game.lua("game.creatures[" + rat + "].health = 100 game.creatures[" + rat
             + "].state = 'awake'");
    game.run(5);
    game.point("world.character(" + rat + ").x", "world.character(" + rat + ").y");
    game.lua("game.pack[5] = { class = 'scroll', kind = 'fire_bolt' } game.chosen = 5");
    key(game, "E");
    bool hit = false;
    for (int i = 0; i < 40 && !hit; ++i) {
        game.run(1);
        hit = game.number("game.creatures[" + rat + "].health") < 100;
    }
    CHECK(hit);
}

TEST_CASE("a burst of light lights the dark around the caster, and harms nothing",
          "[roguelike][magic]")
{
    Game game;
    clear_room(game);
    const std::string id = game.lua(
            "local m = require('magic') local mana, id = m.cast(game, m.spell('burst', 'light'), "
            "game.player, 0, 100, {}) return id");
    REQUIRE(id != "nil");
    game.run(2);
    CHECK(game.lua("require('magic').effects(require('magic').spell('burst', 'light'))"
                   "['spell:burst:light:'][1].light.ticks")
          == "1200");
    CHECK(game.number("game.health") == 100);
}

TEST_CASE("each place's rune is a draw of its own: two places teach the same one in about one "
          "world in eight, not in every world or none",
          "[roguelike][magic]")
{
    Game game(Start::screens);
    // Eight runes to draw from: two places agree by chance in one world in eight. Over 1,000
    // worlds that is 125, with a spread of about 10: 80 to 170 is more than four either
    // side. The worlds are fixed, so the answer is the same each run.
    const std::string agree = game.lua(R"((function()
        local magic = require('magic')
        local out = {}
        for _, pair in ipairs({ { 101, 201 }, { 101, 103 }, { 102, 301 } }) do
            local n = 0
            for seed = 1, 1000 do
                local s = seed * 1000003 + 12345678901
                if magic.place_rune(s, pair[1]) == magic.place_rune(s, pair[2]) then n = n + 1 end
            end
            out[#out + 1] = n
        end
        return table.concat(out, ' ')
    end)())");
    INFO("agreements in 1,000 worlds: " << agree);
    std::size_t at = 0;
    for (int i = 0; i < 3; ++i) {
        const std::size_t end = agree.find(' ', at);
        const int n = std::stoi(agree.substr(at, end - at));
        CHECK(n > 80);
        CHECK(n < 170);
        at = end + 1;
    }
}

TEST_CASE("a tablet by the temple's shrine teaches its rune once, and it is the same rune for "
          "every adventurer of the world",
          "[roguelike][magic]")
{
    Game game;
    REQUIRE(game.lua("quick_temple()") == "true");
    game.lua("for id in pairs(game.creatures) do world.remove_body(id) end game.creatures = {}");
    const std::string rune = game.lua("(function() for _, t in pairs(game.tablets) do "
                                      "return t.rune end end)()");
    INFO("the temple's rune: " << rune);
    REQUIRE(rune != "nil");
    CHECK(rune != "bolt");
    CHECK(rune != "fire");
    CHECK(game.lua("require('magic').place_rune(keep.world.index.seed, 201)") == rune);

    // Read with E, beside it.
    // Out of the shrine's reach: on the tablet's far side.
    game.lua(
            "local b = world.body((next(game.tablets))) "
            "local x = math.floor(b.x) + (b.x > game.shrine.x and 6 or -6) "
            "world.remove_body(game.player) "
            "game.player = world.spawn_character(x, math.floor(b.y), require('creatures').player)");
    game.run(20);
    key(game, "E");
    CHECK(game.lua("game.runes['" + rune + "']") == "true");
    CHECK(game.lua("game.message:sub(1, 34)") == "You read the tablet, and learn the");
    CHECK(game.lua("keep.world.history[#keep.world.history].kind") == "rune");
    const std::string lines = game.lua("#keep.world.history");
    // Known now: E does what it would without the tablet, and the history has no more.
    key(game, "E");
    CHECK(game.lua("#keep.world.history") == lines);
}

TEST_CASE("a tablet stands by each dungeon's amulet, with the dungeon's rune", "[roguelike][magic]")
{
    Game game;
    for (int depth = 1; depth <= 5; ++depth) {
        down(game);
    }
    REQUIRE(game.lua("game.depth") == "5");
    CHECK(game.lua("(function() for id, t in pairs(game.tablets) do local b = world.body(id) "
                   "return t.rune == require('magic').place_rune(keep.world.index.seed, 101) "
                   "and math.abs(b.x - game.floor.amulet.x) < 50 end end)()")
          == "true");
}

TEST_CASE("the tome is written at a shrine from the runes known", "[roguelike][magic]")
{
    Game game;
    REQUIRE(game.lua("quick_temple()") == "true");
    game.lua("game.runes.burst = true game.runes.acid = true game.runes.wider = true "
             "keep.shrine = true");
    const auto write = [&](int page, const char *change) {
        game.lua("keep.shrine_asked = { what = 'write', page = " + std::to_string(page)
                 + ", change = '" + change + "' }");
        game.run(1);
        return game.lua("require('magic').name(game.tome.pages[" + std::to_string(page) + "])");
    };
    // Away from the shrine, nothing is written.
    CHECK(write(2, "new") == "(empty)");
    game.lua("world.remove_body(game.player) game.player = world.spawn_character(game.shrine.x, "
             "game.shrine.y - 4, require('creatures').player)");
    game.run(20);
    CHECK(write(2, "new") == "a bolt of fire");
    CHECK(write(2, "form") == "a burst of fire");
    CHECK(write(2, "element") == "a burst of acid");
    CHECK(write(2, "modifiers") == "a wide burst of acid");
    CHECK(write(2, "modifiers") == "a burst of acid"); // no further, twice: back to none
    CHECK(write(2, "erase") == "(empty)");
}

TEST_CASE("a scroll of fire is copied into the tome at a guild, for 30 gold", "[roguelike][magic]")
{
    Game game(Start::screens);
    key(game, "E");
    key(game, "E");
    REQUIRE(game.lua("game.settlement") == "1");
    game.lua("game.gold = 50 game.pack[3] = { class = 'scroll', kind = 'fire' }");
    game.lua("keep.board = 1 keep.board_asked = { what = 'copy', slot = 3 }");
    game.run(1);
    CHECK(game.lua("require('magic').name(game.tome.pages[2])") == "a burst of fire");
    CHECK(game.lua("game.gold, game.pack[3]") == "20, nil");

    // Not without the gold.
    game.lua("game.pack[3] = { class = 'scroll', kind = 'fire_bolt' }");
    game.lua("keep.board_asked = { what = 'copy', slot = 3 }");
    game.run(1);
    CHECK(game.lua("game.message") == "Copying it is 30 gold, and you have 20.");
    CHECK(game.lua("game.pack[3].kind, game.tome.pages[3]") == "fire_bolt, false");

    // Not into a full tome.
    game.lua("game.gold = 100 for n = 1, 5 do game.tome.pages[n] = game.tome.pages[n] or "
             "require('magic').spell('bolt', 'fire') end");
    game.lua("keep.board_asked = { what = 'copy', slot = 3 }");
    game.run(1);
    CHECK(game.lua("game.message") == "Your tome has no empty page.");
    CHECK(game.lua("game.gold") == "100");
}

TEST_CASE("a dead adventurer's tome lies with their remains, and teaches the runes they knew",
          "[roguelike][magic]")
{
    Game game(Start::screens);
    key(game, "E");
    key(game, "E");
    game.road_out();
    enter(game, "dungeon", 1);
    const std::string dead = game.lua("game.name");
    game.lua("game.runes.acid = true game.runes.twice = true");
    game.lua("local creatures = require('creatures') local me = world.character(game.player) "
             "local id = creatures.spawn(game, 'goblin', me.x + 30, me.y) "
             "creatures.hurt(game, game.player, 1000, id)");
    game.run(2);
    key(game, "R");
    key(game, "E"); // the next adventurer, in the first settlement, who knows bolt and fire
    CHECK(game.lua("game.runes.acid") == "nil");
    game.road_out();
    enter(game, "dungeon", 1);
    REQUIRE(game.lua("game.at") == "dungeon 1 floor 0");
    const std::string runes = game.lua("(function() for _, i in pairs(game.amulets) do "
                                       "if i.kind == 'remains' then "
                                       "return table.concat(i.runes, ' ') end end end)()");
    CHECK(runes == "bolt fire acid twice");

    // Picked up and read.
    game.lua("for id, i in pairs(game.amulets) do if i.kind == 'remains' then "
             "game.amulets[id] = nil world.remove_body(id) game.pack[9] = i end end "
             "game.chosen = 9");
    key(game, "E");
    CHECK(game.lua("game.message")
          == "You read the tome among the remains of " + dead
                  + ": you learn the runes of acid, twice.");
    CHECK(game.lua("game.runes.acid, game.runes.twice") == "true, true");
    CHECK(game.lua("keep.world.history[#keep.world.history].text:match('learnt the rune of twice "
                   "from the tome among the remains of') ~= nil")
          == "true");
    key(game, "E"); // nothing more to learn: a keepsake again
    CHECK(game.lua("game.message:sub(1, 16)") == "The remains of " + dead.substr(0, 1));
}

TEST_CASE("the goblin shaman, from floor 3, casts bolts at its foe while its mana lasts",
          "[roguelike][magic]")
{
    Game game;
    clear_room(game);
    const std::string id = game.lua("local id = require('monsters').spawn(game, 'shaman', 400, "
                                    "260) require('monsters').equip_shaman(game.creatures[id], 3) "
                                    "game.creatures[id].state = 'awake' return id");
    REQUIRE(id != "nil");
    CHECK(game.lua("require('magic').name(game.creatures[" + id + "].tome[1])")
          == "a bolt of fire");
    CHECK(game.lua("game.creatures[" + id + "].pack[1].kind") == "fire_bolt");
    bool cast = false;
    for (int i = 0; i < 300 && !cast; ++i) {
        game.run(1);
        cast = game.lua("game.message") == "The goblin shaman casts a bolt of fire!";
    }
    CHECK(cast);
    CHECK(game.number("game.creatures[" + id + "].mana") < 100);
}

TEST_CASE("an adventurer who set out before magic has a tome when their world is opened",
          "[roguelike][magic]")
{
    const Folder saves;
    {
        Game game(saves.path());
        game.lua("game.tome, game.runes, game.mana = nil, nil, nil");
        game.simulation().quit();
    }
    Game game(saves.path(), Start::screens);
    key(game, "E");
    REQUIRE(game.lua("keep.screen") == "nil");
    CHECK(game.lua("require('magic').name(game.tome.pages[1])") == "a bolt of fire");
    CHECK(game.lua("game.mana, game.runes.bolt") == "100, true");
}
