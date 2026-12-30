#pragma once

// The roguelike as its tests drive it: its own scripts, through the keys (its actions'
// bindings, design 0045) and the pointer, in a mote::Simulation, without a window.

#include "materials.h"

#include <mote/simulation.h>

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <functional>
#include <string>

namespace roguelike::testing {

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
    /// With no folder for saves, each game starts a new run (design 0046, D11).
    explicit Game(const std::filesystem::path &saves = { })
        : m_simulation(roguelike::materials(), 10, 6, 1, MOTE_ROGUELIKE_SCRIPTS)
    {
        m_simulation.set_saves_folder(saves);
        REQUIRE(m_simulation.start());
    }

    /// A key, which the next tick's actions see (design 0045, D4).
    void press(const std::string &key) { m_simulation.input().key(key, true); }
    void release(const std::string &key) { m_simulation.input().key(key, false); }
    /// M, which the game reads raw, as a key event.
    void key_event(mote::Event::Type type, const std::string &key)
    {
        m_simulation.event(mote::Event{ .type = type, .key = key });
    }

    /// The stairs down, and their trigger volume (design 0039), brought to the player, and a
    /// tick for the trigger to find them there.
    void stairs_to_player()
    {
        lua("local me = world.character(game.player) game.stairs = { x = me.x, y = me.y + 8 } "
            "world.move_trigger(game.stairs_at, math.floor(me.x) - 3, math.floor(me.y) + 1)");
        run(1);
    }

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
    std::string lua(const std::string &code) { return m_simulation.lua(code); }
    mote::Simulation &simulation() { return m_simulation; }

    /// Moves the pointer to (x, y), in cells.
    void point(float x, float y)
    {
        m_simulation.event(mote::Event{ .type = mote::Event::Type::mouse_move, .x = x, .y = y });
    }

private:
    mote::Simulation m_simulation;
};

} // namespace roguelike::testing
