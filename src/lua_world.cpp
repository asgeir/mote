#include "lua_world.h"

#include <mote/world.h>

#include <sol/sol.hpp>

#include <cmath>
#include <cstdint>
#include <exception>
#include <string>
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
    return t;
}

double id_number(BodyId id)
{
    return static_cast<double>(static_cast<std::uint32_t>(id));
}

} // namespace

void bind_world(sol::state_view lua, World &world)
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

    t.set_function(
            "material_at", bound("world.material_at", 2, [w](A a, S) {
                return w->materials()[w->material_at(a.integer(0, "x"), a.integer(1, "y"))].name;
            }));
    t.set_function("count", bound("world.count", 4, [w](A a, S) {
                       return static_cast<double>(w->count(a.integer(0, "x"), a.integer(1, "y"),
                                                           a.integer(2, "radius"),
                                                           a.material(*w, 3)));
                   }));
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
}

} // namespace mote
