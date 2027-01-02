// The scripts (design 0006), through mote::Simulation (design 0008, D6).

#include <mote/game.h>
#include <mote/materials.h>
#include <mote/simulation.h>
#include <mote/world.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>
#include <imgui.h>

#include <atomic>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <numbers>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>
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

struct Result
{
    bool ok = false;
    std::string text;
};

/// Runs Lua, and returns its result or its error.
Result attempt(mote::Simulation &simulation, const std::string &code)
{
    try {
        return { true, simulation.lua(code) };
    } catch (const std::runtime_error &error) {
        return { false, error.what() };
    }
}

std::string run(mote::Simulation &simulation, const std::string &code)
{
    const Result result = attempt(simulation, code);
    INFO(code << " -> " << result.text);
    REQUIRE(result.ok);
    return result.text;
}

} // namespace

TEST_CASE("scripts get only the libraries that stay inside the game")
{
    const Folder folder({ { "main.lua", "" } });
    mote::Simulation simulation(standard(), 2, 2, 1, folder.path());
    REQUIRE(simulation.start());

    for (const char *name : { "io", "os", "ffi", "jit", "debug", "package", "dofile", "loadfile",
                              "collectgarbage", "module", "newproxy", "gcinfo" }) {
        INFO(name);
        CHECK(run(simulation, std::string("type(") + name + ")") == "nil");
    }
    for (const char *name : { "math", "string", "table", "bit", "coroutine", "require", "print",
                              "sorted_pairs", "world", "sound", "input", "saves", "settings" }) {
        INFO(name);
        CHECK(run(simulation, std::string("type(") + name + ") ~= 'nil'") == "true");
    }
    CHECK(run(simulation, "load('return 1 + 1')()") == "2");
    CHECK(run(simulation, "loadstring('return 3')()") == "3");
    const Result bytecode = attempt(simulation, "load(string.dump(function() end))");
    CHECK_FALSE(bytecode.ok);
    CHECK_THAT(bytecode.text, ContainsSubstring("not bytecode"));
    CHECK_FALSE(attempt(simulation, "load(function() return nil end)").ok);
    CHECK(run(simulation, "type(math.randomseed)") == "nil");
}

TEST_CASE("require loads a module from the scripts' folder, once, and nothing outside it")
{
    const Folder folder({ { "main.lua", "loads = 0" },
                          { "items/potions.lua", "loads = loads + 1 return { acid = 'acid' }" } });
    mote::Simulation simulation(standard(), 2, 2, 1, folder.path());
    REQUIRE(simulation.start());

    CHECK(run(simulation, "require('items.potions').acid") == "acid");
    CHECK(run(simulation, "require('items.potions').acid") == "acid");
    CHECK(run(simulation, "loads") == "1");
    for (const char *name : { "../secret", "/etc/passwd", "items..potions", ".items", "items.",
                              "items/potions", "" }) {
        INFO(name);
        const Result result = attempt(simulation, std::string("require('") + name + "')");
        CHECK_FALSE(result.ok);
        CHECK_THAT(result.text, ContainsSubstring("isn't a module's name"));
    }
    const Result missing = attempt(simulation, "require('nowhere')");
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
    mote::Simulation simulation(standard(), 2, 2, 1, folder.path());
    REQUIRE(simulation.start());
    for (int i = 0; i < 3; ++i)
        simulation.step();
    simulation.event(
            mote::Event{ .type = mote::Event::Type::key_down, .x = 1.5f, .y = 2, .key = "R" });
    CHECK(run(simulation, "started") == "1");
    CHECK(run(simulation, "ticks") == "3");
    CHECK(run(simulation, "last") == "key_down 1.5 2 R");
}

TEST_CASE("the world table paints the back layer and sets the backdrops")
{
    // Design 0042.
    static const mote::Materials materials = [] {
        mote::Materials m = mote::standard_materials();
        m.add_coating({ .name = "moss", .grows_on = { "stone" } });
        return m;
    }();
    const Folder folder({ { "main.lua", "" } });
    mote::Simulation simulation(materials, 4, 4, 1, folder.path());
    REQUIRE(simulation.start());
    run(simulation, "world.paint_back(0, 0, 99, 99, 'stone')");
    run(simulation, "world.paint_back_circle(150, 150, 5, 'wood')");
    CHECK(run(simulation, "return world.back_at(5, 5)") == "stone");
    CHECK(run(simulation, "return world.back_at(150, 150)") == "wood");
    CHECK(run(simulation, "return world.back_at(200, 5)") == "air");
    CHECK(run(simulation, "return world.coat_back(5, 5, 'moss', 4)") == "true");
    CHECK(run(simulation, "return world.coat_back(200, 5, 'moss', 4)") == "false");
    CHECK(run(simulation, "local c, n = world.back_coating(5, 5) return c .. ' ' .. n")
          == "moss 4");
    run(simulation, "world.set_back_shade(0.25)");
    CHECK(run(simulation, "return world.back_shade()") == "0.25");
    CHECK_THAT(attempt(simulation, "world.set_back_shade(2)").text,
               ContainsSubstring("world.set_back_shade"));

    run(simulation,
        "world.set_backdrops({ { image = 'sky.png', scroll = { x = 0.1, y = 0 }, "
        "at = { y = 40 }, texel = 2, repeat_y = true, "
        "area = { x0 = 0, y0 = 0, x1 = 255, y1 = 100 }, tint = { r = 0.5 } }, "
        "{ image = 'hills.png' } })");
    const std::vector<mote::Backdrop> &b = simulation.world().backdrops();
    REQUIRE(b.size() == 2);
    CHECK(b[0].image == "sky.png");
    CHECK(b[0].scroll_x == 0.1f);
    CHECK(b[0].scroll_y == 0);
    CHECK(b[0].at_x == 0);
    CHECK(b[0].at_y == 40);
    CHECK(b[0].texel == 2);
    CHECK(b[0].repeat_x);
    CHECK(b[0].repeat_y);
    REQUIRE(b[0].area);
    CHECK(b[0].area->y1 == 100);
    CHECK(b[0].tint.r == 0.5f);
    CHECK(b[0].tint.g == 1);
    CHECK(b[1].scroll_x == 1);
    CHECK(run(simulation,
              "return string.format('%.2f', world.backdrops()[1].scroll.x) .. ' ' .. "
              "world.backdrops()[1].area.y1 .. ' ' .. #world.backdrops()")
          == "0.10 100 2");
    CHECK_THAT(attempt(simulation, "world.set_backdrops({ { image = 'a.png', scrol = 1 } })").text,
               ContainsSubstring("backdrop 1: has no field \"scrol\""));
    CHECK_THAT(attempt(simulation, "world.set_backdrops({ { image = 'a.png', texel = 0 } })").text,
               ContainsSubstring("texel"));
    CHECK_THAT(attempt(simulation, "world.set_backdrops({ { } })").text,
               ContainsSubstring("image must be a string"));
    CHECK(simulation.world().backdrops().size() == 2);
}

TEST_CASE("the world table coats cells, with coatings by name")
{
    // Design 0024, D8.
    static const mote::Materials materials = [] {
        mote::Materials m = mote::standard_materials();
        m.add_coating({ .name = "moss", .grows_on = { "stone" } });
        return m;
    }();
    const Folder folder({ { "main.lua", "" } });
    mote::Simulation simulation(materials, 4, 4, 1, folder.path());
    REQUIRE(simulation.start());
    run(simulation, "world.fill_rect(0, 250, 255, 255, 'stone')");
    run(simulation, "world.fill_rect(0, 240, 255, 249, 'sand')");
    CHECK(run(simulation, "world.coat_rect(0, 240, 9, 255, 'moss', 3)") == "60");
    CHECK(run(simulation, "local c, n = world.coating(5, 250) return c .. ' ' .. n") == "moss 3");
    CHECK(run(simulation, "return world.coating(5, 245) == nil") == "true");
    CHECK(run(simulation, "world.coat(5, 245, 'moss', 2)") == "true");
    CHECK(run(simulation, "world.coat(5, 10, 'moss', 2)") == "false");
    CHECK_THAT(attempt(simulation, "world.coat(5, 250, 'rust', 1)").text,
               ContainsSubstring("no coating \"rust\""));
    CHECK_THAT(attempt(simulation, "world.coat(5, 250, 'moss')").text,
               ContainsSubstring("world.coat"));
}

TEST_CASE("world.specks gives the specks in a rectangle, with their kinds and speeds")
{
    // Design 0064, D1.
    const Folder folder({ { "main.lua", "" } });
    mote::Simulation simulation(standard(), 4, 4, 1, folder.path());
    REQUIRE(simulation.start());
    run(simulation, "world.emit(50.5, 50.5, 'spark', 3, { vx = 20 })");
    run(simulation, "world.emit(200.5, 200.5, 'spark', 2)");
    CHECK(run(simulation, "#world.specks(40, 40, 60, 60)") == "3");
    CHECK(run(simulation, "#world.specks(60, 60, 40, 40)") == "3"); // either way round
    CHECK(run(simulation, "#world.specks(0, 0, 255, 255)") == "5");
    CHECK(run(simulation, "#world.specks(100, 100, 150, 150)") == "0");
    CHECK(run(simulation,
              "local s = world.specks(40, 40, 60, 60)[1] "
              "return s.kind, s.x, s.vx > 0, s.life > 0, type(s.colour.r)")
          == "spark, 50.5, true, true, number");
    CHECK_THAT(attempt(simulation, "world.specks(0, 0)").text,
               ContainsSubstring("world.specks: takes 4 arguments, not 2"));
}

TEST_CASE("mark takes a name, and an id: a string, a whole number, or the tick")
{
    // Design 0064, D2: nothing comes back, with Sonde or without.
    const Folder folder({ { "main.lua", "" } });
    mote::Simulation simulation(standard(), 2, 2, 1, folder.path());
    REQUIRE(simulation.start());
    CHECK(run(simulation, "return mark('lua.test', 'a')") == "");
    CHECK(run(simulation, "return mark('lua.test', 7)") == "");
    CHECK(run(simulation, "return mark('lua.test')") == "");
    CHECK_THAT(attempt(simulation, "mark('lua.test', 1.5)").text,
               ContainsSubstring("mark: id must be a string or a whole number of 0 or more"));
    CHECK_THAT(attempt(simulation, "mark('lua.test', {})").text,
               ContainsSubstring("mark: id must be a string or a whole number, not table"));
    CHECK_THAT(attempt(simulation, "mark(1)").text,
               ContainsSubstring("mark: name must be a string"));
}

TEST_CASE("the world table emits visual particles, and reads and pushes the wind")
{
    // Design 0025, D9: the standard table's spark.
    const Folder folder({ { "main.lua", "" } });
    mote::Simulation simulation(standard(), 4, 4, 1, folder.path());
    const mote::World &world = simulation.world();
    REQUIRE(simulation.start());
    CHECK(run(simulation, "world.emit(50, 50, 'spark', 4)") == "4");
    CHECK(run(simulation, "world.emit(50, 50, 'spark', 2, { vy = -10, spread = 3 })") == "2");
    CHECK(run(simulation, "world.emit_rect(10, 10, 12, 11, 'spark', 1)") == "6");
    CHECK(run(simulation, "world.emit_circle(80, 80, 0, 'spark', 1)") == "1");
    CHECK(run(simulation, "world.emit_stencil(20, 20, { 'x.x', ' x ' }, 'spark')") == "3");
    run(simulation, "world.fill_rect(100, 100, 101, 101, 'stone')");
    CHECK(run(simulation, "world.emit_from(90, 90, 110, 110, 'stone', 'spark', 1)") == "4");
    CHECK(world.speck_count() == 20);
    CHECK(run(simulation, "local vx, vy = world.wind_at(200, 30) return type(vx) .. type(vy)")
          == "numbernumber");
    run(simulation, "world.push_wind(200, 30, 10, 0, -20)");
    CHECK_THAT(attempt(simulation, "world.emit(1, 1, 'smoke', 1)").text,
               ContainsSubstring("no particle \"smoke\""));
    CHECK_THAT(attempt(simulation, "world.emit_rect(0, 0, 1, 1, 'spark', 2)").text,
               ContainsSubstring("chance"));
    CHECK_THAT(attempt(simulation, "world.emit(1, 1, 'spark', 1, { spread = -1 })").text,
               ContainsSubstring("spread"));
    CHECK_THAT(attempt(simulation, "world.emit(1, 1, 'spark')").text,
               ContainsSubstring("world.emit"));
}

TEST_CASE("the world table changes the world, with materials by name")
{
    const Folder folder({ { "main.lua", "" } });
    mote::Simulation simulation(standard(), 4, 4, 1, folder.path());
    const mote::World &world = simulation.world();
    REQUIRE(simulation.start());
    const mote::MaterialId sand = world.materials().id("sand");

    run(simulation, "world.spawn_circle(50, 50, 3, 'sand')");
    CHECK(world.material_at(50, 50) == sand);
    CHECK(run(simulation, "world.material_at(50, 50)") == "sand");
    CHECK(run(simulation, "world.count(50, 50, 3, 'sand')") == std::to_string(world.count(sand)));
    run(simulation, "world.carve_circle(50, 50, 3)");
    CHECK(world.count(sand) == 0);
    run(simulation, "world.fill_rect(0, 250, 255, 255, 'stone')");
    CHECK(world.count(world.materials().id("stone")) == 256u * 6u);
    // With the material alone, the whole world.
    CHECK(run(simulation, "world.count('stone')") == std::to_string(256u * 6u));
    CHECK(run(simulation, "world.count('sand')") == "0");
    CHECK(run(simulation, "world.width() .. 'x' .. world.height()") == "256x256");

    const std::string box = run(simulation, "world.spawn_box(100, 100, 10, 10, 'wood')");
    CHECK(box != "0");
    CHECK(run(simulation, "world.body_at(105, 105)") == box);
    CHECK(run(simulation, "world.body(" + box + ").cells") == "100");
    CHECK(run(simulation, "world.push_body(" + box + ", 0, -100)") == "true");
    CHECK(run(simulation, "world.body(0)") == "nil");
    CHECK(run(simulation, "world.push_body(0, 0, 0)") == "false");
    const std::string cart = run(simulation,
                                 "world.spawn_body(150, 20, { '###', '# #', '###' }, "
                                 "{ ['#'] = 'stone' })");
    CHECK(run(simulation, "world.body(" + cart + ").cells") == "8");
    CHECK(run(simulation, "world.spawn_ball(30, 30, 4, 'stone') > 0") == "true");

    // Characters (design 0008, D5).
    const std::string player =
            run(simulation, "world.spawn_character(60, 250, { material = 'wood', step = 3 })");
    CHECK(player != "0");
    CHECK(run(simulation, "world.body(" + player + ").character") == "true");
    CHECK(run(simulation, "world.body(" + player + ").category") == "4");
    CHECK(run(simulation, "world.body(" + box + ").character") == "false");
    CHECK(run(simulation, "world.steer(" + player + ", 0.5, false, false)") == "true");
    CHECK(run(simulation, "world.steer(" + box + ", 0.5, false, false)") == "false");
    for (int i = 0; i < 30; ++i)
        simulation.step();
    CHECK(run(simulation, "world.character(" + player + ").throttle") == "0.5");
    CHECK(run(simulation, "world.character(" + player + ").on_ground") == "true");
    CHECK(run(simulation, "world.character(" + player + ").x > 60") == "true");
    CHECK(run(simulation, "world.character(" + box + ")") == "nil");
    // Levitation (design 0053, D2): rise is a fifth argument, which may be left out.
    CHECK(run(simulation, "world.character(" + player + ").rising") == "false");
    const std::string floater = run(simulation,
                                    "world.spawn_character(120, 250, { material = 'wood', "
                                    "step = 3, levitate_speed = 30 })");
    for (int i = 0; i < 30; ++i)
        simulation.step();
    const std::string before = run(simulation, "world.character(" + floater + ").y");
    CHECK(run(simulation, "world.steer(" + floater + ", 0, false, false, true)") == "true");
    for (int i = 0; i < 30; ++i)
        simulation.step();
    CHECK(run(simulation, "world.character(" + floater + ").rising") == "true");
    std::string risen = "world.character(" + floater + ").y < ";
    risen += before;
    risen += " - 8";
    CHECK(run(simulation, risen) == "true");
    CHECK(run(simulation, "world.steer(" + floater + ", 0, false, false)") == "true");
    // Standing on stone, touching it, and nothing else (design 0009, D2).
    CHECK(run(simulation, "world.character(" + player + ").touching.stone > 0") == "true");
    CHECK(run(simulation, "next(world.character(" + player + ").touching, 'stone')") == "nil");

    // Impacts, breaking and cutting (design 0009, D3 to D5).
    CHECK(run(simulation, "world.watch_hits(" + box + ", 20)") == "true");
    CHECK(run(simulation, "world.watch_hits(0, 20)") == "false");
    CHECK(run(simulation, "#world.bodies_in(105, 105, 1)") == "0"); // it fell
    const std::string on_floor = run(simulation, "world.spawn_box(200, 240, 10, 10, 'wood')");
    simulation.step();
    CHECK(run(simulation, "world.bodies_in(205, 245, 2)[1]") == on_floor);
    run(simulation, "world.cut_circle(205, 245, 2)");
    simulation.step();
    CHECK(run(simulation, "world.body(" + on_floor + ").cells < 100") == "true");
    CHECK(run(simulation, "world.shatter_body(" + on_floor + ")") == "true");
    CHECK(run(simulation, "world.body(" + on_floor + ")") == "nil");
    CHECK(run(simulation, "world.remove_body(" + cart + ")") == "true");
    CHECK(run(simulation, "world.remove_body(" + cart + ")") == "false");

    // Casting a line (design 0013, D3): nil when clear; the first solid cell, with its body.
    run(simulation, "world.fill_rect(120, 0, 121, 60, 'stone')");
    CHECK(run(simulation, "world.cast(110, 30, 119, 30)") == "nil");
    CHECK(run(simulation, "table.concat({ world.cast(110, 30, 130, 30) }, ',')")
          == "120,30,stone,0");
    CHECK(run(simulation, "table.concat({ world.cast(130, 30, 110, 30) }, ',')")
          == "121,30,stone,0");
    // Water, sand and smoke don't block; a body's cell does, and names it.
    run(simulation,
        "world.spawn_circle(100, 30, 2, 'water') world.spawn_circle(105, 30, 1, 'sand')");
    CHECK(run(simulation, "world.cast(90, 30, 119, 30)") == "nil");
    const std::string wall = run(simulation, "world.spawn_box(140, 20, 4, 20, 'wood')");
    CHECK(run(simulation, "select(4, world.cast(122, 30, 160, 30))") == wall);
    CHECK(run(simulation, "(select(3, world.cast(122, 30, 160, 30)))") == "wood");
    // A diagonal step between two blocked cells is blocked; past one, it isn't.
    run(simulation,
        "world.fill_rect(60, 10, 60, 10, 'stone') world.fill_rect(61, 11, 61, 11, 'stone')");
    CHECK(run(simulation, "world.cast(60, 11, 61, 10) ~= nil") == "true");
    run(simulation, "world.carve_circle(61, 11, 0)");
    CHECK(run(simulation, "world.cast(60, 11, 61, 10)") == "nil");
    // A filter (design 0014, D5): a body to see through, and a mask of categories.
    CHECK(run(simulation, "world.cast(122, 30, 160, 30, { through = " + wall + " })") == "nil");
    CHECK(run(simulation, "world.cast(122, 30, 160, 30, { mask = 1 })") == "nil");
    CHECK(run(simulation, "(select(4, world.cast(122, 30, 160, 30, { mask = 2 })))") == wall);
    CHECK(run(simulation, "world.cast(110, 30, 130, 30, { mask = 2 })") == "nil"); // stone
    CHECK(run(simulation, "world.body(" + wall + ").category") == "2");
    CHECK(run(simulation, "world.set_category(" + wall + ", bit.bor(8, 0x80000000))") == "true");
    CHECK(run(simulation, "world.body(" + wall + ").category") == "2147483656");
    CHECK(run(simulation, "world.cast(122, 30, 160, 30, { mask = 2 })") == "nil");
    CHECK(run(simulation, "(select(4, world.cast(122, 30, 160, 30, { mask = 8 })))") == wall);
    CHECK(run(simulation, "world.set_category(0, 1)") == "false");
    // The world's edge blocks; a line to where it starts is clear.
    CHECK(run(simulation, "table.concat({ world.cast(3, 30, -5, 30) }, ',')") == "-1,30,air,0");
    CHECK(run(simulation, "world.cast(3, 30, 3, 30)") == "nil");

    // clear: air everywhere, and no bodies or particles.
    run(simulation, "world.spawn_box(100, 100, 10, 10, 'wood') world.clear()");
    CHECK(world.count(world.materials().id("stone")) == 0);
    std::size_t bodies = 0;
    world.for_each_body([&](mote::BodyId, const mote::BodyState &) { ++bodies; });
    CHECK(bodies == 0);
    CHECK(world.particle_count() == 0);
}

TEST_CASE("on_trigger runs for each change in a trigger, after on_hit and before on_tick")
{
    // Design 0039, D5.
    const Folder folder({ { "main.lua", R"(
        order = {}
        seen = {}
        function on_start()
            world.fill_rect(0, 200, world.width() - 1, world.height() - 1, "stone")
            band = world.add_trigger({ x0 = 0, y0 = 100, x1 = 255, y1 = 110 })
            pit = world.add_trigger({ x = 40, y = 196, radius = 6, materials = { "water" },
                                      at_least = 20 })
            box = world.spawn_box(100, 40, 10, 10, "stone")
            world.watch_hits(box, 30)
            world.fill_rect(30, 180, 33, 199, "stone") -- a basin round the pit
            world.fill_rect(47, 180, 50, 199, "stone")
            world.spawn_circle(40, 150, 4, "water")
        end
        function on_hit(e) order[#order + 1] = "hit" end
        function on_trigger(e)
            order[#order + 1] = "trigger"
            seen[#seen + 1] = e.trigger .. ":" .. e.type .. ":" .. (e.body or e.count >= 20 and "many" or e.count)
        end
        function on_tick()
            if order[#order] ~= "tick" then order[#order + 1] = "tick" end
        end
    )" } });
    mote::Simulation simulation(standard(), 4, 4, 1, folder.path());
    REQUIRE(simulation.start());
    for (int i = 0; i < 300; ++i)
        simulation.step();
    CHECK(simulation.script_status().errors == 0);
    CHECK(run(simulation, "table.concat(seen, ' ')")
          == run(simulation,
                 "pit .. ':filled:many ' .. band .. ':enter:' .. box .. ' ' .. band "
                 ".. ':leave:' .. box"));
    // The box hits the floor after it leaves the band: the hit comes in its own tick.
    CHECK(run(simulation, "table.concat(order, ' ')").find("hit tick") != std::string::npos);
    CHECK(run(simulation, "local t = world.trigger(pit) return t.filled, t.count >= 20, t.radius")
          == "true, true, 6");
    CHECK(run(simulation, "#world.trigger(band).bodies, world.trigger(band).x1") == "0, 255");
    CHECK(run(simulation, "world.move_trigger(band, 90, 180), world.remove_trigger(pit)")
          == "true, true");
    CHECK(run(simulation, "world.trigger(pit)") == "nil");
    simulation.step();
    CHECK(run(simulation, "seen[#seen]") == run(simulation, "band .. ':enter:' .. box"));
}

TEST_CASE("on_body_gone runs for each body that went, last before on_tick; one removed in it, "
          "in the next tick")
{
    // Design 0076, D1, D3 and D4.
    const Folder folder({ { "main.lua", R"(
        order = {}
        seen = {}
        function on_start()
            world.fill_rect(0, 200, world.width() - 1, world.height() - 1, "stone")
            a = world.spawn_box(40, 150, 6, 6, "wood")
            b = world.spawn_box(100, 150, 6, 6, "wood")
            box = world.spawn_box(160, 40, 10, 10, "stone")
            world.watch_hits(box, 30)
        end
        function on_hit(e) order[#order + 1] = "hit" end
        function on_body_gone(e)
            order[#order + 1] = "gone"
            seen[#seen + 1] = e.body .. ":" .. e.why .. "@" .. world.tick()
            if e.body == a then
                where = e.x == ax and e.y == ay
                world.remove_body(b) -- reported in the next tick, not in this call
            end
        end
        function on_tick()
            order[#order + 1] = "tick"
            if world.tick() == 100 then
                ax, ay = world.body(a).x, world.body(a).y
                world.remove_body(a)
            end
        end
    )" } });
    mote::Simulation simulation(standard(), 4, 4, 1, folder.path());
    REQUIRE(simulation.start());
    for (int i = 0; i < 110; ++i)
        simulation.step();
    CHECK(simulation.script_status().errors == 0);
    CHECK(run(simulation, "table.concat(seen, ' ')")
          == run(simulation, "a .. ':removed@101 ' .. b .. ':removed@102'"));
    CHECK(run(simulation, "where") == "true");
    const std::string order = run(simulation, "table.concat(order, ' ')");
    // The box's landing comes first of the events in its tick, and each gone is the last.
    CHECK(order.find("hit tick") != std::string::npos);
    CHECK(order.find("tick gone tick gone tick") != std::string::npos);
    CHECK(order.find("gone gone") == std::string::npos);
}

TEST_CASE("world.add_trigger names what is wrong with its table")
{
    const Folder folder({ { "main.lua", "" } });
    mote::Simulation simulation(standard(), 4, 4, 1, folder.path());
    REQUIRE(simulation.start());
    const auto fails = [&](const std::string &code) {
        const Result result = attempt(simulation, code);
        CHECK_FALSE(result.ok);
        return result.text;
    };
    CHECK_THAT(fails("world.add_trigger({ x0 = 1, y0 = 1, x1 = 4 })"),
               ContainsSubstring("world.add_trigger: a trigger needs x0, y0, x1 and y1, or x, y "
                                 "and radius: no y1"));
    CHECK_THAT(fails("world.add_trigger({ x = 1, y = 1, radius = 0 })"),
               ContainsSubstring("radius must be 1 or more"));
    CHECK_THAT(fails("world.add_trigger({ x = 1, y = 1, radius = 3, materials = { 'lava!' } })"),
               ContainsSubstring("no material \"lava!\""));
    CHECK_THAT(fails("world.add_trigger({ x = 1, y = 1, radius = 3, at_least = 0 })"),
               ContainsSubstring("at_least must be a whole number, 1 or more"));
    CHECK_THAT(fails("world.trigger(-1)"), ContainsSubstring("id must be a trigger's id"));
    CHECK(simulation.world().trigger_count() == 0);
}

TEST_CASE("on_effect runs for a projectile's hit, a signal and an end, after on_trigger and "
          "before on_tick")
{
    // Design 0040, D6.
    const Folder folder({ { "main.lua", R"(
        order = {}
        seen = {}
        function on_start()
            world.fill_rect(60, 90, 60, 110, "stone")
            world.fill_rect(0, 110, 255, 115, "stone")
            -- Sand where the bolt starts, in a trigger, in the tick of its signal.
            world.add_trigger({ x0 = 17, y0 = 97, x1 = 24, y1 = 104, materials = { "sand" } })
            world.define_effect("bolt", {
                { spawn = { material = "sand", radius = 1 } },
                { signal = "loosed" },
                { projectile = { speed = 120, lifetime = 60, through = { "sand" },
                                 trail = { { every = 5, spawn = { material = "sand" } } },
                                 on_hit = "flash" } },
            })
            world.define_effect("flash", { { light = { radius = 20, ticks = 2 } } })
            bolt = world.play("bolt", 20.5, 100.5, { angle = 0 })
        end
        function on_trigger(e) order[#order + 1] = "trigger" end
        function on_effect(e)
            order[#order + 1] = "effect"
            local what = e.type
            if e.type == "signal" then what = what .. ":" .. e.signal end
            if e.type == "hit" then what = what .. ":" .. e.material .. ":" .. e.body .. ":" .. e.x end
            seen[#seen + 1] = e.name .. ":" .. what
        end
        function on_tick()
            if order[#order] ~= "tick" then order[#order + 1] = "tick" end
        end
    )" } });
    mote::Simulation simulation(standard(), 4, 4, 1, folder.path());
    REQUIRE(simulation.start());
    CHECK(run(simulation, "local e = world.effect(bolt) return e.name, e.age, e.projectiles")
          == "bolt, 0, 0");
    for (int i = 0; i < 40; ++i)
        simulation.step();
    CHECK(simulation.script_status().errors == 0);
    CHECK(run(simulation, "table.concat(seen, ' ')")
          == "bolt:signal:loosed bolt:hit:stone:0:60.5 bolt:end flash:end");
    // In the first tick, the trigger fills as the bolt signals: on_trigger runs first.
    CHECK(run(simulation, "table.concat(order, ' ')").starts_with("trigger effect tick"));
    CHECK(run(simulation, "world.effect(bolt)") == "nil");
    CHECK(run(simulation, "world.stop_effect(bolt)") == "false");
}

TEST_CASE("world.define_effect names what is wrong with its table")
{
    const Folder folder({ { "main.lua", "" } });
    mote::Simulation simulation(standard(), 4, 4, 1, folder.path());
    REQUIRE(simulation.start());
    const auto fails = [&](const std::string &code) {
        const Result result = attempt(simulation, code);
        CHECK_FALSE(result.ok);
        return result.text;
    };
    CHECK_THAT(fails("world.define_effect('x', { { explode = { radiuss = 3 } } })"),
               ContainsSubstring("world.define_effect: part 1, explode: has no field \"radiuss\""));
    CHECK_THAT(fails("world.define_effect('x', { { signal = 's' }, { spawn = { material = 'lava!' "
                     "} } })"),
               ContainsSubstring("part 2, spawn: no material \"lava!\""));
    CHECK_THAT(fails("world.define_effect('x', { { emit = { particle = 'spark' }, light = {} } })"),
               ContainsSubstring("part 1: has both emit and light"));
    CHECK_THAT(
            fails("world.define_effect('x', { { projectile = { trail = { { carve = { radius = "
                  "'big' } } } } } })"),
            ContainsSubstring("part 1, projectile, trail part 1, carve: radius must be a number"));
    CHECK_THAT(fails("world.define_effect('x', { { signal = 's', times = 3 } })"),
               ContainsSubstring("a part that runs more than once needs an every of 1 or more"));
    CHECK_THAT(fails("world.define_effect('x', { { wobble = 1 } })"),
               ContainsSubstring("needs one of explode, spawn, carve"));
    CHECK_THAT(fails("world.play('nothing', 1, 1)"), ContainsSubstring("no effect \"nothing\""));
    CHECK(simulation.world().effect_names().empty());
}

TEST_CASE("on_hit runs for each hit of a watched body, before on_tick")
{
    const Folder folder({ { "main.lua", R"(
        order = {}
        function on_start()
            world.fill_rect(0, 200, world.width() - 1, world.height() - 1, "stone")
            bottle = world.spawn_box(60, 100, 4, 6, "wood")
            world.watch_hits(bottle, 30)
        end
        function on_hit(e)
            order[#order + 1] = "hit"
            hit = e
            world.shatter_body(e.body)
        end
        function on_tick()
            if hit and order[#order] == "hit" then order[#order + 1] = "tick" end
        end
    )" } });
    mote::Simulation simulation(standard(), 4, 4, 1, folder.path());
    REQUIRE(simulation.start());
    for (int i = 0; i < 240; ++i)
        simulation.step();
    CHECK(simulation.script_status().errors == 0);
    CHECK(run(simulation, "table.concat(order, ' ')") == "hit tick");
    CHECK(run(simulation, "hit.body == bottle") == "true");
    CHECK(run(simulation, "hit.other") == "0");
    CHECK(run(simulation, "hit.speed >= 30") == "true");
    CHECK(run(simulation, "hit.y > 190 and hit.y < 210") == "true");
    CHECK(run(simulation, "world.body(bottle)") == "nil");
    // Its cells, flown and landed.
    REQUIRE(simulation.world().particle_count() == 0);
    CHECK(simulation.world().count(simulation.world().materials().id("wood")) == 24);
}

TEST_CASE("a mistake in a call to the world names the function and the argument")
{
    const Folder folder({ { "main.lua", "" } });
    mote::Simulation simulation(standard(), 2, 2, 1, folder.path());
    REQUIRE(simulation.start());
    const auto error = [&](const std::string &code) {
        const Result result = attempt(simulation, code);
        CHECK_FALSE(result.ok);
        return result.text;
    };
    CHECK_THAT(error("world.spawn_circle(1, 2, 3, 'snad')"),
               ContainsSubstring("world.spawn_circle: no material \"snad\""));
    CHECK_THAT(error("world.spawn_circle('1', 2, 3, 'sand')"),
               ContainsSubstring("world.spawn_circle: x must be a number, not string"));
    CHECK_THAT(error("world.carve_circle(1.5, 2, 3)"),
               ContainsSubstring("world.carve_circle: x must be a whole number"));
    CHECK_THAT(error("world.count(1, 2, 'sand')"),
               ContainsSubstring("world.count: takes 1, 2, 4 or 5 arguments, not 3"));
    CHECK_THAT(error("world.count('snad')"),
               ContainsSubstring("world.count: no material \"snad\""));
    CHECK_THAT(error("world.carve_circle(1, 2)"),
               ContainsSubstring("world.carve_circle: takes 3 arguments, not 2"));
    CHECK_THAT(error("world.spawn_body(1, 2, { 'x' }, { ['#'] = 'wood' })"),
               ContainsSubstring("rows[1] has \"x\", which the legend doesn't name"));
    CHECK_THAT(error("world.body(-1)"), ContainsSubstring("world.body: id must be a body's id"));
    // World throws std::invalid_argument; its message reaches Lua, not "C++ exception".
    const std::string water = error("world.spawn_box(10, 10, 4, 4, 'water')");
    CHECK_THAT(water, ContainsSubstring("world.spawn_box: "));
    CHECK_THAT(water, ContainsSubstring("solid"));
    CHECK_THAT(error("world.spawn_character(10, 10, { })"),
               ContainsSubstring("world.spawn_character: def.material must be a material's name"));
    CHECK_THAT(error("world.spawn_character(10, 10, { material = 'wood', width = 'wide' })"),
               ContainsSubstring("world.spawn_character: width must be a number, not string"));
    CHECK_THAT(error("world.spawn_character(10, 10, { material = 'wood', height = 4 })"),
               ContainsSubstring("world.spawn_character: mote::World: a character's capsule"));
    CHECK_THAT(error("world.steer(1, 2, false, false)"),
               ContainsSubstring("world.steer: throttle must be a finite number within ±1"));
    CHECK_THAT(error("world.steer(1, 0, 1, false)"),
               ContainsSubstring("world.steer: jump must be a boolean, not number"));
    CHECK_THAT(error("world.steer(1, 0, false)"),
               ContainsSubstring("world.steer: takes 4 to 5 arguments, not 3"));
    CHECK_THAT(error("world.steer(1, 0, false, false, 1)"),
               ContainsSubstring("world.steer: rise must be a boolean, not number"));
    CHECK_THAT(error("world.spawn_character(10, 10, { material = 'wood', levitate_speed = -1 })"),
               ContainsSubstring("a character's speeds must be 0 or more"));
    CHECK_THAT(error("world.cast(0, 0, 1, 1, { mask = 1.5 })"),
               ContainsSubstring("world.cast: mask must be a whole number of 32 bits"));
    CHECK_THAT(error("world.cast(0, 0, 1)"),
               ContainsSubstring("world.cast: takes 4 to 5 arguments, not 3"));
    CHECK_THAT(error("world.watch_hits(1, -1)"),
               ContainsSubstring("world.watch_hits: mote::World: a hit's speed must be 0 or more"));
    CHECK_THAT(error("world.bodies_in(1, 2)"),
               ContainsSubstring("world.bodies_in: takes 3 arguments, not 2"));
    CHECK_THAT(error("ui.text('hello')"), ContainsSubstring("ui.text: works only in on_ui"));
    CHECK_THAT(error("ui.window('Game', 0, 0)"),
               ContainsSubstring("ui.window: works only in on_ui"));
}

TEST_CASE("an error in a hook is reported, and the next tick runs")
{
    const Folder folder({ { "main.lua", R"(ticks = 0
function on_tick()
    ticks = ticks + 1
    if ticks == 2 then error("boom") end
end
)" } });
    mote::Simulation simulation(standard(), 2, 2, 1, folder.path());
    REQUIRE(simulation.start());
    for (int i = 0; i < 5; ++i)
        simulation.step();
    CHECK(run(simulation, "ticks") == "5");
    CHECK(simulation.script_status().errors == 1);
    CHECK_THAT(simulation.script_status().last_error,
               ContainsSubstring("on_tick: main.lua:4: boom"));
    CHECK_THAT(simulation.script_status().last_error, ContainsSubstring("stack traceback"));
}

TEST_CASE("an error in main.lua leaves the scripts unloaded, and a reload can fix it")
{
    const Folder folder({ { "main.lua", "this isn't lua" } });
    mote::Simulation simulation(standard(), 2, 2, 1, folder.path());
    CHECK_FALSE(simulation.start());
    CHECK_FALSE(simulation.script_status().loaded);
    CHECK_THAT(simulation.script_status().last_error,
               ContainsSubstring("loading main.lua: main.lua:1:"));
    simulation.step(); // nothing to run, and nothing breaks
    folder.write("main.lua", "fixed = true");
    CHECK(simulation.reload());
    CHECK(simulation.script_status().loaded);
    CHECK(run(simulation, "fixed") == "true");
}

TEST_CASE("a metatable on _G that raises for a missing global doesn't stop the game")
{
    // The "strict" idiom: reading a global nobody set is an error. The engine looks up
    // hooks the game may not define, outside any protected call.
    const Folder folder({ { "main.lua", R"(
        ticks = 0
        function on_tick() ticks = ticks + 1 end
        setmetatable(_G, {
            __index = function(_, k) error("undeclared " .. tostring(k), 2) end,
            __newindex = function(t, k, v) rawset(t, k, v) end,
        })
    )" } });
    const Folder saves({ });
    mote::Simulation simulation(standard(), 2, 2, 1, folder.path());
    simulation.set_saves_folder(saves.path());
    REQUIRE(simulation.start()); // no on_start
    simulation.step(); // no on_hit, on_trigger or on_effect
    CHECK(run(simulation, "ticks") == "1");
    std::string error;
    CHECK(simulation.reload(&error)); // no on_reload
    INFO(error);
    simulation.write_save(saves.path() / "strict.save"); // keep is read raw
    CHECK(simulation.read_save(saves.path() / "strict.save", &error)); // no on_load
    INFO(error);
    CHECK(simulation.script_status().errors == 0);
}

TEST_CASE("a reload keeps the world, replaces the functions, and runs on_reload")
{
    const Folder folder({ { "main.lua", R"(
        function on_start() world.spawn_circle(20, 20, 2, 'stone') end
        function value() return "old" end
    )" } });
    mote::Simulation simulation(standard(), 2, 2, 1, folder.path());
    const mote::World &world = simulation.world();
    REQUIRE(simulation.start());
    run(simulation, "kept = 'from before'");
    const std::size_t stone = world.count(world.materials().id("stone"));
    REQUIRE(stone > 0);

    folder.write("main.lua", R"(
        function on_start() world.spawn_circle(40, 40, 2, 'stone') end
        function on_reload() reloaded = true end
        function value() return "new" end
    )");
    std::string error;
    REQUIRE(simulation.reload(&error));
    CHECK(world.count(world.materials().id("stone")) == stone); // on_reload, not on_start
    CHECK(run(simulation, "value()") == "new");
    CHECK(run(simulation, "reloaded") == "true");
    CHECK(run(simulation, "kept") == "nil"); // a new state
    CHECK(simulation.script_status().reloads == 1);
}

TEST_CASE("a reload that fails keeps the old scripts running")
{
    const Folder folder({ { "main.lua", "function value() return 'old' end" } });
    mote::Simulation simulation(standard(), 2, 2, 1, folder.path());
    REQUIRE(simulation.start());

    folder.write("main.lua", "function value() return 'new' end\nerror('half written')");
    std::string error;
    CHECK_FALSE(simulation.reload(&error));
    CHECK_THAT(error, ContainsSubstring("half written"));
    CHECK(run(simulation, "value()") == "old");

    folder.write("main.lua",
                 "function value() return 'new' end\n"
                 "function on_reload() error('bad reload') end");
    CHECK_FALSE(simulation.reload(&error));
    CHECK_THAT(error, ContainsSubstring("on_reload: "));
    CHECK(run(simulation, "value()") == "old");
    CHECK(simulation.script_status().reloads == 0);
}

TEST_CASE("math.random follows the world's seed")
{
    const Folder folder({ { "main.lua", "" } });
    const auto first = [&](std::uint64_t seed) {
        mote::Simulation simulation(standard(), 2, 2, seed, folder.path());
        REQUIRE(simulation.start());
        return run(simulation, "math.random(1, 1000000) .. ' ' .. math.random()");
    };
    CHECK(first(7) == first(7));
    CHECK(first(7) != first(8));
}

TEST_CASE("sorted_pairs visits numbers in order, then strings in order")
{
    const Folder folder({ { "main.lua", "" } });
    mote::Simulation simulation(standard(), 2, 2, 1, folder.path());
    REQUIRE(simulation.start());
    CHECK(run(simulation, R"((function()
        local s = ""
        for k, v in sorted_pairs({ b = 1, [3] = 2, a = 3, [1] = 4, [2.5] = 5, k10 = 6, k9 = 7 }) do
            s = s .. tostring(k) .. "=" .. v .. " "
        end
        return s
    end)())")
          == "1=4 2.5=5 3=2 a=3 b=1 k10=6 k9=7 ");
    CHECK_FALSE(attempt(simulation, "for _ in sorted_pairs({ [{}] = 1 }) do end").ok);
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
        mote::Simulation simulation(standard(), 4, 4, 42, folder.path());
        const mote::World &world = simulation.world();
        REQUIRE(simulation.start());
        for (int i = 0; i < 1000; ++i) {
            simulation.step();
        }
        REQUIRE(simulation.script_status().errors == 0);
        std::vector<std::uint32_t> rgba(static_cast<std::size_t>(world.width() * world.height()));
        world.colour(rgba);
        return rgba;
    };
    CHECK(run_world() == run_world());
}

TEST_CASE("run returns an expression's values, runs statements, and returns errors")
{
    const Folder folder({ { "main.lua", "" } });
    mote::Simulation simulation(standard(), 2, 2, 1, folder.path());
    CHECK_FALSE(attempt(simulation, "1").ok); // nothing loaded yet
    REQUIRE(simulation.start());
    CHECK(run(simulation, "1 + 1, 'two', nil") == "2, two, nil");
    CHECK(run(simulation, "x = 5") == "");
    CHECK(run(simulation, "x") == "5");
    const Result error = attempt(simulation, "error('nope')");
    CHECK_FALSE(error.ok);
    CHECK_THAT(error.text, ContainsSubstring("nope"));
    CHECK_FALSE(attempt(simulation, "this isn't lua").ok);
    CHECK(simulation.script_status().errors == 0); // run's errors are returned, not reported
}

TEST_CASE("a method called with a dot, or on the wrong object, is an error, not a crash")
{
    const Folder folder({ { "main.lua", "" } });
    mote::Simulation simulation(standard(), 4, 4, 1, folder.path());
    REQUIRE(simulation.start());
    // Every method of the engine's objects, as their metatables list them, called without
    // the object (a dot for a colon), or on a number, a table or the other object.
    const std::string result = run(simulation, R"((function()
        local objects = { sight = sight, camera = camera }
        local wrong = { 5, {}, 'sight', sight, camera }
        local called, crashed = 0, {}
        for name, object in pairs(objects) do
            for k, v in pairs(getmetatable(object)) do
                local f = type(v) == 'function' and not k:find('^__') and object[k]
                if type(f) == 'function' then
                    local ok = pcall(f)
                    called = called + 1
                    if ok then crashed[#crashed + 1] = name .. '.' .. k .. '()' end
                    for _, self in ipairs(wrong) do
                        if self ~= object then
                            ok = pcall(f, self)
                            called = called + 1
                            if ok and type(self) ~= 'userdata' then
                                crashed[#crashed + 1] = name .. '.' .. k .. '(' .. type(self) .. ')'
                            end
                        end
                    end
                end
            end
        end
        table.sort(crashed)
        return called > 40 and table.concat(crashed, ' ') or ('only ' .. called .. ' calls')
    end)())");
    // None of them succeeded without the object.
    CHECK(result == "");
    // And the error says what is wrong, at the line.
    const Result error = attempt(simulation, "sight.reveal()");
    CHECK_FALSE(error.ok);
    INFO(error.text);
    // The method checks its own object, and names itself (design 0073), where sol2 would
    // name only C++ types.
    CHECK_THAT(error.text, ContainsSubstring("sight:reveal is a method: call it with a colon"));
    CHECK(simulation.script_status().errors == 0); // run's errors are returned, not reported
}

TEST_CASE("args holds the game's settings as strings, there before main.lua runs, and afresh "
          "at a reload")
{
    const Folder folder({ { "main.lua", "seen = args.scene" } });
    mote::Simulation simulation(standard(), 2, 2, 1, folder.path());
    simulation.set_args({ { "scene", "showcase" }, { "count", "3" } });
    REQUIRE(simulation.start());
    CHECK(run(simulation, "seen") == "showcase");
    CHECK(run(simulation, "type(args.count) .. ' ' .. args.count") == "string 3");
    CHECK(run(simulation, "args.missing") == "nil");

    run(simulation, "args.scene = 'changed'");
    simulation.set_args({ { "scene", "basin" } }); // from the next load
    CHECK(run(simulation, "args.scene") == "changed");
    REQUIRE(simulation.reload());
    CHECK(run(simulation, "seen") == "basin");
    CHECK(run(simulation, "args.count") == "nil");
}

TEST_CASE("without settings, args is an empty table")
{
    const Folder folder({ { "main.lua", "" } });
    mote::Simulation simulation(standard(), 2, 2, 1, folder.path());
    REQUIRE(simulation.start());
    CHECK(run(simulation, "type(args) .. ' ' .. tostring(next(args))") == "table nil");
}

TEST_CASE("without a folder there are no scripts")
{
    mote::Simulation simulation(standard(), 2, 2, 1);
    CHECK_FALSE(simulation.start());
    simulation.step();
    std::string error;
    CHECK_FALSE(simulation.reload(&error));
    CHECK_THAT(error, ContainsSubstring("no scripts' folder"));
}

TEST_CASE("on_ui draws with the ui table, in a Dear ImGui frame")
{
    const Folder folder({ { "main.lua", R"(
        frames, clicked = 0, nil
        function on_ui()
            frames = frames + 1
            ui.window("You", 10, 10)
            ui.text("Health")
            ui.bar("Health", 0.5)
            clicked = ui.button("Drink")
            ui.window("Stains", 10, 100) -- ends the first
            ui.text("Wet")
            if frames == 2 then
                ui.text(nil) -- an error, after a window was begun
            end
        end
    )" } });
    mote::Simulation simulation(standard(), 2, 2, 1, folder.path());
    REQUIRE(simulation.start());

    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    io.DisplaySize = ImVec2(640, 360);
    io.IniFilename = nullptr;
    unsigned char *pixels = nullptr;
    int width = 0;
    int height = 0;
    io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
    for (int frame = 0; frame < 3; ++frame) {
        ImGui::NewFrame();
        simulation.ui();
        // Every window the scripts began is ended, even after an error: ImGui would assert.
        ImGui::Render();
    }
    ImGui::DestroyContext();

    CHECK(run(simulation, "frames") == "3");
    CHECK(run(simulation, "clicked") == "false");
    CHECK(simulation.script_status().errors == 1);
    CHECK_THAT(simulation.script_status().last_error,
               ContainsSubstring("ui.text: text must be a string, not nil"));
}

TEST_CASE("ui.tabs gives the tab shown, and select shows another")
{
    // Design 0064, D3.
    const Folder folder({ { "main.lua", R"(
        frames, shown = 0, {}
        function on_ui()
            frames = frames + 1
            ui.window("Guild", 10, 10)
            shown[frames] = ui.tabs("guild", { "Guild", "Tome" }, frames == 3 and "Tome" or nil)
            if frames == 6 then
                ui.tabs("guild", {})
            end
        end
    )" } });
    mote::Simulation simulation(standard(), 2, 2, 1, folder.path());
    REQUIRE(simulation.start());

    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    io.DisplaySize = ImVec2(640, 360);
    io.IniFilename = nullptr;
    unsigned char *pixels = nullptr;
    int width = 0;
    int height = 0;
    io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
    for (int frame = 0; frame < 6; ++frame) {
        ImGui::NewFrame();
        simulation.ui();
        ImGui::Render();
    }
    ImGui::DestroyContext();

    CHECK(run(simulation, "shown[1]") == "Guild");
    CHECK(run(simulation, "shown[2]") == "Guild");
    // Asked once, it stays shown.
    CHECK(run(simulation, "shown[5]") == "Tome");
    CHECK_THAT(simulation.script_status().last_error,
               ContainsSubstring("ui.tabs: labels must name at least one tab"));
    CHECK_THAT(attempt(simulation, "ui.tabs('a', { 'A' })").text,
               ContainsSubstring("ui.tabs: works only in on_ui"));
}

TEST_CASE("a reload keeps what is in keep, as plain data")
{
    const Folder folder({ { "main.lua", R"(
        loads = (keep.loads or 0) + 1 -- keep is there as main.lua loads (design 0010, D3)
        keep.loads = loads
        if loads == 1 then
            keep.n, keep.s, keep.b = 42.5, "a\0b", false
            keep.nested = { list = { 1, 2, 3 }, deep = { deeper = { x = "y" } } }
            keep.shared = { v = 1 }
            keep.other = keep.shared
            keep.cycle = {}
            keep.cycle.self = keep.cycle
            keep[7], keep[true] = "seven", "yes"
            keep.meta = setmetatable({ v = 2 }, { __index = function() return "meta" end })
        end
    )" } });
    mote::Simulation simulation(standard(), 2, 2, 1, folder.path());
    REQUIRE(simulation.start());
    CHECK(run(simulation, "keep.meta.missing") == "meta");
    REQUIRE(simulation.reload());
    REQUIRE(simulation.reload());

    CHECK(run(simulation, "loads") == "3");
    CHECK(run(simulation, "keep.n, keep.b, keep[7], keep[true]") == "42.5, false, seven, yes");
    CHECK(run(simulation, "#keep.s, keep.s:byte(2)") == "3, 0");
    CHECK(run(simulation, "#keep.nested.list, keep.nested.list[3], keep.nested.deep.deeper.x")
          == "3, 3, y");
    // A table reached twice is one table; a cycle stays one.
    CHECK(run(simulation, "rawequal(keep.shared, keep.other)") == "true");
    CHECK(run(simulation, "rawequal(keep.cycle.self, keep.cycle)") == "true");
    // Metatables are dropped.
    CHECK(run(simulation, "keep.meta.v, getmetatable(keep.meta), keep.meta.missing")
          == "2, nil, nil");
}

TEST_CASE("the first start's keep is empty")
{
    const Folder folder({ { "main.lua", "" } });
    mote::Simulation simulation(standard(), 2, 2, 1, folder.path());
    REQUIRE(simulation.start());
    CHECK(run(simulation, "type(keep), next(keep)") == "table, nil");
}

TEST_CASE("what keep can't hold fails the reload, with its path, and the old scripts run on")
{
    const Folder folder({ { "main.lua", "version = 1" } });
    mote::Simulation simulation(standard(), 2, 2, 1, folder.path());
    REQUIRE(simulation.start());
    folder.write("main.lua", "version = 2");
    const auto fails = [&](const std::string &code) {
        run(simulation, "keep = {} " + code);
        std::string error;
        CHECK_FALSE(simulation.reload(&error));
        CHECK(run(simulation, "version") == "1"); // the old scripts, and their keep
        CHECK_THAT(simulation.script_status().last_error, ContainsSubstring(error));
        return error;
    };
    CHECK_THAT(fails("keep.game = { bottles = { [4] = { on_hit = function() end } } }"),
               ContainsSubstring("reloading the scripts: copying keep: "
                                 "keep.game.bottles[4].on_hit is a function"));
    CHECK_THAT(fails("keep['a b'] = { coroutine.create(function() end) }"),
               ContainsSubstring("keep[\"a b\"][1] is a thread"));
    CHECK_THAT(fails("keep.t = { [{}] = 1 }"), ContainsSubstring("keep.t has a table as a key"));
    CHECK_THAT(fails("keep = 5"), ContainsSubstring("keep is a number, not a table"));
    // Plain again, it reloads.
    run(simulation, "keep = { ok = true }");
    REQUIRE(simulation.reload());
    CHECK(run(simulation, "version, keep.ok") == "2, true");
}

TEST_CASE("world.save and world.load keep whole worlds by name, and a reload keeps them")
{
    const Folder folder({ { "main.lua", R"(
        function on_start()
            world.fill_rect(0, 100, 127, 127, 'stone')
            box = world.spawn_box(20, 80, 6, 6, 'wood')
        end
    )" } });
    mote::Simulation simulation(standard(), 2, 2, 1, folder.path());
    REQUIRE(simulation.start());
    run(simulation, "world.save('first')");
    run(simulation, "world.clear(); world.spawn_circle(60, 30, 4, 'sand'); world.save('second')");
    CHECK(run(simulation, "world.material_at(60, 30)") == "sand");

    CHECK(run(simulation, "world.load('first')") == "true");
    CHECK(run(simulation, "world.material_at(60, 30)") == "air");
    CHECK(run(simulation, "world.material_at(0, 100)") == "stone");
    CHECK(run(simulation, "world.body(box) ~= nil") == "true");
    CHECK(run(simulation, "world.load('none')") == "false");

    std::string error;
    REQUIRE(simulation.reload(&error));
    CHECK(run(simulation, "world.load('second')") == "true");
    CHECK(run(simulation, "world.material_at(60, 30)") == "sand");
    CHECK(run(simulation, "world.forget('second')") == "true");
    CHECK(run(simulation, "world.forget('second')") == "false");
    CHECK(run(simulation, "world.load('second')") == "false");
    CHECK_THAT(attempt(simulation, "world.save(3)").text,
               ContainsSubstring("world.save: name must be a string"));
}

TEST_CASE("the camera table sets the camera, and its mistakes say what is wrong")
{
    const Folder folder({ { "main.lua", "" } });
    mote::Simulation simulation(standard(), 4, 4, 1, folder.path());
    REQUIRE(simulation.start());
    mote::Camera &camera = simulation.camera();
    run(simulation,
        "camera.scale = 6 camera.whole = false camera.offset = { y = -8 } camera.lead = 0.25 "
        "camera.dead_zone = { width = 0.1, height = 0.2 } camera.smoothing = 0 "
        "camera.limits = { x0 = 10, y0 = 10, x1 = 200, y1 = 200 } camera.follow = { x = 100, "
        "y = 120 } camera:snap()");
    CHECK(camera.whole == false);
    CHECK(camera.offset.x == 0);
    CHECK(camera.offset.y == -8);
    CHECK(camera.lead == 0.25f);
    CHECK(camera.dead_zone.height == 0.2f);
    REQUIRE(camera.limits);
    CHECK(camera.limits->x1 == 200);
    camera.update(0, simulation.world(), 600, 300);
    CHECK(run(simulation, "return camera.scale") == "6");
    CHECK(run(simulation, "local v = camera.view return v.x, v.y, v.width, v.height")
          == "100, 112, 100, 50");
    CHECK(run(simulation, "local f = camera.follow return f.x, f.y") == "100, 120");
    // A setting's part, through the setting.
    run(simulation, "camera.offset.x = 3 camera.shaking.distance = 4 camera.sway.period = 2");
    CHECK(camera.offset.x == 3);
    CHECK(camera.shaking.distance == 4);
    CHECK(camera.sway.period == 2);
    // Moves queue, and the camera is busy until they end.
    run(simulation,
        "camera:shots({ { pan = { x = 50, y = 50 }, seconds = 1 }, { hold = 0.5 }, "
        "{ zoom = 3, seconds = 0.5, ease = 'linear' } })");
    CHECK(run(simulation, "return camera.busy") == "true");
    run(simulation,
        "camera:stop() camera:shake(0.5) camera:fade({ r = 1 }, 0.5, 0) "
        "camera:flash({ g = 1 }, 0.2)");
    CHECK(run(simulation, "return camera.busy, camera.trauma") == "false, 0.5");
    run(simulation, "camera.follow = nil");
    CHECK_FALSE(camera.following());
    // The look (design 0026, D9): the fields given, from where it is going; the rest kept.
    run(simulation,
        "camera:look({ exposure = 2, vignette = { strength = 0.5 }, memory = { tint = { b = "
        "0.5 } } })");
    CHECK(camera.look().exposure == 2);
    CHECK(camera.look().vignette.strength == 0.5f);
    CHECK(camera.look().vignette.from == 0.6f);
    CHECK(camera.look().memory.tint.b == 0.5f);
    CHECK(camera.look().memory.tint.r == 1);
    run(simulation, "camera:look({ saturation = 0 }, 2)");
    CHECK(camera.look_to().saturation == 0);
    CHECK(camera.look_to().exposure == 2);
    CHECK(run(simulation, "local l = camera:look() return l.exposure, l.vignette.strength")
          == "2, 0.5");

    const auto error = [&](const std::string &code) {
        const Result result = attempt(simulation, code);
        CHECK_FALSE(result.ok);
        return result.text;
    };
    CHECK_THAT(error("camera.scale = 'big'"),
               ContainsSubstring("camera: scale must be a finite number"));
    CHECK_THAT(error("camera.follow = -1"),
               ContainsSubstring("camera: follow must be a body's id or a point"));
    CHECK_THAT(error("camera:pan({ x = 1 }, 1, 'sideways')"),
               ContainsSubstring("camera:pan: an ease must be"));
    CHECK_THAT(error("camera:fade('black', 1, 1)"),
               ContainsSubstring("camera:fade: a colour must be a table"));
    CHECK_THAT(error("camera:look('dark')"),
               ContainsSubstring("camera:look: a look must be a table"));
    CHECK_THAT(error("camera:look({ exposure = 'high' })"),
               ContainsSubstring("camera:look: exposure must be a finite number"));
    // A zoom of 0 would divide by 0 where the view is drawn; NaN in a field lasts for ever.
    CHECK_THAT(error("camera:zoom(0, 1)"), ContainsSubstring("camera:zoom: scale must be above 0"));
    CHECK_THAT(error("camera:shots({ { zoom = -2 } })"),
               ContainsSubstring("camera:shots: a shot's zoom must be above 0"));
    for (const char *field : { "camera.lead", "camera.smoothing", "camera.min_scale",
                               "camera.max_scale", "camera.offset.x", "camera.dead_zone.width",
                               "camera.shaking.frequency", "camera.sway.period" }) {
        INFO(field);
        CHECK_THAT(error(std::string(field) + " = 0/0"),
                   ContainsSubstring("must be a finite number"));
    }
    CHECK(std::isfinite(camera.lead));
    CHECK(std::isfinite(camera.shaking.frequency));
}

TEST_CASE("light and sight from Lua, and their mistakes say what is wrong", "[light]")
{
    const Folder folder({ { "main.lua", "" } });
    mote::Simulation simulation(standard(), 4, 4, 1, folder.path());
    REQUIRE(simulation.start());
    mote::World &world = simulation.world();
    run(simulation,
        "world.set_ambient{ r = 0, g = 0, b = 0 } "
        "torch = world.add_light{ x = 60.5, y = 60.5, colour = { r = 1, g = 1, b = 1 }, "
        "radius = 20, flicker = { amount = 0.2, rate = 4 } }");
    CHECK(world.light_count() == 1);
    CHECK(run(simulation, "local a = world.ambient() return a.r, a.g, a.b") == "0, 0, 0");
    simulation.step();
    CHECK(run(simulation, "return world.light_at(60, 60).luminance > 0.7") == "true");
    CHECK(run(simulation, "return world.light_at(100, 60).luminance") == "0");
    CHECK(run(simulation, "return world.light_at(50, 60).dx > 0.9") == "true");
    CHECK(run(simulation, "return world.sees(40, 60, 60, 60)") == "true");
    CHECK(run(simulation, "return world.sees(100, 60, 120, 60)") == "false");
    CHECK(run(simulation, "return world.sees(100, 60, 120, 60, { darkvision = 30 })") == "true");
    CHECK(run(simulation,
              "return world.move_light(torch, 100, 60), world.remove_light(torch), "
              "world.remove_light(torch)")
          == "true, true, false");
    // The sight.
    CHECK(run(simulation, "return sight.on, sight.follow, sight.darkvision") == "false, nil, 0");
    const mote::BodyId box = world.spawn_box(60, 60, 4, 4, standard().id("stone"));
    run(simulation,
        "sight.follow = " + std::to_string(static_cast<std::uint32_t>(box))
                + " sight.darkvision = 12 sight.range = 100 sight.eye_y = -2");
    CHECK(world.sight().follow == box);
    CHECK(world.sight().darkvision == 12);
    CHECK(world.sight().eye_y == -2);
    // Design 0021, D6 and D7.
    CHECK(run(simulation, "return math.abs(sight.wall_clarity - 0.7) < 1e-6, sight.outside")
          == "true, remembered");
    run(simulation, "sight.wall_clarity = 0.5 sight.outside = 'dimmed'");
    CHECK(world.sight().wall_clarity == 0.5f);
    CHECK(world.sight().outside == mote::Outside::dimmed);
    run(simulation,
        "sight:viewpoint{ x = 150, y = 150, radius = 5, seconds = 0.5, "
        "through_walls = true }");
    REQUIRE(world.sight().viewpoints.size() == 1);
    CHECK(world.sight().viewpoints[0].ticks == 30);
    simulation.step();
    CHECK(run(simulation, "return sight:seen(62, 62), sight:seen(150, 150), sight:seen(10, 10)")
          == "true, true, false");
    CHECK(run(simulation, "return sight.seen_count > 0, sight:remembered(150, 150)")
          == "true, true");
    run(simulation, "sight:forget()");
    CHECK(run(simulation, "return sight.remembered_count") == "0");
    run(simulation, "sight:reveal()");
    CHECK(run(simulation, "return sight:remembered(10, 10)") == "true");
    run(simulation, "sight:clear_viewpoints() sight.follow = nil");
    CHECK_FALSE(world.sight().on());

    const auto error = [&](const std::string &code) {
        const Result result = attempt(simulation, code);
        CHECK_FALSE(result.ok);
        return result.text;
    };
    CHECK_THAT(error("world.add_light{ colour = { r = 1 } }"),
               ContainsSubstring("a light needs x and y, or a body"));
    CHECK_THAT(error("world.add_light{ x = 1, y = 1, radius = -2 }"),
               ContainsSubstring("light.radius must be a finite number"));
    CHECK_THAT(error("world.add_light{ x = 1, y = 1, flicker = { amount = 2 } }"),
               ContainsSubstring("light.flicker.amount"));
    CHECK_THAT(error("world.sees(1, 2, 3)"), ContainsSubstring("world.sees: y1"));
    CHECK_THAT(error("sight.darkvision = 'far'"),
               ContainsSubstring("sight.darkvision must be a number"));
    CHECK_THAT(error("sight:viewpoint{ x = 1 }"), ContainsSubstring("needs x and y"));
    CHECK_THAT(error("sight.wall_clarity = 2"), ContainsSubstring("sight.wall_clarity"));
    CHECK_THAT(error("sight.outside = 'grey'"),
               ContainsSubstring("sight.outside must be \"remembered\" or \"dimmed\""));
}

TEST_CASE("the minimap from Lua, and its mistakes say what is wrong", "[minimap]")
{
    const Folder folder({ { "main.lua", "" } });
    mote::Simulation simulation(standard(), 4, 4, 1, folder.path());
    REQUIRE(simulation.start());
    mote::World &world = simulation.world();
    CHECK(run(simulation, "return minimap.shown, minimap.cells, minimap.width, minimap.height")
          == "hidden, 4, 192, 144");
    run(simulation,
        "minimap.shown = 'corner' minimap.cells = 6 minimap.width = 240 minimap.height = 120 "
        "minimap.marker = { r = 0, g = 1, b = 0.5 }");
    const mote::Minimap &m = world.minimap();
    CHECK(m.shown == mote::MinimapShown::corner);
    CHECK(m.cells == 6);
    CHECK(m.width == 240);
    CHECK(m.height == 120);
    CHECK(m.marker == mote::Colour{ 0, 1, 0.5f });
    CHECK(run(simulation, "return minimap.marker.g") == "1");
    // A step larger, a cell fewer a pixel; and never past 1 or 16.
    run(simulation, "minimap.zoom(1)");
    CHECK(m.cells == 5);
    run(simulation, "minimap.zoom(-40)");
    CHECK(m.cells == 16);
    run(simulation, "minimap.shown = 'whole'");
    CHECK(m.shown == mote::MinimapShown::whole);
    // Its own memory look and floor (design 0079): lighter than a view's by default, and a
    // field left out is kept.
    CHECK(run(simulation, "local m = minimap.memory return m.dim, m.grey, m.tint.b, minimap.floor")
          == "0.69999998807907, 0.40000000596046, 1, 0.15999999642372");
    run(simulation,
        "minimap.memory = { dim = 0.5, tint = { r = 1.5, g = 1, b = 0.5 } } "
        "minimap.floor = 0.25");
    CHECK(m.memory.dim == 0.5f);
    CHECK(m.memory.grey == 0.4f);
    CHECK(m.memory.tint == mote::Colour{ 1.5f, 1, 0.5f });
    CHECK(m.floor == 0.25f);

    const auto error = [&](const std::string &code) {
        const Result result = attempt(simulation, code);
        CHECK_FALSE(result.ok);
        return result.text;
    };
    CHECK_THAT(error("minimap.shown = 'big'"),
               ContainsSubstring(R"(minimap.shown must be "corner", "whole" or "hidden")"));
    CHECK_THAT(error("minimap.cells = 17"),
               ContainsSubstring("minimap.cells must be from 1 to 16"));
    CHECK_THAT(error("minimap.cells = 2.5"), ContainsSubstring("minimap.cells"));
    CHECK_THAT(error("minimap.width = 4"), ContainsSubstring("minimap.width"));
    CHECK_THAT(error("minimap.marker = 3"), ContainsSubstring("minimap.marker must be a colour"));
    CHECK_THAT(error("minimap.zoom('in')"), ContainsSubstring("minimap.zoom: n"));
    CHECK_THAT(error("minimap.new()"), ContainsSubstring("there is one minimap"));
    CHECK_THAT(error("minimap.memory = 0.5"), ContainsSubstring("minimap.memory must be a table"));
    CHECK_THAT(error("minimap.memory = { dim = 2 }"), ContainsSubstring("minimap.memory.dim"));
    CHECK_THAT(error("minimap.memory = { tint = { r = 3 } }"),
               ContainsSubstring("minimap.memory.tint.r"));
    CHECK_THAT(error("minimap.floor = -1"), ContainsSubstring("minimap.floor"));
    CHECK_THAT(error("minimap.floor = nil"), ContainsSubstring("minimap.floor must be a number"));
    CHECK(m.memory.dim == 0.5f); // a mistake changes nothing
}

namespace {

mote::EffectPart part_of(mote::EffectPart::Action action, int at = 0, int every = 0, int times = 1,
                         float chance = 1)
{
    mote::EffectPart part;
    part.action = std::move(action);
    part.at = at;
    part.every = every;
    part.times = times;
    part.chance = chance;
    return part;
}

/// Every kind of part, with fields away from their defaults, and at them.
mote::EffectDef every_kind(const mote::Materials &m)
{
    mote::ProjectilePart bolt;
    bolt.speed = 180;
    bolt.angle = -0.25f;
    bolt.spread = 0.1f;
    bolt.gravity = 0.1f;
    bolt.drag = 0.02f;
    bolt.lifetime = 90;
    bolt.bounces = 2;
    bolt.bounce = 0.5f;
    bolt.liquids = true;
    bolt.through = { m.id("sand"), m.id("water") };
    bolt.light = { .colour = { 1, 0.55f, 0.2f }, .radius = 30, .ticks = 10, .fade = true };
    mote::ProjectilePart inner; // a trail's own projectile, at its defaults
    bolt.trail = { part_of(mote::SpawnPart{ .material = m.id("fire"), .chance = 0.5f }, 0, 3),
                   part_of(mote::EmitPart{ .particle = m.particle("spark"), .spread = 15 }),
                   part_of(inner, 0, 0, 1, 0.25f) };
    bolt.on_hit = "blast";
    bolt.on_end = "say \"bye\"";
    return { { part_of(mote::ExplodePart{ .radius = 9,
                                          .strength = 60,
                                          .push = 50,
                                          .throw_fraction = 0.3f,
                                          .throw_speed = 100,
                                          .leave = m.id("fire"),
                                          .leave_chance = 0.15f }),
               part_of(mote::ExplodePart{ .radius = 3, .strength = 100 }, 2),
               part_of(mote::ExplodePart{ }),
               part_of(mote::SpawnPart{ .material = m.id("oil"),
                                        .radius = 4,
                                        .chance = 0.75f,
                                        .over = { m.id("sand") } },
                       1, 2, 3, 0.5f),
               part_of(mote::EmitPart{ .particle = m.particle("spark"),
                                       .n = 12,
                                       .vx = -3.5f,
                                       .vy = 1e-3f,
                                       .spread = 40 }),
               part_of(mote::LightPart{
                       .colour = { 0.2f, 0.4f, 1 }, .radius = 48, .ticks = 20, .fade = false }),
               part_of(mote::LightPart{ }), part_of(mote::PushPart{ .radius = 12, .speed = -40 }),
               part_of(mote::PushPart{ }), part_of(bolt, 5), part_of(mote::ProjectilePart{ }),
               part_of(mote::PlayPart{ .name = "bomblet",
                                       .count = 5,
                                       .angle = std::numbers::pi_v<float>,
                                       .spread = 1.6f,
                                       .speed = 70 }),
               part_of(mote::PlayPart{ .name = "pop" }, 0, 4, 0),
               part_of(mote::SignalPart{ .name = "shake" }) } };
}

} // namespace

TEST_CASE("an effect's source reads back as the same definition, for every kind of part")
{
    const Folder folder({ { "main.lua", "" } });
    mote::Simulation simulation(standard(), 4, 4, 1, folder.path());
    REQUIRE(simulation.start());
    mote::World &world = simulation.world();
    world.define_effect("every_kind", every_kind(standard()));
    const std::string source = mote::effect_source(world, "every_kind");
    INFO(source);
    CHECK(source.starts_with(mote::effect_source_mark));
    folder.write("effects/copy.lua", source);
    CHECK(run(simulation, "table.concat(world.load_effects(), ' ')") == "copy");
    REQUIRE(world.effect_def("copy") != nullptr);
    CHECK(*world.effect_def("copy") == *world.effect_def("every_kind"));
    CHECK_THROWS_AS(mote::effect_source(world, "nothing"), std::out_of_range);
}

TEST_CASE("an effect's source leaves out the defaults, and writes a projectile a field a line")
{
    const Folder folder({ { "main.lua", "" } });
    mote::Simulation simulation(standard(), 4, 4, 1, folder.path());
    REQUIRE(simulation.start());
    run(simulation, R"(world.define_effect("fire_bolt", {
        { projectile = {
            speed = 180, gravity = 0.1, lifetime = 90,
            light = { colour = { r = 1, g = 0.55, b = 0.2 }, radius = 30 },
            trail = {
                { every = 3, spawn = { material = "fire", chance = 0.5 } },
                { emit = { particle = "spark", spread = 15 } },
            },
            on_hit = "blast", on_end = "blast",
        } },
        { carve = { radius = 4 }, at = 2 },
        { effect = "pop", every = 4, times = 0 },
    }))");
    CHECK(mote::effect_source(simulation.world(), "fire_bolt")
          == R"(-- Written by Mote's effects editor (design 0041).
return {
    { projectile = {
        speed = 180,
        gravity = 0.1,
        lifetime = 90,
        light = { colour = { r = 1, g = 0.55, b = 0.2 }, radius = 30 },
        trail = {
            { spawn = { material = "fire", chance = 0.5 }, every = 3 },
            { emit = { particle = "spark", spread = 15 } },
        },
        on_hit = "blast",
        on_end = "blast",
    } },
    { carve = { radius = 4 }, at = 2 },
    { effect = "pop", every = 4, times = 0 },
}
)");
}

TEST_CASE("world.load_effects defines each file in effects/, by name, in order")
{
    const Folder folder({ { "main.lua", "" },
                          { "effects/zap.lua", "return { { signal = 'zap' } }" },
                          { "effects/boom.lua", "return { { carve = { radius = 2 } } }" },
                          { "effects/notes.txt", "not an effect" } });
    mote::Simulation simulation(standard(), 4, 4, 1, folder.path());
    REQUIRE(simulation.start());
    CHECK(run(simulation, "table.concat(world.load_effects(), ' ')") == "boom zap");
    CHECK(simulation.world().effect_names() == std::vector<std::string>{ "boom", "zap" });

    // A file read again: what was saved is what is loaded.
    folder.write("effects/zap.lua", "return { { signal = 'zip' } }");
    run(simulation, "world.load_effects()");
    const auto &zap =
            std::get<mote::SignalPart>(simulation.world().effect_def("zap")->parts[0].action);
    CHECK(zap.name == "zip");

    // Mistakes name the file.
    folder.write("effects/bad.lua", "return { { explode = { radius = 'big' } } }");
    CHECK_THAT(attempt(simulation, "world.load_effects()").text,
               ContainsSubstring("world.load_effects: effects/bad.lua: world.define_effect: part "
                                 "1, explode: radius must be a number"));
    std::filesystem::remove(folder.path() / "effects/bad.lua");
    folder.write("effects/bad name.lua", "return { }");
    CHECK_THAT(attempt(simulation, "world.load_effects()").text,
               ContainsSubstring("effects/bad name.lua: a name is letters"));
}

TEST_CASE("a figure from figures/ animates a character, and on_animation hears its events")
{
    // Design 0043, D8.
    const Folder folder({ { "main.lua", R"(
        seen = {}
        function on_start()
            world.fill_rect(0, 100, 255, 110, "stone")
            world.load_figures()
            hero = world.spawn_character(60, 100, { material = "wood", width = 4, height = 8,
                                                    step = 2, figure = "hero" })
        end
        function on_animation(e)
            seen[#seen + 1] = e.type .. ":" .. e.animation .. ":" .. (e.event or "") .. ":"
                              .. (e.body == hero and "hero" or "?")
        end
    )" },
                          { "figures/hero.lua", R"(
        local body = { " ww ", " wsw", " ww ", " ww ", " ww ", " ww " }
        local function with(legs)
            local rows = {}
            for i, row in ipairs(body) do rows[i] = row end
            rows[7], rows[8] = legs, legs
            return rows
        end
        return {
            width = 4, height = 8,
            legend = { w = "wood", s = "stone" },
            frames = { stand = with(" ww "), apart = with("w  w"), swing = with("ww w") },
            animations = {
                stand = { frames = { "stand" } },
                walk = { frames = { "apart", "stand" }, stride = 2 },
                attack = { frames = { "swing", { "stand", event = "hit", ticks = 2 } },
                           ticks = 3, play = "once" },
            },
        }
    )" } });
    mote::Simulation simulation(standard(), 4, 4, 1, folder.path());
    REQUIRE(simulation.start());
    CHECK(simulation.world().figure_names() == std::vector<std::string>{ "hero" });
    for (int i = 0; i < 60; ++i)
        simulation.step();
    CHECK(run(simulation, "local c = world.character(hero) return c.animation, c.frame, c.facing")
          == "stand, stand, 1");
    CHECK(run(simulation, "world.animate(hero, 'attack')") == "true");
    CHECK(run(simulation, "world.animate(hero, 'dance')") == "false");
    for (int i = 0; i < 10; ++i)
        simulation.step();
    CHECK(simulation.script_status().errors == 0);
    CHECK(run(simulation, "table.concat(seen, ' ')") == "event:attack:hit:hero end:attack::hero");
    CHECK(run(simulation, "world.face(hero, -1)") == "true");
    CHECK(run(simulation,
              "world.animate(hero, 'attack') world.animate(hero, nil) "
              "return world.character(hero).facing")
          == "-1");
    simulation.step();
    CHECK(run(simulation, "world.character(hero).animation") == "stand");
}

TEST_CASE("world.define_figure names what is wrong with its table")
{
    const Folder folder({ { "main.lua", "" } });
    mote::Simulation simulation(standard(), 4, 4, 1, folder.path());
    REQUIRE(simulation.start());
    const auto fails = [&](const std::string &code) {
        const Result result = attempt(simulation, code);
        CHECK_FALSE(result.ok);
        return result.text;
    };
    const std::string ok = "width = 2, height = 2, legend = { w = 'wood' }, ";
    CHECK_THAT(fails("world.define_figure('x', { " + ok
                     + "frames = { a = { 'ww', 'wq' } }, animations = { stand = { frames = { 'a' "
                       "} } } })"),
               ContainsSubstring("world.define_figure: frame \"a\" row 2 has \"q\", which the "
                                 "legend doesn't name"));
    CHECK_THAT(fails("world.define_figure('x', { " + ok
                     + "frames = { a = { 'ww', 'www' } }, animations = { stand = { frames = { "
                       "'a' } } } })"),
               ContainsSubstring("frame \"a\" row 2 is 3 wide, not 2"));
    CHECK_THAT(fails("world.define_figure('x', { " + ok
                     + "frames = { a = { 'ww', 'ww' } }, animations = { stand = { frames = { 'a' "
                       "}, play = 'twice' } } })"),
               ContainsSubstring("play must be \"loop\", \"ping_pong\" or \"once\""));
    CHECK_THAT(fails("world.define_figure('x', { " + ok
                     + "frames = { a = { 'ww', 'ww' } }, animations = { walk = { frames = { 'a' "
                       "} } } })"),
               ContainsSubstring("has no \"stand\" animation"));
    CHECK_THAT(
            fails("world.define_figure('x', { " + ok + "frames = {}, animations = {}, hats = 1 })"),
            ContainsSubstring("def has no field \"hats\""));
    CHECK_THAT(fails("world.spawn_character(10, 10, { material = 'wood', figure = 'nobody' })"),
               ContainsSubstring("no figure \"nobody\""));
    CHECK_THAT(fails("world.animate(1, '')"), ContainsSubstring("nil gives the engine its choice"));
    CHECK(simulation.world().figure_names().empty());
}

TEST_CASE("world.load_effects with no effects folder defines nothing")
{
    const Folder folder({ { "main.lua", "" } });
    mote::Simulation simulation(standard(), 4, 4, 1, folder.path());
    REQUIRE(simulation.start());
    CHECK(run(simulation, "#world.load_effects()") == "0");
}

TEST_CASE("world.light reads a light back as world.add_light took it, and world.lights lists "
          "them",
          "[scripts]")
{
    const Folder folder({ { "main.lua", "" } });
    mote::Simulation simulation(standard(), 4, 4, 1, folder.path());
    REQUIRE(simulation.start());
    run(simulation, R"(
        world.fill_rect(0, 200, 255, 255, "stone")
        box = world.spawn_box(100, 150, 8, 8, "wood")
        torch = world.add_light({ x = 10, y = 20, colour = { r = 1, g = 0.5, b = 0.25 },
                                  radius = 30, flicker = { amount = 0.5, rate = 2 } })
        lantern = world.add_light({ body = box, y = -6 })
    )");
    CHECK(run(simulation,
              "local l = world.light(torch) return l.x, l.y, l.body, l.colour.r, l.colour.g, "
              "l.colour.b, l.radius, l.flicker.amount, l.flicker.rate, l.flicker.size, "
              "l.flicker.colour")
          == "10, 20, 0, 1, 0.5, 0.25, 30, 0.5, 2, 4, nil");
    CHECK(run(simulation, "local l = world.light(lantern) return l.body == box, l.x, l.y")
          == "true, 0, -6");
    CHECK(run(simulation, "return table.concat(world.lights(), ',') == torch .. ',' .. lantern")
          == "true");
    CHECK(run(simulation,
              "world.move_light(torch, 40, 50) local l = world.light(torch) "
              "return l.x, l.y")
          == "40, 50");
    // A light goes when it is removed, or with its body.
    CHECK(run(simulation, "world.remove_light(torch) return world.light(torch)") == "nil");
    run(simulation, "world.remove_body(box)");
    simulation.step();
    CHECK(run(simulation, "return world.light(lantern), #world.lights()") == "nil, 0");
    CHECK_THAT(attempt(simulation, "world.light('torch')").text,
               ContainsSubstring("world.light: a light's id must be a number"));
}

TEST_CASE("world.projectiles gives where an effect's projectiles are, and how fast they go",
          "[scripts]")
{
    const Folder folder({ { "main.lua", "" } });
    mote::Simulation simulation(standard(), 4, 4, 1, folder.path());
    REQUIRE(simulation.start());
    run(simulation, R"(
        world.define_effect("bolt", { { projectile = { speed = 60, lifetime = 30 } } })
        world.define_effect("flash", { { light = { radius = 10, ticks = 100 } } })
        bolt = world.play("bolt", 20.5, 100.5, { angle = 0 })
        flash = world.play("flash", 50, 50)
    )");
    // Played from the next tick.
    CHECK(run(simulation, "return #world.projectiles(bolt)") == "0");
    for (int i = 0; i < 11; ++i)
        simulation.step();
    // Loosed in its effect's first tick, and moved in it: eleven ticks, at a cell a tick.
    CHECK(run(simulation,
              "local p = world.projectiles(bolt) return #p, p[1].vx, p[1].vy, "
              "p[1].age, p[1].y, math.floor(p[1].x + 0.5)")
          == "1, 60, 0, 11, 100.5, 32");
    CHECK(run(simulation, "return world.effect(bolt).projectiles") == "1");
    CHECK(run(simulation, "return #world.projectiles(flash)") == "0");
    for (int i = 0; i < 40; ++i)
        simulation.step();
    CHECK(run(simulation, "return world.projectiles(bolt)") == "nil");
    CHECK_THAT(attempt(simulation, "world.projectiles()").text,
               ContainsSubstring("world.projectiles: takes 1 argument"));
}

TEST_CASE("world.count with loose leaves out the cells of bodies", "[scripts]")
{
    const Folder folder({ { "main.lua", "" } });
    mote::Simulation simulation(standard(), 4, 4, 1, folder.path());
    REQUIRE(simulation.start());
    run(simulation, R"(
        world.fill_rect(0, 200, 255, 255, "stone")
        world.fill_rect(10, 190, 19, 199, "wood") -- 100 loose cells
        box = world.spawn_box(100, 150, 8, 8, "wood") -- 64 in a body
    )");
    simulation.step();
    CHECK(run(simulation,
              "return world.count('wood'), world.count('wood', { loose = true }), "
              "world.count('wood', { loose = false })")
          == "164, 100, 164");
    CHECK(run(simulation,
              "return world.count(104, 154, 20, 'wood'), "
              "world.count(104, 154, 20, 'wood', { loose = true })")
          == "64, 0");
    CHECK_THAT(attempt(simulation, "world.count('wood', { lose = true })").text,
               ContainsSubstring("world.count: options has one field, loose"));
    CHECK_THAT(attempt(simulation, "world.count('wood', { loose = 1 })").text,
               ContainsSubstring("world.count: options.loose must be a boolean"));
    CHECK_THAT(attempt(simulation, "world.count(1, 2, 3)").text,
               ContainsSubstring("world.count: takes 1, 2, 4 or 5 arguments, not 3"));
}

TEST_CASE("world.temperature, heat and the ambient temperature, and their mistakes", "[heat]")
{
    const Folder folder({ { "main.lua", "" } });
    mote::Simulation simulation(standard(), 2, 2, 1, folder.path());
    REQUIRE(simulation.start());
    CHECK(run(simulation, "return world.ambient_temperature()") == "20");
    run(simulation, "world.fill_rect(10, 10, 20, 20, 'stone') world.heat(15, 15, 1, 100)");
    CHECK(run(simulation, "return world.temperature(15, 15)") == "120");
    CHECK(run(simulation, "return world.temperature(17, 15)") == "20");
    run(simulation, "world.set_ambient_temperature(-10)");
    CHECK(run(simulation, "return world.temperature(19, 19)") == "-10");
    CHECK_THAT(attempt(simulation, "world.set_ambient_temperature(-400)").text,
               ContainsSubstring("world.set_ambient_temperature: degrees must be -273.15 or more"));
    CHECK_THAT(attempt(simulation, "world.heat(1, 2, -1, 5)").text,
               ContainsSubstring("world.heat: radius must be from 0 to 1000"));
    CHECK_THAT(attempt(simulation, "world.heat(1, 2, 3, 0/0)").text,
               ContainsSubstring("world.heat: degrees must be a finite number"));
    CHECK_THAT(attempt(simulation, "world.temperature(1)").text,
               ContainsSubstring("world.temperature: takes 2 arguments, not 1"));
}
