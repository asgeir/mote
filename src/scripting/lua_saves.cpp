// The global `saves` (design 0046, D2): saves on disk, and the settings (D8).

#include "scripting/lua_saves.h"

#include "base/bytes.h"
#include "scripting/plain.h"
#include "scripting/scripts.h"

#include <sol/sol.hpp>

#include <exception>
#include <stdexcept>
#include <string>
#include <tuple>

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

} // namespace

void bind_saves(sol::state_view lua, Scripts &scripts)
{
    sol::table t = lua.create_named_table("saves");
    t.set_function("write",
                   [&scripts](sol::this_state s, const sol::object &name, const sol::object &info) {
                       const std::string n = name_of(s, name, "saves.write");
                       detail::ByteWriter bytes;
                       std::string error;
                       info.push(s);
                       const bool plain = write_plain(s, -1, "info", bytes, error);
                       lua_pop(s, 1);
                       if (!plain)
                           return failed(s, "saves.write: " + error);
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
    t.set_function("list", [&scripts](sol::this_state s) {
        sol::state_view view(s);
        sol::table out = view.create_table();
        int i = 0;
        for (const Scripts::Listing &listing : scripts.list_saves()) {
            sol::table row = view.create_table();
            row["name"] = listing.name;
            row["time"] = static_cast<double>(listing.time);
            detail::ByteReader in(listing.info);
            std::string error;
            if (read_plain(s, in, error))
                row["info"] = sol::stack::pop<sol::object>(s);
            out[++i] = row;
        }
        return out;
    });
    t.set_function("remove", [&scripts](sol::this_state s, const sol::object &name) {
        const std::string n = name_of(s, name, "saves.remove");
        try {
            return std::filesystem::remove(scripts.save_path(n));
        } catch (const std::exception &) {
            return false;
        }
    });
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
