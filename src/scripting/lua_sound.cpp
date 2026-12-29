// The global `sound` (design 0044, D9), and the definitions in sounds/ and music/ (D5, D6).

#include "scripting/lua_sound.h"

#include <mote/sound.h>

#include <sol/sol.hpp>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace mote {

namespace {

/// Whether a field was given: a table's missing key is nil, or none.
bool given(const sol::object &value)
{
    return value.valid() && value.get_type() != sol::type::lua_nil
            && value.get_type() != sol::type::none;
}

[[noreturn]] void fail(sol::this_state state, const std::string &problem)
{
    luaL_error(state, "%s", problem.c_str());
    std::terminate(); // not reached
}

float number(sol::this_state state, const sol::object &value, const std::string &name,
             float fallback)
{
    if (!given(value))
        return fallback;
    if (value.get_type() != sol::type::number || !std::isfinite(value.as<double>()))
        fail(state, name + " must be a finite number");
    return static_cast<float>(value.as<double>());
}

std::string text(sol::this_state state, const sol::object &value, const std::string &name)
{
    if (value.get_type() != sol::type::string)
        fail(state, name + " must be a string");
    return value.as<std::string>();
}

/// Fails for a key of `t` that isn't one of `known`, or is one of `later`, which are
/// refused as not done yet rather than ignored (D5).
void only(sol::this_state state, const sol::table &t, const std::string &what,
          std::initializer_list<const char *> known,
          std::initializer_list<const char *> later = { })
{
    for (const auto &[key, value] : t) {
        std::string k = key.get_type() == sol::type::string ? key.as<std::string>() : "?";
        for (const char *l : later) {
            if (k == l)
                fail(state, what + ": " + k.append(" isn't done yet (design 0044, D5)"));
        }
        bool found = false;
        for (const char *n : known)
            found = found || k == n;
        if (!found)
            fail(state, what + " has no field \"" + k.append("\""));
    }
}

SoundDef sound_def(sol::this_state s, const sol::table &t, const std::string &what)
{
    only(s, t, what, { "files", "file", "bus", "gain", "pitch", "voices" });
    SoundDef def;
    const sol::object files = t["files"];
    const sol::object file = t["file"];
    if (given(file))
        def.files.push_back(text(s, file, what + ": file"));
    if (files.get_type() == sol::type::table) {
        const sol::table list = files.as<sol::table>();
        for (std::size_t i = 1; i <= list.size(); ++i)
            def.files.push_back(text(s, list[i], what + ": files[" + std::to_string(i) + "]"));
    } else if (given(files)) {
        fail(s, what + ": files must be a list of file names");
    }
    if (given(t["bus"]))
        def.bus = text(s, t["bus"], what + ": bus");
    def.gain = number(s, t["gain"], what + ": gain", 1);
    const sol::object pitch = t["pitch"];
    if (pitch.get_type() == sol::type::table) {
        const sol::table range = pitch.as<sol::table>();
        def.pitch_low = number(s, range[1], what + ": pitch[1]", 1);
        def.pitch_high = number(s, range[2], what + ": pitch[2]", def.pitch_low);
    } else {
        def.pitch_low = def.pitch_high = number(s, pitch, what + ": pitch", 1);
    }
    const float voices = number(s, t["voices"], what + ": voices", 8);
    if (std::floor(voices) != voices)
        fail(s, what + ": voices must be a whole number");
    def.voices = static_cast<int>(voices);
    return def;
}

MusicDef music_def(sol::this_state s, const sol::table &t, const std::string &what)
{
    only(s, t, what, { "file", "gain", "loop_from" },
         { "tempo", "metre", "layers", "transitions" });
    MusicDef def;
    def.file = text(s, t["file"], what + ": file");
    def.gain = number(s, t["gain"], what + ": gain", 1);
    def.loop_from = number(s, t["loop_from"], what + ": loop_from", 0);
    return def;
}

bool read_file(const std::filesystem::path &path, std::string &out)
{
    const std::ifstream in(path, std::ios::binary);
    if (!in)
        return false;
    std::ostringstream all;
    all << in.rdbuf();
    out = all.str();
    return true;
}

/// A name that can be a file's: letters, digits and _.
bool file_name(const std::string &name)
{
    return !name.empty() && std::ranges::all_of(name, [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')
                || c == '_';
    });
}

/// Runs `kind/NAME.lua`, if there is one, and gives its table; nil if there is no file.
sol::object definition_file(sol::this_state s, const std::filesystem::path &folder,
                            const char *kind, const std::string &name)
{
    const sol::state_view lua(s);
    if (!file_name(name))
        return sol::make_object(lua, sol::lua_nil);
    const std::string relative = std::string(kind) + "/" + name + ".lua";
    std::string code;
    if (!read_file(folder / relative, code))
        return sol::make_object(lua, sol::lua_nil);
    const std::string chunk = "@" + relative;
    lua_State *L = s;
    if (luaL_loadbufferx(L, code.data(), code.size(), chunk.c_str(), "t") != 0)
        lua_error(L);
    lua_call(L, 0, 1);
    sol::object result = sol::stack::pop<sol::object>(L);
    if (result.get_type() != sol::type::table)
        fail(s, relative + " must return a table");
    return result;
}

/// Defines the sound from sounds/NAME.lua, if it isn't defined and there is such a file.
void ensure_sound(sol::this_state s, Sound &sound, const std::filesystem::path &folder,
                  const std::string &name)
{
    if (sound.defined(name))
        return;
    const sol::object t = definition_file(s, folder, "sounds", name);
    if (t.get_type() != sol::type::table)
        return;
    const std::string what = "sounds/" + name + ".lua";
    try {
        sound.define(name, sound_def(s, t.as<sol::table>(), what));
    } catch (const std::exception &e) {
        fail(s, what + ": " + e.what());
    }
}

void ensure_music(sol::this_state s, Sound &sound, const std::filesystem::path &folder,
                  const std::string &name)
{
    if (sound.music_defined(name))
        return;
    const sol::object t = definition_file(s, folder, "music", name);
    if (t.get_type() != sol::type::table)
        return;
    const std::string what = "music/" + name + ".lua";
    try {
        sound.define_music(name, music_def(s, t.as<sol::table>(), what));
    } catch (const std::exception &e) {
        fail(s, what + ": " + e.what());
    }
}

Ease ease(sol::this_state s, const sol::object &value)
{
    if (!given(value))
        return Ease::linear;
    if (value.get_type() == sol::type::string) {
        if (const auto e = ease_named(value.as<std::string>()))
            return *e;
    }
    fail(s, R"(sound.bus: an ease must be "linear", "in", "out" or "in_out")");
}

/// nil and the message, as a failed call gives them to Lua.
sol::variadic_results failed(sol::this_state s, const std::string &message)
{
    const sol::state_view lua(s);
    sol::variadic_results r;
    r.push_back(sol::make_object(lua, sol::lua_nil));
    r.push_back(sol::make_object(lua, message));
    return r;
}

/// One value, given back alone.
sol::variadic_results only_result(sol::this_state s, const sol::object &value)
{
    sol::variadic_results r;
    r.push_back(value);
    (void)s;
    return r;
}

/// sound.play's options (D6, D7): a place, gain, pitch, loop and range.
PlayOptions play_options(sol::this_state s, const sol::object &options_object)
{
    PlayOptions options;
    if (!given(options_object))
        return options;
    if (options_object.get_type() != sol::type::table)
        fail(s, "sound.play: the options must be a table");
    const sol::table o = options_object.as<sol::table>();
    only(s, o, "sound.play's options", { "x", "y", "gain", "pitch", "loop", "range" });
    const sol::object x = o["x"];
    const sol::object y = o["y"];
    if (given(x) != given(y))
        fail(s, "sound.play: give both x and y, or neither");
    if (given(x))
        options.at = Vec{ number(s, x, "sound.play: x", 0), number(s, y, "sound.play: y", 0) };
    options.gain = number(s, o["gain"], "sound.play: gain", 1);
    options.pitch = number(s, o["pitch"], "sound.play: pitch", 1);
    options.range = number(s, o["range"], "sound.play: range", 400);
    const sol::object loop = o["loop"];
    if (given(loop) && loop.get_type() != sol::type::boolean)
        fail(s, "sound.play: loop must be true or false");
    options.loop = given(loop) && loop.as<bool>();
    return options;
}

void bind_playing(sol::table &t, Sound &sound, const std::filesystem::path &folder)
{
    t.set_function("play",
                   [&sound, &folder](sol::this_state s, const sol::object &name_object,
                                     const sol::object &options_object) -> sol::variadic_results {
                       const std::string name = text(s, name_object, "sound.play: the name");
                       ensure_sound(s, sound, folder, name);
                       const PlayOptions options = play_options(s, options_object);
                       try {
                           const std::uint32_t id = sound.play(name, options);
                           return only_result(
                                   s,
                                   sol::make_object(sol::state_view(s), static_cast<double>(id)));
                       } catch (const std::exception &e) {
                           return failed(s, std::string("sound.play: ") + e.what());
                       }
                   });
    t.set_function(
            "stop", [&sound](sol::this_state s, const sol::object &id, const sol::object &fade) {
                sound.stop(static_cast<std::uint32_t>(number(s, id, "sound.stop: the id", 0)),
                           number(s, fade, "sound.stop: fade", 0));
            });
    t.set_function(
            "move",
            [&sound](sol::this_state s, const sol::object &id, const sol::object &x,
                     const sol::object &y) {
                sound.move(
                        static_cast<std::uint32_t>(number(s, id, "sound.move: the id", 0)),
                        Vec{ number(s, x, "sound.move: x", 0), number(s, y, "sound.move: y", 0) });
            });
    t.set_function("load", [&sound, &folder](sol::this_state s, const sol::object &names) {
        std::vector<std::string> list;
        if (names.get_type() == sol::type::table) {
            const sol::table given_names = names.as<sol::table>();
            for (std::size_t i = 1; i <= given_names.size(); ++i)
                list.push_back(text(s, given_names[i], "sound.load: a name"));
        } else {
            list.push_back(text(s, names, "sound.load: the name"));
        }
        for (const std::string &name : list) {
            ensure_sound(s, sound, folder, name);
            try {
                sound.load(name);
            } catch (const std::exception &e) {
                fail(s, std::string("sound.load: ") + e.what());
            }
        }
    });
}

void bind_mix(sol::table &t, Sound &sound, const std::filesystem::path &folder)
{
    t.set_function("music",
                   [&sound, &folder](sol::this_state s, const sol::object &name_object,
                                     const sol::object &options_object) -> sol::variadic_results {
                       std::string name;
                       if (given(name_object))
                           name = text(s, name_object, "sound.music: the name");
                       float fade = 0;
                       if (options_object.get_type() == sol::type::table) {
                           const sol::table o = options_object.as<sol::table>();
                           only(s, o, "sound.music's options", { "fade" });
                           fade = number(s, o["fade"], "sound.music: fade", 0);
                       } else if (given(options_object)) {
                           fail(s, "sound.music: the options must be a table");
                       }
                       if (!name.empty())
                           ensure_music(s, sound, folder, name);
                       try {
                           sound.music(name, fade);
                       } catch (const std::exception &e) {
                           return failed(s, std::string("sound.music: ") + e.what());
                       }
                       return only_result(s, sol::make_object(sol::state_view(s), true));
                   });
    t.set_function(
            "bus",
            [&sound](sol::this_state s, const sol::object &name_object, const sol::object &fields,
                     const sol::object &seconds, const sol::object &how) -> sol::object {
                const std::string name = text(s, name_object, "sound.bus: the name");
                sol::state_view lua(s);
                if (!given(fields)) {
                    const std::optional<BusFields> now = sound.bus(name);
                    if (!now)
                        return sol::make_object(lua, sol::lua_nil);
                    return sol::make_object(
                            lua,
                            lua.create_table_with("gain", now->gain, "low_pass", now->low_pass));
                }
                if (fields.get_type() != sol::type::table)
                    fail(s, "sound.bus: the fields must be a table");
                const sol::table f = fields.as<sol::table>();
                only(s, f, "sound.bus's fields", { "gain", "low_pass" });
                BusChange change;
                if (given(f["gain"]))
                    change.gain = number(s, f["gain"], "sound.bus: gain", 1);
                if (given(f["low_pass"]))
                    change.low_pass = number(s, f["low_pass"], "sound.bus: low_pass", 20000);
                try {
                    sound.bus(name, change, number(s, seconds, "sound.bus: seconds", 0),
                              ease(s, how));
                } catch (const std::exception &e) {
                    fail(s, std::string("sound.bus: ") + e.what());
                }
                return sol::make_object(lua, true);
            });
    t.set_function("listener",
                   [&sound](sol::this_state s, const sol::object &x, const sol::object &y) {
                       if (!given(x)) {
                           sound.listener(std::nullopt);
                           return;
                       }
                       sound.listener(Vec{ number(s, x, "sound.listener: x", 0),
                                           number(s, y, "sound.listener: y", 0) });
                   });
}

} // namespace

/// `folder` must outlive the state: the functions keep a reference to it.
void bind_sound(sol::state_view lua, Sound &sound, const std::filesystem::path &folder)
{
    sol::table t = lua.create_named_table("sound");
    bind_playing(t, sound, folder);
    bind_mix(t, sound, folder);
}

} // namespace mote
