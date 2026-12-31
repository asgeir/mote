// The global `input` (design 0045, D2): the game's actions, read each tick (D4).

#include "scripting/lua_input.h"

#include <mote/input.h>

#include <sol/sol.hpp>

#include <algorithm>
#include <cmath>
#include <exception>
#include <optional>
#include <string>
#include <vector>

namespace mote {

namespace {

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

std::string text(sol::this_state state, const sol::object &value, const std::string &name)
{
    if (value.get_type() != sol::type::string)
        fail(state, name + " must be a string");
    return value.as<std::string>();
}

/// A list of bindings, as text.
std::vector<std::string> texts(sol::this_state state, const sol::object &value,
                               const std::string &name)
{
    if (value.get_type() != sol::type::table)
        fail(state, name + " must be a list of bindings");
    const sol::table list = value.as<sol::table>();
    std::vector<std::string> out;
    for (std::size_t i = 1; i <= list.size(); ++i)
        out.push_back(text(state, list[i], name + "'s bindings"));
    return out;
}

ActionDef action_def(sol::this_state state, const sol::object &value, const std::string &name)
{
    const std::string what = "input.define: " + name;
    if (value.get_type() != sol::type::table)
        fail(state, what + " must be a table");
    const sol::table t = value.as<sol::table>();
    for (const auto &[key, field] : t) {
        const std::string k = key.get_type() == sol::type::string ? key.as<std::string>() : "?";
        if (k != "axis" && k != "bind" && k != "dead_zone") {
            std::string problem = what;
            problem.append(" has no field \"").append(k).append("\"");
            fail(state, problem);
        }
    }
    ActionDef def;
    const sol::object axis = t["axis"];
    if (given(axis)) {
        if (axis.get_type() != sol::type::boolean)
            fail(state, what + ": axis must be true or false");
        def.axis = axis.as<bool>();
    }
    const sol::object bind = t["bind"];
    if (given(bind))
        def.bind = texts(state, bind, what);
    const sol::object dead_zone = t["dead_zone"];
    if (given(dead_zone)) {
        if (dead_zone.get_type() != sol::type::number || !std::isfinite(dead_zone.as<double>()))
            fail(state, what + ": dead_zone must be a number");
        def.dead_zone = static_cast<float>(dead_zone.as<double>());
    }
    return def;
}

/// The action's name, which must be defined: a misspelt one fails rather than reading as
/// never pressed.
std::string action(sol::this_state state, const Input &input, const sol::object &value,
                   const char *call)
{
    const std::string name = text(state, value, std::string(call) + ": the action");
    if (!input.defined(name))
        fail(state, std::string(call) + ": no action \"" + name + "\"");
    return name;
}

sol::table list(sol::this_state state, const std::vector<std::string> &items)
{
    sol::state_view lua(state);
    sol::table t = lua.create_table(static_cast<int>(items.size()), 0);
    for (std::size_t i = 0; i < items.size(); ++i)
        t[i + 1] = items[i];
    return t;
}

} // namespace

void bind_input(sol::state_view lua, Input &input)
{
    sol::table t = lua.create_named_table("input");
    t.set_function("define", [&input](sol::this_state s, const sol::object &defs) {
        if (defs.get_type() != sol::type::table)
            fail(s, "input.define: give a table of actions, by name");
        // By name, so that the actions' order doesn't change from run to run.
        std::vector<std::string> names;
        for (const auto &[key, value] : defs.as<sol::table>()) {
            if (key.get_type() != sol::type::string)
                fail(s, "input.define: an action's name must be a string");
            names.push_back(key.as<std::string>());
        }
        std::ranges::sort(names);
        const sol::table table = defs.as<sol::table>();
        for (const std::string &name : names) {
            ActionDef def = action_def(s, table[name], name);
            try {
                input.define(name, std::move(def));
            } catch (const std::exception &e) {
                fail(s, std::string("input.define: ") + e.what());
            }
        }
    });
    t.set_function("down", [&input](sol::this_state s, const sol::object &name) {
        return input.down(action(s, input, name, "input.down"));
    });
    t.set_function("pressed", [&input](sol::this_state s, const sol::object &name) {
        return input.pressed(action(s, input, name, "input.pressed"));
    });
    t.set_function("released", [&input](sol::this_state s, const sol::object &name) {
        return input.released(action(s, input, name, "input.released"));
    });
    t.set_function("value", [&input](sol::this_state s, const sol::object &name) {
        return static_cast<double>(input.value(action(s, input, name, "input.value")));
    });
    t.set_function(
            "bind",
            [&input](sol::this_state s, const sol::object &name, const sol::object &bindings) {
                const std::string n = action(s, input, name, "input.bind");
                try {
                    input.bind(n, texts(s, bindings, "input.bind: " + n));
                } catch (const std::exception &e) {
                    fail(s, std::string("input.bind: ") + e.what());
                }
            });
    t.set_function("bindings", [&input](sol::this_state s, const sol::object &name) {
        return list(s, input.bindings(action(s, input, name, "input.bindings")));
    });
    t.set_function("listen", [&input](sol::this_state s, const sol::object &on) -> sol::object {
        if (given(on) && on.get_type() == sol::type::boolean && !on.as<bool>()) {
            input.stop_listening();
            return sol::make_object(s, sol::lua_nil);
        }
        if (std::optional<std::string> heard = input.listen())
            return sol::make_object(s, *heard);
        return sol::make_object(s, sol::lua_nil);
    });
    t.set_function("pads", [&input](sol::this_state s) { return list(s, input.pads()); });
    // The cell under the mouse this tick (design 0058, D3), or nil.
    t.set_function("pointer", [&input](sol::this_state s) -> sol::object {
        const std::optional<Pointer> at = input.pointer();
        if (!at)
            return sol::make_object(s, sol::lua_nil);
        sol::table point = sol::state_view(s).create_table();
        point["x"] = at->x;
        point["y"] = at->y;
        return point;
    });
}

} // namespace mote
