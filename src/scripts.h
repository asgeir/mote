#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>

namespace mote {

class World;
struct Event;

/// The game's Lua scripts (design 0006): one LuaJIT state, the libraries of D4, the
/// `world` table of D8, and the hooks of D3. A reload (D6) builds a new state, and keeps
/// the old one if the new scripts don't load. Every call into Lua is protected, and
/// every error reported (D7): to standard error, to Sonde's log, and in status().
/// Everything runs on the loop's thread.
class Scripts
{
public:
    struct Status
    {
        bool loaded = false; ///< A state is running.
        std::uint64_t reloads = 0;
        std::uint64_t errors = 0;
        std::string last_error = { };
    };

    /// No scripts while `folder` is empty. `world` must outlive the Scripts.
    Scripts(World &world, std::filesystem::path folder);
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

    struct Result
    {
        bool ok = false;
        std::string text; ///< The chunk's results, joined by ", ", or the error.
    };
    /// Runs a chunk of Lua in the running state (D11): first as an expression, then as
    /// statements. Its errors are returned, not reported.
    Result run(std::string_view code);

private:
    struct State;
    std::unique_ptr<State> make_state(std::string &error);
    void report(const std::string &where, const std::string &error);

    World &m_world;
    std::filesystem::path m_folder;
    std::unique_ptr<State> m_state;
    Status m_status;
    std::string m_last_reported;
};

} // namespace mote
