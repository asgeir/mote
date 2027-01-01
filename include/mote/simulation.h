#pragma once

#include <mote/camera.h>
#include <mote/game.h>
#include <mote/input.h>
#include <mote/materials.h>
#include <mote/sound.h>
#include <mote/world.h>

#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>

namespace mote {

/// How a game's Lua scripts are doing (design 0006, D10).
struct ScriptStatus
{
    bool loaded = false; ///< A state is running.
    std::uint64_t reloads = 0;
    /// Saves read (design 0074, D4): each runs main.lua afresh, with the save's world.
    std::uint64_t reads = 0;
    std::uint64_t errors = 0;
    std::string last_error = { };
};

/// A world and its game's Lua scripts, stepped a tick at a time, without a window
/// (design 0008, D6): what run() runs, for a game's own tests and tools. Everything runs on
/// the caller's thread.
class Simulation
{
public:
    /// A world of chunks_x × chunks_y chunks, all air, and the scripts in the folder
    /// `scripts`, whose main.lua is run first; none if it is empty. The scripts start with
    /// start(). Throws as World's constructor does.
    Simulation(const Materials &materials, int chunks_x, int chunks_y, std::uint64_t seed,
               std::filesystem::path scripts = { });
    ~Simulation();
    Simulation(const Simulation &) = delete;
    Simulation &operator=(const Simulation &) = delete;

    World &world() noexcept;
    const World &world() const noexcept;
    /// The camera (design 0019, D4): run() moves it once a frame; a test calls its
    /// update().
    Camera &camera() noexcept;
    const Camera &camera() const noexcept;
    /// What the player hears (design 0044): mixed into memory, silent, until run() opens a
    /// device; run() updates it once a frame, and a test calls its update().
    Sound &sound() noexcept;
    const Sound &sound() const noexcept;
    /// The actions (design 0045): run() hands it SDL's input as it comes, and a test hands
    /// it keys and buttons itself. Each step() takes it first.
    Input &input() noexcept;
    const Input &input() const noexcept;

    /// Loads main.lua and calls its on_start(). False if there are no scripts, or they
    /// fail; script_status() has the error.
    bool start();
    /// Loads the scripts again (design 0006, D6), keeping the old ones if the new fail.
    /// False with the error in `error`, if given.
    bool reload(std::string *error = nullptr);
    /// Where the saves and settings.lua are (design 0046, D3): set before start(). Empty,
    /// the default, for none: the scripts' saves fail, and no settings are read.
    void set_saves_folder(std::filesystem::path folder);
    /// The scripts' `args` (design 0066, D2): set before start(); a later call takes
    /// effect at the next reload.
    void set_args(std::map<std::string, std::string> args);
    /// Writes a save of the game as it is to `file` (design 0046), with no info. Throws
    /// std::runtime_error.
    void write_save(const std::filesystem::path &file);
    /// Reads the save `file` now (design 0046, D2), as a reload, calling on_load with the
    /// file's name. False, the game as it was, and the error reported and given back, if
    /// it can't.
    bool read_save(const std::filesystem::path &file, std::string *error = nullptr);
    /// Writes the world alone, as it is, to `file` (design 0048, D2): no keep, no saved
    /// worlds. Throws std::runtime_error.
    void write_world(const std::filesystem::path &file);
    /// Loads the world in `file`, written by write_world, into the live one now, its size
    /// too (design 0048, D1 and D2). False, with the world as it was, if it can't.
    bool read_world(const std::filesystem::path &file, std::string *error = nullptr);
    /// The scripts' on_quit(), then their settings written (design 0046, D8 and D9).
    void quit();

    /// One tick: the input taken (design 0045, D4), the world stepped, then the scripts'
    /// on_hit() for each of its hits() (design 0009, D3), then their on_tick().
    void step();
    /// The scripts' on_event().
    void event(const Event &event);
    /// The scripts' on_ui(), in which they draw with the `ui` table (design 0009, D6).
    /// Call it within a Dear ImGui frame, between ImGui::NewFrame() and ImGui::Render().
    void ui();
    /// Runs Lua in the scripts, as Sonde's lua.run does (design 0006, D11): an expression's
    /// results joined by ", ", or statements'. Throws std::runtime_error with the error,
    /// or if no scripts are running.
    std::string lua(std::string_view code);
    const ScriptStatus &script_status() const noexcept;

private:
    friend struct SimulationAccess;
    struct Impl;
    std::unique_ptr<Impl> d;
};

} // namespace mote
