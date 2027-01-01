#include "scripting/lua_light.h"

#include "scripting/lua_method.h"

#include <mote/world.h>

#include <sol/sol.hpp>

#include <cmath>
#include <cstdint>
#include <exception>
#include <string>

namespace mote {

namespace {

[[noreturn]] void fail(sol::this_state state, const std::string &problem)
{
    // luaL_error unwinds through this frame: LuaJIT's unwinding runs the destructors
    // (design 0006, "Prior art", the spike).
    luaL_error(state, "%s", problem.c_str());
    std::terminate(); // not reached
}

/// A number from Lua, finite and within [least, most], or `fallback` if nil.
float number(sol::this_state state, const sol::object &value, const std::string &name, double least,
             double most, float fallback)
{
    if (value.get_type() == sol::type::lua_nil)
        return fallback;
    if (value.get_type() != sol::type::number)
        fail(state, name + " must be a number");
    const double n = value.as<double>();
    if (!std::isfinite(n) || n < least || n > most) {
        fail(state,
             name + " must be a finite number from " + std::to_string(least) + " to "
                     + std::to_string(most));
    }
    return static_cast<float>(n);
}

int whole(sol::this_state state, const sol::object &value, const std::string &name)
{
    if (value.get_type() != sol::type::number)
        fail(state, name + " must be a whole number");
    const double n = value.as<double>();
    if (std::floor(n) != n || n < -1'000'000 || n > 1'000'000)
        fail(state, name + " must be a whole number within ±1000000");
    return static_cast<int>(n);
}

BodyId body(sol::this_state state, const sol::object &value, const std::string &name)
{
    if (value.get_type() == sol::type::lua_nil)
        return BodyId::none;
    if (value.get_type() != sol::type::number)
        fail(state, name + " must be a body's id");
    const double n = value.as<double>();
    if (std::floor(n) != n || n < 0 || n > 4'294'967'295.0)
        fail(state, name + " must be a body's id: a whole number, 0 for none");
    return BodyId{ static_cast<std::uint32_t>(n) };
}

sol::table table(sol::this_state state, const sol::object &value, const std::string &name)
{
    if (value.get_type() != sol::type::table)
        fail(state, name + " must be a table");
    return value.as<sol::table>();
}

/// A colour as { r = , g = , b = }: light, so each may exceed 1 (design 0020, D4).
Colour colour(sol::this_state state, const sol::object &value, const std::string &name,
              const Colour &fallback)
{
    if (value.get_type() == sol::type::lua_nil)
        return fallback;
    const sol::table t = table(state, value, name);
    return { number(state, t["r"], name + ".r", 0, 1000, 0),
             number(state, t["g"], name + ".g", 0, 1000, 0),
             number(state, t["b"], name + ".b", 0, 1000, 0) };
}

sol::table colour_table(sol::this_state state, const Colour &c)
{
    return sol::state_view(state).create_table_with("r", c.r, "g", c.g, "b", c.b);
}

Flicker flicker(sol::this_state state, const sol::object &value, const std::string &name)
{
    Flicker f;
    if (value.get_type() == sol::type::lua_nil)
        return f;
    const sol::table t = table(state, value, name);
    f.amount = number(state, t["amount"], name + ".amount", 0, 1, f.amount);
    const sol::object towards = t["colour"];
    if (towards.get_type() != sol::type::lua_nil)
        f.colour = colour(state, towards, name + ".colour", { });
    f.rate = number(state, t["rate"], name + ".rate", 0, 1000, f.rate);
    f.size = number(state, t["size"], name + ".size", 1, 1'000'000, f.size);
    return f;
}

/// world.add_light's table: { x =, y = } or { body =, x =, y = } (an offset from the
/// body's centre), and colour, radius and flicker as Light's defaults where left out.
Light light(sol::this_state state, const sol::table &t)
{
    Light l;
    l.body = body(state, t["body"], "world.add_light: light.body");
    l.x = number(state, t["x"], "world.add_light: light.x", -1e6, 1e6,
                 l.body == BodyId::none ? NAN : 0.0f);
    l.y = number(state, t["y"], "world.add_light: light.y", -1e6, 1e6,
                 l.body == BodyId::none ? NAN : 0.0f);
    if (std::isnan(l.x) || std::isnan(l.y))
        fail(state, "world.add_light: a light needs x and y, or a body");
    l.colour = colour(state, t["colour"], "world.add_light: light.colour", l.colour);
    l.radius = number(state, t["radius"], "world.add_light: light.radius", 0, 4096, l.radius);
    l.flicker = flicker(state, t["flicker"], "world.add_light: light.flicker");
    return l;
}

/// A light's id, for `function`, which its messages name.
LightId light_id(sol::this_state state, const sol::object &value, const char *function)
{
    if (value.get_type() != sol::type::number)
        fail(state, std::string(function) + ": a light's id must be a number");
    const double n = value.as<double>();
    if (std::floor(n) != n || n < 0 || n > 4'294'967'295.0)
        fail(state, std::string(function) + ": a light's id must be a whole number");
    return LightId{ static_cast<std::uint32_t>(n) };
}

/// Category bits: a whole number that fits 32 bits, unsigned or, as LuaJIT's `bit`
/// library gives them, signed (design 0014, D5).
std::uint32_t bits(sol::this_state state, const sol::object &value, std::uint32_t fallback)
{
    if (value.get_type() == sol::type::lua_nil)
        return fallback;
    if (value.get_type() != sol::type::number)
        fail(state, "world.sees: mask must be a number");
    const double n = value.as<double>();
    if (std::floor(n) != n || n < -2'147'483'648.0 || n > 4'294'967'295.0)
        fail(state, "world.sees: mask must be a whole number of 32 bits");
    return n < 0 ? static_cast<std::uint32_t>(static_cast<std::int32_t>(n))
                 : static_cast<std::uint32_t>(n);
}

void bind_lights(sol::table &t, World *w)
{
    t.set_function("add_light", [w](sol::this_state s, const sol::object &def) {
        const Light l = light(s, table(s, def, "world.add_light's light"));
        try {
            return static_cast<double>(static_cast<std::uint32_t>(w->add_light(l)));
        } catch (const std::exception &error) {
            const std::string problem = error.what();
            fail(s, "world.add_light: " + problem);
        }
    });
    t.set_function("move_light",
                   [w](sol::this_state s, const sol::object &id, const sol::object &x,
                       const sol::object &y) {
                       return w->move_light(light_id(s, id, "world.move_light"),
                                            number(s, x, "world.move_light: x", -1e6, 1e6, 0),
                                            number(s, y, "world.move_light: y", -1e6, 1e6, 0));
                   });
    t.set_function("remove_light", [w](sol::this_state s, const sol::object &id) {
        return w->remove_light(light_id(s, id, "world.remove_light"));
    });
    // A light read back (design 0074, D1): as world.add_light takes it, or nil once gone.
    t.set_function("light", [w](sol::this_state s, const sol::object &id) -> sol::object {
        const std::optional<Light> l = w->light(light_id(s, id, "world.light"));
        if (!l)
            return sol::lua_nil;
        sol::state_view lua(s);
        sol::table out = lua.create_table();
        out["x"] = l->x;
        out["y"] = l->y;
        out["body"] = static_cast<double>(static_cast<std::uint32_t>(l->body));
        out["colour"] = colour_table(s, l->colour);
        out["radius"] = l->radius;
        sol::table f = lua.create_table_with("amount", l->flicker.amount, "rate", l->flicker.rate,
                                             "size", l->flicker.size);
        if (l->flicker.colour)
            f["colour"] = colour_table(s, *l->flicker.colour);
        out["flicker"] = f;
        return out;
    });
    t.set_function("lights", [w](sol::this_state s) {
        const std::vector<LightId> ids = w->lights();
        sol::table out = sol::state_view(s).create_table(static_cast<int>(ids.size()), 0);
        for (std::size_t i = 0; i < ids.size(); ++i)
            out[i + 1] = static_cast<double>(static_cast<std::uint32_t>(ids[i]));
        return out;
    });
    t.set_function("light_at", [w](sol::this_state s, const sol::object &x, const sol::object &y) {
        const LightAt at =
                w->light_at(whole(s, x, "world.light_at: x"), whole(s, y, "world.light_at: y"));
        sol::table out = colour_table(s, at.colour);
        out["dx"] = at.dx;
        out["dy"] = at.dy;
        out["luminance"] = luminance(at.colour);
        return out;
    });
    t.set_function("set_ambient", [w](sol::this_state s, const sol::object &c) {
        if (c.get_type() == sol::type::lua_nil)
            fail(s, "world.set_ambient takes a colour: { r =, g =, b = }");
        w->set_ambient(colour(s, c, "world.set_ambient's colour", { }));
    });
    t.set_function("ambient", [w](sol::this_state s) { return colour_table(s, w->ambient()); });
    // D6: options { range, darkvision, mask, through }.
    t.set_function("sees",
                   [w](sol::this_state s, const sol::object &x0, const sol::object &y0,
                       const sol::object &x1, const sol::object &y1, const sol::object &options) {
                       SeeFilter f;
                       if (options.get_type() != sol::type::lua_nil) {
                           const sol::table o = table(s, options, "world.sees' options");
                           f.range = number(s, o["range"], "world.sees: range", 0, 1e9, f.range);
                           f.darkvision = number(s, o["darkvision"], "world.sees: darkvision", 0,
                                                 1e9, f.darkvision);
                           f.mask = bits(s, o["mask"], f.mask);
                           f.through = body(s, o["through"], "world.sees: through");
                       }
                       return w->sees(
                               whole(s, x0, "world.sees: x0"), whole(s, y0, "world.sees: y0"),
                               whole(s, x1, "world.sees: x1"), whole(s, y1, "world.sees: y1"), f);
                   });
}

/// How the sight sees into walls and draws what is out of view (design 0021, D6, D7).
void bind_sight_settings(sol::usertype<Sight> &type)
{
    type["wall_clarity"] = sol::property([](const Sight &v) { return v.wall_clarity; },
                                         [](Sight &v, sol::this_state s, const sol::object &n) {
                                             if (n.get_type() == sol::type::lua_nil)
                                                 fail(s, "sight.wall_clarity must be a number");
                                             v.wall_clarity =
                                                     number(s, n, "sight.wall_clarity", 0, 1, 0);
                                         });
    type["outside"] = sol::property(
            [](const Sight &v) {
                return std::string(v.outside == Outside::dimmed ? "dimmed" : "remembered");
            },
            [](Sight &v, sol::this_state s, const sol::object &o) {
                const sol::optional<std::string> name = o.as<sol::optional<std::string>>();
                if (name && *name == "remembered") {
                    v.outside = Outside::remembered;
                } else if (name && *name == "dimmed") {
                    v.outside = Outside::dimmed;
                } else {
                    fail(s, R"(sight.outside must be "remembered" or "dimmed")");
                }
            });
}

/// The player's sight (design 0020, D5, D7), as the global `sight`.
void bind_sight_type(sol::state_view lua, World *w)
{
    sol::usertype<Sight> type = lua.new_usertype<Sight>("mote.Sight", sol::no_constructor);
    // sol2's no_constructor leaves a `new` that fails naming no method (design 0073).
    type["new"] = [](sol::this_state s) {
        luaL_error(s, "%s", "sight.new: there is one sight, the engine's");
    };
    type["follow"] = sol::property(
            [](const Sight &v) -> sol::optional<double> {
                if (v.follow == BodyId::none)
                    return sol::nullopt;
                return static_cast<double>(static_cast<std::uint32_t>(v.follow));
            },
            [](Sight &v, sol::this_state s, const sol::object &id) {
                v.follow = body(s, id, "sight.follow");
            });
    const auto distance = [](float Sight::*member, const char *name) {
        return sol::property([member](const Sight &v) { return v.*member; },
                             [member, name](Sight &v, sol::this_state s, const sol::object &n) {
                                 if (n.get_type() == sol::type::lua_nil)
                                     fail(s, std::string(name) + " must be a number");
                                 v.*member = number(s, n, name, 0, 1e9, 0);
                             });
    };
    type["darkvision"] = distance(&Sight::darkvision, "sight.darkvision");
    type["range"] = distance(&Sight::range, "sight.range");
    const auto offset = [](float Sight::*member, const char *name) {
        return sol::property([member](const Sight &v) { return v.*member; },
                             [member, name](Sight &v, sol::this_state s, const sol::object &n) {
                                 if (n.get_type() == sol::type::lua_nil)
                                     fail(s, std::string(name) + " must be a number");
                                 v.*member = number(s, n, name, -1e6, 1e6, 0);
                             });
    };
    bind_sight_settings(type);
    type["eye_x"] = offset(&Sight::eye_x, "sight.eye_x");
    type["eye_y"] = offset(&Sight::eye_y, "sight.eye_y");
    type["on"] = sol::readonly_property(&Sight::on);
    type["seen_count"] = sol::readonly_property(
            [](const Sight &v) { return static_cast<double>(v.seen_count()); });
    type["remembered_count"] = sol::readonly_property(
            [](const Sight &v) { return static_cast<double>(v.remembered_count()); });
    type["viewpoints"] = sol::readonly_property(
            [](const Sight &v) { return static_cast<double>(v.viewpoints.size()); });
    // A viewpoint (design 0020): { x, y, radius, seconds, through_walls }; seconds nil for
    // ever.
    type["viewpoint"] = method<Sight>(
            "sight:viewpoint", [](Sight &v, sol::this_state s, const sol::object &def) {
                const sol::table t = table(s, def, "sight:viewpoint's viewpoint");
                Viewpoint p;
                const sol::object x = t["x"];
                const sol::object y = t["y"];
                if (x.get_type() == sol::type::lua_nil || y.get_type() == sol::type::lua_nil)
                    fail(s, "sight:viewpoint needs x and y");
                p.x = number(s, t["x"], "viewpoint.x", -1e6, 1e6, 0);
                p.y = number(s, t["y"], "viewpoint.y", -1e6, 1e6, 0);
                p.radius = number(s, t["radius"], "viewpoint.radius", 0, 4096, p.radius);
                const sol::object seconds = t["seconds"];
                if (seconds.get_type() != sol::type::lua_nil) {
                    p.ticks = static_cast<int>(std::lround(
                            number(s, seconds, "viewpoint.seconds", 0, 1e6, 0) * 60.0f));
                }
                const sol::object walls = t["through_walls"];
                if (walls.get_type() != sol::type::lua_nil) {
                    if (walls.get_type() != sol::type::boolean)
                        fail(s, "viewpoint.through_walls must be a boolean");
                    p.through_walls = walls.as<bool>();
                }
                v.viewpoints.push_back(p);
            });
    type["clear_viewpoints"] =
            method<Sight>("sight:clear_viewpoints", [](Sight &v) { v.viewpoints.clear(); });
    type["seen"] = method<Sight>(
            "sight:seen",
            [](const Sight &v, sol::this_state s, const sol::object &x, const sol::object &y) {
                return v.seen(whole(s, x, "sight:seen: x"), whole(s, y, "sight:seen: y"));
            });
    type["remembered"] = method<Sight>(
            "sight:remembered",
            [](const Sight &v, sol::this_state s, const sol::object &x, const sol::object &y) {
                return v.remembered(whole(s, x, "sight:remembered: x"),
                                    whole(s, y, "sight:remembered: y"));
            });
    type["forget"] = method<Sight>("sight:forget", [](Sight &v) { v.forget(); });
    // Remembers the whole world as it is: a scroll of magic mapping.
    type["reveal"] = method<Sight>("sight:reveal", [w](Sight &) { w->remember_all(); });
    lua["sight"] = &w->sight();
}

/// The minimap (design 0078, D6), as the global `minimap`.
void bind_minimap_type(sol::state_view lua, World *w)
{
    sol::usertype<Minimap> type = lua.new_usertype<Minimap>("mote.Minimap", sol::no_constructor);
    type["new"] = [](sol::this_state s) {
        luaL_error(s, "%s", "minimap.new: there is one minimap, the engine's");
    };
    type["shown"] =
            sol::property([](const Minimap &m) { return std::string(minimap_shown_name(m.shown)); },
                          [](Minimap &m, sol::this_state s, const sol::object &o) {
                              const sol::optional<std::string> name =
                                      o.as<sol::optional<std::string>>();
                              const std::optional<MinimapShown> shown =
                                      name ? minimap_shown(*name) : std::optional<MinimapShown>{ };
                              if (!shown)
                                  fail(s, R"(minimap.shown must be "corner", "whole" or "hidden")");
                              m.shown = *shown;
                          });
    type["cells"] = sol::property([](const Minimap &m) { return m.cells; },
                                  [](Minimap &m, sol::this_state s, const sol::object &n) {
                                      m.cells = whole(s, n, "minimap.cells");
                                      if (m.cells < 1 || m.cells > 16)
                                          fail(s, "minimap.cells must be from 1 to 16");
                                  });
    const auto size = [](float Minimap::*member, const char *name) {
        return sol::property([member](const Minimap &m) { return m.*member; },
                             [member, name](Minimap &m, sol::this_state s, const sol::object &n) {
                                 if (n.get_type() == sol::type::lua_nil)
                                     fail(s, std::string(name) + " must be a number");
                                 m.*member = number(s, n, name, 16, 4096, 0);
                             });
    };
    type["width"] = size(&Minimap::width, "minimap.width");
    type["height"] = size(&Minimap::height, "minimap.height");
    type["marker"] = sol::property(
            [](const Minimap &m, sol::this_state s) {
                sol::state_view l(s);
                return l.create_table_with("r", m.marker.r, "g", m.marker.g, "b", m.marker.b);
            },
            [](Minimap &m, sol::this_state s, const sol::object &c) {
                if (c.get_type() != sol::type::table)
                    fail(s, "minimap.marker must be a colour, { r, g, b }");
                m.marker = colour(s, c, "minimap.marker", m.marker);
            });
    // The minimap's own memory look, and the open blocks' floor (design 0079, D1, D2).
    type["memory"] = sol::property(
            [](const Minimap &m, sol::this_state s) {
                return sol::state_view(s).create_table_with("dim", m.memory.dim, "grey",
                                                            m.memory.grey, "tint",
                                                            colour_table(s, m.memory.tint));
            },
            [](Minimap &m, sol::this_state s, const sol::object &o) {
                if (o.get_type() != sol::type::table)
                    fail(s, "minimap.memory must be a table, { dim, grey, tint }");
                const sol::table t = o.as<sol::table>();
                Memory out = m.memory;
                out.dim = number(s, t["dim"], "minimap.memory.dim", 0, 1, out.dim);
                out.grey = number(s, t["grey"], "minimap.memory.grey", 0, 1, out.grey);
                if (const sol::object tint = t["tint"]; tint.get_type() != sol::type::lua_nil) {
                    const sol::table c = table(s, tint, "minimap.memory.tint");
                    out.tint = { number(s, c["r"], "minimap.memory.tint.r", 0, 2, out.tint.r),
                                 number(s, c["g"], "minimap.memory.tint.g", 0, 2, out.tint.g),
                                 number(s, c["b"], "minimap.memory.tint.b", 0, 2, out.tint.b) };
                }
                m.memory = out;
            });
    type["floor"] = sol::property([](const Minimap &m) { return m.floor; },
                                  [](Minimap &m, sol::this_state s, const sol::object &o) {
                                      if (o.get_type() == sol::type::lua_nil)
                                          fail(s, "minimap.floor must be a number");
                                      m.floor = number(s, o, "minimap.floor", 0, 1, m.floor);
                                  });
    // A step larger for 1 (a cell fewer a pixel), smaller for -1, within 1 to 16 (D5).
    type["zoom"] = [w](sol::this_state s, const sol::object &n) {
        Minimap &m = w->minimap();
        m.cells = std::clamp(m.cells - whole(s, n, "minimap.zoom: n"), 1, 16);
    };
    lua["minimap"] = &w->minimap();
}

} // namespace

void bind_light(sol::state_view lua, World &world)
{
    sol::table t = lua["world"];
    bind_lights(t, &world);
    bind_sight_type(lua, &world);
    bind_minimap_type(lua, &world);
}

} // namespace mote
