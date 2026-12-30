// The global `saves` (design 0046, D2): saves on disk, and the settings (D8); worlds and
// plain data in files of their own, in folders (design 0048).

#include "scripting/lua_saves.h"

#include "base/bytes.h"
#include "scripting/plain.h"
#include "scripting/scripts.h"

#include <sol/sol.hpp>

#include <exception>
#include <optional>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

namespace mote {

namespace {

/// nil and a message, as Lua's own functions fail.
std::tuple<sol::object, sol::object> failed(sol::this_state s, const std::string &message)
{
    return { sol::make_object(s, sol::lua_nil), sol::make_object(s, message) };
}

std::tuple<sol::object, sol::object> done(sol::this_state s)
{
    return { sol::make_object(s, true), sol::make_object(s, sol::lua_nil) };
}

std::string name_of(sol::this_state s, const sol::object &name, const char *call)
{
    if (name.get_type() != sol::type::string) {
        luaL_error(s, "%s: the save's name must be a string", call);
        std::terminate(); // not reached
    }
    return name.as<std::string>();
}

/// `value` as write_plain's bytes, or nil and a message for the caller to return.
std::optional<std::tuple<sol::object, sol::object>> plain_of(sol::this_state s,
                                                             const sol::object &value,
                                                             const char *what, const char *call,
                                                             detail::ByteWriter &bytes)
{
    std::string error;
    value.push(s);
    const bool plain = write_plain(s, -1, what, bytes, error);
    lua_pop(s, 1);
    if (!plain)
        return failed(s, std::string(call) + ": " + error);
    return std::nullopt;
}

const char *kind_name(Scripts::Kind kind)
{
    switch (kind) {
    case Scripts::Kind::save:
        return "save";
    case Scripts::Kind::world:
        return "world";
    case Scripts::Kind::data:
        return "data";
    case Scripts::Kind::folder:
        return "folder";
    }
    return "save";
}

/// The calls for places (design 0048): a world's file, plain data, and tidying.
void bind_places(sol::table &t, Scripts &scripts)
{
    // Design 0048, D2: one world, in a file of its own, a new one at each write (D4).
    t.set_function("write_world",
                   [&scripts](sol::this_state s, const sol::object &name, const sol::object &info) {
                       const std::string n = name_of(s, name, "saves.write_world");
                       detail::ByteWriter bytes;
                       if (auto f = plain_of(s, info, "info", "saves.write_world", bytes))
                           return *f;
                       try {
                           const std::string file = scripts.write_world(n, bytes.bytes());
                           return std::tuple{ sol::make_object(s, file),
                                              sol::make_object(s, sol::lua_nil) };
                       } catch (const std::exception &e) {
                           return failed(s, std::string("saves.write_world: ") + e.what());
                       }
                   });
    t.set_function("read_world", [&scripts](sol::this_state s, const sol::object &name) {
        const std::string n = name_of(s, name, "saves.read_world");
        try {
            scripts.read_world_file(scripts.world_path(n));
        } catch (const std::exception &e) {
            return failed(s, std::string("saves.read_world: ") + e.what());
        }
        return done(s);
    });
    // Design 0048, D5: plain data, such as a world's index.
    t.set_function("write_data",
                   [&scripts](sol::this_state s, const sol::object &name, const sol::object &data) {
                       const std::string n = name_of(s, name, "saves.write_data");
                       detail::ByteWriter bytes;
                       if (auto f = plain_of(s, data, "the data", "saves.write_data", bytes))
                           return *f;
                       try {
                           scripts.write_data(n, { }, bytes.bytes());
                       } catch (const std::exception &e) {
                           return failed(s, std::string("saves.write_data: ") + e.what());
                       }
                       return done(s);
                   });
    t.set_function("read_data", [&scripts](sol::this_state s, const sol::object &name) {
        const std::string n = name_of(s, name, "saves.read_data");
        std::vector<std::byte> data;
        try {
            data = scripts.read_data(n);
        } catch (const std::exception &e) {
            return failed(s, std::string("saves.read_data: ") + e.what());
        }
        detail::ByteReader in(data);
        std::string error;
        if (!read_plain(s, in, error))
            return failed(s, "saves.read_data: " + error);
        const sol::object value = sol::stack::pop<sol::object>(s);
        return std::tuple{ value, sol::make_object(s, sol::lua_nil) };
    });
    t.set_function(
            "tidy",
            [&scripts](sol::this_state s, const sol::object &folder, const sol::object &keep) {
                const std::string f = name_of(s, folder, "saves.tidy");
                std::vector<std::string> names;
                if (keep.get_type() != sol::type::table)
                    return failed(s, "saves.tidy: keep must be a list of names");
                for (const auto &[k, v] : keep.as<sol::table>()) {
                    if (v.get_type() != sol::type::string)
                        return failed(s, "saves.tidy: keep must be a list of names");
                    names.push_back(v.as<std::string>());
                }
                try {
                    const std::size_t n = scripts.tidy(f, names);
                    return std::tuple{ sol::make_object(s, static_cast<double>(n)),
                                       sol::make_object(s, sol::lua_nil) };
                } catch (const std::exception &e) {
                    return failed(s, std::string("saves.tidy: ") + e.what());
                }
            });
}

} // namespace

void bind_saves(sol::state_view lua, Scripts &scripts)
{
    sol::table t = lua.create_named_table("saves");
    t.set_function("write",
                   [&scripts](sol::this_state s, const sol::object &name, const sol::object &info) {
                       const std::string n = name_of(s, name, "saves.write");
                       detail::ByteWriter bytes;
                       if (auto f = plain_of(s, info, "info", "saves.write", bytes))
                           return *f;
                       try {
                           scripts.write_save(scripts.save_path(n), bytes.bytes(), s);
                       } catch (const std::exception &e) {
                           return failed(s, std::string("saves.write: ") + e.what());
                       }
                       return done(s);
                   });
    t.set_function("read", [&scripts](sol::this_state s, const sol::object &name) {
        const std::string n = name_of(s, name, "saves.read");
        try {
            scripts.ask_read(n);
        } catch (const std::exception &e) {
            return failed(s, std::string("saves.read: ") + e.what());
        }
        return done(s);
    });
    t.set_function("list", [&scripts](sol::this_state s, const sol::object &folder) {
        std::string f;
        if (folder.valid() && folder.get_type() != sol::type::lua_nil)
            f = name_of(s, folder, "saves.list");
        sol::state_view view(s);
        sol::table out = view.create_table();
        int i = 0;
        for (const Scripts::Listing &listing : scripts.list(f)) {
            sol::table row = view.create_table();
            row["name"] = listing.name;
            row["kind"] = kind_name(listing.kind);
            row["time"] = static_cast<double>(listing.time);
            row["bytes"] = static_cast<double>(listing.bytes);
            detail::ByteReader in(listing.info);
            std::string error;
            if (!listing.info.empty() && read_plain(s, in, error))
                row["info"] = sol::stack::pop<sol::object>(s);
            out[++i] = row;
        }
        return out;
    });
    t.set_function("remove", [&scripts](sol::this_state s, const sol::object &name) {
        const std::string n = name_of(s, name, "saves.remove");
        try {
            return scripts.remove(n);
        } catch (const std::exception &) {
            return false;
        }
    });
    bind_places(t, scripts);
    t.set_function("write_settings", [&scripts](sol::this_state s) {
        try {
            scripts.write_settings();
        } catch (const std::exception &e) {
            return failed(s, std::string("saves.write_settings: ") + e.what());
        }
        return done(s);
    });
}

} // namespace mote
