// Risk, reward and retiring (design 0054): deeds a guild records, rumours of the dead, the
// roll of the retired, a dungeon's threat felt on its floors, richer floors deeper, and
// the goblin chief at the amulet.

#include "game.h"

#include <catch2/catch_test_macros.hpp>

#include <string>

using roguelike::testing::Game;
using roguelike::testing::Start;

namespace {

void key(Game &game, const char *name)
{
    game.press(name);
    game.release(name);
    game.run(1);
}

/// Down the stairs of the floor the player is on.
void down(Game &game)
{
    game.lua("local at = game.stairs world.remove_body(game.player) "
             "game.player = world.spawn_character(at.x, at.y, "
             "{ material = 'flesh', width = 6, height = 16, step = 4 })");
    game.run(20);
    key(game, "S");
}

} // namespace

TEST_CASE("a deed counts once a guild records it, and is a rumour if its adventurer dies first",
          "[roguelike][retiring]")
{
    Game game(Start::screens);
    key(game, "E");
    key(game, "E");
    // Two deeds, unconfirmed, and a job, which a guild pays and so records at once.
    const std::string counts = game.lua(
            "local history, w = require('history'), keep.world w.index.honours = {} "
            "history.add(w, { kind = 'slew', run = game.run, who = game.name, worth = 300, "
            "text = game.name .. ' slew a chief.' }) "
            "history.add(w, { kind = 'won', run = game.run, who = game.name, worth = 200, "
            "text = game.name .. ' carried an amulet out.' }) "
            "history.add(w, { kind = 'job', run = game.run, who = game.name, worth = 35, "
            "confirmed = true, text = 'a job' }) "
            "local r, u = history.reputation(w.history, game.run) "
            "return r, u, #w.index.honours");
    CHECK(counts == "35, 500, 1");

    SECTION("the guildmaster records them")
    {
        game.lua("keep.board = 1 keep.board_asked = { what = 'pay' }");
        game.run(1);
        CHECK(game.lua("game.message")
              == "The guildmaster: \"I have recorded your 2 deeds: your name is worth 500 more "
                 "to the guild.\"");
        CHECK(game.lua("require('history').reputation(keep.world.history, game.run)") == "535, 0");
        CHECK(game.lua("#keep.world.index.honours, keep.world.index.honours[1].worth") == "3, 300");
        game.lua("keep.board_asked = { what = 'pay' }");
        game.run(1);
        CHECK(game.lua("game.message")
              == "The guildmaster: \"You have done nothing I owe you for.\"");
    }

    SECTION("dead first, they are rumours, and count for nothing")
    {
        const std::string name = game.lua("game.name");
        game.lua("game.health = 0");
        game.run(2);
        REQUIRE(game.lua("game.over") == "true");
        CHECK(game.lua("require('history').reputation(keep.world.history, 1)") == "35, 500");
        CHECK(game.lua("#keep.world.index.honours") == "1");
        CHECK(game.lua("(function() local h = require('history') for _, l in "
                       "ipairs(keep.world.history) do if l.kind == 'slew' then "
                       "return h.told(l, 'killed') end end end)()")
              == "It is rumoured that " + name + " slew a chief.");
        CHECK(game.lua("(function() for _, a in ipairs(require('history').adventurers("
                       "keep.world.history)) do return a.ended, a.worth end end)()")
              == "killed, 35");
        CHECK(game.lua("#keep.world.index.retired") == "0"); // the dead don't retire (D7)
    }
}

TEST_CASE("retiring records the deeds not yet told, gives a title, and keeps the ten best on "
          "the roll",
          "[roguelike][retiring]")
{
    Game game(Start::screens);
    key(game, "E");
    key(game, "E");
    const std::string home = game.lua("keep.world.index.settlements[1].name");
    game.lua("require('history').add(keep.world, { kind = 'won', run = game.run, who = game.name, "
             "worth = 800, said = 'carried the amulet of dungeon 2 out', text = 'an amulet' })");
    game.lua("keep.board = 1 keep.board_asked = { what = 'retire' }");
    game.run(1);
    game.lua("keep.board_asked = { what = 'retire_yes' }");
    game.run(2);
    REQUIRE(game.lua("game.over") == "true");
    CHECK(game.lua("game.retired.title, game.retired.reputation") == "a hero of " + home + ", 800");
    std::string entry = "1, 1, a hero of " + home;
    entry += ", 800, " + home;
    CHECK(game.lua("(function() local r = keep.world.index.retired[1] "
                   "return #keep.world.index.retired, r.run, r.title, r.reputation, r.home end)()")
          == entry);

    // Retired, they do nothing more: at the end of the street they stay in the settlement,
    // and the world's index names no adventurer.
    game.lua("local me = world.character(game.player) world.remove_body(game.player) "
             "game.player = world.spawn_character(8, math.floor(me.y), "
             "{ material = 'flesh', width = 6, height = 16, step = 4 })");
    game.run(2);
    CHECK(game.lua("game.at, keep.world.index.adventurer") == "settlement 1, nil");

    // The titles' bands, and the roll's order.
    CHECK(game.lua("local h = require('history') return h.title(0), h.title(99), h.title(100), "
                   "h.title(300), h.title(700), h.title(1500)")
          == "a sellsword, a sellsword, an adventurer of the guild, a veteran, a hero of their "
             "home, a legend");
    CHECK(game.lua("(function() local h, index = require('history'), { retired = {} } "
                   "for i = 1, 12 do h.enrol(index, { run = i, name = 'a' .. i, home = 'x', "
                   "title = 't', reputation = i % 4 * 100 }) end local out = {} "
                   "for _, r in ipairs(index.retired) do out[#out + 1] = r.run end "
                   "return table.concat(out, ',') end)()")
          == "3,7,11,2,6,10,1,5,9,4");
}

TEST_CASE("a world made before design 0054 fills its roll from its history, its deeds counted",
          "[roguelike][retiring]")
{
    Game game(Start::screens);
    const std::string roll = game.lua(
            "local history = require('history') "
            "local w = { folder = 'nowhere', index = {} } "
            "history.read(w) "
            "w.history = { { day = 0, kind = 'won', run = 1, who = 'Ada', worth = 400, text = "
            "'won' }, "
            "{ day = 0, kind = 'retired', run = 1, who = 'Ada', place = 'Oakmere', worth = 0, "
            "text = 'retired' } } "
            "w.index.retired = nil "
            "local read = saves.read_data saves.read_data = function() return w.history end "
            "history.read(w) saves.read_data = read "
            "local r = w.index.retired[1] return r.name, r.title, r.reputation");
    CHECK(roll == "Ada, a veteran, 400");
}

TEST_CASE("a dungeon's threat is felt on a floor made: it is drawn half the threat deeper",
          "[roguelike][retiring]")
{
    // The same floor, made at threat 0 and at threat 10: more monsters, deeper kinds on
    // floor 1 (slimes from level 2, shamans from 3, design 0057), and its layout the same.
    const auto floor_one = [](int threat) {
        Game game;
        game.lua("keep.world.index.dungeons[1].threat = " + std::to_string(threat));
        down(game);
        REQUIRE(game.lua("game.depth") == "1");
        return game.lua(
                "(function() local n, slimes = 0, 0 for _, c in pairs(game.creatures) do "
                "if c.side == 'monsters' then n = n + 1 end "
                "if c.kind == 'slime' or c.kind == 'shaman' then slimes = slimes + 1 end end "
                "return n .. ' ' .. slimes .. ' ' .. game.floor.stairs.x end)()");
    };
    const std::string calm = floor_one(0);
    const std::string strong = floor_one(10);
    INFO("at threat 0: " << calm << "; at threat 10: " << strong);
    const int calm_n = std::stoi(calm.substr(0, calm.find(' ')));
    const int strong_n = std::stoi(strong.substr(0, strong.find(' ')));
    CHECK(strong_n > calm_n);
    CHECK(calm.substr(calm.find(' ') + 1, 1) == "0"); // no deeper kinds on floor 1, calm
    CHECK(strong.substr(strong.find(' ') + 1, 1) != "0");
    CHECK(calm.substr(calm.rfind(' ')) == strong.substr(strong.rfind(' '))); // the same floor
}

TEST_CASE("deeper, items are costlier and monsters carry more gold", "[roguelike][retiring]")
{
    Game game(Start::screens);
    // The mean price of 2,000 items drawn at each level.
    const std::string means = game.lua(
            "local items, random = require('items'), require('random') "
            "local function mean(level) local r, total, n = random.new(1, 2), 0, 0 "
            "for i = 1, 2000 do local it = items.draw(r, r:next(), level) "
            "total = total + items.price(it) n = n + 1 end return math.floor(total / n) end "
            "return mean(nil), mean(1), mean(5), mean(10)");
    INFO(means);
    int previous = 0;
    std::string rest = means;
    for (int i = 0; i < 4; ++i) {
        const int m = std::stoi(rest);
        CHECK(m >= previous);
        previous = m;
        rest = rest.substr(std::min(rest.size(), rest.find(',') + 2));
    }
    // The monster made in a room cleared for it: a character isn't made where there is no
    // room (design 0056).
    CHECK(game.lua("(function() local monsters, g = require('monsters'), { creatures = {} } "
                   "world.fill_rect(280, 60, 320, 99, 'air') "
                   "local marks = { { x = 300, y = 100 } } "
                   "monsters.place(g, marks, 3, 5, { x = 0, y = 0 }, nil, 10) "
                   "for id, c in pairs(g.creatures) do world.remove_body(id) "
                   "return c.gold == math.floor((monsters.kinds[c.kind].gold or 0) * 3) end "
                   "return 'none' end)()")
          == "true");
}

TEST_CASE("a goblin chief guards the amulet, its health by the threat, and slaying it is a deed",
          "[roguelike][retiring]")
{
    Game game;
    game.lua("keep.world.index.dungeons[1].threat = 4");
    for (int depth = 1; depth <= 5; ++depth) {
        down(game);
    }
    REQUIRE(game.lua("game.depth") == "5");
    const std::string chief =
            game.lua("(function() for id, c in pairs(game.creatures) do if c.kind == 'chief' then "
                     "local me = world.character(id) return id, c.health, c.gold, "
                     "math.abs(me.x - game.floor.amulet.x) < 30 end end end)()");
    REQUIRE(!chief.empty());
    const std::string id = chief.substr(0, chief.find(','));
    CHECK(chief.substr(chief.find(',') + 2) == "100, 40, true");
    game.lua("require('creatures').hurt(game, " + id + ", 1000, game.player)");
    game.run(1);
    CHECK(game.lua("(function() local l = keep.world.history[#keep.world.history] "
                   "return l.kind, l.worth, l.confirmed end)()")
          == "slew, 200, false");
    CHECK(game.lua("keep.world.history[#keep.world.history].text")
          == game.lua("game.name") + " slew the goblin chief of dungeon 1, when its threat was 4.");
}
