#include "scripting/scripts.h"

#include "scripting/keep.h"
#include "scripting/lua_camera.h"
#include "scripting/lua_input.h"
#include "scripting/lua_saves.h"
#include "scripting/lua_sound.h"

#include <mote/sound.h>
#include "scripting/lua_light.h"
#include "scripting/lua_maths.h"
#include "scripting/lua_world.h"
#include "scripting/plain.h"
#include "scripting/save_file.h"

#include "base/bytes.h"
#include "world/world_access.h"

#include <mote/effects.h>
#include <mote/game.h>
#include <mote/world.h>

#include <imgui.h>
#include <sol/sol.hpp>

#if MOTE_WITH_SONDE
#  include <sonde/log.h>
#endif

#include <sys/stat.h>

#include <algorithm>
#include <optional>
#include <span>
#include <array>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace mote {

namespace {

/// Lua that each new state runs once its libraries are open (design 0006, D4 and D5).
/// Its arguments: the world's seed, for math.random, and the engine's log, for print.
constexpr std::string_view prelude = R"lua(
local seed, log = ...
local type, error, select, tostring = type, error, select, tostring
local byte, concat, sort = string.byte, table.concat, table.sort

-- Text only: no bytecode, no reader functions (D4).
local raw_load = load
function load(chunk, name, _mode, env)
    if type(chunk) ~= "string" then
        error("load: takes the text of a chunk", 2)
    end
    if byte(chunk, 1) == 27 then
        error("load: takes text, not bytecode", 2)
    end
    return raw_load(chunk, name, "t", env)
end
function loadstring(text, name)
    return load(text, name)
end
dofile, loadfile, collectgarbage = nil, nil, nil
-- Nothing that tells of the memory, or runs when the collector does: newproxy's __gc would
-- run at no tick of the world's choosing, and gcinfo differs from run to run (D5).
newproxy, gcinfo = nil, nil

-- The same numbers for the same world (D5).
math.randomseed(seed)
math.randomseed = nil

function print(...)
    local parts = {}
    for i = 1, select("#", ...) do
        parts[i] = tostring((select(i, ...)))
    end
    log(concat(parts, "\t"))
end

-- pairs() visits keys in an order that changes from one state to the next (D5).
local function before(a, b)
    local ta, tb = type(a), type(b)
    if ta ~= tb then
        return ta == "number"
    end
    return a < b
end
function sorted_pairs(t)
    local keys = {}
    for k in pairs(t) do
        local tk = type(k)
        if tk ~= "number" and tk ~= "string" then
            error("sorted_pairs: keys must be numbers or strings, not " .. tk, 2)
        end
        keys[#keys + 1] = k
    end
    sort(keys, before)
    local i = 0
    return function()
        i = i + 1
        local k = keys[i]
        if k ~= nil then
            return k, t[k]
        end
    end
end
)lua";

/// The error handler of every call into Lua: the message, with a traceback.
int traceback(lua_State *L)
{
    const char *message = lua_tostring(L, 1);
    if (message == nullptr)
        message = lua_pushfstring(L, "(an error that is a %s)", luaL_typename(L, 1));
    luaL_traceback(L, L, message, 1);
    return 1;
}

/// Calls the function under `nargs` arguments on top of the stack, protected, with a
/// traceback (design 0006, D7). False, and the error, if it raised one.
bool protected_call(lua_State *L, int nargs, int nresults, std::string &error)
{
    const int base = lua_gettop(L) - nargs;
    lua_pushcfunction(L, traceback);
    lua_insert(L, base);
    const int status = lua_pcall(L, nargs, nresults, base);
    lua_remove(L, base);
    if (status != 0) {
        const char *message = lua_tostring(L, -1);
        error = message != nullptr ? message : "(an error with no message)";
        lua_pop(L, 1);
        return false;
    }
    return true;
}

bool read_file(const std::filesystem::path &path, std::string &text)
{
    const std::ifstream in(path, std::ios::binary);
    if (!in)
        return false;
    std::ostringstream all;
    all << in.rdbuf();
    text = all.str();
    return true;
}

/// A module's name: letters, digits and _, in parts joined by dots ("items.potions").
/// Nothing else, so it can't name a file outside the scripts' folder (D4).
bool valid_module(std::string_view name)
{
    if (name.empty() || name.front() == '.' || name.back() == '.')
        return false;
    char last = 0;
    for (const char c : name) {
        const bool word = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')
                || c == '_';
        if (!word && (c != '.' || last == '.'))
            return false;
        last = c;
    }
    return true;
}

/// require(name): name.lua from the scripts' folder, run once per state. Its upvalues are
/// the folder and the table of the modules already run.
int lua_require(lua_State *L)
{
    const char *name = luaL_checkstring(L, 1);
    if (!valid_module(name)) {
        return luaL_error(L,
                          "require: \"%s\" isn't a module's name: letters, digits and _, in "
                          "parts joined by dots",
                          name);
    }
    lua_getfield(L, lua_upvalueindex(2), name);
    if (!lua_isnil(L, -1))
        return 1;
    lua_pop(L, 1);

    std::string relative(name);
    for (char &c : relative) {
        if (c == '.')
            c = '/';
    }
    relative += ".lua";
    const std::filesystem::path path =
            std::filesystem::path(lua_tostring(L, lua_upvalueindex(1))) / relative;
    std::string text;
    if (!read_file(path, text))
        return luaL_error(L, "require: no module \"%s\" (no file %s)", name, path.c_str());
    const std::string chunk = "@" + relative;
    if (luaL_loadbufferx(L, text.data(), text.size(), chunk.c_str(), "t") != 0)
        return lua_error(L);
    lua_call(L, 0, 1);
    if (lua_isnil(L, -1)) {
        lua_pop(L, 1);
        lua_pushboolean(L, 1);
    }
    lua_pushvalue(L, -1);
    lua_setfield(L, lua_upvalueindex(2), name);
    return 1;
}

/// Whether an effect's file name, without ".lua", is a name: letters, digits and _.
bool effect_file_name(std::string_view name)
{
    return valid_module(name) && name.find('.') == std::string_view::npos;
}

/// Defines the effect in the scripts' effects/<name>.lua (design 0041, D4), or the figure in
/// figures/<name>.lua (design 0043). Upvalue 1 is the scripts' folder, 2 world.define_effect
/// or world.define_figure, and 3 the folder's name, "effects" or "figures".
void define_from_file(lua_State *L, const std::string &name)
{
    const std::string kind = lua_tostring(L, lua_upvalueindex(3));
    const std::string loader = "world.load_" + kind;
    const std::string relative = kind + "/" + name + ".lua";
    const std::filesystem::path path =
            std::filesystem::path(lua_tostring(L, lua_upvalueindex(1))) / relative;
    std::string text;
    if (!read_file(path, text))
        luaL_error(L, "%s: no file %s", loader.c_str(), path.c_str());
    const std::string chunk = "@" + relative;
    if (luaL_loadbufferx(L, text.data(), text.size(), chunk.c_str(), "t") != 0)
        lua_error(L);
    lua_call(L, 0, 1);
    lua_pushvalue(L, lua_upvalueindex(2));
    lua_pushstring(L, name.c_str());
    lua_pushvalue(L, -3);
    if (lua_pcall(L, 2, 0, 0) != 0) {
        const char *message = lua_tostring(L, -1);
        luaL_error(L, "%s: %s: %s", loader.c_str(), relative.c_str(),
                   message != nullptr ? message : "(an error with no message)");
    }
    lua_pop(L, 1);
}

/// world.load_effects(): defines each effects/*.lua, by its name, in the order of the
/// names, and returns the names (design 0041, D4). No folder is no effects. And
/// world.load_figures(), the same for figures/*.lua (design 0043).
int lua_load_effects(lua_State *L)
{
    const std::string kind = lua_tostring(L, lua_upvalueindex(3));
    const std::string loader = "world.load_" + kind;
    const std::filesystem::path folder =
            std::filesystem::path(lua_tostring(L, lua_upvalueindex(1))) / kind;
    std::vector<std::string> names;
    std::error_code error;
    for (std::filesystem::directory_iterator it(folder, error), end; !error && it != end;
         it.increment(error)) {
        const std::filesystem::path &path = it->path();
        if (path.extension() != ".lua" || !it->is_regular_file(error))
            continue;
        const std::string name = path.stem().string();
        if (!effect_file_name(name)) {
            return luaL_error(L, "%s: %s/%s.lua: a name is letters, digits and _", loader.c_str(),
                              kind.c_str(), name.c_str());
        }
        names.push_back(name);
    }
    if (error && error != std::errc::no_such_file_or_directory)
        return luaL_error(L, "%s: %s: %s", loader.c_str(), folder.c_str(), error.message().c_str());
    std::sort(names.begin(), names.end());
    for (const std::string &name : names)
        define_from_file(L, name);
    lua_createtable(L, static_cast<int>(names.size()), 0);
    for (std::size_t i = 0; i < names.size(); ++i) {
        lua_pushstring(L, names[i].c_str());
        lua_rawseti(L, -2, static_cast<int>(i + 1));
    }
    return 1;
}

/// One effect's file, by name: the effects editor's Revert.
int lua_load_effect(lua_State *L)
{
    const std::string name = luaL_checkstring(L, 1);
    if (!effect_file_name(name))
        return luaL_error(L, "\"%s\" isn't an effect's name: letters, digits and _", name.c_str());
    define_from_file(L, name);
    return 0;
}

/// Pushes a closure of `f` over the scripts' folder, world.define_effect (or define_figure)
/// and the folder's name, "effects" (or "figures").
void push_effect_loader(lua_State *L, const std::filesystem::path &folder, lua_CFunction f,
                        const char *kind = "effects")
{
    lua_pushstring(L, folder.c_str());
    push_raw_global(L, "world");
    push_raw_field(L, -1, std::string(kind) == "figures" ? "define_figure" : "define_effect");
    lua_remove(L, -2);
    lua_pushstring(L, kind);
    lua_pushcclosure(L, f, 3);
}

/// print's way out: standard output, and Sonde's log. Flushed at once: written to a file,
/// as `sonde start` does, standard output is buffered, and `sonde log` showed nothing.
int lua_log(lua_State *L)
{
    const char *text = luaL_checkstring(L, 1);
    (void)std::printf("lua: %s\n", text);
    (void)std::fflush(stdout);
#if MOTE_WITH_SONDE
    Sonde::log(Sonde::LogLevel::Info, "lua", text);
#endif
    return 0;
}

const char *event_type(Event::Type type)
{
    switch (type) {
    case Event::Type::mouse_down:
        return "mouse_down";
    case Event::Type::mouse_up:
        return "mouse_up";
    case Event::Type::mouse_move:
        return "mouse_move";
    case Event::Type::key_down:
        return "key_down";
    case Event::Type::key_up:
        return "key_up";
    }
    return "?";
}

/// Calls the global function `name`, if the scripts define one, with the arguments
/// `push` pushes. False, and the error, if it raised one.
template <typename Push>
bool call_hook(lua_State *L, const char *name, Push push, std::string &error)
{
    push_raw_global(L, name);
    if (!lua_isfunction(L, -1)) {
        lua_pop(L, 1);
        return true;
    }
    return protected_call(L, push(L), 0, error);
}

int no_arguments(lua_State * /*L*/)
{
    return 0;
}

bool has_global_function(lua_State *L, const char *name)
{
    push_raw_global(L, name);
    const bool is = lua_isfunction(L, -1);
    lua_pop(L, 1);
    return is;
}

/// Sets the global `name` to the plain data in `bytes`, which must be a table or nil.
bool set_plain_global(lua_State *L, const char *name, std::span<const std::byte> bytes,
                      std::string &error)
{
    detail::ByteReader in(bytes);
    if (!read_plain(L, in, error))
        return false;
    if (lua_isnil(L, -1)) {
        lua_pop(L, 1);
        lua_newtable(L);
    } else if (!lua_istable(L, -1)) {
        error = std::string(name) + " is a " + luaL_typename(L, -1) + ", not a table";
        lua_pop(L, 1);
        return false;
    }
    lua_setglobal(L, name);
    return true;
}

/// The seed of math.random after a read (design 0046, D7): the world's seed and the
/// save's tick, mixed, so that a save read twice draws the same numbers.
std::uint64_t seed_after_read(std::uint64_t seed, std::uint64_t tick) noexcept
{
    std::uint64_t x = seed ^ (tick * 0x9e3779b97f4a7c15ULL);
    x ^= x >> 31U;
    x *= 0xbf58476d1ce4e5b9ULL;
    x ^= x >> 29U;
    return x;
}

} // namespace

struct Scripts::State
{
    sol::state lua;
};

Scripts::Scripts(World &world, Camera &camera, Sound &sound, Input &input,
                 std::filesystem::path folder)
    : m_world(world),
      m_camera(camera),
      m_sound(sound),
      m_input(input),
      m_folder(std::move(folder)),
      m_ui(std::make_unique<UiFrame>())
{
}

// The state goes first: whatever closing it runs may still reach the members after it.
Scripts::~Scripts()
{
    m_state.reset();
}

bool Scripts::enabled() const noexcept
{
    return !m_folder.empty();
}

const std::filesystem::path &Scripts::folder() const noexcept
{
    return m_folder;
}

const Scripts::Status &Scripts::status() const noexcept
{
    return m_status;
}

Scripts::Fresh Scripts::fresh() const
{
    return Fresh{ .keep = { },
                  .settings = { },
                  .has_keep = false,
                  .has_settings = false,
                  .seed = m_world.seed() };
}

std::unique_ptr<Scripts::State> Scripts::make_state(const State *old, const Fresh &fresh,
                                                    std::string &error)
{
    auto state = std::make_unique<State>();
    sol::state &lua = state->lua;
    // D4: no io, os, ffi, jit, debug or package. bit32 is LuaJIT's `bit`.
    lua.open_libraries(sol::lib::base, sol::lib::math, sol::lib::string, sol::lib::table,
                       sol::lib::bit32, sol::lib::coroutine);
    lua_State *L = lua.lua_state();
    bind_world(sol::state_view(L), m_world, m_saves);
    bind_ui(sol::state_view(L), *m_ui);
    bind_camera(sol::state_view(L), m_camera);
    // Definitions are read again from their files when next named (design 0044, D6).
    m_sound.forget_definitions();
    bind_sound(sol::state_view(L), m_sound, m_folder);
    bind_input(sol::state_view(L), m_input);
    bind_light(sol::state_view(L), m_world);
    bind_saves(sol::state_view(L), *this);
    // What the old state kept, before main.lua runs (design 0010, D3), or a save's
    // (design 0046, D2).
    lua_State *from = old != nullptr ? old->lua.lua_state() : nullptr;
    if (fresh.has_keep) {
        if (!set_plain_global(L, "keep", fresh.keep, error)) {
            error = "reading the save's keep: " + error;
            return nullptr;
        }
    } else if (!copy_keep(from, L, error)) {
        error = "copying keep: " + error;
        return nullptr;
    }
    // The settings, from the last state, or settings.lua at the start (design 0046, D8).
    if (from == nullptr && fresh.has_settings) {
        if (!set_plain_global(L, "settings", fresh.settings, error)) {
            error = "reading settings.lua: " + error;
            return nullptr;
        }
    } else if (!copy_plain_global(from, L, "settings", error)) {
        error = "copying settings: " + error;
        return nullptr;
    }
    // The game's settings for its scripts (design 0066, D1), afresh at each load.
    lua_createtable(L, 0, static_cast<int>(m_args.size()));
    for (const auto &[name, value] : m_args) {
        lua_pushstring(L, value.c_str()); // from a command line: no NUL inside
        lua_setfield(L, -2, name.c_str());
    }
    lua_setglobal(L, "args");

    lua_pushstring(L, m_folder.c_str());
    lua_newtable(L);
    lua_pushcclosure(L, lua_require, 2);
    lua_setglobal(L, "require");
    push_raw_global(L, "world");
    push_effect_loader(L, m_folder, lua_load_effects);
    lua_setfield(L, -2, "load_effects");
    push_effect_loader(L, m_folder, lua_load_effects, "figures");
    lua_setfield(L, -2, "load_figures");
    lua_pop(L, 1);

    install_maths(L); // the same on every platform (design 0070, D3)

    if (luaL_loadbufferx(L, prelude.data(), prelude.size(), "=prelude", "t") != 0) {
        error = lua_tostring(L, -1);
        return nullptr;
    }
    // LuaJIT seeds from a double: the seed's low 53 bits, which it holds exactly.
    lua_pushnumber(L, static_cast<double>(fresh.seed & ((std::uint64_t{ 1 } << 53) - 1)));
    lua_pushcfunction(L, lua_log);
    if (!protected_call(L, 2, 0, error))
        return nullptr;

    push_raw_global(L, "require");
    lua_pushstring(L, "main");
    if (!protected_call(L, 1, 0, error))
        return nullptr;
    return state;
}

void Scripts::report(const std::string &where, const std::string &error)
{
    ++m_status.errors;
    m_status.last_error = where + ": " + error;
    // An error repeated every tick is counted, but printed once (D7).
    if (m_status.last_error == m_last_reported)
        return;
    m_last_reported = m_status.last_error;
    (void)std::fprintf(stderr, "lua: %s\n", m_status.last_error.c_str());
#if MOTE_WITH_SONDE
    Sonde::log(Sonde::LogLevel::Error, "lua", m_status.last_error);
#endif
}

bool Scripts::start()
{
    if (!enabled())
        return false;
    std::string error;
    Fresh first = fresh();
    std::vector<std::byte> settings;
    read_settings(settings);
    first.settings = settings;
    first.has_settings = !settings.empty();
    m_state = make_state(nullptr, first, error);
    if (!m_state) {
        report("loading main.lua", error);
        m_status.loaded = false;
        return false;
    }
    m_status.loaded = true;
    if (!call_hook(m_state->lua.lua_state(), "on_start", no_arguments, error)) {
        report("on_start", error);
        return false;
    }
    return true;
}

bool Scripts::reload(std::string *error_out)
{
    std::string error;
    std::string where = "reloading the scripts";
    std::unique_ptr<State> state = enabled() ? make_state(m_state.get(), fresh(), error) : nullptr;
    if (!enabled())
        error = "the game has no scripts' folder";
    if (state) {
        lua_State *L = state->lua.lua_state();
        const char *hook = has_global_function(L, "on_reload") ? "on_reload" : "on_start";
        if (call_hook(L, hook, no_arguments, error)) {
            m_state = std::move(state);
            m_status.loaded = true;
            ++m_status.reloads;
            m_last_reported.clear();
            return true;
        }
        where = hook;
    }
    // The old state keeps running (D6).
    report(where, error);
    if (error_out != nullptr)
        *error_out = where + ": " + error;
    return false;
}

void Scripts::on_tick()
{
    if (!m_state)
        return;
    std::string error;
    if (!call_hook(m_state->lua.lua_state(), "on_tick", no_arguments, error))
        report("on_tick", error);
}

void Scripts::on_event(const Event &event)
{
    if (!m_state)
        return;
    const auto push = [&event](lua_State *L) {
        lua_createtable(L, 0, 5);
        lua_pushstring(L, event_type(event.type));
        lua_setfield(L, -2, "type");
        lua_pushnumber(L, static_cast<double>(event.x));
        lua_setfield(L, -2, "x");
        lua_pushnumber(L, static_cast<double>(event.y));
        lua_setfield(L, -2, "y");
        lua_pushinteger(L, event.button);
        lua_setfield(L, -2, "button");
        lua_pushstring(L, event.key.c_str());
        lua_setfield(L, -2, "key");
        return 1;
    };
    std::string error;
    if (!call_hook(m_state->lua.lua_state(), "on_event", push, error))
        report("on_event", error);
}

void Scripts::on_hit(const Hit &hit)
{
    if (!m_state)
        return;
    const auto push = [&hit](lua_State *L) {
        lua_createtable(L, 0, 5);
        lua_pushnumber(L, static_cast<double>(static_cast<std::uint32_t>(hit.body)));
        lua_setfield(L, -2, "body");
        lua_pushnumber(L, static_cast<double>(static_cast<std::uint32_t>(hit.other)));
        lua_setfield(L, -2, "other");
        lua_pushnumber(L, static_cast<double>(hit.x));
        lua_setfield(L, -2, "x");
        lua_pushnumber(L, static_cast<double>(hit.y));
        lua_setfield(L, -2, "y");
        lua_pushnumber(L, static_cast<double>(hit.speed));
        lua_setfield(L, -2, "speed");
        return 1;
    };
    std::string error;
    if (!call_hook(m_state->lua.lua_state(), "on_hit", push, error))
        report("on_hit", error);
}

void Scripts::on_trigger(const TriggerEvent &event)
{
    if (!m_state)
        return;
    const auto push = [&event](lua_State *L) {
        static constexpr std::array<const char *, 4> types = { "enter", "leave", "filled",
                                                               "emptied" };
        lua_createtable(L, 0, 3);
        lua_pushnumber(L, static_cast<double>(static_cast<std::uint32_t>(event.trigger)));
        lua_setfield(L, -2, "trigger");
        lua_pushstring(L, types[static_cast<std::size_t>(event.type)]);
        lua_setfield(L, -2, "type");
        if (event.type == TriggerEvent::Type::enter || event.type == TriggerEvent::Type::leave) {
            lua_pushnumber(L, static_cast<double>(static_cast<std::uint32_t>(event.body)));
            lua_setfield(L, -2, "body");
        } else {
            lua_pushnumber(L, static_cast<double>(event.count));
            lua_setfield(L, -2, "count");
        }
        return 1;
    };
    std::string error;
    if (!call_hook(m_state->lua.lua_state(), "on_trigger", push, error))
        report("on_trigger", error);
}

void Scripts::on_effect(const EffectEvent &event)
{
    if (!m_state)
        return;
    const World *world = &m_world;
    const auto push = [&event, world](lua_State *L) {
        static constexpr std::array<const char *, 3> types = { "hit", "signal", "end" };
        lua_createtable(L, 0, 8);
        lua_pushstring(L, types[static_cast<std::size_t>(event.type)]);
        lua_setfield(L, -2, "type");
        lua_pushnumber(L, static_cast<double>(static_cast<std::uint32_t>(event.effect)));
        lua_setfield(L, -2, "effect");
        lua_pushstring(L, event.name.c_str());
        lua_setfield(L, -2, "name");
        lua_pushnumber(L, static_cast<double>(event.x));
        lua_setfield(L, -2, "x");
        lua_pushnumber(L, static_cast<double>(event.y));
        lua_setfield(L, -2, "y");
        // Who played it, or 0 (design 0062, D1).
        lua_pushnumber(L, static_cast<double>(static_cast<std::uint32_t>(event.by)));
        lua_setfield(L, -2, "by");
        if (event.type == EffectEvent::Type::signal) {
            lua_pushstring(L, event.signal.c_str());
            lua_setfield(L, -2, "signal");
        } else if (event.type == EffectEvent::Type::hit) {
            lua_pushnumber(L, static_cast<double>(static_cast<std::uint32_t>(event.body)));
            lua_setfield(L, -2, "body");
            lua_pushstring(L, world->materials()[event.material].name.c_str());
            lua_setfield(L, -2, "material");
        }
        return 1;
    };
    std::string error;
    if (!call_hook(m_state->lua.lua_state(), "on_effect", push, error))
        report("on_effect", error);
}

void Scripts::on_animation(const AnimationEvent &event)
{
    if (!m_state)
        return;
    const auto push = [&event](lua_State *L) {
        lua_createtable(L, 0, 4);
        lua_pushstring(L, event.type == AnimationEvent::Type::end ? "end" : "event");
        lua_setfield(L, -2, "type");
        lua_pushnumber(L, static_cast<double>(static_cast<std::uint32_t>(event.body)));
        lua_setfield(L, -2, "body");
        lua_pushstring(L, event.animation.c_str());
        lua_setfield(L, -2, "animation");
        if (event.type == AnimationEvent::Type::event) {
            lua_pushstring(L, event.event.c_str());
            lua_setfield(L, -2, "event");
        }
        return 1;
    };
    std::string error;
    if (!call_hook(m_state->lua.lua_state(), "on_animation", push, error))
        report("on_animation", error);
}

namespace {

const char *why_name(BodyGone::Why why)
{
    switch (why) {
    case BodyGone::Why::lost:
        return "lost";
    case BodyGone::Why::left:
        return "left";
    case BodyGone::Why::removed:
        return "removed";
    case BodyGone::Why::shattered:
        return "shattered";
    }
    return "lost";
}

} // namespace

void Scripts::on_body_gone(const BodyGone &gone)
{
    if (!m_state)
        return;
    const auto push = [&gone](lua_State *L) {
        lua_createtable(L, 0, 4);
        lua_pushnumber(L, static_cast<double>(static_cast<std::uint32_t>(gone.body)));
        lua_setfield(L, -2, "body");
        lua_pushstring(L, why_name(gone.why));
        lua_setfield(L, -2, "why");
        lua_pushnumber(L, static_cast<double>(gone.x));
        lua_setfield(L, -2, "x");
        lua_pushnumber(L, static_cast<double>(gone.y));
        lua_setfield(L, -2, "y");
        return 1;
    };
    std::string error;
    if (!call_hook(m_state->lua.lua_state(), "on_body_gone", push, error))
        report("on_body_gone", error);
}

void Scripts::on_ui()
{
    if (!m_state)
        return;
    m_ui->active = true;
    std::string error;
    const bool ok = call_hook(m_state->lua.lua_state(), "on_ui", no_arguments, error);
    if (m_ui->window_open)
        ImGui::End();
    *m_ui = UiFrame{ };
    if (!ok)
        report("on_ui", error);
}

Scripts::EffectFile Scripts::effect_file(std::string_view name) const
{
    std::string text;
    if (!read_file(m_folder / "effects" / (std::string(name) + ".lua"), text))
        return EffectFile::none;
    return text.starts_with(effect_source_mark) ? EffectFile::ours : EffectFile::theirs;
}

std::filesystem::path Scripts::save_effect(std::string_view name) const
{
    if (!effect_file_name(name)) {
        throw std::invalid_argument("\"" + std::string(name)
                                    + "\" isn't an effect's name: letters, digits and _");
    }
    const std::string text = effect_source(m_world, name);
    if (m_folder.empty())
        throw std::runtime_error("there is no scripts' folder to save effects in");
    const std::filesystem::path folder = m_folder / "effects";
    std::error_code error;
    std::filesystem::create_directories(folder, error);
    if (error)
        throw std::runtime_error("can't make " + folder.string() + ": " + error.message());
    const std::filesystem::path path = folder / (std::string(name) + ".lua");
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << text;
    out.close();
    if (!out)
        throw std::runtime_error("can't write " + path.string());
    return path;
}

bool Scripts::load_effect(std::string_view name, std::string &error)
{
    if (!m_state) {
        error = "no scripts are loaded";
        return false;
    }
    lua_State *L = m_state->lua.lua_state();
    push_effect_loader(L, m_folder, lua_load_effect);
    lua_pushstring(L, std::string(name).c_str());
    return protected_call(L, 1, 0, error);
}

Scripts::Result Scripts::run(std::string_view code)
{
    if (!m_state)
        return { false, "no scripts are loaded" };
    lua_State *L = m_state->lua.lua_state();
    const int top = lua_gettop(L);
    // An expression first, so "world.tick()" returns its value; then statements.
    const std::string expression = "return " + std::string(code);
    if (luaL_loadbufferx(L, expression.data(), expression.size(), "=sonde", "t") != 0) {
        lua_pop(L, 1);
        if (luaL_loadbufferx(L, code.data(), code.size(), "=sonde", "t") != 0) {
            Result result{ false, lua_tostring(L, -1) };
            lua_settop(L, top);
            return result;
        }
    }
    std::string error;
    if (!protected_call(L, 0, LUA_MULTRET, error)) {
        lua_settop(L, top);
        return { false, error };
    }
    Result result{ true, { } };
    for (int i = top + 1; i <= lua_gettop(L); ++i) {
        push_raw_global(L, "tostring");
        lua_pushvalue(L, i);
        std::string text;
        if (protected_call(L, 1, 1, text)) {
            const char *s = lua_tostring(L, -1);
            text = s != nullptr ? s : "?";
            lua_pop(L, 1);
        }
        if (i > top + 1)
            result.text += ", ";
        result.text += text;
    }
    lua_settop(L, top);
    return result;
}

} // namespace mote

namespace mote {

// ---- Saves on disk (design 0046) ----

void Scripts::set_saves_folder(std::filesystem::path folder)
{
    m_saves_folder = std::move(folder);
}

void Scripts::set_args(std::map<std::string, std::string> args)
{
    m_args = std::move(args);
}

std::filesystem::path Scripts::saves_file(std::string_view name, std::string_view extension) const
{
    if (m_saves_folder.empty())
        throw std::invalid_argument("the game has no folder for saves");
    if (!saves_path(name)) {
        throw std::invalid_argument("\"" + std::string(name)
                                    + "\" can't name a save: letters, digits, spaces, - and _, "
                                      "in up to four parts joined by /");
    }
    return m_saves_folder / (std::string(name) + std::string(extension));
}

std::filesystem::path Scripts::save_path(std::string_view name) const
{
    return saves_file(name, ".save");
}

namespace {

/// The kind of a file in the saves folder by its name, and the name it is listed by: a
/// world file's with its number (design 0048, D3 and D4).
std::optional<std::pair<Scripts::Kind, std::string>> listed(const std::filesystem::path &file,
                                                            bool folder)
{
    const std::string name = file.filename().string();
    if (folder) {
        if (save_name(name))
            return std::pair{ Scripts::Kind::folder, name };
        return std::nullopt;
    }
    const std::string stem = file.stem().string();
    const std::string extension = file.extension().string();
    if (extension == ".save" && save_name(stem))
        return std::pair{ Scripts::Kind::save, stem };
    if (extension == ".data" && save_name(stem))
        return std::pair{ Scripts::Kind::data, stem };
    if (extension == ".world") {
        const std::optional<WorldFileName> w = world_file_name(stem);
        if (w && save_name(w->base))
            return std::pair{ Scripts::Kind::world, stem };
    }
    return std::nullopt;
}

} // namespace

std::vector<Scripts::Listing> Scripts::list(std::string_view folder) const
{
    std::vector<Listing> out;
    if (m_saves_folder.empty())
        return out;
    std::filesystem::path where = m_saves_folder;
    std::string prefix;
    if (!folder.empty()) {
        if (!saves_path(folder))
            return out;
        where /= std::string(folder);
        prefix = std::string(folder) + "/";
    }
    std::error_code error;
    if (!std::filesystem::is_directory(where, error))
        return out;
    for (const auto &entry : std::filesystem::directory_iterator(where, error)) {
        const std::filesystem::path &file = entry.path();
        std::error_code type_error;
        const bool is_folder = entry.is_directory(type_error);
        const auto kind = listed(file, is_folder);
        if (!kind)
            continue;
        struct stat about{ };
        if (::stat(file.c_str(), &about) != 0)
            continue;
        Listing row{ .name = prefix + kind->second,
                     .kind = kind->first,
                     .time = static_cast<std::int64_t>(about.st_mtime),
                     .bytes = is_folder ? 0 : static_cast<std::uintmax_t>(about.st_size),
                     .info = { } };
        if (!is_folder) {
            try {
                row.info = read_save_info(file);
            } catch (const std::runtime_error &) {
                continue; // not one this Mote can read: not listed
            }
        }
        out.push_back(std::move(row));
    }
    std::ranges::sort(out, [](const Listing &a, const Listing &b) {
        return a.time != b.time ? a.time > b.time : a.name < b.name;
    });
    return out;
}

std::vector<Scripts::Listing> Scripts::list_saves() const
{
    std::vector<Listing> out = list({ });
    std::erase_if(out, [](const Listing &l) { return l.kind != Kind::save; });
    return out;
}

void Scripts::write_save(const std::filesystem::path &file, std::span<const std::byte> info,
                         lua_State *L)
{
    if (L == nullptr && m_state)
        L = m_state->lua.lua_state();
    SaveData save;
    save.info.assign(info.begin(), info.end());
    if (save.info.empty())
        save.info.push_back(std::byte{ 0 }); // nil
    detail::ByteWriter keep;
    if (L != nullptr) {
        std::string error;
        push_raw_global(L, "keep");
        const bool ok = write_plain(L, -1, "keep", keep, error);
        lua_pop(L, 1);
        if (!ok)
            throw std::runtime_error(error);
    } else {
        keep.put(std::uint8_t{ 0 }); // no scripts: no keep
    }
    save.keep = std::move(keep.bytes());
    save.seed = m_world.seed();
    save.tick = m_world.tick();
    save.next_body = WorldAccess::next_body(m_world);
    save.world = m_world.save();
    save.worlds = m_saves;
    std::vector<const World::Saved *> all{ &save.world };
    for (const auto &[name, saved] : save.worlds)
        all.push_back(&saved);
    save.effects = WorldAccess::effects_needed(m_world, all); // design 0075, D1
    const std::vector<std::byte> bytes = encode_save(save, m_world.materials());
    if (!file.parent_path().empty())
        std::filesystem::create_directories(file.parent_path());
    write_atomically(file, bytes);
}

namespace {

void write_file(const std::filesystem::path &file, std::span<const std::byte> bytes)
{
    if (!file.parent_path().empty())
        std::filesystem::create_directories(file.parent_path());
    write_atomically(file, bytes);
}

/// Defines each of a read file's effects the game hasn't (design 0075, D2): the game's own
/// definition of a name stays. Throws std::runtime_error for one that isn't a definition
/// this game could make.
void define_missing(World &world, const std::map<std::string, EffectDef> &effects)
{
    for (const auto &[name, def] : effects) {
        if (world.effect_def(name) != nullptr)
            continue;
        try {
            world.define_effect(name, def);
        } catch (const std::invalid_argument &e) {
            throw std::runtime_error(std::string("the effect \"") + name
                                     + "\" in it can't be defined: " + e.what());
        }
    }
}

} // namespace

void Scripts::write_world_file(const std::filesystem::path &file, std::span<const std::byte> info)
{
    const World::Saved world = m_world.save();
    const std::array<const World::Saved *, 1> all{ &world };
    write_file(file,
               encode_world(info, m_world.seed(), m_world.tick(), WorldAccess::next_body(m_world),
                            world, m_world.materials(),
                            WorldAccess::effects_needed(m_world, all))); // design 0075
}

std::string Scripts::write_world(std::string_view name, std::span<const std::byte> info)
{
    const std::filesystem::path base = saves_file(name, "");
    // One more than any world file of this name in its folder (design 0048, D4).
    std::uint32_t last = 0;
    std::error_code error;
    const std::filesystem::path folder = base.parent_path();
    const std::string stem = base.filename().string();
    if (std::filesystem::is_directory(folder, error)) {
        for (const auto &entry : std::filesystem::directory_iterator(folder, error)) {
            const std::filesystem::path &file = entry.path();
            if (file.extension() != ".world")
                continue;
            const std::optional<WorldFileName> w = world_file_name(file.stem().string());
            if (w && w->base == stem)
                last = std::max(last, w->number);
        }
    }
    const std::string file_name = std::string(name) + "." + std::to_string(last + 1);
    write_world_file(world_path(file_name), info);
    return file_name;
}

std::filesystem::path Scripts::world_path(std::string_view file_name) const
{
    if (!world_file_name(file_name)) {
        throw std::invalid_argument("\"" + std::string(file_name)
                                    + "\" isn't a world file's name: the name write_world gave");
    }
    if (m_saves_folder.empty())
        throw std::invalid_argument("the game has no folder for saves");
    return m_saves_folder / (std::string(file_name) + ".world");
}

void Scripts::read_world_file(const std::filesystem::path &file)
{
    // Read whole before the world is touched: a world that can't be read leaves it as it
    // was.
    const SaveData read = decode_save(read_whole(file), m_world);
    if (!read.keep.empty() || !read.worlds.empty())
        throw std::runtime_error("a save, not a world's file");
    define_missing(m_world, read.effects);
    m_world.load(read.world); // its size too; the seed goes on (design 0048, D1)
    // The tick and the next body's id go on too, and come back to where they were when a
    // file from before a restart is read: forward to the file's, never back (design 0068).
    WorldAccess::set_clock(m_world, m_world.seed(), std::max(m_world.tick(), read.tick));
    WorldAccess::advance_next_body(m_world, read.next_body);
}

void Scripts::write_data(std::string_view name, std::span<const std::byte> info,
                         std::span<const std::byte> data) const
{
    write_file(saves_file(name, ".data"), encode_data(info, data));
}

std::vector<std::byte> Scripts::read_data(std::string_view name) const
{
    return decode_data(read_whole(saves_file(name, ".data")));
}

bool Scripts::remove(std::string_view name) const
{
    bool removed = false;
    if (world_file_name(name)) {
        removed = std::filesystem::remove(world_path(name));
    } else {
        removed = std::filesystem::remove(saves_file(name, ".save"));
        removed = std::filesystem::remove(saves_file(name, ".data")) || removed;
        if (!removed) {
            const std::filesystem::path folder = saves_file(name, "");
            std::error_code error;
            if (std::filesystem::is_directory(folder, error))
                removed = std::filesystem::remove_all(folder) > 0;
        }
    }
    return removed;
}

std::size_t Scripts::tidy(std::string_view folder, const std::vector<std::string> &keep)
{
    std::filesystem::path where = m_saves_folder;
    std::string prefix;
    if (m_saves_folder.empty())
        throw std::invalid_argument("the game has no folder for saves");
    if (!folder.empty()) {
        if (!saves_path(folder))
            throw std::invalid_argument("\"" + std::string(folder) + "\" can't name a folder");
        where /= std::string(folder);
        prefix = std::string(folder) + "/";
    }
    std::vector<std::filesystem::path> gone;
    std::error_code error;
    if (!std::filesystem::is_directory(where, error))
        return 0;
    for (const auto &entry : std::filesystem::directory_iterator(where, error)) {
        const std::filesystem::path &file = entry.path();
        const std::string name = file.filename().string();
        // What a crash left: a world's file no index names, and a write never finished.
        if (name.ends_with(".world.tmp") || name.ends_with(".data.tmp")
            || name.ends_with(".save.tmp")) {
            gone.push_back(file);
            continue;
        }
        if (file.extension() != ".world" || !world_file_name(file.stem().string()))
            continue;
        if (std::ranges::find(keep, prefix + file.stem().string()) == keep.end())
            gone.push_back(file);
    }
    std::size_t removed = 0;
    for (const std::filesystem::path &file : gone) {
        if (std::filesystem::remove(file, error))
            ++removed;
    }
    return removed;
}

bool Scripts::read_save(const std::filesystem::path &file, const std::string &name,
                        std::string *error_out)
{
    std::string error;
    const std::string where = "reading the save " + file.filename().string();
    const auto fail = [&] {
        report(where, error);
        if (error_out != nullptr)
            *error_out = where + ": " + error;
        return false;
    };
    SaveData save;
    try {
        save = decode_save(read_whole(file), m_world);
        define_missing(m_world, save.effects);
    } catch (const std::runtime_error &e) {
        error = e.what();
        return fail();
    }
    if (!m_state) { // no scripts: the world alone
        m_world.load(save.world);
        WorldAccess::set_clock(m_world, save.seed, save.tick);
        WorldAccess::advance_next_body(m_world, save.next_body); // design 0068, D2
        m_saves = std::move(save.worlds);
        ++m_status.reads;
        return true;
    }
    // What there is now, put back if the scripts fail with the save's.
    const World::Saved old_world = m_world.save();
    const std::uint64_t old_seed = m_world.seed();
    const std::uint64_t old_tick = m_world.tick();
    SavedWorlds old_saves = m_saves;
    m_world.load(save.world);
    WorldAccess::set_clock(m_world, save.seed, save.tick);
    WorldAccess::advance_next_body(m_world, save.next_body); // design 0068, D2
    m_saves = std::move(save.worlds);

    Fresh from_save = fresh();
    from_save.keep = save.keep;
    from_save.has_keep = true;
    from_save.seed = seed_after_read(save.seed, save.tick);
    std::unique_ptr<State> state = make_state(m_state.get(), from_save, error);
    std::string hook = "loading main.lua";
    if (state) {
        lua_State *L = state->lua.lua_state();
        // on_load, or on_reload without it; never on_start, which would build the game
        // again over the save's.
        hook = has_global_function(L, "on_load") ? "on_load" : "on_reload";
        const auto push_name = [&name](lua_State *to) {
            lua_pushstring(to, name.c_str()); // a save's name has no NUL in it
            return 1;
        };
        const bool ok = hook == "on_load" ? call_hook(L, "on_load", push_name, error)
                                          : call_hook(L, "on_reload", no_arguments, error);
        if (ok) {
            m_state = std::move(state);
            m_status.loaded = true;
            ++m_status.reads; // design 0074, D4
            m_last_reported.clear();
            return true;
        }
    }
    m_world.load(old_world);
    WorldAccess::set_clock(m_world, old_seed, old_tick);
    m_saves = std::move(old_saves);
    error = hook + ": " + error;
    return fail();
}

void Scripts::ask_read(std::string_view name)
{
    const std::filesystem::path file = save_path(name);
    std::error_code ignored;
    if (!std::filesystem::is_regular_file(file, ignored))
        throw std::runtime_error("no save \"" + std::string(name) + "\"");
    m_asked = std::string(name);
}

void Scripts::carry_out_read()
{
    if (!m_asked)
        return;
    const std::string name = std::move(*m_asked);
    m_asked.reset();
    read_save(save_path(name), name);
}

void Scripts::quit()
{
    if (m_state) {
        std::string error;
        if (!call_hook(m_state->lua.lua_state(), "on_quit", no_arguments, error))
            report("on_quit", error);
    }
    if (m_state && !m_saves_folder.empty()) {
        try {
            write_settings();
        } catch (const std::runtime_error &e) {
            report("writing settings.lua", e.what());
        }
    }
}

void Scripts::write_settings()
{
    if (!m_state)
        throw std::runtime_error("the scripts aren't running");
    if (m_saves_folder.empty())
        throw std::runtime_error("the game has no folder for saves");
    lua_State *L = m_state->lua.lua_state();
    std::string text;
    std::string error;
    push_raw_global(L, "settings");
    const bool ok = plain_text(L, -1, "settings", false, text, error);
    lua_pop(L, 1);
    if (!ok)
        throw std::runtime_error(error);
    text = "-- The game's settings (design 0046, D8): plain data, read when the game starts.\n"
           "return "
            + text + "\n";
    std::filesystem::create_directories(m_saves_folder);
    write_atomically(m_saves_folder / "settings.lua",
                     std::as_bytes(std::span(text.data(), text.size())));
}

void Scripts::read_settings(std::vector<std::byte> &out)
{
    out.clear();
    if (m_saves_folder.empty())
        return;
    const std::filesystem::path file = m_saves_folder / "settings.lua";
    std::error_code ignored;
    if (!std::filesystem::is_regular_file(file, ignored))
        return;
    std::string error;
    try {
        const std::vector<std::byte> bytes = read_whole(file);
        const std::string_view text(reinterpret_cast<const char *>(bytes.data()), bytes.size());
        detail::ByteWriter plain;
        if (plain_from_text(text, "settings.lua", plain, error)) {
            out = std::move(plain.bytes());
            return;
        }
    } catch (const std::runtime_error &e) {
        error = e.what();
    }
    report("reading settings.lua", error + "; the game starts with no settings");
}

} // namespace mote
