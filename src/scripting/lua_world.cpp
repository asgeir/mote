#include "scripting/lua_world.h"

#include "base/maths.h"

#include <mote/marks.h>
#include <mote/world.h>

#include <imgui.h>
#include <sol/sol.hpp>

#include <algorithm>
#include <array>

#include <cmath>
#include <cstdint>
#include <exception>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace mote {

namespace {

/// A bound function's arguments, checked one by one. A mistake raises a Lua error that
/// names the function and the argument (design 0006, D7).
class Arguments
{
public:
    Arguments(sol::this_state state, const char *function, const sol::variadic_args &args)
        : m_state(state), m_function(function), m_args(args)
    {
    }

    [[noreturn]] void fail(const std::string &problem) const
    {
        // luaL_error unwinds through this frame: LuaJIT's unwinding runs the destructors
        // (design 0006, "Prior art", the spike).
        luaL_error(m_state, "%s: %s", m_function, problem.c_str());
        std::terminate(); // not reached
    }

    double number(int i, const char *name, double limit) const
    {
        const sol::object value = m_args[i];
        if (value.get_type() != sol::type::number)
            fail(std::string(name) + " must be a number, not " + type_name(value));
        const double n = value.as<double>();
        if (!std::isfinite(n) || n < -limit || n > limit)
            fail(std::string(name) + " must be a finite number within ±" + whole(limit));
        return n;
    }

    /// A whole number within ±1,000,000: far beyond any world, and safe to add and square
    /// as an int.
    int integer(int i, const char *name) const
    {
        const double n = number(i, name, 1'000'000);
        if (std::floor(n) != n)
            fail(std::string(name) + " must be a whole number");
        return static_cast<int>(n);
    }

    BodyId body(int i, const char *name) const
    {
        const double n = number(i, name, 4'294'967'295.0);
        if (std::floor(n) != n || n < 0)
            fail(std::string(name) + " must be a body's id: a whole number, 0 for none");
        return BodyId{ static_cast<std::uint32_t>(n) };
    }

    /// Argument i as it is, for a function that takes more than one type.
    sol::object object(int i) const { return m_args[i]; }

    /// The name of argument i's type, for an error.
    std::string type_of(int i) const { return type_name(m_args[i]); }

    bool boolean(int i, const char *name) const
    {
        const sol::object value = m_args[i];
        if (value.get_type() != sol::type::boolean)
            fail(std::string(name) + " must be a boolean, not " + type_name(value));
        return value.as<bool>();
    }

    /// A table's field: a number within ±limit, or `fallback` if the field is nil.
    double field(const sol::table &table, const char *name, double limit, double fallback) const
    {
        const sol::object value = table[name];
        if (value.get_type() == sol::type::lua_nil)
            return fallback;
        if (value.get_type() != sol::type::number)
            fail(std::string(name) + " must be a number, not " + type_name(value));
        const double n = value.as<double>();
        if (!std::isfinite(n) || n < -limit || n > limit)
            fail(std::string(name) + " must be a finite number within ±" + whole(limit));
        return n;
    }

    int whole_field(const sol::table &table, const char *name, int fallback) const
    {
        const double n = field(table, name, 1'000'000, fallback);
        if (std::floor(n) != n)
            fail(std::string(name) + " must be a whole number");
        return static_cast<int>(n);
    }

    bool nil(int i) const { return m_args[i].get_type() == sol::type::lua_nil; }

    std::string string(int i, const char *name) const
    {
        const sol::object value = m_args[i];
        if (value.get_type() != sol::type::string)
            fail(std::string(name) + " must be a string, not " + type_name(value));
        return value.as<std::string>();
    }

    sol::table table(int i, const char *name) const
    {
        const sol::object value = m_args[i];
        if (value.get_type() != sol::type::table)
            fail(std::string(name) + " must be a table, not " + type_name(value));
        return value.as<sol::table>();
    }

    MaterialId material(const World &world, int i) const
    {
        return material(world, string(i, "material"));
    }

    CoatingId coating(const World &world, int i) const
    {
        const std::string name = string(i, "coating");
        if (!world.materials().contains_coating(name))
            fail("no coating \"" + name + "\"");
        return world.materials().coating(name);
    }

    ParticleId particle(const World &world, int i) const
    {
        const std::string name = string(i, "particle");
        if (!world.materials().contains_particle(name))
            fail("no particle \"" + name + "\"");
        return world.materials().particle(name);
    }

    /// A chance, from 0 to 1.
    float chance(int i) const
    {
        const double n = number(i, "chance", 1);
        if (n < 0)
            fail("chance must be from 0 to 1");
        return static_cast<float>(n);
    }

    /// The optional speed table, { vx, vy, spread }, at i if given (design 0025, D9).
    EmitSpeed speed(int i, int count) const
    {
        if (i >= count)
            return { };
        const sol::table t = table(i, "speed");
        constexpr double fastest = 1'000'000;
        const double spread = field(t, "spread", fastest, 0);
        if (spread < 0)
            fail("spread must be 0 or more");
        return { .vx = static_cast<float>(field(t, "vx", fastest, 0)),
                 .vy = static_cast<float>(field(t, "vy", fastest, 0)),
                 .spread = static_cast<float>(spread) };
    }

    MaterialId material(const World &world, const std::string &name) const
    {
        if (!world.materials().contains(name))
            fail("no material \"" + name + "\"");
        return world.materials().id(name);
    }

    /// Runs `f`, and turns a C++ exception into a Lua error with its message: one that
    /// crosses LuaJIT reaches Lua only as "C++ exception" (design 0006, the spike).
    template <typename F>
    auto guard(F &&f) const -> decltype(f())
    {
        std::string problem;
        try {
            return std::forward<F>(f)();
        } catch (const std::exception &error) {
            problem = error.what();
        }
        // Outside the catch block: luaL_error must not unwind past a live exception.
        fail(problem);
    }

private:
    static std::string type_name(const sol::object &value)
    {
        return sol::type_name(value.lua_state(), value.get_type());
    }

    static std::string whole(double n) { return std::to_string(static_cast<long long>(n)); }

    sol::this_state m_state;
    const char *m_function;
    const sol::variadic_args &m_args;
};

/// Checks the count of arguments, then calls `f` with them.
template <typename F>
auto bound(const char *function, int count, F f)
{
    return [function, count, f](sol::this_state state, const sol::variadic_args &args) {
        const Arguments a(state, function, args);
        if (std::cmp_not_equal(args.size(), count)) {
            a.fail("takes " + std::to_string(count) + " argument" + (count == 1 ? "" : "s")
                   + ", not " + std::to_string(args.size()));
        }
        return f(a, state);
    };
}

/// As bound(), for a function whose last arguments may be left out: from `least` to
/// `most` of them. `f` gets the count too.
template <typename F>
auto bound_between(const char *function, int least, int most, F f)
{
    return [function, least, most, f](sol::this_state state, const sol::variadic_args &args) {
        const Arguments a(state, function, args);
        const auto count = static_cast<int>(args.size());
        if (count < least || count > most) {
            a.fail("takes " + std::to_string(least) + " to " + std::to_string(most)
                   + " arguments, not " + std::to_string(count));
        }
        return f(a, state, count);
    };
}

/// Category bits from Lua: a whole number that fits 32 bits, unsigned or, as LuaJIT's
/// `bit` library gives them, signed (design 0014, D5).
std::uint32_t category_bits(const Arguments &a, double n, const char *name)
{
    if (std::floor(n) != n || n < -2'147'483'648.0 || n > 4'294'967'295.0)
        a.fail(std::string(name) + " must be a whole number of 32 bits");
    return n < 0 ? static_cast<std::uint32_t>(static_cast<std::int32_t>(n))
                 : static_cast<std::uint32_t>(n);
}

/// world.spawn_body's rows and legend: the cells, row by row, 0 for air.
std::vector<MaterialId> body_cells(const World &world, const Arguments &a, const sol::table &rows,
                                   const sol::table &legend, int &width, int &height)
{
    std::vector<std::string> lines;
    for (std::size_t i = 1; i <= rows.size(); ++i) {
        const sol::object row = rows[i];
        if (row.get_type() != sol::type::string)
            a.fail("rows[" + std::to_string(i) + "] must be a string");
        lines.push_back(row.as<std::string>());
    }
    if (lines.empty())
        a.fail("rows must have at least one row");
    width = 0;
    for (const std::string &line : lines)
        width = std::max(width, static_cast<int>(line.size()));
    height = static_cast<int>(lines.size());
    if (width > 1024 || height > 1024)
        a.fail("a body is at most 1024 cells each way");
    std::vector<MaterialId> cells(static_cast<std::size_t>(width) * lines.size(), 0);
    for (std::size_t y = 0; y < lines.size(); ++y) {
        for (std::size_t x = 0; x < lines[y].size(); ++x) {
            const char c = lines[y][x];
            if (c == ' ')
                continue;
            const sol::object name = legend[std::string(1, c)];
            if (name.get_type() != sol::type::string) {
                a.fail("rows[" + std::to_string(y + 1) + "] has \"" + std::string(1, c)
                       + "\", which the legend doesn't name");
            }
            cells[y * static_cast<std::size_t>(width) + x] =
                    a.material(world, name.as<std::string>());
        }
    }
    return cells;
}

sol::object body_table(sol::this_state state, const BodyState &b)
{
    sol::state_view lua(state);
    sol::table t = lua.create_table();
    t["x"] = b.x;
    t["y"] = b.y;
    t["angle"] = b.angle;
    t["vx"] = b.vx;
    t["vy"] = b.vy;
    t["spin"] = b.spin;
    t["cells"] = b.cells;
    t["mass"] = b.mass;
    t["awake"] = b.awake;
    t["character"] = b.character;
    t["category"] = b.category;
    return t;
}

sol::object character_table(sol::this_state state, const World &world, const CharacterState &c)
{
    sol::state_view lua(state);
    sol::table t = lua.create_table();
    sol::table touching = lua.create_table();
    for (const auto &[material, count] : c.touching)
        touching[world.materials()[material].name] = count;
    t["touching"] = touching;
    t["x"] = c.x;
    t["y"] = c.y;
    t["vx"] = c.vx;
    t["vy"] = c.vy;
    t["throttle"] = c.throttle;
    t["on_ground"] = c.on_ground;
    t["rising"] = c.rising;
    t["submerged"] = c.submerged;
    t["facing"] = c.facing;
    t["feet_x"] = c.feet_x; // design 0062, D3
    t["feet_y"] = c.feet_y;
    if (!c.figure.empty())
        t["figure"] = c.figure;
    if (!c.animation.empty()) {
        t["animation"] = c.animation;
        t["frame"] = c.frame;
    }
    return t;
}

/// world.spawn_character's table: the material by name, and the rest as CharacterDef's
/// defaults where left out.
CharacterDef character_def(const World &world, const Arguments &a, const sol::table &t)
{
    CharacterDef def;
    const sol::object material = t["material"];
    if (material.get_type() != sol::type::string)
        a.fail("def.material must be a material's name");
    def.material = a.material(world, material.as<std::string>());
    def.width = a.whole_field(t, "width", def.width);
    def.height = a.whole_field(t, "height", def.height);
    def.step = a.whole_field(t, "step", def.step);
    def.max_speed = static_cast<float>(a.field(t, "max_speed", 1e6, def.max_speed));
    def.jump_speed = static_cast<float>(a.field(t, "jump_speed", 1e6, def.jump_speed));
    def.air_steer = static_cast<float>(a.field(t, "air_steer", 1, def.air_steer));
    def.levitate_speed = static_cast<float>(a.field(t, "levitate_speed", 1e6, def.levitate_speed));
    const sol::object figure = t["figure"];
    if (figure.get_type() != sol::type::lua_nil) {
        if (figure.get_type() != sol::type::string)
            a.fail("def.figure must be a figure's name");
        def.figure = figure.as<std::string>();
    }
    return def;
}

double id_number(BodyId id)
{
    return static_cast<double>(static_cast<std::uint32_t>(id));
}

void bind_tools(sol::table &t, World *w);
void bind_cells(sol::table &t, const World *w);
void bind_saves(sol::table &t, World *w, SavedWorlds &saves);
void bind_coatings(sol::table &t, World *w);
void bind_back(sol::table &t, World *w);
void bind_particles(sol::table &t, World *w);
void bind_sight(sol::table &t, World *w);
void bind_triggers(sol::table &t, World *w);
void bind_effects(sol::table &t, World *w);
void bind_characters(sol::table &t, World *w);

} // namespace

namespace {

/// A timing mark for `sonde marks` (design 0064, D2): nothing without Sonde, and no time
/// back to the script, so a game can't come to depend on it. The strings go as C strings:
/// without Sonde, MOTE_MARK takes only their sizeof.
void take_mark(const Arguments &a, int count, const World &w)
{
    const std::string name = a.string(0, "name");
    if (count == 1 || a.nil(1)) {
        MOTE_MARK(name.c_str(), w.tick());
        return;
    }
    const sol::object id = a.object(1);
    if (id.get_type() == sol::type::string) {
        const std::string text = id.as<std::string>();
        MOTE_MARK(name.c_str(), text.c_str());
    } else if (id.get_type() == sol::type::number) {
        const double n = id.as<double>();
        if (std::floor(n) != n || n < 0 || n > 9'007'199'254'740'992.0)
            a.fail("id must be a string or a whole number of 0 or more");
        MOTE_MARK(name.c_str(), static_cast<std::uint64_t>(n));
    } else {
        a.fail("id must be a string or a whole number, not " + a.type_of(1));
    }
}

void bind_mark(sol::state_view lua, const World *w)
{
    lua.set_function(
            "mark",
            bound_between("mark", 1, 2, [w](const Arguments &a, sol::this_state, int count) {
                take_mark(a, count, *w);
            }));
}

/// A name Dear ImGui makes an id from: a window's title, a button's label, a tab's. Dear
/// ImGui asserts on an empty one, and a NUL would cut it short (design 0073).
std::string imgui_name(const Arguments &a, const std::string &value, const char *what)
{
    if (value.empty() || value.find('\0') != std::string::npos)
        a.fail(std::string(what) + " must not be empty, or hold a NUL");
    return value;
}

/// ui.tabs' labels: a list of strings, at least one.
std::vector<std::string> tab_labels(const Arguments &a)
{
    const sol::object list = a.object(1);
    if (list.get_type() != sol::type::table)
        a.fail("labels must be a list of strings");
    std::vector<std::string> labels;
    const sol::table t = list.as<sol::table>();
    for (std::size_t i = 1; i <= t.size(); ++i) {
        const sol::object label = t[i];
        if (label.get_type() != sol::type::string)
            a.fail("labels must be a list of strings");
        labels.push_back(imgui_name(a, label.as<std::string>(), "a tab's label"));
    }
    if (labels.empty())
        a.fail("labels must name at least one tab");
    return labels;
}

/// Draws the tab bar, `select` shown if it names a tab, and gives the label shown: before
/// Dear ImGui has drawn the bar once, the first.
std::string tab_bar(const std::string &id, const std::vector<std::string> &labels,
                    const std::string &select)
{
    std::string shown;
    if (ImGui::BeginTabBar(id.c_str())) {
        for (const std::string &label : labels) {
            const ImGuiTabItemFlags item_flags =
                    label == select ? ImGuiTabItemFlags_SetSelected : 0;
            if (ImGui::BeginTabItem(label.c_str(), nullptr, item_flags)) {
                shown = label;
                ImGui::EndTabItem();
            }
        }
        ImGui::EndTabBar();
    }
    return shown.empty() ? labels.front() : shown;
}

} // namespace

void bind_world(sol::state_view lua, World &world, SavedWorlds &saves)
{
    World *const w = &world;
    sol::table t = lua.create_named_table("world");
    using A = const Arguments &;
    using S = sol::this_state;

    t.set_function("width", bound("world.width", 0, [w](A, S) { return w->width(); }));
    t.set_function("height", bound("world.height", 0, [w](A, S) { return w->height(); }));
    t.set_function("tick",
                   bound("world.tick", 0, [w](A, S) { return static_cast<double>(w->tick()); }));
    t.set_function("seed",
                   bound("world.seed", 0, [w](A, S) { return static_cast<double>(w->seed()); }));
    t.set_function("gravity", bound("world.gravity", 0, [](A, S) { return World::gravity(); }));

    bind_cells(t, w);
    t.set_function("spawn_circle", bound("world.spawn_circle", 4, [w](A a, S) {
                       const int x = a.integer(0, "x");
                       const int y = a.integer(1, "y");
                       const int radius = a.integer(2, "radius");
                       const MaterialId material = a.material(*w, 3);
                       a.guard([&] { w->spawn_circle(x, y, radius, material); });
                   }));
    t.set_function("carve_circle", bound("world.carve_circle", 3, [w](A a, S) {
                       const int x = a.integer(0, "x");
                       const int y = a.integer(1, "y");
                       const int radius = a.integer(2, "radius");
                       a.guard([&] { w->carve_circle(x, y, radius); });
                   }));
    t.set_function("fill_rect", bound("world.fill_rect", 5, [w](A a, S) {
                       const int x0 = a.integer(0, "x0");
                       const int y0 = a.integer(1, "y0");
                       const int x1 = a.integer(2, "x1");
                       const int y1 = a.integer(3, "y1");
                       const MaterialId material = a.material(*w, 4);
                       a.guard([&] { w->fill_rect(x0, y0, x1, y1, material); });
                   }));
    bind_coatings(t, w); // and the back layer's
    bind_particles(t, w);
    // A new floor starts from an empty world (design 0011, implementation notes); a new
    // place, from one of its own size (design 0048, D1).
    t.set_function("clear", bound_between("world.clear", 0, 2, [w](A a, S, int count) {
                       if (count == 0) {
                           w->clear();
                           return;
                       }
                       if (count == 1)
                           a.fail("takes no size, or chunks_x and chunks_y");
                       const int cx = a.integer(0, "chunks_x");
                       const int cy = a.integer(1, "chunks_y");
                       a.guard([&] { w->clear(cx, cy); });
                   }));
    t.set_function("chunks_x", bound("world.chunks_x", 0, [w](A, S) { return w->chunks_x(); }));
    t.set_function("chunks_y", bound("world.chunks_y", 0, [w](A, S) { return w->chunks_y(); }));
    bind_saves(t, w, saves);

    t.set_function("spawn_box", bound("world.spawn_box", 5, [w](A a, S) {
                       const int x = a.integer(0, "x");
                       const int y = a.integer(1, "y");
                       const int width = a.integer(2, "width");
                       const int height = a.integer(3, "height");
                       const MaterialId material = a.material(*w, 4);
                       return id_number(a.guard(
                               [&] { return w->spawn_box(x, y, width, height, material); }));
                   }));
    t.set_function("spawn_ball", bound("world.spawn_ball", 4, [w](A a, S) {
                       const int x = a.integer(0, "x");
                       const int y = a.integer(1, "y");
                       const int radius = a.integer(2, "radius");
                       const MaterialId material = a.material(*w, 3);
                       return id_number(
                               a.guard([&] { return w->spawn_ball(x, y, radius, material); }));
                   }));
    t.set_function("spawn_body", bound("world.spawn_body", 4, [w](A a, S) {
                       const int x = a.integer(0, "x");
                       const int y = a.integer(1, "y");
                       int width = 0;
                       int height = 0;
                       const std::vector<MaterialId> cells = body_cells(
                               *w, a, a.table(2, "rows"), a.table(3, "legend"), width, height);
                       return id_number(
                               a.guard([&] { return w->spawn_body(x, y, width, height, cells); }));
                   }));
    t.set_function("body_at", bound("world.body_at", 2, [w](A a, S) {
                       return id_number(w->body_at(a.integer(0, "x"), a.integer(1, "y")));
                   }));
    t.set_function("body", bound("world.body", 1, [w](A a, S state) -> sol::object {
                       const std::optional<BodyState> b = w->body(a.body(0, "id"));
                       if (!b)
                           return sol::lua_nil;
                       return body_table(state, *b);
                   }));
    t.set_function("push_body", bound("world.push_body", 3, [w](A a, S) {
                       const BodyId id = a.body(0, "id");
                       const auto ix = static_cast<float>(a.number(1, "ix", 1e9));
                       const auto iy = static_cast<float>(a.number(2, "iy", 1e9));
                       return w->push_body(id, ix, iy);
                   }));
    t.set_function("move_body", bound("world.move_body", 3, [w](A a, S) {
                       const BodyId id = a.body(0, "id");
                       const auto x = static_cast<float>(a.number(1, "x", 1e9));
                       const auto y = static_cast<float>(a.number(2, "y", 1e9));
                       return w->move_body(id, x, y);
                   }));

    bind_characters(t, w);
    bind_tools(t, w);
    bind_sight(t, w);
    bind_triggers(t, w);
    bind_effects(t, w);
    bind_mark(lua, w);
}

namespace {

/// world's functions for impacts, breaking and cutting (design 0009, D3 to D5).
/// What is in the cells: a cell's material and its state, and how many cells of a material.
namespace {

/// world.count's options, argument i (design 0074, D3): `loose` leaves out the cells of
/// bodies.
World::Count count_options(const Arguments &a, int i)
{
    World::Count c = World::Count::all;
    for (const auto &[key, value] : a.table(i, "options")) {
        if (key.get_type() != sol::type::string || key.as<std::string>() != "loose")
            a.fail("options has one field, loose");
        if (value.get_type() != sol::type::boolean)
            a.fail("options.loose must be a boolean");
        if (value.as<bool>())
            c = World::Count::loose;
    }
    return c;
}

} // namespace

void bind_cells(sol::table &t, const World *w)
{
    using A = const Arguments &;
    using S = sol::this_state;
    t.set_function(
            "material_at", bound("world.material_at", 2, [w](A a, S) {
                return w->materials()[w->material_at(a.integer(0, "x"), a.integer(1, "y"))].name;
            }));
    // Whether the cell is solid, powder, liquid or gas, by its material: what a throw's arc
    // stops at (design 0058, D9). Air outside the world, which is a gas.
    t.set_function("state_at", bound("world.state_at", 2, [w](A a, S) {
                       constexpr std::array<const char *, 4> states = { "solid", "powder", "liquid",
                                                                        "gas" };
                       const MaterialDef &m =
                               w->materials()[w->material_at(a.integer(0, "x"), a.integer(1, "y"))];
                       return std::string(states.at(static_cast<std::size_t>(m.state)));
                   }));
    // world.count(material) counts the whole world; world.count(x, y, radius, material)
    // within a circle.
    t.set_function("count", [w](S state, const sol::variadic_args &args) {
        const Arguments a(state, "world.count", args);
        const auto which = [&a](int i) { return count_options(a, i); };
        const int n = static_cast<int>(args.size());
        if (n == 1 || n == 2) {
            const MaterialId m = a.material(*w, 0);
            return static_cast<double>(w->count(m, n == 2 ? which(1) : World::Count::all));
        }
        if (n != 4 && n != 5)
            a.fail("takes 1, 2, 4 or 5 arguments, not " + std::to_string(n));
        const int x = a.integer(0, "x");
        const int y = a.integer(1, "y");
        const int radius = a.integer(2, "radius");
        const MaterialId m = a.material(*w, 3);
        return static_cast<double>(
                w->count(x, y, radius, m, n == 5 ? which(4) : World::Count::all));
    });
}

void bind_tools(sol::table &t, World *w)
{
    using A = const Arguments &;
    using S = sol::this_state;
    // Heat (design 0080, D9): a cell's temperature, heat added round a place, and the open
    // air's temperature, in degrees Celsius.
    t.set_function("temperature", bound("world.temperature", 2, [w](A a, S) {
                       return static_cast<double>(
                               w->temperature_at(a.integer(0, "x"), a.integer(1, "y")));
                   }));
    t.set_function("heat", bound("world.heat", 4, [w](A a, S) {
                       const int x = a.integer(0, "x");
                       const int y = a.integer(1, "y");
                       const int radius = a.integer(2, "radius");
                       if (radius < 0 || radius > 1000)
                           a.fail("radius must be from 0 to 1000");
                       w->heat(x, y, radius, static_cast<float>(a.number(3, "degrees", 100000)));
                   }));
    t.set_function("ambient_temperature", bound("world.ambient_temperature", 0, [w](A, S) {
                       return static_cast<double>(w->ambient_temperature());
                   }));
    t.set_function("set_ambient_temperature",
                   bound("world.set_ambient_temperature", 1, [w](A a, S) {
                       const double degrees = a.number(0, "degrees", 100000);
                       if (degrees < absolute_zero)
                           a.fail("degrees must be -273.15 or more");
                       w->set_ambient_temperature(static_cast<float>(degrees));
                   }));
    t.set_function("watch_hits", bound("world.watch_hits", 2, [w](A a, S) {
                       const BodyId id = a.body(0, "id");
                       const auto speed = static_cast<float>(a.number(1, "speed", 1e6));
                       return a.guard([&] { return w->watch_hits(id, speed); });
                   }));
    t.set_function("shatter_body", bound("world.shatter_body", 1, [w](A a, S) {
                       return w->shatter_body(a.body(0, "id"));
                   }));
    t.set_function("remove_body", bound("world.remove_body", 1, [w](A a, S) {
                       return w->remove_body(a.body(0, "id"));
                   }));
    t.set_function("bodies_in", bound("world.bodies_in", 3, [w](A a, S state) {
                       const std::vector<BodyId> found = w->bodies_in(
                               a.integer(0, "x"), a.integer(1, "y"), a.integer(2, "radius"));
                       sol::table ids = sol::state_view(state).create_table(
                               static_cast<int>(found.size()), 0);
                       for (std::size_t i = 0; i < found.size(); ++i)
                           ids[i + 1] = id_number(found[i]);
                       return ids;
                   }));
    t.set_function("cut_circle", bound("world.cut_circle", 3, [w](A a, S) {
                       w->cut_circle(a.integer(0, "x"), a.integer(1, "y"), a.integer(2, "radius"));
                   }));
}

/// Lines of sight (design 0013, D3).
void bind_sight(sol::table &t, World *w)
{
    using A = const Arguments &;
    using S = sol::this_state;
    t.set_function("cast", bound_between("world.cast", 4, 5, [w](A a, S state, int count) {
                       CastFilter filter;
                       if (count == 5) {
                           const sol::table f = a.table(4, "filter");
                           filter.mask = category_bits(
                                   a, a.field(f, "mask", 4'294'967'295.0, 4'294'967'295.0), "mask");
                           const double through = a.field(f, "through", 4'294'967'295.0, 0);
                           if (std::floor(through) != through || through < 0)
                               a.fail("through must be a body's id: a whole number, 0 for none");
                           filter.through = BodyId{ static_cast<std::uint32_t>(through) };
                       }
                       const std::optional<CastHit> h =
                               w->cast(a.integer(0, "x0"), a.integer(1, "y0"), a.integer(2, "x1"),
                                       a.integer(3, "y1"), filter);
                       sol::variadic_results out;
                       if (h) {
                           out.push_back(sol::make_object(state, h->x));
                           out.push_back(sol::make_object(state, h->y));
                           out.push_back(sol::make_object(state, w->materials()[h->material].name));
                           out.push_back(sol::make_object(state, id_number(h->body)));
                       } else {
                           out.push_back(sol::make_object(state, sol::lua_nil));
                       }
                       return out;
                   }));
    t.set_function("set_category", bound("world.set_category", 2, [w](A a, S) {
                       const BodyId id = a.body(0, "id");
                       return w->set_category(
                               id, category_bits(a, a.number(1, "bits", 4'294'967'295.0), "bits"));
                   }));
}

TriggerId trigger_id(const Arguments &a, int i)
{
    const double n = a.number(i, "id", 4'294'967'295.0);
    if (std::floor(n) != n || n < 0)
        a.fail("id must be a trigger's id: a whole number");
    return TriggerId{ static_cast<std::uint32_t>(n) };
}

/// world.add_trigger's table: x0, y0, x1, y1, or x, y, radius; mask, materials, at_least.
TriggerDef trigger_def(const World &world, const Arguments &a, const sol::table &t)
{
    TriggerDef def;
    const sol::object radius = t["radius"];
    if (radius.get_type() != sol::type::lua_nil) {
        def.x0 = a.whole_field(t, "x", 0);
        def.y0 = a.whole_field(t, "y", 0);
        def.x1 = def.x0;
        def.y1 = def.y0;
        def.radius = a.whole_field(t, "radius", 0);
        if (def.radius < 1)
            a.fail("radius must be 1 or more");
    } else {
        for (const char *name : { "x0", "y0", "x1", "y1" }) {
            const sol::object corner = t[name];
            if (corner.get_type() == sol::type::lua_nil) {
                a.fail(std::string("a trigger needs x0, y0, x1 and y1, or x, y and radius: no ")
                       + name);
            }
        }
        def.x0 = a.whole_field(t, "x0", 0);
        def.y0 = a.whole_field(t, "y0", 0);
        def.x1 = a.whole_field(t, "x1", 0);
        def.y1 = a.whole_field(t, "y1", 0);
    }
    def.mask = category_bits(a, a.field(t, "mask", 4'294'967'295.0, def.mask), "mask");
    const sol::object materials = t["materials"];
    if (materials.get_type() != sol::type::lua_nil) {
        if (materials.get_type() != sol::type::table)
            a.fail("materials must be a table of names");
        const sol::table names = materials.as<sol::table>();
        for (std::size_t i = 1; i <= names.size(); ++i) {
            const sol::object name = names[i];
            if (name.get_type() != sol::type::string)
                a.fail("materials must be a table of names");
            def.materials.push_back(a.material(world, name.as<std::string>()));
        }
    }
    const double at_least = a.field(t, "at_least", 4'294'967'295.0, 1);
    if (std::floor(at_least) != at_least || at_least < 1)
        a.fail("at_least must be a whole number, 1 or more");
    def.at_least = static_cast<std::uint32_t>(at_least);
    return def;
}

/// Trigger volumes (design 0039).
void bind_triggers(sol::table &t, World *w)
{
    using A = const Arguments &;
    using S = sol::this_state;
    t.set_function("add_trigger", bound("world.add_trigger", 1, [w](A a, S) {
                       const TriggerDef def = trigger_def(*w, a, a.table(0, "def"));
                       return static_cast<double>(static_cast<std::uint32_t>(
                               a.guard([&] { return w->add_trigger(def); })));
                   }));
    t.set_function("move_trigger", bound("world.move_trigger", 3, [w](A a, S) {
                       return w->move_trigger(trigger_id(a, 0), a.integer(1, "x"),
                                              a.integer(2, "y"));
                   }));
    t.set_function("remove_trigger", bound("world.remove_trigger", 1, [w](A a, S) {
                       return w->remove_trigger(trigger_id(a, 0));
                   }));
    t.set_function("trigger", bound("world.trigger", 1, [w](A a, S state) -> sol::object {
                       const std::optional<TriggerState> s = w->trigger(trigger_id(a, 0));
                       if (!s)
                           return sol::lua_nil;
                       sol::state_view lua(state);
                       sol::table bodies = lua.create_table(static_cast<int>(s->bodies.size()), 0);
                       for (std::size_t i = 0; i < s->bodies.size(); ++i)
                           bodies[i + 1] = id_number(s->bodies[i]);
                       sol::table out = lua.create_table(0, 4);
                       out["bodies"] = bodies;
                       out["count"] = s->count;
                       out["filled"] = s->filled;
                       if (s->def.radius > 0) {
                           out["x"] = s->def.x0;
                           out["y"] = s->def.y0;
                           out["radius"] = s->def.radius;
                       } else {
                           out["x0"] = s->def.x0;
                           out["y0"] = s->def.y0;
                           out["x1"] = s->def.x1;
                           out["y1"] = s->def.y1;
                       }
                       return out;
                   }));
}

/// Reads an effect's table into an EffectDef (design 0040, D2), naming where a mistake is:
/// "part 2, explode: radius must be a number".
class EffectReader
{
public:
    EffectReader(const Arguments &a, const World &world) : m_a(a), m_world(world) { }

    std::vector<EffectPart> parts(const sol::object &value, const std::string &where,
                                  bool trail) const
    {
        if (value.get_type() != sol::type::table)
            fail(where, "must be a list of parts");
        const sol::table list = value.as<sol::table>();
        std::vector<EffectPart> out;
        const std::size_t n = list.size();
        for (std::size_t i = 1; i <= n; ++i) {
            const std::string at = (where.empty() ? std::string() : where + ", ")
                    + (trail ? "trail part " : "part ") + std::to_string(i);
            const sol::object part = list[i];
            if (part.get_type() != sol::type::table)
                fail(at, "must be a table");
            out.push_back(this->part(part.as<sol::table>(), at));
        }
        return out;
    }

private:
    [[noreturn]] void fail(const std::string &where, const std::string &problem) const
    {
        m_a.fail(where.empty() ? problem : where + ": " + problem);
    }

    /// Fails for a key that isn't one of `known`, so a misspelt field isn't quietly unused.
    void only(const sol::table &t, std::initializer_list<std::string_view> known,
              const std::string &where) const
    {
        for (const auto &[key, value] : t) {
            if (key.get_type() != sol::type::string)
                fail(where, "has a field that isn't a name");
            const std::string name = key.as<std::string>();
            if (std::ranges::find(known, name) == known.end())
                fail(where, "has no field \"" + name + "\"");
        }
    }

    double number(const sol::table &t, const char *name, double fallback,
                  const std::string &where) const
    {
        const sol::object value = t[name];
        if (value.get_type() == sol::type::lua_nil)
            return fallback;
        if (value.get_type() != sol::type::number)
            fail(where, std::string(name) + " must be a number");
        const double n = value.as<double>();
        if (std::isnan(n))
            fail(where, std::string(name) + " must be a number");
        return n;
    }

    float real(const sol::table &t, const char *name, double fallback,
               const std::string &where) const
    {
        return static_cast<float>(number(t, name, fallback, where));
    }

    int whole(const sol::table &t, const char *name, int fallback, const std::string &where) const
    {
        const double n = number(t, name, fallback, where);
        if (std::floor(n) != n || std::fabs(n) > 1'000'000)
            fail(where, std::string(name) + " must be a whole number");
        return static_cast<int>(n);
    }

    bool flag(const sol::table &t, const char *name, bool fallback, const std::string &where) const
    {
        const sol::object value = t[name];
        if (value.get_type() == sol::type::lua_nil)
            return fallback;
        if (value.get_type() != sol::type::boolean)
            fail(where, std::string(name) + " must be a boolean");
        return value.as<bool>();
    }

    std::string name(const sol::object &value, const char *what, const std::string &where) const
    {
        if (value.get_type() != sol::type::string)
            fail(where, std::string(what) + " must be a string");
        return value.as<std::string>();
    }

    std::string text(const sol::table &t, const char *field, const std::string &where) const
    {
        const sol::object value = t[field];
        if (value.get_type() == sol::type::lua_nil)
            return { };
        return name(value, field, where);
    }

    MaterialId material(const sol::object &value, const char *what, const std::string &where) const
    {
        const std::string n = name(value, what, where);
        if (!m_world.materials().contains(n))
            fail(where, "no material \"" + n + "\"");
        return m_world.materials().id(n);
    }

    std::vector<MaterialId> materials(const sol::table &t, const char *field,
                                      const std::string &where) const
    {
        std::vector<MaterialId> out;
        const sol::object value = t[field];
        if (value.get_type() == sol::type::lua_nil)
            return out;
        if (value.get_type() != sol::type::table)
            fail(where, std::string(field) + " must be a list of materials");
        const sol::table list = value.as<sol::table>();
        for (std::size_t i = 1; i <= list.size(); ++i)
            out.push_back(material(list[i], field, where));
        return out;
    }

    sol::table table(const sol::object &value, const std::string &where) const
    {
        if (value.get_type() != sol::type::table)
            fail(where, "must be a table");
        return value.as<sol::table>();
    }

    Colour colour(const sol::table &t, const std::string &where, Colour fallback) const
    {
        const sol::object value = t["colour"];
        if (value.get_type() == sol::type::lua_nil)
            return fallback;
        const std::string at = where + ", colour";
        const sol::table c = table(value, at);
        only(c, { "r", "g", "b" }, at);
        return { real(c, "r", 0, at), real(c, "g", 0, at), real(c, "b", 0, at) };
    }

    /// Which of the actions the part's table has: one, and only one.
    std::string_view action_of(const sol::table &t, const std::string &where) const
    {
        static constexpr std::array<std::string_view, 9> actions = {
            "explode", "spawn", "carve", "emit", "light", "push", "projectile", "effect", "signal"
        };
        std::string_view action;
        for (const std::string_view a : actions) {
            const sol::object value = t[a];
            if (value.get_type() == sol::type::lua_nil)
                continue;
            if (!action.empty())
                fail(where, "has both " + std::string(action) + " and " + std::string(a));
            action = a;
        }
        if (action.empty()) {
            fail(where,
                 "needs one of explode, spawn, carve, emit, light, push, projectile, "
                 "effect or signal");
        }
        return action;
    }

    EffectPart part(const sol::table &t, const std::string &where) const
    {
        const std::string_view action = action_of(t, where);
        only(t, { action, "at", "every", "times", "chance" }, where);
        EffectPart part;
        part.at = whole(t, "at", 0, where);
        part.every = whole(t, "every", 0, where);
        part.times = whole(t, "times", 1, where);
        part.chance = real(t, "chance", 1, where);
        const sol::object value = t[action];
        const std::string at = where + ", " + std::string(action);
        // `effect = "name"` and `signal = "name"`, for short.
        if (action == "signal" && value.get_type() == sol::type::string) {
            part.action = SignalPart{ value.as<std::string>() };
        } else if (action == "effect" && value.get_type() == sol::type::string) {
            part.action = PlayPart{ .name = value.as<std::string>() };
        } else {
            part.action = this->action(action, table(value, at), at);
        }
        return part;
    }

    ExplodePart explosion(const sol::table &f, const std::string &at, bool carve) const
    {
        ExplodePart p;
        if (carve) {
            only(f, { "radius", "strength" }, at);
        } else {
            only(f, { "radius", "strength", "push", "throw", "throw_speed", "leave" }, at);
            p.push = real(f, "push", 0, at);
            p.throw_fraction = real(f, "throw", 0, at);
            p.throw_speed = real(f, "throw_speed", p.throw_speed, at);
            const sol::object leave = f["leave"];
            if (leave.get_type() != sol::type::lua_nil) {
                const std::string lat = at + ", leave";
                const sol::table l = table(leave, lat);
                only(l, { "material", "chance" }, lat);
                p.leave = material(l["material"], "material", lat);
                p.leave_chance = real(l, "chance", 1, lat);
            }
        }
        p.radius = real(f, "radius", p.radius, at);
        p.strength = real(f, "strength", p.strength, at);
        return p;
    }

    EffectPart::Action action(std::string_view action, const sol::table &f,
                              const std::string &at) const
    {
        if (action == "explode" || action == "carve")
            return explosion(f, at, action == "carve");
        if (action == "spawn") {
            only(f, { "material", "radius", "chance", "over" }, at);
            return SpawnPart{ .material = material(f["material"], "material", at),
                              .radius = whole(f, "radius", 0, at),
                              .chance = real(f, "chance", 1, at),
                              .over = materials(f, "over", at) };
        }
        if (action == "emit") {
            only(f, { "particle", "n", "vx", "vy", "spread" }, at);
            const std::string kind = name(f["particle"], "particle", at);
            if (!m_world.materials().contains_particle(kind))
                fail(at, "no particle \"" + kind + "\"");
            return EmitPart{ .particle = m_world.materials().particle(kind),
                             .n = whole(f, "n", 1, at),
                             .vx = real(f, "vx", 0, at),
                             .vy = real(f, "vy", 0, at),
                             .spread = real(f, "spread", 0, at) };
        }
        if (action == "light")
            return light(f, at, true);
        if (action == "push") {
            only(f, { "radius", "speed" }, at);
            return PushPart{ .radius = real(f, "radius", 8, at),
                             .speed = real(f, "speed", 30, at) };
        }
        if (action == "projectile")
            return projectile(f, at);
        if (action == "effect") {
            only(f, { "name", "count", "angle", "spread", "speed" }, at);
            return PlayPart{ .name = name(f["name"], "name", at),
                             .count = whole(f, "count", 1, at),
                             .angle = real(f, "angle", 0, at),
                             .spread = real(f, "spread", 0, at),
                             .speed = real(f, "speed", 0, at) };
        }
        only(f, { "name" }, at);
        return SignalPart{ name(f["name"], "name", at) };
    }

    LightPart light(const sol::table &f, const std::string &at, bool timed) const
    {
        if (timed) {
            only(f, { "colour", "radius", "ticks", "fade" }, at);
        } else {
            only(f, { "colour", "radius" }, at);
        }
        LightPart p;
        p.colour = colour(f, at, p.colour);
        p.radius = real(f, "radius", p.radius, at);
        if (timed) {
            p.ticks = whole(f, "ticks", p.ticks, at);
            p.fade = flag(f, "fade", p.fade, at);
        }
        return p;
    }

    ProjectilePart projectile(const sol::table &f, const std::string &at) const
    {
        only(f,
             { "speed", "angle", "spread", "gravity", "drag", "lifetime", "bounces", "bounce",
               "liquids", "through", "light", "trail", "on_hit", "on_end" },
             at);
        ProjectilePart p;
        p.speed = real(f, "speed", 0, at);
        p.angle = real(f, "angle", 0, at);
        p.spread = real(f, "spread", 0, at);
        p.gravity = real(f, "gravity", 0, at);
        p.drag = real(f, "drag", 0, at);
        p.lifetime = whole(f, "lifetime", p.lifetime, at);
        p.bounces = whole(f, "bounces", 0, at);
        p.bounce = real(f, "bounce", p.bounce, at);
        p.liquids = flag(f, "liquids", false, at);
        p.through = materials(f, "through", at);
        const sol::object light = f["light"];
        if (light.get_type() != sol::type::lua_nil)
            p.light = this->light(table(light, at + ", light"), at + ", light", false);
        const sol::object trail = f["trail"];
        if (trail.get_type() != sol::type::lua_nil)
            p.trail = parts(trail, at, true);
        p.on_hit = text(f, "on_hit", at);
        p.on_end = text(f, "on_end", at);
        return p;
    }

    const Arguments &m_a;
    const World &m_world;
};

EffectId effect_id(const Arguments &a, int i)
{
    const double n = a.number(i, "id", 4'294'967'295.0);
    if (std::floor(n) != n || n < 0)
        a.fail("id must be an effect's id: a whole number");
    return EffectId{ static_cast<std::uint32_t>(n) };
}

/// world.define_figure's table (design 0043, D3): frames as rows of characters with a legend
/// of materials, and animations over them by name. Frames and animations are kept in the
/// order of their names, so a figure doesn't depend on the order Lua walks a table in.
class FigureReader
{
public:
    FigureReader(const Arguments &a, const World &world) : m_a(a), m_world(world) { }

    FigureDef read(const sol::table &t) const
    {
        only(t, { "width", "height", "legend", "frames", "animations" }, "def");
        FigureDef def;
        def.width = m_a.whole_field(t, "width", 0);
        def.height = m_a.whole_field(t, "height", 0);
        if (def.width < 1 || def.height < 1 || def.width > 256 || def.height > 256)
            m_a.fail("def.width and def.height must be from 1 to 256");
        const sol::table legend = table(t["legend"], "def.legend");
        for (const auto &[name, rows] : sorted(table(t["frames"], "def.frames"), "def.frames"))
            def.frames.push_back(frame(name, rows, legend, def));
        for (const auto &[name, value] :
             sorted(table(t["animations"], "def.animations"), "def.animations")) {
            def.animations.push_back(animation(name, value));
        }
        return def;
    }

private:
    const Arguments &m_a;
    const World &m_world;

    sol::table table(const sol::object &value, const std::string &where) const
    {
        if (value.get_type() != sol::type::table)
            m_a.fail(where + " must be a table");
        return value.as<sol::table>();
    }

    void only(const sol::table &t, std::initializer_list<std::string_view> known,
              const std::string &where) const
    {
        for (const auto &[key, value] : t) {
            const std::string name =
                    key.get_type() == sol::type::string ? key.as<std::string>() : "";
            if (std::ranges::find(known, name) == known.end()) {
                std::string problem = where;
                problem += " has no field \"" + name + "\"";
                m_a.fail(problem);
            }
        }
    }

    /// A table's entries by name, in the order of the names.
    std::vector<std::pair<std::string, sol::object>> sorted(const sol::table &t,
                                                            const std::string &where) const
    {
        std::vector<std::pair<std::string, sol::object>> out;
        for (const auto &[key, value] : t) {
            if (key.get_type() != sol::type::string)
                m_a.fail(where + " must be keyed by name");
            out.emplace_back(key.as<std::string>(), value);
        }
        std::ranges::sort(out, { }, &std::pair<std::string, sol::object>::first);
        return out;
    }

    FigureFrame frame(const std::string &name, const sol::object &value, const sol::table &legend,
                      const FigureDef &def) const
    {
        const std::string where = "frame \"" + name + "\"";
        const sol::table rows = table(value, where);
        if (std::cmp_not_equal(rows.size(), def.height)) {
            m_a.fail(where + " has " + std::to_string(rows.size()) + " rows, not "
                     + std::to_string(def.height));
        }
        FigureFrame frame{ name,
                           std::vector<MaterialId>(static_cast<std::size_t>(def.width)
                                                   * static_cast<std::size_t>(def.height)) };
        for (int y = 0; y < def.height; ++y) {
            const sol::object row = rows[y + 1];
            const std::string at = where + " row " + std::to_string(y + 1);
            if (row.get_type() != sol::type::string)
                m_a.fail(at + " must be a string");
            const std::string text = row.as<std::string>();
            if (std::cmp_not_equal(text.size(), def.width)) {
                m_a.fail(at + " is " + std::to_string(text.size()) + " wide, not "
                         + std::to_string(def.width));
            }
            for (int x = 0; x < def.width; ++x) {
                const char c = text[static_cast<std::size_t>(x)];
                if (c == ' ')
                    continue;
                const sol::object material = legend[std::string(1, c)];
                if (material.get_type() != sol::type::string) {
                    m_a.fail(at + " has \"" + std::string(1, c)
                             + "\", which the legend doesn't name");
                }
                frame.cells[static_cast<std::size_t>(y * def.width + x)] =
                        m_a.material(m_world, material.as<std::string>());
            }
        }
        return frame;
    }

    FigureAnimation animation(const std::string &name, const sol::object &value) const
    {
        const std::string where = "animation \"" + name + "\"";
        const sol::table t = table(value, where);
        only(t, { "frames", "ticks", "stride", "play" }, where);
        FigureAnimation animation;
        animation.name = name;
        animation.ticks = m_a.whole_field(t, "ticks", animation.ticks);
        animation.stride = static_cast<float>(m_a.field(t, "stride", 1e6, 0));
        const sol::object play = t["play"];
        if (play.get_type() != sol::type::lua_nil) {
            const std::string how =
                    play.get_type() == sol::type::string ? play.as<std::string>() : "";
            if (how == "loop") {
                animation.play = Playback::loop;
            } else if (how == "ping_pong") {
                animation.play = Playback::ping_pong;
            } else if (how == "once") {
                animation.play = Playback::once;
            } else {
                m_a.fail(where + R"(: play must be "loop", "ping_pong" or "once")");
            }
        }
        const sol::table frames = table(t["frames"], where + ".frames");
        for (std::size_t i = 1; i <= frames.size(); ++i) {
            const sol::object step = frames[i];
            if (step.get_type() == sol::type::string) {
                animation.frames.push_back({ step.as<std::string>(), 0, { } });
                continue;
            }
            const std::string at = where + " frame " + std::to_string(i);
            const sol::table s = table(step, at);
            const sol::object frame = s[1];
            if (frame.get_type() != sol::type::string)
                m_a.fail(at + " must start with a frame's name");
            const sol::object event = s["event"];
            if (event.get_type() != sol::type::lua_nil && event.get_type() != sol::type::string)
                m_a.fail(at + ": event must be a name");
            animation.frames.push_back({ frame.as<std::string>(), m_a.whole_field(s, "ticks", 0),
                                         event.get_type() == sol::type::string
                                                 ? event.as<std::string>()
                                                 : std::string() });
        }
        return animation;
    }
};

/// Characters (design 0008, D5), and their figures (design 0043).
void bind_characters(sol::table &t, World *w)
{
    using A = const Arguments &;
    using S = sol::this_state;
    t.set_function("spawn_character", bound("world.spawn_character", 3, [w](A a, S) {
                       const int x = a.integer(0, "x");
                       const int y = a.integer(1, "y");
                       const CharacterDef def = character_def(*w, a, a.table(2, "def"));
                       return id_number(a.guard([&] { return w->spawn_character(x, y, def); }));
                   }));
    t.set_function("steer", bound_between("world.steer", 4, 5, [w](A a, S, int count) {
                       const BodyId id = a.body(0, "id");
                       const auto throttle = static_cast<float>(a.number(1, "throttle", 1));
                       const bool rise = count == 5 && a.boolean(4, "rise");
                       return w->steer(id, throttle, a.boolean(2, "jump"), a.boolean(3, "dive"),
                                       rise);
                   }));
    t.set_function("character", bound("world.character", 1, [w](A a, S state) -> sol::object {
                       const std::optional<CharacterState> c = w->character(a.body(0, "id"));
                       if (!c)
                           return sol::lua_nil;
                       return character_table(state, *w, *c);
                   }));
    // Figures (design 0043).
    t.set_function("define_figure", bound("world.define_figure", 2, [w](A a, S) {
                       const std::string name = a.string(0, "name");
                       if (name.empty())
                           a.fail("name must not be empty");
                       FigureDef def = FigureReader(a, *w).read(a.table(1, "def"));
                       a.guard([&] { w->define_figure(name, std::move(def)); });
                   }));
    t.set_function("animate", bound_between("world.animate", 1, 2, [w](A a, S, int count) {
                       const BodyId id = a.body(0, "id");
                       if (count < 2 || a.nil(1))
                           return w->animate(id, "");
                       const std::string name = a.string(1, "name");
                       if (name.empty())
                           a.fail("name must not be empty; nil gives the engine its choice back");
                       return w->animate(id, name);
                   }));
    // Equipment (design 0055, D8): a character's figure changed; nil takes it away.
    t.set_function("set_figure", bound_between("world.set_figure", 1, 2, [w](A a, S, int count) {
                       const BodyId id = a.body(0, "id");
                       if (count < 2 || a.nil(1))
                           return w->set_figure(id, "");
                       const std::string name = a.string(1, "name");
                       if (name.empty())
                           a.fail("name must not be empty; nil takes the figure away");
                       return w->set_figure(id, name);
                   }));
    t.set_function("face", bound("world.face", 2, [w](A a, S) {
                       const BodyId id = a.body(0, "id");
                       const int dir = a.integer(1, "dir");
                       if (dir != 1 && dir != -1)
                           a.fail("dir must be 1 or -1");
                       return w->face(id, dir);
                   }));
}

/// Effects (design 0040).
void bind_effects(sol::table &t, World *w)
{
    using A = const Arguments &;
    using S = sol::this_state;
    t.set_function("define_effect", bound("world.define_effect", 2, [w](A a, S) {
                       const std::string name = a.string(0, "name");
                       if (name.empty())
                           a.fail("name must not be empty");
                       EffectDef def;
                       def.parts = EffectReader(a, *w).parts(a.table(1, "def"), "", false);
                       a.guard([&] { w->define_effect(name, std::move(def)); });
                   }));
    t.set_function("play", bound_between("world.play", 3, 4, [w](A a, S, int count) {
                       const std::string name = a.string(0, "name");
                       if (w->effect_def(name) == nullptr)
                           a.fail("no effect \"" + name + "\"");
                       PlayAt at;
                       at.x = static_cast<float>(a.number(1, "x", 1'000'000));
                       at.y = static_cast<float>(a.number(2, "y", 1'000'000));
                       if (count == 4) {
                           const sol::table o = a.table(3, "opts");
                           constexpr double fastest = 1'000'000;
                           const sol::object angle = o["angle"];
                           if (angle.get_type() != sol::type::lua_nil) {
                               const double r = a.field(o, "angle", fastest, 0);
                               const double speed = a.field(o, "speed", fastest, 1);
                               at.vx = static_cast<float>(maths::cos(r) * speed);
                               at.vy = static_cast<float>(maths::sin(r) * speed);
                           } else {
                               at.vx = static_cast<float>(a.field(o, "vx", fastest, 0));
                               at.vy = static_cast<float>(a.field(o, "vy", fastest, 0));
                           }
                           const double by = a.field(o, "by", 4'294'967'295.0, 0);
                           if (std::floor(by) != by || by < 0)
                               a.fail("by must be a body's id: a whole number, 0 for none");
                           at.by = BodyId{ static_cast<std::uint32_t>(by) };
                       }
                       return static_cast<double>(static_cast<std::uint32_t>(
                               a.guard([&] { return w->play(name, at); })));
                   }));
    t.set_function("stop_effect", bound("world.stop_effect", 1, [w](A a, S) {
                       return w->stop_effect(effect_id(a, 0));
                   }));
    t.set_function("effect", bound("world.effect", 1, [w](A a, S state) -> sol::object {
                       const std::optional<EffectState> e = w->effect(effect_id(a, 0));
                       if (!e)
                           return sol::lua_nil;
                       sol::table out = sol::state_view(state).create_table(0, 5);
                       out["name"] = e->name;
                       out["x"] = e->x;
                       out["y"] = e->y;
                       out["age"] = e->age;
                       out["projectiles"] = e->projectiles;
                       return out;
                   }));
    // Where its projectiles are (design 0074, D2).
    t.set_function("projectiles", bound("world.projectiles", 1, [w](A a, S state) -> sol::object {
                       const auto list = w->projectiles(effect_id(a, 0));
                       if (!list)
                           return sol::lua_nil;
                       sol::state_view lua(state);
                       sol::table out = lua.create_table(static_cast<int>(list->size()), 0);
                       for (std::size_t i = 0; i < list->size(); ++i) {
                           const ProjectileState &p = (*list)[i];
                           out[i + 1] = lua.create_table_with("x", p.x, "y", p.y, "vx", p.vx, "vy",
                                                              p.vy, "age", p.age);
                       }
                       return out;
                   }));
}
} // namespace

void bind_ui(sol::state_view lua, UiFrame &frame)
{
    UiFrame *const f = &frame;
    sol::table t = lua.create_named_table("ui");
    using A = const Arguments &;
    using S = sol::this_state;
    // A game's panels don't take the focus, or the keys, from the world (design 0009, D6).
    // ImGui's flags are a signed int, by its design.
    // NOLINTNEXTLINE(bugprone-signed-bitwise)
    constexpr ImGuiWindowFlags flags = ImGuiWindowFlags_AlwaysAutoResize
            | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav
            | ImGuiWindowFlags_NoSavedSettings;
    const auto in_window = [f](A a) {
        if (!f->active)
            a.fail("works only in on_ui");
        if (!f->window_open)
            a.fail("call ui.window first");
    };

    t.set_function("window", bound("ui.window", 3, [f](A a, S) {
                       const std::string title = imgui_name(a, a.string(0, "title"), "title");
                       const auto x = static_cast<float>(a.number(1, "x", 100'000));
                       const auto y = static_cast<float>(a.number(2, "y", 100'000));
                       if (!f->active)
                           a.fail("works only in on_ui");
                       if (f->window_open)
                           ImGui::End();
                       ImGui::SetNextWindowPos(ImVec2(x, y), ImGuiCond_FirstUseEver);
                       ImGui::Begin(title.c_str(), nullptr, flags);
                       f->window_open = true;
                   }));
    t.set_function("text", bound("ui.text", 1, [in_window](A a, S) {
                       const std::string text = a.string(0, "text");
                       in_window(a);
                       ImGui::TextUnformatted(text.c_str());
                   }));
    t.set_function("bar", bound("ui.bar", 2, [in_window](A a, S) {
                       const std::string label = a.string(0, "label");
                       const auto fraction = static_cast<float>(a.number(1, "fraction", 1e6));
                       in_window(a);
                       ImGui::TextUnformatted(label.c_str());
                       ImGui::SameLine();
                       ImGui::ProgressBar(std::clamp(fraction, 0.0f, 1.0f), ImVec2(120, 0));
                   }));
    t.set_function("button", bound("ui.button", 1, [in_window](A a, S) {
                       const std::string label = imgui_name(a, a.string(0, "label"), "label");
                       in_window(a);
                       return ImGui::Button(label.c_str());
                   }));
    // A row of tabs (design 0064, D3): the label of the one shown, whose content the
    // script draws after it. ImGui keeps which is shown, by the bar's id; `select` shows
    // one from the script.
    t.set_function("tabs", bound_between("ui.tabs", 2, 3, [in_window](A a, S, int count) {
                       const std::string id = imgui_name(a, a.string(0, "id"), "id");
                       const std::vector<std::string> labels = tab_labels(a);
                       // A select of nil is none, as one left out.
                       const std::string select =
                               count == 3 && !a.nil(2) ? a.string(2, "select") : "";
                       in_window(a);
                       return tab_bar(id, labels, select);
                   }));
}

namespace {

/// Kept floors (design 0016, D2): the whole world, by name.
/// Coatings (design 0024, D8).
void bind_coatings(sol::table &t, World *w)
{
    using A = const Arguments &;
    using S = sol::this_state;
    t.set_function("coat", bound("world.coat", 4, [w](A a, S) {
                       const int x = a.integer(0, "x");
                       const int y = a.integer(1, "y");
                       const CoatingId coating = a.coating(*w, 2);
                       const int amount = a.integer(3, "amount");
                       bool done = false;
                       a.guard([&] { done = w->coat(x, y, coating, amount); });
                       return done;
                   }));
    t.set_function("coat_rect", bound("world.coat_rect", 6, [w](A a, S) {
                       const int x0 = a.integer(0, "x0");
                       const int y0 = a.integer(1, "y0");
                       const int x1 = a.integer(2, "x1");
                       const int y1 = a.integer(3, "y1");
                       const CoatingId coating = a.coating(*w, 4);
                       const int amount = a.integer(5, "amount");
                       std::size_t n = 0;
                       a.guard([&] { n = w->coat_rect(x0, y0, x1, y1, coating, amount); });
                       return static_cast<double>(n);
                   }));
    t.set_function("coating", bound("world.coating", 2, [w](A a, S s) {
                       const World::CoatingAt c =
                               w->coating_at(a.integer(0, "x"), a.integer(1, "y"));
                       const sol::state_view state(s);
                       sol::variadic_results out;
                       if (c.coating == 0) {
                           out.push_back(sol::make_object(state, sol::lua_nil));
                           return out;
                       }
                       out.push_back(sol::make_object(
                               state, w->materials().coatings()[c.coating - 1U].name));
                       out.push_back(sol::make_object(state, c.amount));
                       return out;
                   }));
    bind_back(t, w);
}

/// A backdrop from its table (design 0042, D6): every field checked, and a misspelt one
/// refused.
class BackdropReader
{
public:
    explicit BackdropReader(const Arguments &a) : m_a(a) { }

    Backdrop read(const sol::object &value, const std::string &where) const
    {
        if (value.get_type() != sol::type::table)
            fail(where, "must be a table");
        const sol::table t = value.as<sol::table>();
        only(t, { "image", "scroll", "at", "texel", "repeat_x", "repeat_y", "area", "tint" },
             where);
        Backdrop b;
        const sol::object image = t["image"];
        if (image.get_type() != sol::type::string)
            fail(where, "image must be a string, a PNG's path in the scripts folder");
        b.image = image.as<std::string>();
        if (const auto v = pair(t, "scroll", { "x", "y" }, where)) {
            b.scroll_x = (*v)[0].value_or(1.0f);
            b.scroll_y = (*v)[1].value_or(1.0f);
        }
        if (const auto v = pair(t, "at", { "x", "y" }, where)) {
            b.at_x = (*v)[0].value_or(0.0f);
            b.at_y = (*v)[1].value_or(0.0f);
        }
        b.texel = real(t, "texel", 1, where);
        b.repeat_x = flag(t, "repeat_x", true, where);
        b.repeat_y = flag(t, "repeat_y", false, where);
        const sol::object area = t["area"];
        if (area.get_type() != sol::type::lua_nil) {
            if (area.get_type() != sol::type::table)
                fail(where, "area must be a table { x0, y0, x1, y1 }");
            const sol::table r = area.as<sol::table>();
            const std::string at = where + ", area";
            only(r, { "x0", "y0", "x1", "y1" }, at);
            b.area = Backdrop::Area{ real(r, "x0", 0, at), real(r, "y0", 0, at),
                                     real(r, "x1", 0, at), real(r, "y1", 0, at) };
        }
        const sol::object tint = t["tint"];
        if (tint.get_type() != sol::type::lua_nil) {
            if (tint.get_type() != sol::type::table)
                fail(where, "tint must be a table { r, g, b }");
            const sol::table c = tint.as<sol::table>();
            const std::string at = where + ", tint";
            only(c, { "r", "g", "b" }, at);
            b.tint = { real(c, "r", 1, at), real(c, "g", 1, at), real(c, "b", 1, at) };
        }
        return b;
    }

private:
    [[noreturn]] void fail(const std::string &where, const std::string &problem) const
    {
        m_a.fail(where + ": " + problem);
    }

    void only(const sol::table &t, std::initializer_list<std::string_view> known,
              const std::string &where) const
    {
        for (const auto &[key, value] : t) {
            if (key.get_type() != sol::type::string)
                fail(where, "has a field that isn't a name");
            const std::string name = key.as<std::string>();
            if (std::ranges::find(known, name) == known.end())
                fail(where, "has no field \"" + name + "\"");
        }
    }

    float real(const sol::table &t, const char *name, double fallback,
               const std::string &where) const
    {
        const sol::object value = t[name];
        if (value.get_type() == sol::type::lua_nil)
            return static_cast<float>(fallback);
        if (value.get_type() != sol::type::number || !std::isfinite(value.as<double>()))
            fail(where, std::string(name) + " must be a finite number");
        return static_cast<float>(value.as<double>());
    }

    bool flag(const sol::table &t, const char *name, bool fallback, const std::string &where) const
    {
        const sol::object value = t[name];
        if (value.get_type() == sol::type::lua_nil)
            return fallback;
        if (value.get_type() != sol::type::boolean)
            fail(where, std::string(name) + " must be a boolean");
        return value.as<bool>();
    }

    /// A field `{ x, y }`, each optional; none if the field is nil.
    std::optional<std::array<std::optional<float>, 2>> pair(const sol::table &t, const char *name,
                                                            std::array<const char *, 2> keys,
                                                            const std::string &where) const
    {
        const sol::object value = t[name];
        if (value.get_type() == sol::type::lua_nil)
            return std::nullopt;
        if (value.get_type() != sol::type::table)
            fail(where, std::string(name) + " must be a table { x, y }");
        const sol::table p = value.as<sol::table>();
        const std::string at = where + ", " + name;
        only(p, { keys[0], keys[1] }, at);
        std::array<std::optional<float>, 2> out;
        for (std::size_t i = 0; i < 2; ++i) {
            if (p[keys.at(i)].get_type() != sol::type::lua_nil)
                out.at(i) = real(p, keys.at(i), 0, at);
        }
        return out;
    }

    const Arguments &m_a;
};

sol::table backdrop_table(sol::state_view state, const Backdrop &b)
{
    sol::table t = state.create_table();
    t["image"] = b.image;
    t["scroll"] = state.create_table_with("x", b.scroll_x, "y", b.scroll_y);
    t["at"] = state.create_table_with("x", b.at_x, "y", b.at_y);
    t["texel"] = b.texel;
    t["repeat_x"] = b.repeat_x;
    t["repeat_y"] = b.repeat_y;
    if (b.area) {
        t["area"] = state.create_table_with("x0", b.area->x0, "y0", b.area->y0, "x1", b.area->x1,
                                            "y1", b.area->y1);
    }
    t["tint"] = state.create_table_with("r", b.tint.r, "g", b.tint.g, "b", b.tint.b);
    return t;
}

/// The back layer and the backdrops (design 0042).
void bind_back(sol::table &t, World *w)
{
    using A = const Arguments &;
    using S = sol::this_state;
    t.set_function("paint_back", bound("world.paint_back", 5, [w](A a, S) {
                       const int x0 = a.integer(0, "x0");
                       const int y0 = a.integer(1, "y0");
                       const int x1 = a.integer(2, "x1");
                       const int y1 = a.integer(3, "y1");
                       const MaterialId material = a.material(*w, 4);
                       a.guard([&] { w->paint_back(x0, y0, x1, y1, material); });
                   }));
    t.set_function("paint_back_circle", bound("world.paint_back_circle", 4, [w](A a, S) {
                       const int x = a.integer(0, "x");
                       const int y = a.integer(1, "y");
                       const int radius = a.integer(2, "radius");
                       const MaterialId material = a.material(*w, 3);
                       a.guard([&] { w->paint_back_circle(x, y, radius, material); });
                   }));
    t.set_function("back_at", bound("world.back_at", 2, [w](A a, S) {
                       const MaterialId m = w->back_at(a.integer(0, "x"), a.integer(1, "y"));
                       return w->materials()[m].name;
                   }));
    t.set_function("coat_back", bound("world.coat_back", 4, [w](A a, S) {
                       const int x = a.integer(0, "x");
                       const int y = a.integer(1, "y");
                       const CoatingId coating = a.coating(*w, 2);
                       const int amount = a.integer(3, "amount");
                       bool done = false;
                       a.guard([&] { done = w->coat_back(x, y, coating, amount); });
                       return done;
                   }));
    t.set_function("back_coating", bound("world.back_coating", 2, [w](A a, S s) {
                       const World::CoatingAt c =
                               w->back_coating_at(a.integer(0, "x"), a.integer(1, "y"));
                       const sol::state_view state(s);
                       sol::variadic_results out;
                       if (c.coating == 0) {
                           out.push_back(sol::make_object(state, sol::lua_nil));
                           return out;
                       }
                       out.push_back(sol::make_object(
                               state, w->materials().coatings()[c.coating - 1U].name));
                       out.push_back(sol::make_object(state, c.amount));
                       return out;
                   }));
    t.set_function("set_back_shade", bound("world.set_back_shade", 1, [w](A a, S) {
                       const auto shade = static_cast<float>(a.number(0, "shade", 1));
                       a.guard([&] { w->set_back_shade(shade); });
                   }));
    t.set_function("back_shade",
                   bound("world.back_shade", 0, [w](A, S) { return w->back_shade(); }));
    t.set_function("set_backdrops", bound("world.set_backdrops", 1, [w](A a, S) {
                       const sol::table list = a.table(0, "backdrops");
                       const BackdropReader reader(a);
                       std::vector<Backdrop> backdrops;
                       for (std::size_t i = 1; i <= list.size(); ++i) {
                           backdrops.push_back(
                                   reader.read(list[i], "backdrop " + std::to_string(i)));
                       }
                       a.guard([&] { w->set_backdrops(std::move(backdrops)); });
                   }));
    t.set_function("backdrops", bound("world.backdrops", 0, [w](A, S s) {
                       sol::state_view state(s);
                       sol::table out = state.create_table();
                       for (const Backdrop &b : w->backdrops())
                           out.add(backdrop_table(state, b));
                       return out;
                   }));
}

/// Visual particles and the wind (design 0025, D9).
void bind_particles(sol::table &t, World *w)
{
    using A = const Arguments &;
    using S = sol::this_state;
    t.set_function("emit", bound_between("world.emit", 4, 5, [w](A a, S, int count) {
                       const auto x = static_cast<float>(a.number(0, "x", 1'000'000));
                       const auto y = static_cast<float>(a.number(1, "y", 1'000'000));
                       const ParticleId particle = a.particle(*w, 2);
                       const int n = a.integer(3, "n");
                       if (n < 0 || n > 65536)
                           a.fail("n must be from 0 to 65536");
                       const EmitSpeed speed = a.speed(4, count);
                       return static_cast<double>(w->emit(x, y, particle, n, speed));
                   }));
    t.set_function("emit_rect", bound_between("world.emit_rect", 6, 7, [w](A a, S, int count) {
                       const int x0 = a.integer(0, "x0");
                       const int y0 = a.integer(1, "y0");
                       const int x1 = a.integer(2, "x1");
                       const int y1 = a.integer(3, "y1");
                       const ParticleId particle = a.particle(*w, 4);
                       const float chance = a.chance(5);
                       const EmitSpeed speed = a.speed(6, count);
                       return static_cast<double>(
                               w->emit_rect(x0, y0, x1, y1, particle, chance, speed));
                   }));
    t.set_function("emit_circle", bound_between("world.emit_circle", 5, 6, [w](A a, S, int count) {
                       const int x = a.integer(0, "x");
                       const int y = a.integer(1, "y");
                       const int radius = a.integer(2, "radius");
                       const ParticleId particle = a.particle(*w, 3);
                       const float chance = a.chance(4);
                       const EmitSpeed speed = a.speed(5, count);
                       return static_cast<double>(
                               w->emit_circle(x, y, radius, particle, chance, speed));
                   }));
    t.set_function("emit_stencil",
                   bound_between("world.emit_stencil", 4, 5, [w](A a, S, int count) {
                       const int x = a.integer(0, "x");
                       const int y = a.integer(1, "y");
                       const sol::table rows = a.table(2, "rows");
                       const ParticleId particle = a.particle(*w, 3);
                       const EmitSpeed speed = a.speed(4, count);
                       std::vector<std::string> kept;
                       for (std::size_t i = 1; i <= rows.size(); ++i) {
                           const sol::object row = rows[i];
                           if (row.get_type() != sol::type::string)
                               a.fail("rows[" + std::to_string(i) + "] must be a string");
                           kept.push_back(row.as<std::string>());
                       }
                       const std::vector<std::string_view> views(kept.begin(), kept.end());
                       return static_cast<double>(w->emit_stencil(x, y, views, particle, speed));
                   }));
    t.set_function("emit_from", bound_between("world.emit_from", 7, 8, [w](A a, S, int count) {
                       const int x0 = a.integer(0, "x0");
                       const int y0 = a.integer(1, "y0");
                       const int x1 = a.integer(2, "x1");
                       const int y1 = a.integer(3, "y1");
                       const MaterialId material = a.material(*w, 4);
                       const ParticleId particle = a.particle(*w, 5);
                       const float chance = a.chance(6);
                       const EmitSpeed speed = a.speed(7, count);
                       return static_cast<double>(
                               w->emit_from(x0, y0, x1, y1, material, particle, chance, speed));
                   }));
    t.set_function("push_wind", bound("world.push_wind", 5, [w](A a, S) {
                       constexpr double far = 1'000'000;
                       const double radius = a.number(2, "radius", far);
                       if (radius < 0)
                           a.fail("radius must be 0 or more");
                       w->push_wind(static_cast<float>(a.number(0, "x", far)),
                                    static_cast<float>(a.number(1, "y", far)),
                                    static_cast<float>(radius),
                                    static_cast<float>(a.number(3, "vx", far)),
                                    static_cast<float>(a.number(4, "vy", far)));
                   }));
    t.set_function("wind_at", bound("world.wind_at", 2, [w](A a, S) {
                       const auto [vx, vy] =
                               w->wind_at(static_cast<float>(a.number(0, "x", 1'000'000)),
                                          static_cast<float>(a.number(1, "y", 1'000'000)));
                       return std::make_tuple(static_cast<double>(vx), static_cast<double>(vy));
                   }));
    // The specks in a rectangle, corners included (design 0064, D1).
    t.set_function("specks", bound("world.specks", 4, [w](A a, S s) {
                       const int x0 = a.integer(0, "x0");
                       const int y0 = a.integer(1, "y0");
                       const int x1 = a.integer(2, "x1");
                       const int y1 = a.integer(3, "y1");
                       sol::state_view lua(s);
                       sol::table list = lua.create_table();
                       const auto &kinds = w->materials().particles();
                       int n = 0;
                       for (const World::SpeckAt &at : w->specks()) {
                           const auto cx = static_cast<int>(std::floor(at.x));
                           const auto cy = static_cast<int>(std::floor(at.y));
                           if (cx < std::min(x0, x1) || cx > std::max(x0, x1)
                               || cy < std::min(y0, y1) || cy > std::max(y0, y1))
                               continue;
                           sol::table speck = lua.create_table();
                           speck["x"] = at.x;
                           speck["y"] = at.y;
                           speck["vx"] = at.vx;
                           speck["vy"] = at.vy;
                           if (at.particle < kinds.size())
                               speck["kind"] = kinds[at.particle].name;
                           speck["colour"] = lua.create_table_with("r", at.colour & 0xffU, "g",
                                                                   (at.colour >> 8U) & 0xffU, "b",
                                                                   (at.colour >> 16U) & 0xffU);
                           speck["life"] = at.life;
                           list[++n] = speck;
                       }
                       return list;
                   }));
}

void bind_saves(sol::table &t, World *w, SavedWorlds &saves)
{
    using A = const Arguments &;
    using S = sol::this_state;
    SavedWorlds *const kept = &saves;
    t.set_function("save", bound("world.save", 1, [w, kept](A a, S) {
                       (*kept)[a.string(0, "name")] = w->save();
                   }));
    t.set_function("load", bound("world.load", 1, [w, kept](A a, S) {
                       const auto it = kept->find(a.string(0, "name"));
                       if (it == kept->end())
                           return false;
                       a.guard([&] { w->load(it->second); });
                       return true;
                   }));
    t.set_function("forget", bound("world.forget", 1, [kept](A a, S) {
                       return kept->erase(a.string(0, "name")) > 0;
                   }));
}

} // namespace

} // namespace mote
