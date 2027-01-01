// Settlements (design 0050): the place, its people, the days that step the world, the
// guild's jobs and the news.

#include "game.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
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

/// Puts the player at `where` (a Lua expression for { x, y }, their feet's middle), as if
/// they had walked there, and lets them settle.
void stand_at(Game &game, const std::string &where)
{
    game.lua("local at = " + where
             + " world.remove_body(game.player) "
               "game.player = world.spawn_character(at.x, at.y, "
               "{ material = 'flesh', width = 6, height = 16, step = 4 })");
    game.run(20);
}

/// How many of the place's creatures are of `kind`.
std::string count(Game &game, const std::string &kind)
{
    return game.lua("(function() local n = 0 for _, c in pairs(game.creatures) do "
                    "if c.kind == '"
                    + kind + "' then n = n + 1 end end return n end)()");
}

/// A job posted by hand on settlement 1's board, for dungeon 1, with its trouble: its id.
std::string post(Game &game, const std::string &fields)
{
    return game.lua(
            "(function() local i = keep.world.index local days = require('days') "
            "local s = i.settlements[1] "
            "local job = { id = i.next_job, settlement = 1, dungeon = 1, floor = 1, "
            "reward = 50, due = days.of(i.clock) + 9, "
            + fields
            + " } i.jobs[job.id] = job i.next_job = i.next_job + 1 "
              "table.insert(s.troubles, { kind = job.kind, clock = 0, size = 6, dungeon = 1, "
              "job = job.id, who = job.who }) return job.id end)()");
}

/// The player beside the guildmaster, and T.
void talk_to_guildmaster(Game &game)
{
    game.lua("local post = game.floor.guild.post world.remove_body(game.player) "
             "game.player = world.spawn_character(post.x - 10, post.y, "
             "{ material = 'flesh', width = 6, height = 16, step = 4 })");
    game.run(2);
    key(game, "T");
}

} // namespace

TEST_CASE("a new adventurer starts in their settlement, among its people",
          "[roguelike][settlements]")
{
    Game game(Start::screens);
    key(game, "E"); // the world, new
    key(game, "E"); // the first settlement
    CHECK(game.lua("game.at, game.settlement, game.depth") == "settlement 1, 1, nil");
    CHECK(count(game, "guildmaster") == "1");
    CHECK(count(game, "shopkeeper") == "1");
    // A villager a named person of its summary (D3, D8).
    CHECK(count(game, "villager") == game.lua("#keep.world.index.settlements[1].named"));
    // The shop's goods are for sale.
    CHECK(game.lua("(function() local n = 0 for _, t in ipairs({ game.bottles, game.scrolls, "
                   "game.torches }) do for _, i in pairs(t) do if i.price then n = n + 1 end "
                   "end end return n > 0 end)()")
          == "true");
}

TEST_CASE("a settlement's people agree with its summary when the player comes back",
          "[roguelike][settlements]")
{
    Game game(Start::screens);
    key(game, "E");
    key(game, "E");
    const std::string named = game.lua("#keep.world.index.settlements[1].named");
    game.road_out();
    // While away, one villager dies, and the stores rise (D8).
    game.lua("local s = keep.world.index.settlements[1] s.named[1].alive = false "
             "s.stores = s.stocked + 2");
    key(game, "E");
    REQUIRE(game.lua("game.at") == "settlement 1");
    CHECK(count(game, "villager") == std::to_string(std::stoi(named) - 1));
    CHECK(game.lua("keep.world.index.settlements[1].stocked")
          == game.lua("keep.world.index.settlements[1].stores"));
}

TEST_CASE("100 days keep every number of the world in range, the same for its seed",
          "[roguelike][settlements]")
{
    const char *const step =
            "(function() local days = require('days') local i = keep.world.index "
            "local d0 = i.day i.clock = i.clock + 100 * 24 * 60 local steps = days.catch_up(i) "
            "local ok = steps == days.rules.catch_up + 1 and i.day == d0 + 100 "
            "local out = {} "
            "for n, d in ipairs(i.dungeons) do "
            "  ok = ok and d.threat >= 0 and d.threat <= 10 out[#out + 1] = d.threat end "
            "for n, s in ipairs(i.settlements) do "
            "  ok = ok and s.safety >= 0 and s.safety <= 10 and s.stores >= 0 "
            "     and s.stores <= 10 and s.people >= 0 and #s.troubles <= 3 and #s.news <= 10 "
            "  for _, t in ipairs(s.troubles) do ok = ok and t.clock < t.size end "
            "  out[#out + 1] = s.safety .. '/' .. s.stores .. '/' .. s.people .. '/' "
            "     .. #s.troubles .. '/' .. #s.news end "
            "for _, j in pairs(i.jobs) do ok = ok and i.settlements[j.settlement] ~= nil "
            "  and j.reward > 0 end "
            "return tostring(ok) .. ' ' .. table.concat(out, ' ') end)()";
    // Two games, each with a new world from the same seed: the same days (D4).
    Game first;
    Game second;
    REQUIRE(first.lua("keep.world.index.seed") == second.lua("keep.world.index.seed"));
    const std::string stepped = first.lua(step);
    CHECK(stepped.substr(0, 4) == "true");
    CHECK(second.lua(step) == stepped);
}

TEST_CASE("news reaches the neighbours a day later, and isn't told on again",
          "[roguelike][settlements]")
{
    Game game;
    const std::string neighbour =
            game.lua("(function() for n, s in ipairs(keep.world.index.settlements) do "
                     "if #s.tells > 0 then return n .. ' ' .. s.tells[1] end end end)()");
    REQUIRE(!neighbour.empty());
    const std::string from = neighbour.substr(0, neighbour.find(' '));
    const std::string to = neighbour.substr(neighbour.find(' ') + 1);
    game.lua("local days = require('days') local i = keep.world.index "
             "days.tell(i.settlements["
             + from
             + "], i.day, 'A test of the news.') i.clock = i.clock + 24 * 60 "
               "days.catch_up(i)");
    CHECK(game.lua("(function() for _, l in ipairs(keep.world.index.settlements[" + to
                   + "].news) do if l.text:find('A test of the news.', 1, true) then "
                     "return l.text end end end)()")
          == game.lua("'From ' .. keep.world.index.settlements[" + from
                      + "].name .. ': A test of the news.'"));
    // Heard news isn't told again: after another day the first settlement has no echo.
    game.lua("local i = keep.world.index i.clock = i.clock + 24 * 60 "
             "require('days').catch_up(i)");
    CHECK(game.lua("(function() local n = 0 for _, l in ipairs(keep.world.index.settlements[" + from
                   + "].news) do if l.text:find('A test', 1, true) then n = n + 1 end "
                     "end return n end)()")
          == "1");
}

TEST_CASE("the clock's day is the guild's: it turns at 06:00", "[roguelike][settlements]")
{
    Game game;
    // The clock starts at 08:00 of day 0, day 1 to the player.
    CHECK(game.lua("local w = require('worlds') return w.time(8 * 60), w.time(24 * 60 + 5 * 60), "
                   "w.time(24 * 60 + 6 * 60)")
          == "day 1, 08:00, day 1, 05:00, day 2, 06:00");
    CHECK(game.lua("require('days').of(24 * 60 + 5 * 60) + 1") == "1");
}

TEST_CASE("a job past its day lapses, and its trouble fills a segment", "[roguelike][settlements]")
{
    Game game;
    const std::string id = post(game, "kind = 'recover', thing = 'a test ledger'");
    game.lua("local i = keep.world.index i.jobs[" + id
             + "].due = i.day i.clock = i.clock + 24 * 60 "
               "require('days').rules.fill_chance = 0 require('days').catch_up(i)");
    CHECK(game.lua("keep.world.index.jobs[" + id + "]") == "nil");
    CHECK(game.lua("(function() for _, t in ipairs(keep.world.index.settlements[1].troubles) "
                   "do if t.size == 6 and t.kind == 'recover' then return t.clock end end end)()")
          == "1");
}

TEST_CASE("a job done but not yet paid stops its trouble's clock, and its raids",
          "[roguelike][settlements]")
{
    Game game;
    const std::string id = post(game, "kind = 'clear', count = 2, slain = 2, done = true");
    // Every draw fills, for 30 days: the trouble of a job not done would have filled.
    game.lua("local i = keep.world.index i.jobs[" + id
             + "].due = nil i.clock = i.clock + 30 * 24 * 60 "
               "require('days').rules.fill_chance = 1 require('days').catch_up(i)");
    CHECK(game.lua("keep.world.index.jobs[" + id + "].done") == "true");
    CHECK(game.lua("(function() for _, t in ipairs(keep.world.index.settlements[1].troubles) "
                   "do if t.job == "
                   + id + " then return t.clock end end end)()")
          == "0");
}

TEST_CASE("quick_start puts the adventurer in play aside: their jobs go back, and the "
          "history says they went",
          "[roguelike][settlements]")
{
    Game game(Start::screens);
    key(game, "E");
    key(game, "E");
    const std::string id = post(game, "kind = 'recover', thing = 'a test ledger'");
    REQUIRE(game.lua("require('guild').take(game, " + id + ")").rfind("You take", 0) == 0);
    const std::string run = game.lua("game.run");
    game.lua("quick_start()");
    CHECK(game.lua("keep.world.index.jobs[" + id + "].taker") == "nil");
    CHECK(game.lua("(function() for _, a in ipairs(require('history').adventurers("
                   "keep.world.history)) do if a.run == "
                   + run + " then return a.ended end end end)()")
          == "gone");
}

TEST_CASE("the guildmaster's board: a job taken, at most three held, and paid when done",
          "[roguelike][settlements]")
{
    Game game(Start::screens);
    key(game, "E");
    key(game, "E");
    talk_to_guildmaster(game);
    CHECK(game.lua("keep.board") == "1");
    std::array<std::string, 4> ids;
    for (auto &id : ids)
        id = post(game, "kind = 'clear', count = 2, slain = 0");
    for (int i = 0; i < 3; ++i)
        CHECK(game.lua("require('guild').take(game, " + ids[i] + ")").rfind("You take", 0) == 0);
    CHECK(game.lua("require('guild').take(game, " + ids[3] + ")") == "You hold 3 jobs already.");
    // A clearing job is done when its monsters are slain in its dungeon (D6).
    game.lua("game.dungeon = 1 local guild = require('guild') "
             "for _ = 1, 2 do guild.died(game, { side = 'monsters' }) end game.dungeon = nil");
    CHECK(game.lua("keep.world.index.jobs[" + ids[0] + "].done") == "true");
    const std::string gold = game.lua("game.gold");
    talk_to_guildmaster(game);
    // All three were for dungeon 1, and each counted the two deaths.
    CHECK(game.number("game.gold") == std::stod(gold) + 3 * 50);
    CHECK(game.lua("keep.world.index.jobs[" + ids[0] + "]") == "nil");
    CHECK(game.lua("#require('guild').held(game)") == "0");
}

TEST_CASE("a thing to recover is on its floor, and paid for when brought to the guildmaster",
          "[roguelike][settlements]")
{
    Game game(Start::screens);
    key(game, "E");
    key(game, "E");
    const std::string id = post(game, "kind = 'recover', thing = \"Odo's ledger\"");
    game.lua("require('guild').take(game, " + id + ")");
    game.road_out();
    game.lua("local map = require('map') map.draw_tile(keep.world.map, game.tile.x, game.tile.y) "
             "for _, p in ipairs(keep.world.map.places) do if p.kind == 'dungeon' and p.number "
             "== 1 then game.tile = { x = p.x, y = p.y } end end");
    key(game, "E");
    REQUIRE(game.lua("game.at") == "dungeon 1 floor 0");
    // Down to floor 1, where it was lost.
    stand_at(game, "game.stairs");
    key(game, "Down");
    REQUIRE(game.lua("game.at") == "dungeon 1 floor 1");
    const std::string found =
            "(function() for _, i in pairs(game.amulets) do if i.class == 'keepsake' and i.job == "
            + id + " then return i.name end end end)()";
    CHECK(game.lua(found) == "Odo's ledger");
    CHECK(game.lua("keep.world.index.jobs[" + id + "].placed") == "true");
    // Into the pack, and back the way they came: up, out, and to the settlement's tile.
    game.lua("for bid, i in pairs(game.amulets) do if i.job == " + id
             + " then game.amulets[bid] = nil world.remove_body(bid) game.pack[9] = i end end");
    const std::string gold = game.lua("game.gold");
    for (int floor = 1; floor >= 0; --floor) {
        stand_at(game, "game.up");
        key(game, "W");
    }
    REQUIRE(game.lua("game.at") == "map");
    game.lua("local map = require('map') map.draw_tile(keep.world.map, game.tile.x, game.tile.y) "
             "for _, p in ipairs(keep.world.map.places) do if p.kind == 'settlement' and "
             "p.number == 1 then game.tile = { x = p.x, y = p.y } end end");
    key(game, "E");
    REQUIRE(game.lua("game.at") == "settlement 1");
    talk_to_guildmaster(game);
    CHECK(game.number("game.gold") == std::stod(gold) + 50);
    CHECK(game.lua("game.pack[9]") == "nil");
}

TEST_CASE("a lost villager found follows the player home, and the rescue is paid",
          "[roguelike][settlements]")
{
    Game game(Start::screens);
    key(game, "E");
    key(game, "E");
    const std::string who = game.lua("keep.world.index.settlements[1].named[1].name");
    game.lua("keep.world.index.settlements[1].named[1].lost = true");
    const std::string id = post(game, "kind = 'rescue', who = '" + who + "'");
    game.lua("require('guild').take(game, " + id + ")");
    // The lost villager isn't at home (D8).
    game.road_out();
    key(game, "E");
    CHECK(game.lua("(function() for _, c in pairs(game.creatures) do if c.named == '" + who
                   + "' then return true end end return false end)()")
          == "false");
    // On their floor, they are placed once, lost; talked to, they follow (D6, D9).
    game.road_out();
    game.lua("local map = require('map') map.draw_tile(keep.world.map, game.tile.x, game.tile.y) "
             "for _, p in ipairs(keep.world.map.places) do if p.kind == 'dungeon' and p.number "
             "== 1 then game.tile = { x = p.x, y = p.y } end end");
    key(game, "E");
    stand_at(game, "game.stairs");
    key(game, "Down");
    REQUIRE(game.lua("game.at") == "dungeon 1 floor 1");
    const std::string villager = "(function() for id, c in pairs(game.creatures) do if c.named "
                                 "== '"
            + who + "' then return id end end end)()";
    REQUIRE(game.lua(villager) != "nil");
    CHECK(game.lua("game.creatures[" + game.lua(villager) + "].lost") == "true");
    game.lua("local c = world.character(" + game.lua(villager)
             + ") world.remove_body(game.player) "
               "game.player = world.spawn_character(math.floor(c.x) + 8, math.floor(c.y), "
               "{ material = 'flesh', width = 6, height = 16, step = 4 })");
    game.run(2);
    key(game, "T");
    CHECK(game.lua("game.creatures[" + game.lua(villager) + "].leader") == "player");
    // Home with them, by the stairs and the road, as followers come: kept beside the player.
    for (int floor = 1; floor >= 0; --floor) {
        game.lua("local up = game.up local c = world.character(" + game.lua(villager)
                 + ") world.remove_body(game.player) game.player = world.spawn_character("
                   "math.floor(up.x), math.floor(up.y), "
                   "{ material = 'flesh', width = 6, height = 16, step = 4 }) "
                   "if c then world.remove_body("
                 + game.lua(villager) + ") end");
        game.lua("local id = world.spawn_character(math.floor(game.up.x) + 6, "
                 "math.floor(game.up.y), require('creatures').kinds.villager.def) "
                 "for old, c in pairs(game.creatures) do if c.named == '"
                 + who + "' then game.creatures[old] = nil game.creatures[id] = c end end");
        game.run(5);
        key(game, "W");
    }
    REQUIRE(game.lua("game.at") == "map");
    REQUIRE(game.lua("#game.following") == "1");
    game.lua("local map = require('map') map.draw_tile(keep.world.map, game.tile.x, game.tile.y) "
             "for _, p in ipairs(keep.world.map.places) do if p.kind == 'settlement' and "
             "p.number == 1 then game.tile = { x = p.x, y = p.y } end end");
    key(game, "E");
    CHECK(game.lua("keep.world.index.jobs[" + id + "].done") == "true");
    CHECK(game.lua("keep.world.index.settlements[1].named[1].lost") == "nil");
    const std::string gold = game.lua("game.gold");
    talk_to_guildmaster(game);
    CHECK(game.number("game.gold") == std::stod(gold) + 50);
}

TEST_CASE("a world made before settlements gets them where its camps were",
          "[roguelike][settlements]")
{
    const Folder saves;
    std::string where;
    {
        Game game(saves.path());
        where = game.lua("(function() local out = {} for _, p in ipairs(keep.world.map.places) "
                         "do if p.kind == 'settlement' then out[#out + 1] = p.x .. ',' .. p.y "
                         "end end return table.concat(out, ' ') end)()");
        // As design 0049 wrote it: camps, and no summaries in the index.
        game.lua("local w = keep.world for _, p in ipairs(w.map.places) do if p.kind == "
                 "'settlement' then p.kind, p.number = 'camp', nil end end "
                 "saves.write_data(w.folder .. '/map', w.map) w.index.settlements = nil "
                 "w.index.dungeons, w.index.jobs, w.index.next_job, w.index.day = nil "
                 "require('worlds').write_index(w)");
        game.simulation().quit();
    }
    Game game(saves.path(), Start::screens);
    key(game, "E"); // the world, opened: its adventurer goes on in dungeon 1
    CHECK(game.lua("(function() local out = {} for _, p in ipairs(keep.world.map.places) "
                   "do if p.kind == 'settlement' then out[#out + 1] = p.x .. ',' .. p.y "
                   "end end return table.concat(out, ' ') end)()")
          == where);
    CHECK(game.lua("#keep.world.index.settlements, #keep.world.index.dungeons")
          == game.lua("#keep.world.index.settlements") + ", 3");
    CHECK(game.lua("keep.world.index.day ~= nil") == "true");
}
