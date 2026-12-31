// Equipment (design 0055): what the adventurer wields and wears, how it guards them and
// how it wears, how it is learnt and mended, where it is found, and how it is seen.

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

/// Down the stairs of the floor the player is on.
void down(Game &game)
{
    game.lua("local at = game.stairs world.remove_body(game.player) "
             "game.player = world.spawn_character(at.x, at.y, "
             "{ material = 'flesh', width = 6, height = 16, step = 4 })");
    game.run(20);
    key(game, "S");
}

/// Uses the item in the pack's `slot`, as E does.
void use(Game &game, int slot)
{
    game.lua("game.chosen = " + std::to_string(slot));
    key(game, "E");
}

} // namespace

TEST_CASE("an adventurer sets out with a sword, and wears what they find in its place",
          "[roguelike][equipment]")
{
    Game game;
    CHECK(game.lua("require('gear').name(game.worn.weapon)") == "a +0 sword");
    CHECK(game.lua("game.worn.armour, game.worn.cloak") == "nil, nil");
    CHECK(game.lua("world.character(game.player).figure") == "player:cloth:none");

    // Mail from the pack: worn, out of it, and seen.
    game.lua("game.pack[1] = require('gear').new('armour', 'mail', 'iron', 1)");
    use(game, 1);
    CHECK(game.lua("game.message") == "You put on a coat of mail.");
    CHECK(game.lua("game.worn.armour.kind, game.pack[1]") == "mail, nil");
    CHECK(game.lua("world.character(game.player).figure") == "player:iron:none");
    CHECK(game.lua("world.count(0, 0, 2000, 'iron') > 0") == "true");

    // A blow is less by its protection, 4 and 1 for its enchantment, and is at least 1.
    CHECK(game.lua("require('gear').protection(game)") == "5");
    game.lua("game.health = 100 require('creatures').hurt(game, game.player, 8)");
    CHECK(game.lua("game.health") == "97");
    game.lua("require('creatures').hurt(game, game.player, 3)");
    CHECK(game.lua("game.health") == "96");

    // An axe in place of the sword, which goes in the pack where the axe was.
    game.lua("game.pack[2] = require('gear').new('weapon', 'axe', 'iron', 2)");
    use(game, 2);
    CHECK(game.lua("game.message") == "You wield an axe. A +0 sword goes in your pack (2).");
    CHECK(game.lua("game.worn.weapon.kind, game.pack[2].kind") == "axe, sword");
    CHECK(game.lua("(function() local w = require('gear').weapon(game) return w.harm, w.ticks, "
                   "w.reach end)()")
          == "38, 12, 9");
    // Its swing is its own.
    game.lua("game.pointer = nil");
    key(game, "F");
    game.run(12);
    CHECK(game.lua("game.swing.ticks, game.swing.reach") == "12, 9");

    // A cloak a shop sells is paid for first.
    game.lua("game.pack[3] = require('gear').new('cloak', 'cloak', 'cloth', 0) "
             "game.pack[3].owner, game.pack[3].price = 1, 20");
    use(game, 3);
    CHECK(game.lua("game.message") == "The shopkeeper: \"Pay for it before you put it on.\"");
    CHECK(game.lua("game.worn.cloak") == "nil");
    game.lua("game.pack[3].owner, game.pack[3].price = nil, nil");
    use(game, 3);
    CHECK(game.lua("world.character(game.player).figure") == "player:iron:cloth");

    SECTION("the dead leave what they wore with their remains")
    {
        game.lua("game.health = 0");
        game.run(2);
        CHECK(game.lua("(function() local kinds = {} for _, item in sorted_pairs(game.gear) do "
                       "kinds[#kinds + 1] = item.kind end table.sort(kinds) "
                       "return table.concat(kinds, ' ') end)()")
              == "axe cloak mail sword");
    }
}

TEST_CASE("what is worn is learnt in a minute of play, or by a scroll of identify",
          "[roguelike][equipment]")
{
    Game game;
    game.lua(
            "game.worn.armour = require('gear').new('armour', 'leather', 'leather', 2, 'warding')");
    CHECK(game.lua("require('gear').name(game.worn.armour)") == "a leather coat");
    game.run(60);
    CHECK(game.lua("game.worn.armour.worn") == "60");
    game.lua("game.worn.armour.worn = 3598");
    game.run(2);
    CHECK(game.lua("game.worn.armour.known") == "true");
    CHECK(game.lua("game.message") == "You know your armour now: a +2 leather coat of warding.");

    // A scroll of identify knows a piece, each by itself: two daggers aren't one kind.
    game.lua("local gear = require('gear') game.pack = { gear.new('weapon', 'dagger', 'iron', -1), "
             "gear.new('weapon', 'dagger', 'iron', 1) }");
    CHECK(game.lua("(function() local read, out = require('scrolls').read, {} for i = 1, 2 do "
                   "out[i] = read('identify', game, nil, require('items')) end table.sort(out) "
                   "return table.concat(out, ' ') end)()")
          == "A dagger is a +1 dagger. A dagger is a -1 dagger.");
    CHECK(game.lua("require('scrolls').read('identify', game, nil, require('items'))")
          == "You feel knowledgeable, but about nothing you carry.");
}

TEST_CASE("fire burns the cloak, which spares the armour beneath; wear eats a bonus, and a guild "
          "mends it",
          "[roguelike][equipment]")
{
    Game game;
    game.lua("local gear = require('gear') "
             "game.worn.armour = gear.new('armour', 'leather', 'leather', 2) "
             "game.worn.cloak = gear.new('cloak', 'cloak', 'cloth', 0) "
             "game.worn.armour.known, game.worn.cloak.known = true, true "
             "burn = function(stain, ticks) local m for _ = 1, ticks do game.stains[stain] = 1 "
             "m = gear.tick(game) or m end game.stains[stain] = 0 return m end");
    CHECK(game.lua("burn('burning', 300)") == "Your cloak is burnt.");
    CHECK(game.lua("game.worn.cloak.erosion, game.worn.armour.erosion") == "1, 0");
    CHECK(game.lua("require('gear').name(game.worn.cloak)") == "a burnt +0 cloth cloak");
    CHECK(game.lua("burn('burning', 600)") == "Your cloak burns away.");
    CHECK(game.lua("game.worn.cloak") == "nil");
    game.run(1);
    CHECK(game.lua("world.character(game.player).figure") == "player:leather:none");

    // Now the armour burns: its +2 is worn away, but never below +0.
    CHECK(game.lua("burn('burning', 300)") == "Your armour is burnt.");
    CHECK(game.lua("require('gear').protection(game)") == "3");
    game.lua("burn('burning', 900)");
    CHECK(game.lua("game.worn.armour.erosion, require('gear').enchant(game.worn.armour)")
          == "3, 0");
    CHECK(game.lua("require('gear').protection(game)") == "2");
    CHECK(game.lua("require('gear').name(game.worn.armour)")
          == "a thoroughly burnt +2 leather coat");
    // Acid doesn't burn leather: it corrodes the iron sword.
    CHECK(game.lua("burn('acid', 300)") == "Your weapon is corroded.");
    CHECK(game.lua("game.worn.weapon.erosion, require('gear').weapon(game).harm") == "1, 20");

    // A guild mends it all, at 15 gold a level.
    game.lua("game.gold = 30");
    CHECK(game.lua("require('gear').mend(game)")
          == "The guildmaster: \"Mending that is 60 gold, and you have 30.\"");
    game.lua("game.gold = 100");
    CHECK(game.lua("require('gear').mend(game)")
          == "The guildmaster has your gear mended, for 60 gold.");
    CHECK(game.lua("game.gold, game.worn.armour.erosion, game.worn.weapon.erosion, "
                   "require('gear').protection(game)")
          == "40, 0, 0, 4");

    SECTION("a cloak keeps acid off mail, and a proofed cloak doesn't wear")
    {
        game.lua("local gear = require('gear') game.worn.armour = gear.new('armour', 'mail', "
                 "'iron', 0) "
                 "game.worn.cloak = gear.new('cloak', 'cloak', 'leather', 0, 'proofed')");
        game.lua("burn('acid', 300) burn('burning', 300)");
        CHECK(game.lua(
                      "game.worn.armour.erosion, game.worn.cloak.erosion, game.worn.weapon.erosion")
              == "0, 0, 1");
        game.lua("game.worn.cloak = nil burn('acid', 300)");
        CHECK(game.lua("game.worn.armour.erosion") == "1");
    }
}

TEST_CASE("a cloak slows the stains from what is touched, and warding halves fire's harm",
          "[roguelike][equipment]")
{
    Game game;
    const auto after = [&game](const std::string &touching, const std::string &worn,
                               const std::string &stain) {
        return game.lua("(function() local stains = require('stains') local s = stains.new() "
                        "local lost = 0 for _ = 1, 30 do lost = lost + stains.update(s, { "
                        + touching + " = 10 }, nil, " + worn
                        + ") end return string.format("
                          "'%.4g, %.4g', s."
                        + stain + ", lost) end)()");
    };
    CHECK(after("acid", "nil", "acid") == "0.5, 2");
    CHECK(after("acid", "{ cloak = true }", "acid") == "0.25, 2");
    CHECK(after("poison_gas", "{ cloak = true, healthy = true }", "poisoned") == "0.25, 0.5");
    // Fire catches at once, at half under a cloak; then it goes out over three seconds.
    CHECK(game.lua("(function() local stains = require('stains') local s = stains.new() "
                   "stains.update(s, { fire = 1 }, nil, { cloak = true }) return s.burning < 0.5, "
                   "s.burning > 0.49 end)()")
          == "true, true");
    CHECK(after("fire", "{ warding = true }", "burning") == "0.9944, 1.25");
    CHECK(after("water", "{ cloak = true }", "wet") == "0.5, 0");
}

TEST_CASE("gear is a fifth of what is drawn, better and with properties deeper, and the chief "
          "carries a piece",
          "[roguelike][equipment]")
{
    Game game;
    CHECK(game.lua("require('items').draw(require('random').new(1, 2), 0.9, 0).class ~= nil")
          == "true");
    CHECK(game.lua("require('gear').is(require('items').draw(require('random').new(1, 2), 0.9, 0))")
          == "true");
    CHECK(game.lua("require('items').draw(require('random').new(1, 2), 0.7, 0).class") == "torch");
    // At level 0: no bonus, a tenth -1, and no properties, and no mail; at 10, up to +3,
    // mail, and properties half the time.
    const std::string drawn = "(function(level) local gear, r = require('gear'), "
                              "require('random').new(7, level) local most, least, props, mail = "
                              "0, 0, 0, 0 for _ = 1, 400 do local p = gear.draw(r, level) "
                              "most = math.max(most, p.enchant) least = math.min(least, p.enchant) "
                              "props = props + (p.property and 1 or 0) mail = mail + (p.kind == "
                              "'mail' and 1 or 0) end return most, least, props, mail end)";
    CHECK(game.lua(drawn + "(0)") == "0, -1, 0, 0");
    const std::string deep = game.lua(drawn + "(10)");
    CHECK(deep.substr(0, 7) == "3, -1, ");
    const int props = std::stoi(deep.substr(7));
    CHECK(props > 160);
    CHECK(props < 240);
    CHECK(deep.substr(deep.rfind(", ") + 2) != "0");
    // A shop sells gear at its kind's price, which says nothing of its enchantment.
    CHECK(game.lua("(function() local gear, items = require('gear'), require('items') "
                   "return items.price(gear.new('armour', 'mail', 'iron', 3)), "
                   "items.price(gear.new('weapon', 'dagger', 'iron', -1)) end)()")
          == "90, 15");

    // The chief carries a piece, which falls where it dies.
    for (int depth = 1; depth <= 5; ++depth) {
        down(game);
    }
    REQUIRE(game.lua("game.depth") == "5");
    const std::string chief =
            game.lua("(function() for id, c in pairs(game.creatures) do if c.kind == 'chief' then "
                     "return id end end end)()");
    REQUIRE(!chief.empty());
    std::string carried = "#game.creatures[";
    carried += chief;
    carried += "].pack, require('gear').is(game.creatures[";
    carried += chief;
    carried += "].pack[1])";
    CHECK(game.lua(carried) == "1, true");
    game.lua("for id in pairs(game.gear) do game.gear[id] = nil end "
             "require('creatures').hurt(game, "
             + chief + ", 1000, game.player)");
    game.run(1);
    CHECK(game.lua("next(game.gear) ~= nil") == "true");
}

TEST_CASE("an adventurer who set out before equipment has a sword when their world is opened",
          "[roguelike][equipment]")
{
    const Folder saves;
    {
        Game game(saves.path());
        game.lua("game.worn, game.wearing = nil, nil");
        game.simulation().quit();
    }
    Game game(saves.path(), Start::screens);
    key(game, "E");
    REQUIRE(game.lua("keep.screen") == "nil");
    CHECK(game.lua("require('gear').name(game.worn.weapon)") == "a +0 sword");
    CHECK(game.lua("world.character(game.player).figure") == "player:cloth:none");
}
