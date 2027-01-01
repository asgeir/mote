#pragma once

#include "scripting/lua_world.h"

#include <mote/simulation.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

struct lua_State;

namespace mote {

class Camera;
class Input;
class Sound;

class World;
struct Event;
struct Hit;
struct UiFrame;

/// The game's Lua scripts (design 0006): one LuaJIT state, the libraries of D4, the
/// `world` table of D8, and the hooks of D3. A reload (D6) builds a new state, and keeps
/// the old one if the new scripts don't load. Every call into Lua is protected, and
/// every error reported (D7): to standard error, to Sonde's log, and in status().
/// Everything runs on the loop's thread.
class Scripts
{
public:
    using Status = ScriptStatus;

    /// No scripts while `folder` is empty. `world` and `camera` must outlive the Scripts.
    Scripts(World &world, Camera &camera, Sound &sound, Input &input, std::filesystem::path folder);
    ~Scripts();
    Scripts(const Scripts &) = delete;
    Scripts &operator=(const Scripts &) = delete;

    bool enabled() const noexcept;
    const std::filesystem::path &folder() const noexcept;
    const Status &status() const noexcept;

    /// Loads main.lua and calls on_start(). False, with the error reported, if it fails.
    bool start();
    /// A new state: loads main.lua and calls on_reload(), or on_start() without one. On
    /// failure, the old state keeps running; the error is reported and returned in
    /// `error`, if given.
    bool reload(std::string *error = nullptr);

    void on_tick();
    void on_event(const Event &event);
    /// on_hit(e) for a watched body's impact (design 0009, D3).
    void on_hit(const Hit &hit);
    /// on_trigger(e) for a change in a trigger volume (design 0039, D5).
    void on_trigger(const TriggerEvent &event);
    /// on_effect(e) for a projectile's hit, a signal, or an effect's end (design 0040, D6).
    void on_effect(const EffectEvent &event);
    /// on_animation(e) for a frame's event, or a `once` animation's end (design 0043, D8).
    void on_animation(const AnimationEvent &event);
    /// on_body_gone(e) for a body that went while the world went on (design 0076).
    void on_body_gone(const BodyGone &gone);
    /// on_ui(), within a Dear ImGui frame (design 0009, D6).
    void on_ui();

    struct Result
    {
        bool ok = false;
        std::string text; ///< The chunk's results, joined by ", ", or the error.
    };
    /// Runs a chunk of Lua in the running state (D11): first as an expression, then as
    /// statements. Its errors are returned, not reported.
    Result run(std::string_view code);

    /// Defines the effect in the scripts' effects/<name>.lua again, as world.load_effects
    /// does (design 0041, D7: the editor's Revert). Its errors are returned, not reported.
    bool load_effect(std::string_view name, std::string &error);

    /// What is at an effect's file (design 0041, D5).
    enum class EffectFile : std::uint8_t {
        none, ///< No file.
        ours, ///< One effect_source wrote, by its first line.
        theirs ///< One written by hand, whose comments a save would lose.
    };
    EffectFile effect_file(std::string_view name) const;
    /// Writes effect_source's text to effects/<name>.lua, making the folder, and returns
    /// its path. Throws std::runtime_error if it can't, std::out_of_range for no effect,
    /// and std::invalid_argument for a name that isn't letters, digits and _.
    std::filesystem::path save_effect(std::string_view name) const;

    /// The worlds the scripts saved, by name (design 0016, D2); a reload keeps them.
    const SavedWorlds &saves() const noexcept { return m_saves; }

    // ---- Saves on disk (design 0046) ----

    /// Where the saves and settings.lua are (D3), set before start(); empty for none.
    void set_saves_folder(std::filesystem::path folder);
    const std::filesystem::path &saves_folder() const noexcept { return m_saves_folder; }
    /// The global table `args` (design 0066, D2): made afresh at each load.
    void set_args(std::map<std::string, std::string> args);
    /// What is in the saves folder (design 0048, D3).
    enum class Kind : std::uint8_t { save, world, data, folder };
    /// Something in the saves folder: its name, from the top folder, its kind, when it was
    /// written (seconds since 1970), its size, and its info, as write_plain's bytes.
    struct Listing
    {
        std::string name;
        Kind kind = Kind::save;
        std::int64_t time = 0;
        std::uintmax_t bytes = 0;
        std::vector<std::byte> info;
    };
    /// The saves, worlds, data and folders in `folder` ("" for the top), newest first; a
    /// file that can't be read is left out.
    std::vector<Listing> list(std::string_view folder) const;
    /// The top folder's saves.
    std::vector<Listing> list_saves() const;
    /// `name`, with `extension`, in the folder. Throws std::invalid_argument for a name
    /// that can't be one (design 0048, D3), or no folder.
    std::filesystem::path saves_file(std::string_view name, std::string_view extension) const;
    /// The save `name` in the folder; throws as saves_file does.
    std::filesystem::path save_path(std::string_view name) const;
    /// Writes the live world to `file`, as a world's file (design 0048, D2). Throws
    /// std::runtime_error.
    void write_world_file(const std::filesystem::path &file, std::span<const std::byte> info);
    /// Writes the live world to a new file, `name.N.world`, N one more than any of that
    /// name in its folder, and returns its name, `name.N` (design 0048, D4).
    std::string write_world(std::string_view name, std::span<const std::byte> info);
    /// The file of a name write_world gave. Throws std::invalid_argument.
    std::filesystem::path world_path(std::string_view file_name) const;
    /// Loads the world in `file` into the live one, its size too; the world is as it was if
    /// it throws std::runtime_error (design 0048, D2).
    void read_world_file(const std::filesystem::path &file);
    /// Plain data in a file of its own, `name.data` (design 0048, D5). Throw
    /// std::runtime_error.
    void write_data(std::string_view name, std::span<const std::byte> info,
                    std::span<const std::byte> data) const;
    std::vector<std::byte> read_data(std::string_view name) const;
    /// Removes the save and data file `name`, or the world file of a name write_world
    /// gave, or, if there is no such file, the folder `name` with all in it. Whether
    /// anything was removed.
    bool remove(std::string_view name) const;
    /// Removes the world files in `folder` that `keep` doesn't name, and the files a write
    /// left half done; how many (design 0048, D4).
    std::size_t tidy(std::string_view folder, const std::vector<std::string> &keep);
    /// Writes a save of the game as it is to `file`, with `info`, and keep from `L`, or
    /// from the running state if null (D1, D6). Throws std::runtime_error.
    void write_save(const std::filesystem::path &file, std::span<const std::byte> info,
                    lua_State *L = nullptr);
    /// Reads `file` now, as a reload (D2), and calls on_load(`name`). False, with the
    /// error reported and given back, and the game as it was, if it can't.
    bool read_save(const std::filesystem::path &file, const std::string &name,
                   std::string *error = nullptr);
    /// Asks for the save `name` to be read once the hook running returns (D2). Throws
    /// std::runtime_error if there is no such save.
    void ask_read(std::string_view name);
    /// Reads the save asked for, if one was.
    void carry_out_read();
    /// on_quit(), then the settings written (D8, D9).
    void quit();
    /// `settings` to settings.lua in the folder. Throws std::runtime_error.
    void write_settings();

private:
    struct State;
    /// A new state, with `old`'s keep table (design 0010), or an empty one without it.
    /// What a new state starts with besides `old`'s: keep and settings as bytes, and the
    /// seed of math.random.
    struct Fresh
    {
        std::span<const std::byte> keep;
        std::span<const std::byte> settings;
        bool has_keep = false;
        bool has_settings = false;
        std::uint64_t seed = 0;
    };
    std::unique_ptr<State> make_state(const State *old, const Fresh &fresh, std::string &error);
    Fresh fresh() const;
    /// settings.lua as bytes, or none; its errors are reported.
    void read_settings(std::vector<std::byte> &out);
    void report(const std::string &where, const std::string &error);

    World &m_world;
    Camera &m_camera;
    Sound &m_sound;
    Input &m_input;
    SavedWorlds m_saves;
    std::filesystem::path m_saves_folder;
    std::map<std::string, std::string> m_args;
    std::optional<std::string> m_asked; ///< A save to read once the hook returns.
    std::filesystem::path m_folder;
    std::unique_ptr<State> m_state;
    Status m_status;
    std::unique_ptr<UiFrame> m_ui;
    std::string m_last_reported;
};

} // namespace mote
