// The scripts (design 0006). Scripts is inside the engine (D2), so these tests reach past
// the public API, in a test executable of their own.
#include "scripts.h"

#include <mote/game.h>
#include <mote/materials.h>
#include <mote/world.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

using Catch::Matchers::ContainsSubstring;

namespace {

const mote::Materials &standard()
{
    static const mote::Materials materials = mote::standard_materials();
    return materials;
}

/// A folder of scripts, removed at the end of the test.
class Folder
{
public:
    explicit Folder(const std::map<std::string, std::string> &files)
    {
        static std::atomic<int> next = 0;
        m_path = std::filesystem::temp_directory_path()
                / ("mote-scripts-" + std::to_string(next++) + "-"
                   + std::to_string(reinterpret_cast<std::uintptr_t>(this)));
        std::filesystem::remove_all(m_path);
        for (const auto &[name, text] : files)
            write(name, text);
    }
    ~Folder() { std::filesystem::remove_all(m_path); }
    Folder(const Folder &) = delete;
    Folder &operator=(const Folder &) = delete;

    void write(const std::string &name, const std::string &text) const
    {
        const std::filesystem::path file = m_path / name;
        std::filesystem::create_directories(file.parent_path());
        std::ofstream(file) << text;
    }
    const std::filesystem::path &path() const { return m_path; }

private:
    std::filesystem::path m_path;
};

std::string run(mote::Scripts &scripts, const std::string &code)
{
    const mote::Scripts::Result result = scripts.run(code);
    INFO(code << " -> " << result.text);
    REQUIRE(result.ok);
    return result.text;
}

} // namespace

TEST_CASE("scripts get only the libraries that stay inside the game")
{
    const Folder folder({ { "main.lua", "" } });
    mote::World world(standard(), 2, 2, 1);
    mote::Scripts scripts(world, folder.path());
    REQUIRE(scripts.start());

    for (const char *name : { "io", "os", "ffi", "jit", "debug", "package", "dofile", "loadfile",
                              "collectgarbage", "module" }) {
        INFO(name);
        CHECK(run(scripts, std::string("type(") + name + ")") == "nil");
    }
    for (const char *name : { "math", "string", "table", "bit", "coroutine", "require", "print",
                              "sorted_pairs", "world" }) {
        INFO(name);
        CHECK(run(scripts, std::string("type(") + name + ") ~= 'nil'") == "true");
    }
    CHECK(run(scripts, "load('return 1 + 1')()") == "2");
    CHECK(run(scripts, "loadstring('return 3')()") == "3");
    const mote::Scripts::Result bytecode = scripts.run("load(string.dump(function() end))");
    CHECK_FALSE(bytecode.ok);
    CHECK_THAT(bytecode.text, ContainsSubstring("not bytecode"));
    CHECK_FALSE(scripts.run("load(function() return nil end)").ok);
    CHECK(run(scripts, "type(math.randomseed)") == "nil");
}

TEST_CASE("require loads a module from the scripts' folder, once, and nothing outside it")
{
    const Folder folder({ { "main.lua", "loads = 0" },
                          { "items/potions.lua", "loads = loads + 1 return { acid = 'acid' }" } });
    mote::World world(standard(), 2, 2, 1);
    mote::Scripts scripts(world, folder.path());
    REQUIRE(scripts.start());

    CHECK(run(scripts, "require('items.potions').acid") == "acid");
    CHECK(run(scripts, "require('items.potions').acid") == "acid");
    CHECK(run(scripts, "loads") == "1");
    for (const char *name : { "../secret", "/etc/passwd", "items..potions", ".items", "items.",
                              "items/potions", "" }) {
        INFO(name);
        const mote::Scripts::Result result = scripts.run(std::string("require('") + name + "')");
        CHECK_FALSE(result.ok);
        CHECK_THAT(result.text, ContainsSubstring("isn't a module's name"));
    }
    const mote::Scripts::Result missing = scripts.run("require('nowhere')");
    CHECK_FALSE(missing.ok);
    CHECK_THAT(missing.text, ContainsSubstring("no module \"nowhere\""));
}

TEST_CASE("the hooks run at start, after each tick, and for each event")
{
    const Folder folder({ { "main.lua", R"(
        started, ticks, last = 0, 0, ""
        function on_start() started = started + 1 end
        function on_tick() ticks = ticks + 1 end
        function on_event(e) last = e.type .. " " .. e.x .. " " .. e.y .. " " .. e.key end
    )" } });
    mote::World world(standard(), 2, 2, 1);
    mote::Scripts scripts(world, folder.path());
    REQUIRE(scripts.start());
    for (int i = 0; i < 3; ++i)
        scripts.on_tick();
    scripts.on_event(
            mote::Event{ .type = mote::Event::Type::key_down, .x = 1.5f, .y = 2, .key = "R" });
    CHECK(run(scripts, "started") == "1");
    CHECK(run(scripts, "ticks") == "3");
    CHECK(run(scripts, "last") == "key_down 1.5 2 R");
}

TEST_CASE("the world table changes the world, with materials by name")
{
    const Folder folder({ { "main.lua", "" } });
    mote::World world(standard(), 4, 4, 1);
    mote::Scripts scripts(world, folder.path());
    REQUIRE(scripts.start());
    const mote::MaterialId sand = world.materials().id("sand");

    run(scripts, "world.spawn_circle(50, 50, 3, 'sand')");
    CHECK(world.material_at(50, 50) == sand);
    CHECK(run(scripts, "world.material_at(50, 50)") == "sand");
    CHECK(run(scripts, "world.count(50, 50, 3, 'sand')") == std::to_string(world.count(sand)));
    run(scripts, "world.carve_circle(50, 50, 3)");
    CHECK(world.count(sand) == 0);
    run(scripts, "world.fill_rect(0, 250, 255, 255, 'stone')");
    CHECK(world.count(world.materials().id("stone")) == 256u * 6u);
    CHECK(run(scripts, "world.width() .. 'x' .. world.height()") == "256x256");

    const std::string box = run(scripts, "world.spawn_box(100, 100, 10, 10, 'wood')");
    CHECK(box != "0");
    CHECK(run(scripts, "world.body_at(105, 105)") == box);
    CHECK(run(scripts, "world.body(" + box + ").cells") == "100");
    CHECK(run(scripts, "world.push_body(" + box + ", 0, -100)") == "true");
    CHECK(run(scripts, "world.body(0)") == "nil");
    CHECK(run(scripts, "world.push_body(0, 0, 0)") == "false");
    const std::string cart = run(scripts,
                                 "world.spawn_body(150, 20, { '###', '# #', '###' }, "
                                 "{ ['#'] = 'stone' })");
    CHECK(run(scripts, "world.body(" + cart + ").cells") == "8");
    CHECK(run(scripts, "world.spawn_ball(30, 30, 4, 'stone') > 0") == "true");
}

TEST_CASE("a mistake in a call to the world names the function and the argument")
{
    const Folder folder({ { "main.lua", "" } });
    mote::World world(standard(), 2, 2, 1);
    mote::Scripts scripts(world, folder.path());
    REQUIRE(scripts.start());
    const auto error = [&](const std::string &code) {
        const mote::Scripts::Result result = scripts.run(code);
        CHECK_FALSE(result.ok);
        return result.text;
    };
    CHECK_THAT(error("world.spawn_circle(1, 2, 3, 'snad')"),
               ContainsSubstring("world.spawn_circle: no material \"snad\""));
    CHECK_THAT(error("world.spawn_circle('1', 2, 3, 'sand')"),
               ContainsSubstring("world.spawn_circle: x must be a number, not string"));
    CHECK_THAT(error("world.carve_circle(1.5, 2, 3)"),
               ContainsSubstring("world.carve_circle: x must be a whole number"));
    CHECK_THAT(error("world.carve_circle(1, 2)"),
               ContainsSubstring("world.carve_circle: takes 3 arguments, not 2"));
    CHECK_THAT(error("world.spawn_body(1, 2, { 'x' }, { ['#'] = 'wood' })"),
               ContainsSubstring("rows[1] has \"x\", which the legend doesn't name"));
    CHECK_THAT(error("world.body(-1)"), ContainsSubstring("world.body: id must be a body's id"));
    // World throws std::invalid_argument; its message reaches Lua, not "C++ exception".
    const std::string water = error("world.spawn_box(10, 10, 4, 4, 'water')");
    CHECK_THAT(water, ContainsSubstring("world.spawn_box: "));
    CHECK_THAT(water, ContainsSubstring("solid"));
}

TEST_CASE("an error in a hook is reported, and the next tick runs")
{
    const Folder folder({ { "main.lua", R"(ticks = 0
function on_tick()
    ticks = ticks + 1
    if ticks == 2 then error("boom") end
end
)" } });
    mote::World world(standard(), 2, 2, 1);
    mote::Scripts scripts(world, folder.path());
    REQUIRE(scripts.start());
    for (int i = 0; i < 5; ++i)
        scripts.on_tick();
    CHECK(run(scripts, "ticks") == "5");
    CHECK(scripts.status().errors == 1);
    CHECK_THAT(scripts.status().last_error, ContainsSubstring("on_tick: main.lua:4: boom"));
    CHECK_THAT(scripts.status().last_error, ContainsSubstring("stack traceback"));
}

TEST_CASE("an error in main.lua leaves the scripts unloaded, and a reload can fix it")
{
    const Folder folder({ { "main.lua", "this isn't lua" } });
    mote::World world(standard(), 2, 2, 1);
    mote::Scripts scripts(world, folder.path());
    CHECK_FALSE(scripts.start());
    CHECK_FALSE(scripts.status().loaded);
    CHECK_THAT(scripts.status().last_error, ContainsSubstring("loading main.lua: main.lua:1:"));
    scripts.on_tick(); // nothing to run, and nothing breaks
    folder.write("main.lua", "fixed = true");
    CHECK(scripts.reload());
    CHECK(scripts.status().loaded);
    CHECK(run(scripts, "fixed") == "true");
}

TEST_CASE("a reload keeps the world, replaces the functions, and runs on_reload")
{
    const Folder folder({ { "main.lua", R"(
        function on_start() world.spawn_circle(20, 20, 2, 'stone') end
        function value() return "old" end
    )" } });
    mote::World world(standard(), 2, 2, 1);
    mote::Scripts scripts(world, folder.path());
    REQUIRE(scripts.start());
    run(scripts, "kept = 'from before'");
    const std::size_t stone = world.count(world.materials().id("stone"));
    REQUIRE(stone > 0);

    folder.write("main.lua", R"(
        function on_start() world.spawn_circle(40, 40, 2, 'stone') end
        function on_reload() reloaded = true end
        function value() return "new" end
    )");
    std::string error;
    REQUIRE(scripts.reload(&error));
    CHECK(world.count(world.materials().id("stone")) == stone); // on_reload, not on_start
    CHECK(run(scripts, "value()") == "new");
    CHECK(run(scripts, "reloaded") == "true");
    CHECK(run(scripts, "kept") == "nil"); // a new state
    CHECK(scripts.status().reloads == 1);
}

TEST_CASE("a reload that fails keeps the old scripts running")
{
    const Folder folder({ { "main.lua", "function value() return 'old' end" } });
    mote::World world(standard(), 2, 2, 1);
    mote::Scripts scripts(world, folder.path());
    REQUIRE(scripts.start());

    folder.write("main.lua", "function value() return 'new' end\nerror('half written')");
    std::string error;
    CHECK_FALSE(scripts.reload(&error));
    CHECK_THAT(error, ContainsSubstring("half written"));
    CHECK(run(scripts, "value()") == "old");

    folder.write("main.lua",
                 "function value() return 'new' end\n"
                 "function on_reload() error('bad reload') end");
    CHECK_FALSE(scripts.reload(&error));
    CHECK_THAT(error, ContainsSubstring("on_reload: "));
    CHECK(run(scripts, "value()") == "old");
    CHECK(scripts.status().reloads == 0);
}

TEST_CASE("math.random follows the world's seed")
{
    const Folder folder({ { "main.lua", "" } });
    const auto first = [&](std::uint64_t seed) {
        mote::World world(standard(), 2, 2, seed);
        mote::Scripts scripts(world, folder.path());
        REQUIRE(scripts.start());
        return run(scripts, "math.random(1, 1000000) .. ' ' .. math.random()");
    };
    CHECK(first(7) == first(7));
    CHECK(first(7) != first(8));
}

TEST_CASE("sorted_pairs visits numbers in order, then strings in order")
{
    const Folder folder({ { "main.lua", "" } });
    mote::World world(standard(), 2, 2, 1);
    mote::Scripts scripts(world, folder.path());
    REQUIRE(scripts.start());
    CHECK(run(scripts, R"((function()
        local s = ""
        for k, v in sorted_pairs({ b = 1, [3] = 2, a = 3, [1] = 4, [2.5] = 5, k10 = 6, k9 = 7 }) do
            s = s .. tostring(k) .. "=" .. v .. " "
        end
        return s
    end)())")
          == "1=4 2.5=5 3=2 a=3 b=1 k10=6 k9=7 ");
    CHECK_FALSE(scripts.run("for _ in sorted_pairs({ [{}] = 1 }) do end").ok);
}

TEST_CASE("worlds run by the same scripts, each with a new state, stay the same")
{
    // The script uses everything that could differ between states: random numbers, and
    // tables iterated in sorted order.
    const Folder folder({ { "main.lua", R"(
        local spots = { left = 40, middle = 128, right = 210, ["far right"] = 240 }
        function on_tick()
            local t = world.tick()
            if t % 7 == 0 then
                for name, x in sorted_pairs(spots) do
                    world.spawn_circle(x + math.random(-5, 5), 10, 2, (#name % 2 == 0) and "sand" or "water")
                end
            end
            if t % 97 == 0 then
                world.spawn_box(math.random(20, 220), 30, 6, 6, "wood")
            end
        end
        function on_start() world.fill_rect(0, 240, 255, 255, "stone") end
    )" } });
    const auto run_world = [&] {
        mote::World world(standard(), 4, 4, 42);
        mote::Scripts scripts(world, folder.path());
        REQUIRE(scripts.start());
        for (int i = 0; i < 1000; ++i) {
            world.step();
            scripts.on_tick();
        }
        REQUIRE(scripts.status().errors == 0);
        std::vector<std::uint32_t> rgba(static_cast<std::size_t>(world.width() * world.height()));
        world.colour(rgba);
        return rgba;
    };
    CHECK(run_world() == run_world());
}

TEST_CASE("run returns an expression's values, runs statements, and returns errors")
{
    const Folder folder({ { "main.lua", "" } });
    mote::World world(standard(), 2, 2, 1);
    mote::Scripts scripts(world, folder.path());
    CHECK_FALSE(scripts.run("1").ok); // nothing loaded yet
    REQUIRE(scripts.start());
    CHECK(run(scripts, "1 + 1, 'two', nil") == "2, two, nil");
    CHECK(run(scripts, "x = 5") == "");
    CHECK(run(scripts, "x") == "5");
    const mote::Scripts::Result error = scripts.run("error('nope')");
    CHECK_FALSE(error.ok);
    CHECK_THAT(error.text, ContainsSubstring("nope"));
    CHECK_FALSE(scripts.run("this isn't lua").ok);
    CHECK(scripts.status().errors == 0); // run's errors are returned, not reported
}

TEST_CASE("without a folder there are no scripts")
{
    mote::World world(standard(), 2, 2, 1);
    mote::Scripts scripts(world, { });
    CHECK_FALSE(scripts.enabled());
    CHECK_FALSE(scripts.start());
    scripts.on_tick();
    std::string error;
    CHECK_FALSE(scripts.reload(&error));
    CHECK_THAT(error, ContainsSubstring("no scripts' folder"));
}
