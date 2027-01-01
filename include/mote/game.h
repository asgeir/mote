#pragma once

#include <mote/materials.h>
#include <mote/world.h>

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>

namespace mote {

/// Input, in the world's terms (design 0003, D7), so a game doesn't see SDL. Events that
/// Dear ImGui takes (a click on a panel, typing in a field) don't reach the game.
struct Event
{
    enum class Type : std::uint8_t { mouse_down, mouse_up, mouse_move, key_down, key_up };
    Type type = Type::mouse_move;
    /// The pointer, in world cells (it may be outside the world).
    float x = 0;
    float y = 0;
    /// 1 left, 2 middle, 3 right, for mouse_down and mouse_up.
    int button = 0;
    /// The key's name, as SDL names it ("Space", "A"), for key_down and key_up.
    std::string key = { };
};

/// A game, as the engine's loop calls it (design 0003, D7). Everything runs on the loop's
/// thread. The scripts' hooks (design 0006, D3) run just before each of on_start, on_tick
/// (on_hit, then on_tick: design 0009), on_event and on_ui.
class Game
{
public:
    virtual ~Game() = default;
    /// Once, before the first tick.
    virtual void on_start(World & /*world*/) { }
    /// After each tick.
    virtual void on_tick(World & /*world*/) { }
    /// For each input event ImGui doesn't take.
    virtual void on_event(const Event & /*event*/) { }
    /// Each frame, after the input and before the ticks, paused or not (design 0066, D4):
    /// `seconds` since the last frame, at most 0.25. What it changes in the world happens
    /// once a frame, not once a tick, so it isn't the same from run to run, as input isn't.
    virtual void on_frame(World & /*world*/, float /*seconds*/) { }
    /// Each frame, while Dear ImGui is drawing: the game's panels.
    virtual void on_ui(World & /*world*/) { }
};

struct RunConfig
{
    std::string title = "Mote";
    /// The name agents see the game by in Sonde.
    std::string name = "mote-game";
    int chunks_x = 10;
    int chunks_y = 6;
    std::uint64_t seed = 1;
    /// Stop after this many frames; 0 runs until the window closes. For scripted runs.
    std::uint64_t frame_limit = 0;
    /// Start with the loop paused, so that nothing has ticked when Sonde attaches: the
    /// ticks are then stepped through Sonde's sim_stats (design 0032, D5).
    bool paused = false;
    /// The folder of the game's Lua scripts, whose main.lua is run first (design 0006).
    /// Empty: no scripts.
    std::filesystem::path scripts = { };
    /// The folder of the saves and settings.lua (design 0046, D3). Empty: SDL's pref path,
    /// SDL_GetPrefPath("Mote", name), the user's own folder for the game.
    std::filesystem::path saves = { };
    /// Named settings for the game's scripts, from its own command line (design 0066,
    /// D1): the global table `args`, there before main.lua runs.
    std::map<std::string, std::string> args = { };
};

/// Runs `game` in a window until it closes (design 0003, D7): Sonde, input, ticks at 60 a
/// second, the world and the panels, each frame. Returns main()'s exit code: 0, or 1
/// after printing why it couldn't start.
int run(Game &game, const Materials &materials, const RunConfig &config);

} // namespace mote
