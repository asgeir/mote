// The necromancer's tower (design 0072): its rooms and layout, climbed and climbed back
// down (D2); its place on the map (D1); its dead and the necromancer's raising (D4); its
// blight, with its grace, on the map and in the settlements (D5, D6); and his slaying
// (D7).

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

/// The player made again at (x, y), as the tests of design 0051 do.
void put_player(Game &game, const std::string &x, const std::string &y)
{
    game.lua("world.remove_body(game.player) game.player = world.spawn_character(" + x + ", " + y
             + ", require('creatures').player)");
    game.run(20);
}

/// The world's days stepped one at a time, `n` of them, with the adventurer's reputation.
void step_days(Game &game, int n, int renown = 0)
{
    game.lua("local days, i = require('days'), keep.world.index for _ = 1, " + std::to_string(n)
             + " do i.clock = i.clock + 24 * 60 days.catch_up(i, nil, " + std::to_string(renown)
             + ") end");
}

/// The blighted tiles.
int blighted(Game &game)
{
    return std::stoi(game.lua("local n = 0 for _ in pairs(keep.world.index.tower.blight) do "
                              "n = n + 1 end return n"));
}

} // namespace

TEST_CASE("the tower's rooms keep the exits' rules, and every tower of 200 seeds climbs to its "
          "top, and back down, with no dead end",
          "[roguelike][tower]")
{
    Game game(Start::screens);
    const std::string result = game.lua(R"((function()
        local floor, rooms, tower = require('floor'), require('tower_rooms'), require('tower')
        for set, list in pairs({ rooms = rooms, ends = rooms.ends }) do
            for i, t in ipairs(list) do
                local ok, why = floor.lint(t)
                if not ok then return set .. ' ' .. i .. ': ' .. why end
            end
        end
        local most = 0
        for seed = 1, 200 do
            local ok, layout = pcall(tower.layout, seed * 104729)
            if not ok then return layout end
            local fine, why = floor.check(layout)
            if not fine then return 'seed ' .. seed .. ': ' .. why end
            local first, last = layout.path[1], layout.path[#layout.path]
            if first.ry ~= tower.shape.down or last.ry ~= 1 then
                return 'seed ' .. seed .. ': the path does not climb'
            end
            most = math.max(most, layout.attempts)
        end
        return 'ok, at most ' .. most .. ' attempts'
    end)())");
    INFO(result);
    CHECK(result.starts_with("ok"));
}

TEST_CASE("a world's map has at most one tower, on marsh or forest, a few days from a "
          "settlement, far from the other places, the same when settled again",
          "[roguelike][tower]")
{
    Game game(Start::screens);
    const std::string result = game.lua(R"((function()
        local map = require('map')
        local with = 0
        for seed = 1, 20 do
            local t = map.make(seed * 7919)
            local towers, far, settlements = {}, {}, {}
            for _, p in ipairs(t.places) do
                if p.kind == 'tower' then towers[#towers + 1] = p
                elseif p.kind == 'settlement' then settlements[#settlements + 1] = p
                else far[#far + 1] = p end
            end
            if #towers > 1 then return 'seed ' .. seed .. ': ' .. #towers .. ' towers' end
            local p = towers[1]
            if p then
                with = with + 1
                local land = map.land(t, p.x, p.y)
                if land ~= 'm' and land ~= 'f' then return 'seed ' .. seed .. ' on ' .. land end
                for _, q in ipairs(far) do
                    if math.abs(q.x - p.x) + math.abs(q.y - p.y) < 24 then
                        return 'seed ' .. seed .. ': near ' .. q.name
                    end
                end
                local nearest, reached = math.huge, false
                for _, s in ipairs(settlements) do
                    nearest = math.min(nearest, math.abs(s.x - p.x) + math.abs(s.y - p.y))
                    reached = reached or map.travel(t, s.x, s.y)[map.index(p.x, p.y)] ~= nil
                end
                if nearest < 8 or nearest > 16 then
                    return 'seed ' .. seed .. ': ' .. nearest .. ' tiles from a settlement'
                end
                if not reached then return 'seed ' .. seed .. ': not reached on foot' end
                -- A map made before design 0072 gets the same tower when it is opened.
                for i, q in ipairs(t.places) do
                    if q == p then table.remove(t.places, i) break end
                end
                map.settle(t)
                local again
                for _, q in ipairs(t.places) do
                    if q.kind == 'tower' then again = q end
                end
                if not again or again.x ~= p.x or again.y ~= p.y then
                    return 'seed ' .. seed .. ': another tower when settled again'
                end
            end
        end
        return 'ok, ' .. with .. ' of 20'
    end)())");
    INFO(result);
    REQUIRE(result.starts_with("ok"));
    CHECK(result == "ok, 20 of 20");
}

TEST_CASE("the blight waits out its grace, or an adventurer's renown, then spreads over land "
          "within its reach, and costs the settlements it takes",
          "[roguelike][tower]")
{
    Game game;
    REQUIRE(game.lua("keep.world.index.tower ~= nil") == "true");
    game.lua("keep.world.index.clock = 8 * 60 keep.world.index.day = 0"); // a world's first day

    SECTION("the grace ends on its day, and the blight spreads from the tower's tile")
    {
        step_days(game, 29);
        CHECK(game.lua("keep.world.index.tower.woke") == "nil");
        CHECK(blighted(game) == 0);
        step_days(game, 1);
        CHECK(game.lua("keep.world.index.tower.woke") == "30");
        CHECK(game.lua("keep.world.index.tower.blight[keep.world.index.tower.tile]") == "30");
        step_days(game, 40);
        const int tiles = blighted(game);
        INFO(tiles << " tiles blighted after 40 days");
        CHECK(tiles > 20);
        // Only land within the reach: every blighted tile is one of those it can take.
        CHECK(game.lua("local t = keep.world.index.tower local can = {} "
                       "for _, i in ipairs(t.tiles) do can[i] = true end "
                       "for i in pairs(t.blight) do if not can[i] then return i end end "
                       "return 'all within'")
              == "all within");
    }

    SECTION("an adventurer renowned enough ends it sooner")
    {
        step_days(game, 2, 299);
        CHECK(game.lua("keep.world.index.tower.woke") == "nil");
        step_days(game, 1, 300);
        CHECK(game.lua("keep.world.index.tower.woke") == "3");
        // Ended, it stays ended, whoever comes next.
        step_days(game, 1, 0);
        CHECK(game.lua("keep.world.index.tower.woke") == "3");
    }

    SECTION("a blighted settlement loses safety and trade, hears of it, and its guild posts a job")
    {
        // The first settlement the blight can reach: its tile blighted, and no other.
        const std::string n =
                game.lua("local t = keep.world.index.tower local best "
                         "for k in pairs(t.towns) do best = math.min(best or k, k) end "
                         "return best");
        REQUIRE(n != "nil");
        const std::string s1 = "keep.world.index.settlements[" + n + "]";
        // No dungeon's threat near enough to cost it safety: a day unblighted is +1.
        std::string setup = "local i = keep.world.index local t = i.tower t.woke = 0 ";
        setup += "for _, d in pairs(i.dungeons) do d.threat = 0 end ";
        setup += "t.blight[t.towns[" + n + "]] = 0 " + s1 + ".safety = 5";
        game.lua(setup);
        step_days(game, 1);
        CHECK(game.lua(s1 + ".blighted") == "true");
        CHECK(game.lua("require('days').blighted(keep.world.index, " + n + ")") == "true");
        // +1 a day as ever, less one for the blight.
        CHECK(game.lua(s1 + ".safety") == "5");
        std::string heard = "local s = " + s1 + " local found = false ";
        heard += "for _, l in ipairs(s.news) do ";
        heard += "found = found or l.text == 'The blight has reached ' .. s.name .. '.' end ";
        heard += "return found";
        CHECK(game.lua(heard) == "true");
        CHECK(game.lua("local n = 0 for _, j in pairs(keep.world.index.jobs) do "
                       "if j.kind == 'lift' then n = n + 1 end end return n")
              == "1");
        CHECK(game.lua("local j = keep.world.index.jobs[keep.world.index.tower.job] "
                       "return j.settlement .. ', ' .. j.reward .. ', ' .. tostring(j.due)")
              == n + ", 200, nil");
    }
}

TEST_CASE("the necromancer raises a skeleton from loose bone in sight, and none while six of "
          "his walk",
          "[roguelike][tower]")
{
    Game game;
    // An arena on a stone floor, the player at one end.
    game.lua("for id in pairs(game.creatures) do world.remove_body(id) end game.creatures = {} "
             "world.fill_rect(280, 140, 480, 239, 'air') world.fill_rect(280, 240, 480, 250, "
             "'stone') "
             "game.health = 10000");
    put_player(game, "440", "230");
    // The cells of loose bone in a rectangle: not those of a body, as a skeleton's are.
    game.lua(
            "keep.loose = function(x0, y0, x1, y1) local n = 0 for y = y0, y1 do for x = x0, x1 do "
            "if world.material_at(x, y) == 'bone' and world.body_at(x, y) == 0 then n = n + 1 end "
            "end end return n end");
    game.lua("local monsters = require('monsters') keep.nid = monsters.spawn(game, 'necromancer', "
             "340, 230) local c = game.creatures[keep.nid] monsters.equip_necromancer(c) "
             "c.state = 'awake' world.fill_rect(360, 235, 374, 239, 'bone')");
    REQUIRE(game.lua("keep.loose(360, 235, 374, 239)") == "75");
    // Read at the raise: once he can't raise again he casts at the player, and acid eats
    // bone in its path.
    for (int tick = 0; tick < 120 && game.lua("#game.creatures[keep.nid].raised") == "0"; ++tick) {
        game.run(1);
    }
    INFO("raised " << game.lua("#game.creatures[keep.nid].raised"));
    CHECK(game.lua("#game.creatures[keep.nid].raised") == "1");
    CHECK(game.lua("keep.loose(360, 235, 374, 239)") == "35");

    // With six of his own walking, he raises no more, whatever bone lies beside him.
    game.lua("game.health = 10000 local c = game.creatures[keep.nid] c.mana = 100 for k = 1, 5 do "
             "c.raised[#c.raised + 1] = require('monsters').spawn(game, 'skeleton', 290 + k * 30, "
             "230) end");
    game.run(20);
    game.lua("local me = world.character(keep.nid) keep.hx = math.floor(me.x) - 16 "
             "world.fill_rect(keep.hx, 230, keep.hx + 10, 239, 'bone')");
    // Counted wider than it lies, as a foot may scatter a cell or two.
    const std::string heap = game.lua("keep.loose(keep.hx - 12, 200, keep.hx + 22, 239)");
    game.lua("keep.known = {} for id in pairs(game.creatures) do keep.known[id] = true end");
    game.run(120);
    // No skeleton but those he had; one of them may have died meanwhile, by his own bolt.
    CHECK(game.lua("local n = 0 for id, c in pairs(game.creatures) do "
                   "if c.kind == 'skeleton' and not keep.known[id] then n = n + 1 end end return n")
          == "0");
    CHECK(game.lua("keep.loose(keep.hx - 12, 200, keep.hx + 22, 239)") == heap);
}

TEST_CASE("acid eats bone", "[roguelike][tower]")
{
    Game game;
    game.lua("for id in pairs(game.creatures) do world.remove_body(id) end game.creatures = {} "
             "world.fill_rect(280, 140, 480, 239, 'air') world.fill_rect(280, 240, 480, 250, "
             "'brick')");
    put_player(game, "300", "230");
    game.lua("world.fill_rect(380, 230, 390, 239, 'bone') world.fill_rect(380, 220, 390, 229, "
             "'acid')");
    const int before = std::stoi(game.lua("world.count(385, 225, 20, 'bone')"));
    game.run(120);
    const int after = std::stoi(game.lua("world.count(385, 225, 20, 'bone')"));
    INFO(before << " cells of bone, " << after << " after two seconds under acid");
    CHECK(before == 110);
    CHECK(after < before);
}

TEST_CASE("the tower: in at its foot, skeletons and the necromancer, his tablet, and his slaying "
          "lifts the blight, a deed once",
          "[roguelike][tower]")
{
    Game game;
    REQUIRE(game.lua("quick_tower()") == "true");
    CHECK(game.lua("game.at") == "tower 1");
    CHECK(game.lua("world.width() .. ' x ' .. world.height()") == "384 x 960");
    CHECK(game.lua("keep.world.index.found[\"the necromancer's tower\"]") == "true");
    CHECK(game.lua("world.count('bone') > 0") == "true");
    CHECK(game.lua("local kinds = {} for _, c in pairs(game.creatures) do kinds[c.kind] = true end "
                   "return kinds.necromancer and kinds.skeleton and not kinds.goblin "
                   "and not kinds.rat")
          == "true");
    // The tablet teaches a rune no dungeon, the temple or the city teaches, while any is left.
    CHECK(game.lua("local magic, i = require('magic'), keep.world.index "
                   "local rune = select(2, next(game.tablets)).rune local others = {} "
                   "for _, p in ipairs(keep.world.map.places) do "
                   "if p.kind == 'dungeon' then others[#others + 1] = 100 + p.number "
                   "elseif p.kind == 'temple' then others[#others + 1] = 200 + p.number "
                   "elseif p.kind == 'city' then others[#others + 1] = 300 + p.number end end "
                   "return rune == magic.place_rune(i.seed, 401, others)")
          == "true");

    SECTION("slain by the job's taker: the deed, the job done, and the blight recedes")
    {
        game.lua("local i = keep.world.index local t = i.tower t.woke = 0 "
                 "for _, k in ipairs(t.tiles) do t.blight[k] = 0 end "
                 "local job = { id = i.next_job, kind = 'lift', settlement = 1, reward = 200, "
                 "taker = game.run } i.next_job = i.next_job + 1 i.jobs[job.id] = job "
                 "t.job = job.id");
        const int all = blighted(game);
        game.lua("for id, c in pairs(game.creatures) do if c.kind == 'necromancer' then "
                 "require('creatures').hurt(game, id, 1000, game.player) end end");
        game.run(2);
        CHECK(game.lua("keep.world.history[#keep.world.history].kind .. ' ' .. "
                       "keep.world.history[#keep.world.history].worth")
              == "lifted 150");
        CHECK(game.lua("keep.world.index.tower.slain ~= nil") == "true");
        CHECK(game.lua("keep.world.index.jobs[keep.world.index.tower.job].done") == "true");
        step_days(game, 3);
        const int left = blighted(game);
        INFO(all << " tiles blighted, " << left << " three days after his death");
        CHECK(left < all);
        step_days(game, 60);
        CHECK(blighted(game) == 0);

        // Back in, it is quiet: no necromancer.
        put_player(game, "game.up.x", "game.up.y");
        key(game, "W");
        CHECK(game.lua("game.at") == "map");
        key(game, "E");
        CHECK(game.lua("game.at") == "tower 1");
        CHECK(game.lua("for _, c in pairs(game.creatures) do if c.kind == 'necromancer' then "
                       "return 'there' end end return 'gone'")
              == "gone");
    }

    SECTION("slain with the job on the board: it comes off it")
    {
        game.lua("local i = keep.world.index local job = { id = i.next_job, kind = 'lift', "
                 "settlement = 1, reward = 200 } i.next_job = i.next_job + 1 i.jobs[job.id] = job "
                 "i.tower.job = job.id");
        game.lua("for id, c in pairs(game.creatures) do if c.kind == 'necromancer' then "
                 "require('creatures').hurt(game, id, 1000, game.player) end end");
        game.run(2);
        CHECK(game.lua("keep.world.index.jobs[keep.world.index.tower.job]") == "nil");
        // Slain in the grace, the blight never starts.
        step_days(game, 40);
        CHECK(blighted(game) == 0);
    }
}

TEST_CASE("the blight is kept with the world, and read back the same", "[roguelike][tower]")
{
    Game game;
    game.lua("local t = keep.world.index.tower t.woke = 3 for k = 1, 20 do "
             "t.blight[t.tiles[k]] = k end");
    REQUIRE(game.lua("(require('worlds').write_index(keep.world))") == "true");
    CHECK(game.lua("local w = require('worlds').open(keep.world.folder) local t = w.index.tower "
                   "local n = 0 for i, day in pairs(t.blight) do "
                   "if type(i) ~= 'number' or t.blight[i] ~= keep.world.index.tower.blight[i] "
                   "then return 'differs at ' .. tostring(i) end n = n + 1 end "
                   "return n .. ', woke ' .. t.woke")
          == "20, woke 3");
}
