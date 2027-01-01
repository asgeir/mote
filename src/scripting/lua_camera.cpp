#include "scripting/lua_camera.h"

#include "scripting/lua_method.h"

#include <mote/camera.h>

#include <sol/sol.hpp>

#include <cmath>
#include <string>

namespace mote {

namespace {

/// Fails with `problem`, named by the method running, or by "camera" for a field.
[[noreturn]] void fail(sol::this_state state, const std::string &problem)
{
    luaL_error(state, "%s: %s", running_method() ? running_method() : "camera", problem.c_str());
    std::terminate(); // not reached
}

float number(sol::this_state state, const sol::object &value, const char *name, float fallback)
{
    if (value.get_type() == sol::type::lua_nil)
        return fallback;
    if (value.get_type() != sol::type::number || !std::isfinite(value.as<double>()))
        fail(state, std::string() + name + " must be a finite number");
    return static_cast<float>(value.as<double>());
}

/// A scale: a finite number above 0.
float positive_scale(sol::this_state state, const sol::object &value, const char *name)
{
    const float v = number(state, value, name, 1);
    if (!(v > 0))
        fail(state, std::string() + name + " must be above 0");
    return v;
}

/// A member that Lua reads and sets as a field, a finite number: sol2's own binding of a
/// member would take NaN, which then lasts for ever.
template <typename T>
auto finite_field(float T::*member, const char *name)
{
    return sol::property([member](const T &o) { return o.*member; },
                         [member, name](T &o, sol::this_state s, const sol::object &v) {
                             if (v.get_type() == sol::type::lua_nil) {
                                 fail(s, std::string() + name + " must be a finite number");
                             }
                             o.*member = number(s, v, name, o.*member);
                         });
}

sol::table table(sol::this_state state, const sol::object &value, const char *name)
{
    if (value.get_type() != sol::type::table)
        fail(state, std::string() + name + " must be a table");
    return value.as<sol::table>();
}

/// A body's id, or a point as { x = , y = }.
Target target(sol::this_state state, const sol::object &value, const char *name)
{
    if (value.get_type() == sol::type::number) {
        const double n = value.as<double>();
        if (std::floor(n) != n || n < 1 || n > 4'294'967'295.0)
            fail(state, std::string() + name + " must be a body's id or a point");
        return Target{ BodyId{ static_cast<std::uint32_t>(n) }, { } };
    }
    const sol::table t = table(state, value, name);
    return Target{ BodyId::none,
                   { number(state, t["x"], (std::string(name) + "'s x").c_str(), 0),
                     number(state, t["y"], (std::string(name) + "'s y").c_str(), 0) } };
}

sol::object target_object(sol::this_state state, const std::optional<Target> &t)
{
    sol::state_view lua(state);
    if (!t)
        return sol::make_object(lua, sol::lua_nil);
    if (t->body != BodyId::none)
        return sol::make_object(lua, static_cast<double>(static_cast<std::uint32_t>(t->body)));
    return sol::make_object(lua, lua.create_table_with("x", t->point.x, "y", t->point.y));
}

Ease ease(sol::this_state state, const sol::object &value)
{
    if (value.get_type() == sol::type::lua_nil)
        return Ease::in_out;
    if (value.get_type() == sol::type::string) {
        if (const auto e = ease_named(value.as<std::string>()))
            return *e;
    }
    fail(state, R"(an ease must be "linear", "in", "out" or "in_out")");
}

/// A colour as { r = , g = , b = , a = }, each from 0 to 1; a defaults to 1.
Tint tint(sol::this_state state, const sol::object &value)
{
    const sol::table t = table(state, value, "a colour");
    return Tint{ number(state, t["r"], "r", 0), number(state, t["g"], "g", 0),
                 number(state, t["b"], "b", 0), number(state, t["a"], "a", 1) };
}

Shot shot(sol::this_state state, const sol::table &t)
{
    Shot s;
    const sol::object pan = t["pan"];
    if (pan.get_type() != sol::type::lua_nil)
        s.pan = target(state, pan, "a shot's pan");
    const sol::object zoom = t["zoom"];
    if (zoom.get_type() != sol::type::lua_nil)
        s.zoom = positive_scale(state, zoom, "a shot's zoom");
    const sol::object hold = t["hold"];
    s.seconds =
            number(state, hold.get_type() != sol::type::lua_nil ? hold : sol::object(t["seconds"]),
                   "a shot's seconds", 0);
    s.ease = ease(state, t["ease"]);
    return s;
}

/// Following (D6).
void bind_following(sol::usertype<Camera> &type)
{
    type["follow"] = sol::property(
            [](const Camera &c, sol::this_state s) { return target_object(s, c.following()); },
            [](Camera &c, sol::this_state s, const sol::object &v) {
                if (v.get_type() == sol::type::lua_nil) {
                    c.stop_following();
                } else {
                    c.follow(target(s, v, "follow"));
                }
            });
    const auto vec_setter = [](Vec Camera::*member, const char *name) {
        return [member, name](Camera &c, sol::this_state s, const sol::object &v) {
            const sol::table t = table(s, v, name);
            (c.*member).x = number(s, t["x"], name, (c.*member).x);
            (c.*member).y = number(s, t["y"], name, (c.*member).y);
        };
    };
    type["offset"] = sol::property([](Camera &c) { return &c.offset; },
                                   vec_setter(&Camera::offset, "offset"));
    type["lead"] = finite_field(&Camera::lead, "lead");
    type["dead_zone"] = sol::property(
            [](Camera &c) { return &c.dead_zone; },
            [](Camera &c, sol::this_state s, const sol::object &v) {
                const sol::table t = table(s, v, "dead_zone");
                c.dead_zone.width = number(s, t["width"], "dead_zone's width", c.dead_zone.width);
                c.dead_zone.height =
                        number(s, t["height"], "dead_zone's height", c.dead_zone.height);
            });
    type["smoothing"] = finite_field(&Camera::smoothing, "smoothing");
    type["limits"] = sol::property(
            [](const Camera &c, sol::this_state s) -> sol::object {
                sol::state_view l(s);
                if (!c.limits)
                    return sol::make_object(l, sol::lua_nil);
                return sol::make_object(l,
                                        l.create_table_with("x0", c.limits->x0, "y0", c.limits->y0,
                                                            "x1", c.limits->x1, "y1",
                                                            c.limits->y1));
            },
            [](Camera &c, sol::this_state s, const sol::object &v) {
                if (v.get_type() == sol::type::lua_nil) {
                    c.limits.reset();
                    return;
                }
                const sol::table t = table(s, v, "limits");
                c.limits = Rect{ number(s, t["x0"], "limits' x0", 0),
                                 number(s, t["y0"], "limits' y0", 0),
                                 number(s, t["x1"], "limits' x1", 0),
                                 number(s, t["y1"], "limits' y1", 0) };
            });
    type["snap"] = method<Camera>("camera:snap", [](Camera &c) { c.snap(); });
}

/// Scripted moves (D7).
void bind_moves(sol::usertype<Camera> &type)
{
    type["pan"] = method<Camera>("camera:pan",
                                 [](Camera &c, sol::this_state s, const sol::object &to,
                                    const sol::object &seconds, const sol::object &e) {
                                     Shot shot;
                                     shot.pan = target(s, to, "target");
                                     shot.seconds = number(s, seconds, "seconds", 1);
                                     shot.ease = ease(s, e);
                                     c.add(shot);
                                 });
    type["zoom"] = method<Camera>("camera:zoom",
                                  [](Camera &c, sol::this_state s, const sol::object &scale,
                                     const sol::object &seconds, const sol::object &e) {
                                      Shot shot;
                                      shot.zoom = positive_scale(s, scale, "scale");
                                      shot.seconds = number(s, seconds, "seconds", 1);
                                      shot.ease = ease(s, e);
                                      c.add(shot);
                                  });
    type["hold"] = method<Camera>("camera:hold",
                                  [](Camera &c, sol::this_state s, const sol::object &seconds) {
                                      Shot shot;
                                      shot.seconds = number(s, seconds, "seconds", 1);
                                      c.add(shot);
                                  });
    type["shots"] = method<Camera>("camera:shots",
                                   [](Camera &c, sol::this_state s, const sol::object &list) {
                                       const sol::table t = table(s, list, "shots");
                                       for (std::size_t i = 1; i <= t.size(); ++i)
                                           c.add(shot(s, table(s, t[i], "a shot")));
                                   });
    type["stop"] = method<Camera>("camera:stop", [](Camera &c) { c.stop_moves(); });
    type["busy"] = sol::readonly_property([](const Camera &c) { return c.busy(); });
}

/// Shake, sway, fades and flashes (D8).
void bind_effects(sol::usertype<Camera> &type)
{
    // Shake, sway, fades and flashes (D8). `shaking` is shake()'s settings.
    type["shake"] = method<Camera>("camera:shake",
                                   [](Camera &c, sol::this_state s, const sol::object &amount) {
                                       c.shake(number(s, amount, "amount", 0.5f));
                                   });
    type["shaking"] = sol::property(
            [](Camera &c) { return &c.shaking; },
            [](Camera &c, sol::this_state s, const sol::object &v) {
                const sol::table t = table(s, v, "shaking");
                c.shaking.distance =
                        number(s, t["distance"], "shaking's distance", c.shaking.distance);
                c.shaking.angle = number(s, t["angle"], "shaking's angle", c.shaking.angle);
                c.shaking.frequency =
                        number(s, t["frequency"], "shaking's frequency", c.shaking.frequency);
                c.shaking.decay = number(s, t["decay"], "shaking's decay", c.shaking.decay);
            });
    type["trauma"] = sol::property([](const Camera &c) { return c.trauma(); },
                                   [](Camera &c, sol::this_state s, const sol::object &v) {
                                       c.set_trauma(number(s, v, "trauma", 0));
                                   });
    type["sway"] = sol::property(
            [](Camera &c) { return &c.sway; },
            [](Camera &c, sol::this_state s, const sol::object &v) {
                const sol::table t = table(s, v, "sway");
                c.sway.distance = number(s, t["distance"], "sway's distance", c.sway.distance);
                c.sway.angle = number(s, t["angle"], "sway's angle", c.sway.angle);
                c.sway.period = number(s, t["period"], "sway's period", c.sway.period);
            });
    type["fade"] = method<Camera>("camera:fade",
                                  [](Camera &c, sol::this_state s, const sol::object &colour,
                                     const sol::object &alpha, const sol::object &seconds) {
                                      c.fade(tint(s, colour), number(s, alpha, "alpha", 1),
                                             number(s, seconds, "seconds", 0.5f));
                                  });
    type["flash"] =
            method<Camera>("camera:flash",
                           [](Camera &c, sol::this_state s, const sol::object &colour,
                              const sol::object &seconds) {
                               c.flash(tint(s, colour), number(s, seconds, "seconds", 0.25f));
                           });
}

/// A colour as { r = , g = , b = }; a field left out keeps `was`'s.
Colour colour(sol::this_state s, const sol::object &value, const char *name, Colour was)
{
    if (value.get_type() == sol::type::lua_nil)
        return was;
    const sol::table t = table(s, value, name);
    return { number(s, t["r"], "r", was.r), number(s, t["g"], "g", was.g),
             number(s, t["b"], "b", was.b) };
}

sol::table colour_table(sol::state_view lua, const Colour &c)
{
    return lua.create_table_with("r", c.r, "g", c.g, "b", c.b);
}

/// `look`, with the fields `t` gives changed.
Look changed(sol::this_state s, const sol::table &t, Look look)
{
    look.exposure = number(s, t["exposure"], "exposure", look.exposure);
    look.glow = number(s, t["glow"], "glow", look.glow);
    look.saturation = number(s, t["saturation"], "saturation", look.saturation);
    look.contrast = number(s, t["contrast"], "contrast", look.contrast);
    look.tint = colour(s, t["tint"], "tint", look.tint);
    if (const sol::object v = t["vignette"]; v.get_type() != sol::type::lua_nil) {
        const sol::table w = table(s, v, "vignette");
        Vignette &out = look.vignette;
        out.strength = number(s, w["strength"], "vignette's strength", out.strength);
        out.from = number(s, w["from"], "vignette's from", out.from);
        out.softness = number(s, w["softness"], "vignette's softness", out.softness);
        out.colour = colour(s, w["colour"], "vignette's colour", out.colour);
    }
    if (const sol::object v = t["memory"]; v.get_type() != sol::type::lua_nil) {
        const sol::table m = table(s, v, "memory");
        Memory &out = look.memory;
        out.dim = number(s, m["dim"], "memory's dim", out.dim);
        out.grey = number(s, m["grey"], "memory's grey", out.grey);
        out.tint = colour(s, m["tint"], "memory's tint", out.tint);
    }
    return look;
}

sol::table look_table(sol::state_view lua, const Look &l)
{
    return lua.create_table_with(
            "exposure", l.exposure, "glow", l.glow, "saturation", l.saturation, "contrast",
            l.contrast, "tint", colour_table(lua, l.tint), "vignette",
            lua.create_table_with("strength", l.vignette.strength, "from", l.vignette.from,
                                  "softness", l.vignette.softness, "colour",
                                  colour_table(lua, l.vignette.colour)),
            "memory",
            lua.create_table_with("dim", l.memory.dim, "grey", l.memory.grey, "tint",
                                  colour_table(lua, l.memory.tint)));
}

/// The look (design 0026, D9): `camera:look(fields, seconds)` eases the fields given from
/// the look it is easing to, the rest kept; `camera:look()` gives the look now.
void bind_look(sol::usertype<Camera> &type)
{
    type["look"] = method<Camera>("camera:look",
                                  [](Camera &c, sol::this_state s, const sol::object &fields,
                                     const sol::object &seconds) -> sol::object {
                                      if (fields.get_type() == sol::type::lua_nil)
                                          return look_table(sol::state_view(s), c.look());
                                      c.look(changed(s, table(s, fields, "a look"), c.look_to()),
                                             number(s, seconds, "seconds", 0));
                                      return sol::nil;
                                  });
}

} // namespace

void bind_camera(sol::state_view lua, Camera &camera)
{
    lua.new_usertype<Vec>("CameraVec", sol::no_constructor, "x", finite_field(&Vec::x, "x"), "y",
                          finite_field(&Vec::y, "y"));
    lua.new_usertype<DeadZone>("CameraDeadZone", sol::no_constructor, "width",
                               finite_field(&DeadZone::width, "width"), "height",
                               finite_field(&DeadZone::height, "height"));
    lua.new_usertype<Shaking>("CameraShaking", sol::no_constructor, "distance",
                              finite_field(&Shaking::distance, "distance"), "angle",
                              finite_field(&Shaking::angle, "angle"), "frequency",
                              finite_field(&Shaking::frequency, "frequency"), "decay",
                              finite_field(&Shaking::decay, "decay"));
    lua.new_usertype<Sway>("CameraSway", sol::no_constructor, "distance",
                           finite_field(&Sway::distance, "distance"), "angle",
                           finite_field(&Sway::angle, "angle"), "period",
                           finite_field(&Sway::period, "period"));

    sol::usertype<Camera> type = lua.new_usertype<Camera>("Camera", sol::no_constructor);
    // sol2's no_constructor leaves a `new` that fails naming no method (design 0073).
    type["new"] = [](sol::this_state s) {
        luaL_error(s, "%s", "camera.new: there is one camera, the engine's");
    };
    // Zoom (D5).
    type["scale"] = sol::property([](const Camera &c) { return c.view().scale; },
                                  [](Camera &c, sol::this_state s, const sol::object &v) {
                                      c.set_scale(number(s, v, "scale", 1));
                                  });
    type["whole"] = sol::property([](const Camera &c) { return c.whole; },
                                  [](Camera &c, sol::this_state s, const sol::object &v) {
                                      if (v.get_type() != sol::type::boolean)
                                          fail(s, "whole must be a boolean");
                                      c.whole = v.as<bool>();
                                  });
    type["min_scale"] = finite_field(&Camera::min_scale, "min_scale");
    type["max_scale"] = finite_field(&Camera::max_scale, "max_scale");
    type["fit"] = method<Camera>(
            "camera:fit",
            [](Camera &c, sol::this_state s, const sol::object &w, const sol::object &h) {
                c.fit(number(s, w, "width", 0), number(s, h, "height", 0));
            });
    type["fill"] = method<Camera>(
            "camera:fill",
            [](Camera &c, sol::this_state s, const sol::object &w, const sol::object &h) {
                c.fill(number(s, w, "width", 0), number(s, h, "height", 0));
            });
    bind_following(type);
    bind_moves(type);
    bind_effects(type);
    bind_look(type);
    // What it shows: the view's centre, size and scale, in cells.
    type["view"] = sol::readonly_property([](const Camera &c, sol::this_state s) {
        const View &v = c.view();
        return sol::state_view(s).create_table_with(
                "x", v.centre.x, "y", v.centre.y, "width", v.size.x, "height", v.size.y, "scale",
                v.scale, "x0", v.centre.x - v.size.x / 2, "y0", v.centre.y - v.size.y / 2, "x1",
                v.centre.x + v.size.x / 2, "y1", v.centre.y + v.size.y / 2);
    });
    lua["camera"] = &camera;
}

} // namespace mote
