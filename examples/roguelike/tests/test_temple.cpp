// The mountaintop temple (design 0052): its rooms and layout, climbed by rising on the
// guild's amulet (design 0053, D6); its place on the map; its shrine's blessings; and its
// snow and ice.

#include "game.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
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

} // namespace

TEST_CASE("the temple's rooms keep the exits' rules, and join every way its path goes",
          "[roguelike][temple]")
{
    Game game(Start::screens);
    // Each way in and out the path can ask of a room, at the middle of a row and at
    // either wall: one room at least must join it.
    const std::string missing = game.lua(R"((function()
        local floor, rooms = require('floor'), require('temple_rooms')
        for i, t in ipairs(rooms) do
            local ok, why = floor.lint(t)
            if not ok then return 'room ' .. i .. ': ' .. why end
        end
        local out = {}
        for _, way in ipairs({ 'SL', 'SR', 'ST', 'LR', 'LT', 'RL', 'RT', 'BL', 'BR', 'BT' }) do
            local from, to = way:sub(1, 1), way:sub(2, 2)
            for _, wall in ipairs({ 'none', 'left', 'right' }) do
                local blocked = (wall == 'left' and (from == 'L' or to == 'L'))
                    or (wall == 'right' and (from == 'R' or to == 'R'))
                local closed = { left = wall == 'left', right = wall == 'right',
                                 hole = from ~= 'B' }
                local any = blocked
                for _, t in ipairs(rooms) do
                    any = any or floor.joins(t, closed, from, to, 8, true)
                end
                if not any then out[#out + 1] = way .. ' at ' .. wall end
            end
        end
        return table.concat(out, ', ')
    end)())");
    CHECK(missing.empty());
}

TEST_CASE("a rise lets the search climb out of a room, and the dungeon's search has none",
          "[roguelike][temple]")
{
    Game game(Start::screens);
    // The first temple room: in from below, out at the top, by rising (design 0053, D6).
    const std::string joins =
            game.lua("local floor, t = require('floor'), require('temple_rooms')[1] "
                     "local closed = { hole = false } "
                     "return floor.joins(t, closed, 'B', 'T', 8, true), floor.joins(t, closed, "
                     "'B', 'T', 0, true), "
                     "floor.dungeon.rise");
    CHECK(joins == "true, false, 0");
}

TEST_CASE("every temple of 200 seeds reaches its shrine from its foot, and back, with no dead end",
          "[roguelike][temple]")
{
    Game game(Start::screens);
    // temple.layout() tries again until floor.check() passes, which for a path going up
    // also asks that the foot be reached from every tile (design 0052, D3).
    const std::string result = game.lua(R"((function()
        local floor, temple = require('floor'), require('temple')
        local most = 0
        for seed = 1, 200 do
            local ok, layout = pcall(temple.layout, seed * 104729)
            if not ok then return layout end
            local fine, why = floor.check(layout)
            if not fine then return 'seed ' .. seed .. ': ' .. why end
            if layout.path[#layout.path].ry ~= 1 or layout.path[1].ry ~= temple.shape.down then
                return 'seed ' .. seed .. ': the path does not climb'
            end
            most = math.max(most, layout.attempts)
        end
        return 'ok, at most ' .. most .. ' attempts'
    end)())");
    INFO(result);
    CHECK(result.starts_with("ok"));
}

TEST_CASE("a world's map has at most one temple, on snow or hills beside a mountain, far from "
          "the dungeons",
          "[roguelike][temple]")
{
    Game game(Start::screens);
    const std::string result = game.lua(R"((function()
        local map = require('map')
        local with = 0
        for seed = 1, 20 do
            local t = map.make(seed * 7919)
            local temples, dungeons = {}, {}
            for _, p in ipairs(t.places) do
                if p.kind == 'temple' then temples[#temples + 1] = p end
                if p.kind == 'dungeon' then dungeons[#dungeons + 1] = p end
            end
            if #temples > 1 then return 'seed ' .. seed .. ': ' .. #temples .. ' temples' end
            local p = temples[1]
            if p then
                with = with + 1
                local land = map.land(t, p.x, p.y)
                if land ~= '*' and land ~= 'h' then return 'seed ' .. seed .. ' on ' .. land end
                local beside = false
                for _, d in ipairs({ { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } }) do
                    beside = beside or map.land(t, p.x + d[1], p.y + d[2]) == 'M'
                end
                if not beside then return 'seed ' .. seed .. ': no mountain beside it' end
                -- On hills, the fire temple (design 0081, D1).
                local volcano = land == 'h'
                if (p.setting == 'volcano') ~= volcano
                    or (p.name == map.fire_temple_name) ~= volcano then
                    return 'seed ' .. seed .. ': ' .. tostring(p.setting) .. ', ' .. p.name
                        .. ' on ' .. land
                end
                for _, d in ipairs(dungeons) do
                    if math.abs(d.x - p.x) + math.abs(d.y - p.y) < 24 then
                        return 'seed ' .. seed .. ': near ' .. d.name
                    end
                end
                -- A map made before design 0052 gets the same temple when it is opened.
                for i, q in ipairs(t.places) do
                    if q == p then table.remove(t.places, i) break end
                end
                map.settle(t)
                local again
                for _, q in ipairs(t.places) do
                    if q.kind == 'temple' then again = q end
                end
                if not again or again.x ~= p.x or again.y ~= p.y then
                    return 'seed ' .. seed .. ': another temple when settled again'
                end
                -- One placed before design 0081 stays on the mountain.
                again.setting = nil
                map.settle(t)
                if again.setting ~= 'mountain' then
                    return 'seed ' .. seed .. ': an old temple settled as ' .. tostring(again.setting)
                end
            end
        end
        return 'ok, ' .. with .. ' of 20'
    end)())");
    INFO(result);
    REQUIRE(result.starts_with("ok"));
    CHECK(result != "ok, 0 of 20");
}

TEST_CASE("a blessing spares the harm of its stain, and not the others", "[roguelike][temple]")
{
    Game game(Start::screens);
    const std::string lost =
            game.lua("local stains = require('stains') "
                     "local function lost(blessing, stain) local s = stains.new() s[stain] = 1 "
                     "return stains.update(s, {}, blessing) > 0 end "
                     "return lost('fireproof', 'burning'), lost(nil, 'burning'), "
                     "lost('poisonproof', 'poisoned'), lost('fireproof', 'poisoned')");
    CHECK(lost == "false, true, false, true");
}

TEST_CASE("the temple: in at its foot, up by rising, blessed once at its shrine, and out the "
          "way the player came",
          "[roguelike][temple]")
{
    Game game;
    REQUIRE(game.lua("quick_temple()") == "true");
    CHECK(game.lua("game.at") == "temple 1");
    CHECK(game.lua("world.width() .. ' x ' .. world.height()") == "512 x 768");
    // The test world's temple stands on hills: the fire temple (design 0081, D1).
    CHECK(game.lua("keep.world.index.found['the fire temple']") == "true");

    SECTION("up from the flank's ledge into the hall above")
    {
        // The first room on the path whose way out is up, and the ledge under its hole.
        const std::string ledge = game.lua(R"((function()
            local floor, temple = require('floor'), require('temple')
            local l = temple.layout(game.seed)
            for _, p in ipairs(l.path) do
                local room = l.grid[p.ry][p.rx]
                if room.to == 'T' then
                    for r = 4, 2, -1 do
                        for _, c in ipairs({ 10, 11 }) do
                            local gc, gr = (p.rx - 1) * floor.cols + c, (p.ry - 1) * floor.rows + r
                            if not floor.solid[l.get(gc, gr)] and floor.solid[l.get(gc, gr + 1)] then
                                local x, y = floor.feet(gc, gr)
                                return x .. ', ' .. y .. ', ' .. p.ry
                            end
                        end
                    end
                end
            end
        end)())");
        REQUIRE(!ledge.empty());
        const std::string x = ledge.substr(0, ledge.find(','));
        const std::string rest = ledge.substr(ledge.find(',') + 2);
        const std::string y = rest.substr(0, rest.find(','));
        const int row = std::stoi(rest.substr(rest.find(',') + 2));
        game.lua(
                "for id in pairs(game.creatures) do world.remove_body(id) end game.creatures = {}");
        put_player(game, x, y);
        // Held Jump: a jump, then a rise while the meter lasts, two seconds.
        game.press("Space");
        double highest = game.number("world.character(game.player).y + 8");
        for (int i = 0; i < 150; ++i) {
            game.run(1);
            highest = std::min(highest, game.number("world.character(game.player).y + 8"));
        }
        game.release("Space");
        INFO("from the ledge at " << y << ", in room row " << row << ", up to " << highest);
        CHECK(highest < (row - 1) * 96 - 8); // the feet well into the room above
    }

    SECTION("the shrine, and the way out")
    {
        game.lua(
                "for id in pairs(game.creatures) do world.remove_body(id) end game.creatures = {}");
        put_player(game, "game.shrine.x", "game.shrine.y - 4");
        key(game, "E");
        CHECK(game.lua("keep.shrine") == "true");
        game.lua("keep.shrine_asked = { what = 'bless', blessing = 'poisonproof' }");
        game.run(2);
        CHECK(game.lua("game.blessing") == "poisonproof");
        CHECK(game.lua("keep.world.index.temples[1].blessed[game.run]") == "true");
        CHECK(game.lua("keep.world.history[#keep.world.history].kind .. ' ' .. "
                       "keep.world.history[#keep.world.history].worth")
              == "blessed 150");
        // Once in a life.
        game.lua("keep.shrine = true keep.shrine_asked = { what = 'bless', blessing = 'fireproof' "
                 "}");
        game.run(2);
        CHECK(game.lua("game.blessing") == "poisonproof");

        put_player(game, "game.up.x", "game.up.y");
        key(game, "W");
        CHECK(game.lua("game.at") == "map");
        CHECK(game.lua("game.temple") == "nil");
        key(game, "E"); // back in, as it was left
        CHECK(game.lua("game.at") == "temple 1");
        CHECK(game.lua("next(game.creatures)") == "nil");
        CHECK(game.lua("game.blessing") == "poisonproof");
    }
}

TEST_CASE("loose snow packs beside stone, and snow and ice melt beside fire", "[roguelike][temple]")
{
    Game game;
    // A clear room on the first level's ground, out of the way of its door and brazier.
    game.lua("world.fill_rect(300, 200, 340, 260, 'air') world.fill_rect(300, 261, 340, 270, "
             "'stone') "
             "world.fill_rect(310, 258, 330, 260, 'snow')");
    game.run(1);
    const int loose = std::stoi(game.lua("world.count(320, 258, 12, 'snow')"));
    game.run(600);
    const std::string after = game.lua("world.count(320, 258, 12, 'snow') .. ', ' .. "
                                       "world.count(320, 258, 12, 'packed snow')");
    INFO("loose " << loose << ", then loose and packed " << after);
    CHECK(std::stoi(after.substr(0, after.find(','))) < loose / 4);
    CHECK(std::stoi(after.substr(after.find(',') + 2)) > loose / 2);

    game.lua(
            "world.fill_rect(300, 200, 340, 260, 'air') world.fill_rect(310, 250, 330, 260, 'ice') "
            "world.fill_rect(311, 240, 329, 249, 'fire')");
    game.run(30);
    CHECK(std::stoi(game.lua("world.count(320, 250, 14, 'water')")) > 0);
}

TEST_CASE("the fire temple: halls of basalt, pools of lava that hold their heat, and vents",
          "[roguelike][temple][lava]")
{
    Game game;
    // The test world's temple stands on hills (design 0081, D1).
    REQUIRE(game.lua("quick_temple()") == "true");
    CHECK(game.lua("game.floor.setting") == "volcano");
    // Every wall and ledge of the rooms is basalt, at the middle of its tile.
    CHECK(game.lua(R"((function()
        local floor, temple = require('floor'), require('temple')
        local l = temple.layout(game.seed)
        local t = floor.tile
        for row = 1, floor.rows * temple.shape.down do
            for c = 1, floor.cols * temple.shape.across do
                local tile = l.get(c, row)
                if tile == '#' or tile == '=' then
                    local m = world.material_at((c - 1) * t + t / 2, (row - 1) * t + t / 2)
                    if m ~= 'basalt' and m ~= 'lava' and m ~= 'lava crust' then
                        return m .. ' at ' .. c .. ', ' .. row
                    end
                end
            end
        end
        return 'basalt'
    end)())")
          == "basalt");
    CHECK(game.number("world.count('held lava')") > 0);
    CHECK(game.number("#game.floor.vents") > 0);
    // The pools keep their heat, and light the halls.
    CHECK(game.lua(R"((function()
        for y = 0, world.height() - 1 do
            for x = 0, 240 do
                if world.material_at(x, y) == 'held lava' then
                    return world.temperature(x, y)
                end
            end
        end
    end)())")
          == "1150");
    // While the player is in it, the vents pour lava that flows.
    game.run(300);
    CHECK(game.number("world.count('lava', { loose = true })") > 0);
    // The mountain temple of a world has none of it.
    CHECK(game.lua("require('place').settings.mountain.tiles.indoors['~']") == "ice");
}

TEST_CASE("a vent pours lava into free air, and stops while the place holds more than its budget",
          "[roguelike][temple][lava]")
{
    Game game;
    game.lua("world.fill_rect(300, 200, 340, 260, 'air')");
    const auto pour = [&] {
        game.lua("keep.vent_test = { info = { vents = { { x = 320, y = 210 } } }, state = {} }");
        for (int i = 0; i < 20; ++i) {
            game.lua("require('temple').pour(keep.vent_test.info, keep.vent_test.state)");
            game.run(1);
        }
        return game.lua("world.count(320, 230, 30, 'lava', { loose = true })");
    };
    CHECK(std::stoi(pour()) > 0);
    // Over its budget: none.
    game.lua("world.fill_rect(300, 200, 340, 260, 'air') require('temple').vent.budget = -1");
    CHECK(pour() == "0");
    game.lua("require('temple').vent.budget = 2000");
    // Into a character or what has built up to it: none.
    game.lua("world.fill_rect(300, 200, 340, 260, 'basalt')");
    CHECK(pour() == "0");
}

TEST_CASE("lava burns and harms by its touch; the fire blessing spares it, warding halves it",
          "[roguelike][temple][lava]")
{
    Game game(Start::screens);
    const std::string lost = game.lua(R"((function()
        local stains = require('stains')
        local function lost(material, blessing, worn)
            local s = stains.new()
            local total = stains.update(s, { [material] = 10 }, blessing, worn)
            return string.format('%.3f/%.0f', total * 60, s.burning)
        end
        return table.concat({ lost('lava'), lost('held lava'), lost('lava crust'),
            lost('lava', 'fireproof'), lost('lava', nil, { warding = true }) }, ' ')
    end)())");
    // A second's worth: lava's 30 and burning's 5; the crust only burns; fireproof spares
    // both; warding halves both.
    CHECK(lost == "35.000/1 35.000/1 5.000/1 0.000/1 17.500/1");
}
