#pragma once

// The roguelike as its tests drive it: its own scripts, through the keys (its actions'
// bindings, design 0045) and the pointer, in a mote::Simulation, without a window.

#include "materials.h"

#include <mote/simulation.h>

#include <catch2/catch_test_macros.hpp>

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <random>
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

/// A folder for the saves, removed at the end of the test.
class Folder
{
public:
    Folder()
    {
        // Each test case runs in a process of its own, many at once (ctest -j), and the
        // count and this object's address were the same in each: two tests shared a folder,
        // and one removed it while the other wrote in it. A random number tells them apart.
        static std::atomic<int> next = 0;
        static const std::uint64_t process =
                (std::uint64_t{ std::random_device{ }() } << 32U) | std::random_device{ }();
        m_path = std::filesystem::temp_directory_path()
                / ("roguelike-saves-" + std::to_string(process) + "-" + std::to_string(next++));
        std::filesystem::remove_all(m_path);
        std::filesystem::create_directories(m_path);
    }
    ~Folder() { std::filesystem::remove_all(m_path); }
    Folder(const Folder &) = delete;
    Folder &operator=(const Folder &) = delete;

    const std::filesystem::path &path() const { return m_path; }

private:
    std::filesystem::path m_path;
};

/// How a game starts: straight into dungeon 1's first level, with a new adventurer from
/// the world's first camp, as most tests want; or at the screens, as a player does.
enum class Start { dungeon, screens };

class Game
{
public:
    /// In a folder of its own for the worlds (design 0049), removed with the game.
    explicit Game(Start start = Start::dungeon) : Game({ }, start) { }

    /// In `saves`, which outlives the game, for a test of what a later start finds.
    explicit Game(const std::filesystem::path &saves, Start start = Start::dungeon)
        : m_simulation(roguelike::materials(), 10, 6, 1, MOTE_ROGUELIKE_SCRIPTS)
    {
        m_simulation.set_saves_folder(saves.empty() ? m_own.path() : saves);
        REQUIRE(m_simulation.start());
        if (start == Start::dungeon) {
            m_simulation.lua("quick_start()");
            REQUIRE(m_simulation.script_status().errors == 0);
            REQUIRE(m_simulation.lua("game.at") == "dungeon 1 floor 0");
        }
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
        lua("local me = world.character(game.player) game.stairs = { x = me.feet_x, y = me.feet_y "
            "} "
            "world.move_trigger(game.stairs_at, math.floor(me.x) - 3, math.floor(me.y) + 1)");
        run(1);
    }

    /// The player out along the road at a settlement's left end, to the map (design
    /// 0050, D1): put just inside the end, as if they had walked there.
    void road_out()
    {
        REQUIRE(lua("game.settlement ~= nil") == "true");
        lua("local me = world.character(game.player) world.remove_body(game.player) "
            "game.player = world.spawn_character(8, math.floor(me.y), "
            "{ material = 'flesh', width = 6, height = 16, step = 4 })");
        run(2);
        REQUIRE(lua("game.at") == "map");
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
    /// As point(x, y), at Lua expressions.
    void point(const std::string &x, const std::string &y)
    {
        point(static_cast<float>(number(x)), static_cast<float>(number(y)));
    }
    std::string lua(const std::string &code) { return m_simulation.lua(code); }
    mote::Simulation &simulation() { return m_simulation; }

    /// Moves the pointer to (x, y), in cells: the mouse over that cell, as the loop says each
    /// frame, and a move there, so that it aims (design 0058, D3, D4). The next tick sees it.
    void point(float x, float y)
    {
        m_simulation.input().point(mote::Pointer{ .x = x, .y = y });
        m_simulation.event(mote::Event{ .type = mote::Event::Type::mouse_move, .x = x, .y = y });
    }

private:
    Folder m_own; // first, so it outlives the simulation
    mote::Simulation m_simulation;
};

} // namespace roguelike::testing
