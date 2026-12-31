// History and the dead (design 0051): adventurers' names, the world's history and its
// honours, the remains a dead adventurer leaves, the job to bring them home, and an
// adventurer who retires (design 0054, D1).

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

/// The history's lines, "kind: text", joined by " / ".
std::string lines(Game &game)
{
    return game.lua("(function() local out = {} for _, l in ipairs(keep.world.history) do "
                    "out[#out + 1] = l.kind .. ': ' .. l.text end "
                    "return table.concat(out, ' / ') end)()");
}

/// Kills the adventurer with a goblin beside them, and lets the run end.
void killed_by_goblin(Game &game)
{
    game.lua("local creatures = require('creatures') local me = world.character(game.player) "
             "local id = creatures.spawn(game, 'goblin', me.x + 30, me.y) "
             "creatures.hurt(game, game.player, 1000, id)");
    game.run(2);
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

} // namespace

TEST_CASE("an adventurer has a name and a home, and the history says they set out",
          "[roguelike][history]")
{
    Game game(Start::screens);
    key(game, "E"); // the world, new
    key(game, "E"); // the first settlement
    const std::string home = game.lua("keep.world.index.settlements[1].name");
    const std::string name = game.lua("game.name");
    CHECK(name.ends_with(" of " + home));
    CHECK(game.lua("game.home") == "1");
    std::string set_out = "set_out: " + name;
    set_out += " set out from " + home + ".";
    CHECK(lines(game) == set_out);
    // The name is the world's: the same seed and number give it again.
    CHECK(game.lua("require('random').new(keep.world.index.seed, 0x51000 + game.run)"
                   ":pick(require('settlement').givens) .. ' of "
                   + home + "'")
          == name);
}

TEST_CASE("a dead adventurer's remains and all they carried lie where they fell",
          "[roguelike][history]")
{
    const Folder saves;
    std::string name;
    {
        Game game(saves.path()); // dungeon 1's first level
        name = game.lua("game.name");
        const std::string carried =
                game.lua("(function() local n = 0 for s = 1, 9 do "
                         "if game.pack[s] then n = n + 1 end end return n end)()");
        killed_by_goblin(game);
        REQUIRE(game.lua("game.over") == "true");
        CHECK(lines(game).ends_with("killed: " + name
                                    + " was killed by a goblin on the first level of dungeon 1."));
        // The remains, the pack's items and the gold lie on the floor; the pack is empty.
        CHECK(game.lua("(function() for _, i in pairs(game.amulets) do if i.name == "
                       "'the remains of "
                       + name + "' then return i.job end end end)()")
              == "1");
        CHECK(game.lua("(function() local n = 0 for _, t in ipairs({ game.bottles, game.scrolls, "
                       "game.torches, game.amulets }) do for _, i in pairs(t) do if i.class ~= "
                       "'keepsake' then n = n + 1 end end end return n end)()")
              == carried);
        CHECK(game.lua("(function() local n = 0 for _, c in pairs(game.coins) do n = n + c.amount "
                       "end return n end)()")
              == "50");
        CHECK(game.lua("next(game.pack), game.gold") == "nil, 0");
        // Home hears of it, and its guild posts a job with no deadline (D7).
        CHECK(game.lua("keep.world.index.settlements[1].news[1].text")
              == name
                      + " died on the first level of dungeon 1. The guild pays to bring them "
                        "home.");
        CHECK(game.lua(
                      "(function() local j = keep.world.index.jobs[1] return j.kind, j.settlement, "
                      "j.dungeon, j.floor, j.reward, j.due, require('guild').left(j, "
                      "keep.world.index) end)()")
              == "recover, 1, 1, 0, 35, nil, no deadline");
        game.simulation().quit();
    }
    // The next start finds them: the history read from its file, the remains on their floor.
    Game game(saves.path(), Start::screens);
    key(game, "E"); // the world: no adventurer in it, so its settlements
    CHECK(lines(game).find("killed: " + name) != std::string::npos);
    key(game, "E"); // the next adventurer
    CHECK(game.lua("game.run") == "2");
    CHECK(game.lua("game.name") != name);
    game.road_out();
    enter(game, "dungeon", 1);
    REQUIRE(game.lua("game.at") == "dungeon 1 floor 0");
    CHECK(game.lua("(function() for _, i in pairs(game.amulets) do if i.job == 1 then "
                   "return i.name end end end)()")
          == "the remains of " + name);
}

TEST_CASE("bringing the remains home pays, and the deed is in the history and the honours",
          "[roguelike][history]")
{
    Game game(Start::screens);
    key(game, "E");
    key(game, "E");
    game.road_out();
    enter(game, "dungeon", 1);
    const std::string dead = game.lua("game.name");
    killed_by_goblin(game);
    key(game, "R");
    key(game, "E"); // the next adventurer, in the first settlement
    const std::string name = game.lua("game.name");
    game.lua("require('guild').take(game, 1)");
    game.road_out();
    enter(game, "dungeon", 1);
    // Into the pack, and home.
    game.lua("for bid, i in pairs(game.amulets) do if i.job == 1 then game.amulets[bid] = nil "
             "world.remove_body(bid) game.pack[9] = i end end");
    game.lua("local at = game.up world.remove_body(game.player) "
             "game.player = world.spawn_character(at.x, at.y, "
             "{ material = 'flesh', width = 6, height = 16, step = 4 })");
    game.run(20);
    key(game, "W");
    REQUIRE(game.lua("game.at") == "map");
    enter(game, "settlement", 1);
    REQUIRE(game.lua("game.at") == "settlement 1");
    const double gold = game.number("game.gold");
    game.lua("keep.board = 1 keep.board_asked = { what = 'pay' }");
    game.run(1);
    CHECK(game.number("game.gold") == gold + 35);
    CHECK(game.lua("keep.world.index.jobs[1]") == "nil");
    CHECK(game.lua("(function() local l = keep.world.history[#keep.world.history] "
                   "return l.kind, l.run, l.worth end)()")
          == "job, 2, 35");
    std::string did = name + " did this for ";
    did += game.lua("keep.world.index.settlements[1].name");
    did += ": Bring back the remains of " + dead;
    did += ", lost on the first level of dungeon 1.";
    CHECK(game.lua("keep.world.history[#keep.world.history].text") == did);
    CHECK(game.lua("#keep.world.index.honours, keep.world.index.honours[1].worth") == "1, 35");
    // The chronicle: the adventurers newest first, with their deeds' worth.
    CHECK(game.lua("(function() local out = {} for _, a in ipairs(require('history')"
                   ".adventurers(keep.world.history)) do out[#out + 1] = a.run .. ' ' .. "
                   "tostring(a.ended) .. ' ' .. a.worth end return table.concat(out, ', ') end)()")
          == "2 nil 35, 1 killed 0");
}

TEST_CASE("the honours keep the ten worthiest deeds, ties to the earlier", "[roguelike][history]")
{
    Game game;
    game.lua("local history = require('history') keep.world.index.honours = {} "
             "for i = 1, 15 do history.add(keep.world, { kind = 'job', text = 'deed ' .. i, "
             "worth = i % 4 * 10, confirmed = true }) end "
             "history.add(keep.world, { kind = 'found', text = 'nothing' })");
    CHECK(game.lua("(function() local out = {} for _, h in ipairs(keep.world.index.honours) do "
                   "out[#out + 1] = h.text end return table.concat(out, ',') end)()")
          == "deed 3,deed 7,deed 11,deed 15,deed 2,deed 6,deed 10,deed 14,deed 1,deed 5");
}

TEST_CASE("an adventurer who retires at a guild settles there, where the next meets them",
          "[roguelike][history]")
{
    Game game(Start::screens);
    key(game, "E");
    key(game, "E");
    const std::string name = game.lua("game.name");
    const std::string home = game.lua("keep.world.index.settlements[1].name");
    game.road_out();
    enter(game, "dungeon", 1);
    game.lua("keep.world.index.dungeons[1].threat = 4 "
             "game.pack[9] = { class = 'amulet', kind = 'amulet', labelled = true, dungeon = 1 }");
    game.run(3);
    CHECK(game.lua("game.over") == "nil"); // the run goes on (design 0054, D2)
    CHECK(game.lua("(function() for _, l in ipairs(keep.world.history) do if l.kind == 'won' "
                   "then return l.worth end end end)()")
          == "400");
    game.lua("local at = game.up world.remove_body(game.player) "
             "game.player = world.spawn_character(at.x, at.y, "
             "{ material = 'flesh', width = 6, height = 16, step = 4 })");
    game.run(20);
    key(game, "W");
    REQUIRE(game.lua("game.at") == "map");
    enter(game, "settlement", 1);
    REQUIRE(game.lua("game.at") == "settlement 1");
    // To the guildmaster: the board closes on walking away.
    game.lua("for id, c in pairs(game.creatures) do if c.kind == 'guildmaster' then "
             "local me = world.character(id) world.remove_body(game.player) "
             "game.player = world.spawn_character(math.floor(me.x) - 10, math.floor(me.y), "
             "{ material = 'flesh', width = 6, height = 16, step = 4 }) end end");
    game.run(20);
    game.lua("keep.board = 1 keep.board_asked = { what = 'retire' }");
    game.run(1);
    CHECK(game.lua("keep.retiring") == "true");
    game.lua("keep.board_asked = { what = 'retire_yes' }");
    game.run(3);
    REQUIRE(game.lua("game.over") == "true");
    std::string retired = "retired: " + name;
    retired += " retired to " + home;
    retired += ", a veteran, with a reputation of 400.";
    CHECK(lines(game).ends_with(retired));
    CHECK(game.lua("(function() local s = keep.world.index.settlements[1] local p = "
                   "s.named[#s.named] return p.name, p.alive, p.retired, p.title end)()")
          == name + ", true, 1, a veteran");
    key(game, "R");
    key(game, "E"); // the next adventurer sets out from the same settlement
    const std::string said =
            game.lua("(function() for id, c in pairs(game.creatures) do if c.named == '" + name
                     + "' then return require('creatures').kinds.villager.talk(game, id, c) end "
                       "end end)()");
    CHECK(said
          == name + ", a veteran: \"On day 1 I carried the amulet of dungeon 1 out. Now I rest.\"");
}

TEST_CASE("a trouble's cost is a line of the world's history, with no adventurer",
          "[roguelike][history]")
{
    Game game(Start::screens);
    key(game, "E");
    key(game, "E");
    game.road_out();
    // A raid whose clock is full, and the clock a minute before the day turns: a step on
    // the map takes it into the next day.
    game.lua("local s = keep.world.index.settlements[1] s.troubles = { { kind = 'clear', "
             "clock = 7, size = 7, dungeon = 1 } } "
             "local i = keep.world.index i.clock = (i.day + 1) * 1440 + 360 - 1");
    const std::string day = game.lua("keep.world.index.day");
    for (const char *way : { "Left", "Right", "Up", "Down" }) {
        key(game, way);
        if (game.lua("keep.world.index.day") != day) {
            break;
        }
    }
    REQUIRE(game.lua("keep.world.index.day") != day);
    const std::string raid =
            game.lua("(function() for _, l in ipairs(keep.world.history) do "
                     "if l.kind == 'raid' then return l.run, l.text end end end)()");
    CHECK(raid.starts_with("nil, Monsters from dungeon 1 raided "));
}

TEST_CASE("a world made before the history opens with none, and its adventurer is named",
          "[roguelike][history]")
{
    const Folder saves;
    {
        Game game(saves.path());
        game.lua("local w = keep.world saves.remove(w.folder .. '/history') "
                 "w.index.honours = nil w.history_unwritten = false game.name = nil");
        game.simulation().quit();
    }
    Game game(saves.path(), Start::screens);
    key(game, "E"); // the world, opened: its adventurer goes on
    CHECK(game.lua("#keep.world.history, #keep.world.index.honours") == "0, 0");
    CHECK(game.lua("game.name") == "Adventurer 1");
}
