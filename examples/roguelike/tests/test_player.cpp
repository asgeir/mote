// The roguelike's player (design 0008), through its own scripts and the keys, in a
// mote::Simulation, without a window. Each test walks the first level from the start
// (scripts/level.lua) as far as it needs.

#include "materials.h"

#include <mote/simulation.h>

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <functional>
#include <string>

namespace {

struct Player
{
    double x = 0;
    double y = 0;
    double vx = 0;
    double vy = 0;
    bool on_ground = false;
    double submerged = 0;
};

class Game
{
public:
    Game() : m_simulation(roguelike::materials(), 10, 6, 1, MOTE_ROGUELIKE_SCRIPTS)
    {
        REQUIRE(m_simulation.start());
    }

    void press(const std::string &key) { key_event(mote::Event::Type::key_down, key); }
    void release(const std::string &key) { key_event(mote::Event::Type::key_up, key); }

    void run(int ticks)
    {
        for (int i = 0; i < ticks; ++i)
            m_simulation.step();
        REQUIRE(m_simulation.script_status().errors == 0);
    }

    /// Runs until `done`, for at most `ticks`; false if it never was.
    bool run_until(const std::function<bool(const Player &)> &done, int ticks)
    {
        for (int i = 0; i < ticks; ++i) {
            if (done(player()))
                return true;
            run(1);
        }
        return done(player());
    }

    Player player()
    {
        const std::string text =
                m_simulation.lua("(function() local c = world.character(game.player) "
                                 "return c.x, c.y, c.vx, c.vy, c.on_ground, c.submerged end)()");
        Player p;
        std::size_t at = 0;
        const auto next = [&] {
            const std::size_t comma = text.find(", ", at);
            std::string field = text.substr(at, comma - at);
            at = comma == std::string::npos ? text.size() : comma + 2;
            return field;
        };
        p.x = std::stod(next());
        p.y = std::stod(next());
        p.vx = std::stod(next());
        p.vy = std::stod(next());
        p.on_ground = next() == "true";
        p.submerged = std::stod(next());
        return p;
    }

    double number(const std::string &code) { return std::stod(m_simulation.lua(code)); }

private:
    void key_event(mote::Event::Type type, const std::string &key)
    {
        m_simulation.event(mote::Event{ .type = type, .key = key });
    }

    mote::Simulation m_simulation;
};

// Where things are in scripts/level.lua.
constexpr double floor_y = 344;
constexpr double dry = floor_y - 3; // beyond the steps
constexpr double ledge = floor_y - 23;
constexpr double water_x0 = 260;
constexpr double water_x1 = 339;
constexpr double wall_x = 420;
constexpr double oil_x0 = 540;
/// From the player's centre of mass down to its feet, standing.
constexpr double to_feet = 8.5;

/// Walks right from the start to the water's edge, over the slopes, the steps and the sand.
void walk_to_water(Game &game)
{
    game.press("D");
    REQUIRE(game.run_until([](const Player &p) { return p.x > water_x0 - 5; }, 400));
}

/// Jumps the wall: Space until it leaves the ground, so that it jumps once.
void jump_wall(Game &game)
{
    REQUIRE(game.run_until([](const Player &p) { return p.x > wall_x - 10; }, 120));
    game.press("Space");
    REQUIRE(game.run_until([](const Player &p) { return !p.on_ground; }, 10));
    game.release("Space");
    REQUIRE(game.run_until([](const Player &p) { return p.x > wall_x + 15 && p.on_ground; }, 120));
}

/// Then into the water, and out of it, swimming; it stops on the far bank.
void swim_across(Game &game)
{
    walk_to_water(game);
    REQUIRE(game.run_until([](const Player &p) { return p.x > water_x1 - 5; }, 300));
    // Space held swims; held on landing, it jumps, so let go once out of the water.
    game.press("Space");
    REQUIRE(game.run_until([](const Player &p) { return p.x > water_x1 + 1 && p.submerged < 0.3; },
                           600));
    game.release("Space");
    game.release("D");
    REQUIRE(game.run_until(
            [](const Player &p) { return p.on_ground && std::abs(p.vx) < 1 && std::abs(p.vy) < 1; },
            180));
    REQUIRE(game.player().x < wall_x - 10);
    game.press("D");
}

} // namespace

TEST_CASE("the player starts standing on the floor", "[roguelike]")
{
    Game game;
    game.run(30);
    const Player p = game.player();
    CHECK(p.on_ground);
    CHECK(p.x > 29);
    CHECK(p.x < 31);
    CHECK(p.y + to_feet > floor_y - 1);
    CHECK(p.y + to_feet < floor_y + 1);
}

TEST_CASE("the player walks up the slopes, the steps and the sand pile", "[roguelike]")
{
    Game game;
    game.press("D");
    // Up the 30° slope, onto the ledge.
    REQUIRE(game.run_until([](const Player &p) { return p.x > 110; }, 200));
    CHECK(game.player().on_ground);
    CHECK(game.player().y + to_feet < ledge + 1);
    // Down the 45° one, up the steps and over the sand.
    double highest_on_sand = floor_y;
    REQUIRE(game.run_until(
            [&](const Player &p) {
                if (p.x > 225 && p.x < 245)
                    highest_on_sand = std::min(highest_on_sand, p.y + to_feet);
                return p.x > water_x0 - 5;
            },
            300));
    CHECK(highest_on_sand < dry - 4); // it went over the pile, not through it
}

TEST_CASE("the player floats in water, and swims out of it", "[roguelike]")
{
    Game game;
    walk_to_water(game);
    // Against the far bank, which is as high as the water: floating, not sunk.
    REQUIRE(game.run_until([](const Player &p) { return p.x > water_x1 - 5; }, 300));
    game.run(180);
    const Player floating = game.player();
    CHECK(floating.submerged > 0.5);
    CHECK(floating.y < floor_y + 10); // the bottom is 30 cells down
    CHECK(floating.x < water_x1);
    // Swimming up lifts it over the bank.
    game.press("Space");
    CHECK(game.run_until([](const Player &p) { return p.x > water_x1 + 10 && p.on_ground; }, 600));
}

TEST_CASE("a wall of 6 cells stops the player, and a jump clears it", "[roguelike]")
{
    Game game;
    swim_across(game);
    REQUIRE(game.run_until([](const Player &p) { return p.x > wall_x - 10; }, 120));
    game.run(120);
    CHECK(game.player().x < wall_x);
    CHECK(game.player().on_ground);
    jump_wall(game);
}

TEST_CASE("the player pushes the crate into the oil, where it floats, and sinks itself",
          "[roguelike]")
{
    Game game;
    const double crate = game.number("world.body_at(506, 335)");
    REQUIRE(crate > 0);
    const std::string where = "world.body(" + std::to_string(static_cast<int>(crate)) + ")";
    swim_across(game);
    jump_wall(game);
    // Pushed into the oil, the wooden crate floats.
    REQUIRE(game.run_until([&](const Player &) { return game.number(where + ".x") > oil_x0; },
                           400));
    game.run(240);
    CHECK(game.number(where + ".y") < floor_y);
    // The player, of flesh, sinks to the bottom.
    REQUIRE(game.run_until([](const Player &p) { return p.x > oil_x0 + 10; }, 400));
    REQUIRE(game.run_until([](const Player &p) { return p.y > floor_y + 15; }, 600));
    const Player sunk = game.player();
    CHECK(sunk.submerged > 0.9);
    // Swimming up, it rises.
    game.press("Space");
    CHECK(game.run_until([&](const Player &p) { return p.y < sunk.y - 10; }, 120));
}
