// Saving to disk (design 0046), through mote::Simulation and the scripts' `saves`.

#include <mote/materials.h>
#include <mote/simulation.h>
#include <mote/world.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <ranges>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

using Catch::Matchers::ContainsSubstring;

namespace {

/// The standard materials, and flesh for a character, brick for a back layer and blood
/// to coat with.
const mote::Materials &standard()
{
    static const mote::Materials materials = [] {
        mote::Materials m = mote::standard_materials();
        m.add({ .name = "flesh", .density = 0.9f, .colours = { mote::rgb(220, 170, 140) } });
        m.add({ .name = "brick", .colours = { mote::rgb(140, 60, 40) } });
        m.add_coating(
                { .name = "blood", .colours = { mote::rgb(150, 0, 0) }, .grows_on = { "stone" } });
        m.add_coating(
                { .name = "moss", .colours = { mote::rgb(0, 200, 0) }, .grows_on = { "stone" } });
        return m;
    }();
    return materials;
}

/// The standard materials, coatings and particles, added in the other order, with no
/// reactions: the same names at other ids. Without `leave_out`, if one is given.
mote::Materials reversed(const std::string &leave_out = { })
{
    mote::Materials out;
    const mote::Materials &from = standard();
    for (const mote::MaterialDef &def : std::views::reverse(from.all())) {
        if (def.name != "air" && def.name != leave_out)
            out.add(def);
    }
    for (const mote::CoatingDef &def : std::views::reverse(from.coatings()))
        out.add_coating(def);
    for (const mote::ParticleDef &def : std::views::reverse(from.particles()))
        out.add_particle(def);
    return out;
}

/// A folder, removed at the end of the test.
class Folder
{
public:
    explicit Folder(const std::map<std::string, std::string> &files = { })
    {
        static std::atomic<int> next = 0;
        m_path = std::filesystem::temp_directory_path()
                / ("mote-saves-" + std::to_string(next++) + "-"
                   + std::to_string(reinterpret_cast<std::uintptr_t>(this)));
        std::filesystem::remove_all(m_path);
        std::filesystem::create_directories(m_path);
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
        std::ofstream(file, std::ios::binary) << text;
    }
    std::string read(const std::string &name) const
    {
        std::ifstream in(m_path / name, std::ios::binary);
        return { std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>() };
    }
    std::filesystem::path operator/(const std::string &name) const { return m_path / name; }
    const std::filesystem::path &path() const { return m_path; }

private:
    std::filesystem::path m_path;
};

std::string run(mote::Simulation &simulation, const std::string &code)
{
    try {
        return simulation.lua(code);
    } catch (const std::runtime_error &error) {
        FAIL(code << " -> " << error.what());
        return { };
    }
}

/// Every cell's material by name, and the back layer's, row by row.
std::vector<std::string> cells(const mote::World &world, const mote::Materials &materials)
{
    std::vector<std::string> all;
    for (int y = 0; y < world.height(); ++y) {
        for (int x = 0; x < world.width(); ++x) {
            all.push_back(materials[world.material_at(x, y)].name);
            all.push_back(materials[world.back_at(x, y)].name);
        }
    }
    return all;
}

std::vector<std::pair<mote::BodyId, mote::BodyState>> bodies(const mote::World &world)
{
    std::vector<std::pair<mote::BodyId, mote::BodyState>> all;
    world.for_each_body([&](mote::BodyId b, const mote::BodyState &s) { all.emplace_back(b, s); });
    return all;
}

/// A game with something of each kind the world keeps: water, a floating box, a character
/// with a figure, a trigger, a back layer, and a bolt in flight with its effect after it.
const char *const scene = R"(
    function on_start()
        world.fill_rect(0, 200, 255, 255, "stone")
        world.fill_rect(10, 170, 119, 199, "water")
        world.paint_back(0, 100, 255, 199, "brick")
        world.spawn_box(50, 150, 12, 8, "wood")
        world.define_figure("p", {
            width = 4, height = 4, legend = { f = "flesh", e = "wood" },
            frames = { stand = { "  e ", "ffff", "ffff", "f  f" } },
            animations = { stand = { frames = { "stand" } } },
        })
        player = world.spawn_character(180, 199, { material = "flesh", figure = "p" })
        pool = world.add_trigger({ x0 = 10, y0 = 170, x1 = 119, y1 = 199, materials = { "water" } })
        world.fill_rect(240, 150, 245, 199, "stone")
        world.define_effect("bolt", {
            { projectile = { speed = 60, lifetime = 200, on_hit = "flash" } },
        })
        world.define_effect("flash", { { light = { radius = 20, ticks = 30 } } })
        keep.hits = keep.hits or 0
        keep.player = player
    end
    function on_effect(e)
        if e.type == "hit" then keep.hits = keep.hits + 1 end
    end
    function on_load(name) loaded = name end
)";

} // namespace

TEST_CASE("a save read back is the game as it was written: world, tick, seed and keep", "[saves]")
{
    const Folder scripts({ { "main.lua", scene } });
    const Folder saves;
    mote::Simulation a(standard(), 4, 4, 7, scripts.path());
    a.set_saves_folder(saves.path());
    REQUIRE(a.start());
    for (int i = 0; i < 60; ++i)
        a.step();
    run(a, "bolt = world.play('bolt', 200.5, 180.5, { angle = 0 }) world.save('upstairs')");
    a.step();
    a.step();
    REQUIRE(run(a, "world.effect(bolt).projectiles") == "1");
    run(a, "keep.shared = { n = 1 } keep.again = keep.shared keep.loop = keep");
    a.write_save(saves / "one.save");

    const std::vector<std::string> was = cells(a.world(), standard());
    const auto were = bodies(a.world());
    const std::string character = run(a,
                                      "local c = world.character(player) "
                                      "return c.x, c.y, c.facing, c.animation");
    const std::string trigger = run(a, "local t = world.trigger(pool) return t.count, t.filled");
    const std::uint64_t tick = a.world().tick();

    // Another game, another seed, with the same scripts, a few ticks in.
    mote::Simulation b(standard(), 4, 4, 99, scripts.path());
    b.set_saves_folder(saves.path());
    REQUIRE(b.start());
    for (int i = 0; i < 5; ++i)
        b.step();
    REQUIRE(b.read_save(saves / "one.save"));

    CHECK(b.world().tick() == tick);
    CHECK(b.world().seed() == 7);
    CHECK(run(b, "loaded") == "one");
    CHECK(cells(b.world(), standard()) == was);
    const auto are = bodies(b.world());
    REQUIRE(are.size() == were.size());
    for (std::size_t i = 0; i < were.size(); ++i) {
        CHECK(are[i].first == were[i].first);
        // As a load from memory: within 1e-4 of a cell (design 0016, implementation notes).
        CHECK(std::fabs(are[i].second.x - were[i].second.x) <= 1e-4f);
        CHECK(std::fabs(are[i].second.y - were[i].second.y) <= 1e-4f);
        CHECK(are[i].second.cells == were[i].second.cells);
    }
    CHECK(run(b, "local c = world.character(keep.player) return c.x, c.y, c.facing, c.animation")
          == character);
    CHECK(run(b, "local t = world.trigger(1) return t.count, t.filled") == trigger);
    CHECK(run(b, "world.load('upstairs')") == "true"); // the worlds the scripts saved
    REQUIRE(b.read_save(saves / "one.save"));
    // keep, with its shared table and its cycle.
    CHECK(run(b, "keep.shared.n, keep.again == keep.shared, keep.loop == keep") == "1, true, true");

    // The bolt flies on and hits the wall; its flash runs.
    CHECK(run(b, "keep.hits") == "0");
    for (int i = 0; i < 60; ++i)
        b.step();
    CHECK(b.script_status().errors == 0);
    CHECK(run(b, "keep.hits") == "1");
}

TEST_CASE("a save maps its materials by name, and refuses one this game hasn't", "[saves]")
{
    const Folder saves;
    mote::Simulation a(standard(), 2, 2, 1, { });
    a.world().fill_rect(0, 100, 127, 127, standard().id("stone"));
    a.world().fill_rect(10, 80, 60, 99, standard().id("water"));
    a.world().fill_rect(70, 80, 90, 99, standard().id("sand"));
    a.world().spawn_box(100, 60, 8, 8, standard().id("wood"));
    REQUIRE(a.world().coat_rect(0, 100, 127, 100, standard().coating("blood"), 3) > 0);
    a.write_save(saves / "a.save");

    const mote::Materials other = reversed();
    REQUIRE(other.id("stone") != standard().id("stone"));
    mote::Simulation b(other, 2, 2, 1, { });
    REQUIRE(b.read_save(saves / "a.save"));
    CHECK(cells(b.world(), other) == cells(a.world(), standard()));
    REQUIRE(other.coating("blood") != standard().coating("blood"));
    CHECK(b.world().coating_at(5, 100).coating == other.coating("blood"));
    CHECK(b.world().coating_at(5, 100).amount == a.world().coating_at(5, 100).amount);

    const mote::Materials fewer = reversed("sand");
    mote::Simulation c(fewer, 2, 2, 1, { });
    c.world().fill_rect(0, 0, 3, 3, fewer.id("stone"));
    std::string error;
    CHECK_FALSE(c.read_save(saves / "a.save", &error));
    CHECK_THAT(error, ContainsSubstring("the material \"sand\""));
    CHECK(fewer[c.world().material_at(1, 1)].name == "stone"); // as it was

    mote::Simulation d(standard(), 3, 2, 1, { });
    CHECK_FALSE(d.read_save(saves / "a.save", &error));
    CHECK_THAT(error, ContainsSubstring("cells"));
}

TEST_CASE("a broken save, or one of another format, is refused, and the game goes on as it was",
          "[saves]")
{
    const Folder saves;
    mote::Simulation a(standard(), 2, 2, 1, { });
    a.world().fill_rect(0, 100, 127, 127, standard().id("stone"));
    a.write_save(saves / "good.save");
    const std::string good = saves.read("good.save");
    a.world().clear();
    a.world().fill_rect(0, 0, 3, 3, standard().id("sand"));
    const auto as_it_was = [&] {
        CHECK(standard()[a.world().material_at(1, 1)].name == "sand");
        CHECK(standard()[a.world().material_at(1, 110)].name == "air");
    };

    std::string error;
    std::string flipped = good;
    char &byte = flipped[flipped.size() - 3];
    byte = static_cast<char>(static_cast<unsigned char>(byte) ^ 0x10U);
    saves.write("flipped.save", flipped);
    CHECK_FALSE(a.read_save(saves / "flipped.save", &error));
    CHECK_THAT(error, ContainsSubstring("CRC"));
    as_it_was();

    saves.write("short.save", good.substr(0, good.size() / 2));
    CHECK_FALSE(a.read_save(saves / "short.save", &error));
    CHECK_THAT(error, ContainsSubstring("broken"));
    as_it_was();

    std::string later = good;
    later[8] = 2; // the format: a u32 after "MOTESAVE"
    saves.write("later.save", later);
    CHECK_FALSE(a.read_save(saves / "later.save", &error));
    CHECK_THAT(error, ContainsSubstring("format 2"));
    CHECK_THAT(error, ContainsSubstring("reads format 1"));
    as_it_was();

    saves.write("text.save", "return {}");
    CHECK_FALSE(a.read_save(saves / "text.save", &error));
    CHECK_THAT(error, ContainsSubstring("not a Mote save"));
    CHECK_FALSE(a.read_save(saves / "none.save", &error));
    as_it_was();

    REQUIRE(a.read_save(saves / "good.save"));
    CHECK(standard()[a.world().material_at(1, 110)].name == "stone");
}

TEST_CASE("a write that fails leaves the old save as it was, and no temporary file", "[saves]")
{
    const Folder saves;
    mote::Simulation a(standard(), 2, 2, 1, { });
    a.write_save(saves / "s.save");
    const std::string before = saves.read("s.save");
    REQUIRE_FALSE(before.empty());
    a.world().fill_rect(0, 0, 50, 50, standard().id("stone"));

    // A folder where the temporary file goes: it can't be written.
    std::filesystem::create_directories(saves / "s.save.tmp");
    CHECK_THROWS_AS(a.write_save(saves / "s.save"), std::runtime_error);
    CHECK(saves.read("s.save") == before);
    std::filesystem::remove(saves / "s.save.tmp");

    a.write_save(saves / "s.save");
    CHECK(saves.read("s.save") != before);
    CHECK_FALSE(std::filesystem::exists(saves / "s.save.tmp"));
}

TEST_CASE("saves.write, list and remove; a bad name or no folder is nil and a message", "[saves]")
{
    const Folder scripts({ { "main.lua", "" } });
    const Folder saves;
    mote::Simulation simulation(standard(), 2, 2, 1, scripts.path());
    simulation.set_saves_folder(saves.path());
    REQUIRE(simulation.start());

    CHECK(run(simulation, "saves.write('first', { depth = 3, who = 'rat' })") == "true, nil");
    CHECK(std::filesystem::is_regular_file(saves / "first.save"));
    CHECK(run(simulation, "saves.write('Second run-2_b')") == "true, nil");
    // Newest first: set the times, since two writes can share a second.
    std::filesystem::last_write_time(saves / "first.save",
                                     std::filesystem::last_write_time(saves / "first.save")
                                             - std::chrono::hours(1));
    CHECK(run(simulation,
              "local l = saves.list() return #l, l[1].name, l[2].name, "
              "l[2].info.depth, l[2].info.who, l[1].info, type(l[1].time)")
          == "2, Second run-2_b, first, 3, rat, nil, number");

    CHECK_THAT(run(simulation, "saves.write('../up')"),
               ContainsSubstring("nil, saves.write: \"../up\" can't name a save"));
    CHECK_THAT(run(simulation, "saves.write('x', { f = print })"),
               ContainsSubstring("info.f is a function"));
    CHECK_FALSE(std::filesystem::exists(saves / "x.save"));
    CHECK_THAT(run(simulation, "saves.read('nothing')"), ContainsSubstring("no save \"nothing\""));

    // One that isn't whole is left out: here its info claims 2 GB.
    using namespace std::string_literals;
    saves.write("broken.save", "MOTESAVE\x01\0\0\0\x01\0\0\0xINFO\0\xff\xff\xff\x7f\0\0\0\0"s);
    CHECK(run(simulation, "#saves.list()") == "2");

    CHECK(run(simulation, "saves.remove('first')") == "true");
    CHECK(run(simulation, "saves.remove('first')") == "false");
    CHECK(run(simulation, "#saves.list()") == "1");

    mote::Simulation none(standard(), 2, 2, 1, scripts.path());
    REQUIRE(none.start());
    CHECK_THAT(run(none, "saves.write('a')"), ContainsSubstring("no folder for saves"));
    CHECK(run(none, "#saves.list()") == "0");
}

TEST_CASE("saves.read is carried out once the hook returns, as a reload, and calls on_load",
          "[saves]")
{
    const Folder scripts({ { "main.lua", R"(
        reads = 0
        function on_start() world.fill_rect(0, 0, 9, 9, "stone") end
        function on_load(name)
            loaded = name
            first = math.random(1000000)
        end
        function on_reload() reloaded = true end
    )" } });
    const Folder saves;
    mote::Simulation simulation(standard(), 2, 2, 1, scripts.path());
    simulation.set_saves_folder(saves.path());
    REQUIRE(simulation.start());
    for (int i = 0; i < 10; ++i)
        simulation.step();
    run(simulation, "keep.n = 1 saves.write('s')");
    run(simulation, "keep.n = 2 world.clear()");

    // Asked for: nothing changes until the chunk has returned.
    CHECK(run(simulation, "saves.read('s') return keep.n, world.tick()") == "2, 10");
    simulation.step(); // the read, then tick 11
    CHECK(run(simulation, "keep.n, loaded, reloaded, world.tick()") == "1, s, nil, 11");
    CHECK(standard()[simulation.world().material_at(5, 5)].name == "stone");
    const std::string first = run(simulation, "first");

    // Read again: math.random draws the same, from the seed and the save's tick (D7).
    run(simulation, "saves.read('s')");
    simulation.ui(); // carried out after the frame's hooks, even when paused
    CHECK(run(simulation, "first, world.tick()") == first + ", 10");

    // Without on_load, on_reload.
    scripts.write("main.lua", "function on_reload() reloaded = true end");
    run(simulation, "saves.read('s')");
    simulation.ui();
    CHECK(run(simulation, "reloaded, loaded") == "true, nil");
}

TEST_CASE("a read whose on_load fails keeps the game as it was", "[saves]")
{
    const Folder scripts({ { "main.lua", R"(
        function on_start() world.fill_rect(0, 0, 9, 9, "stone") end
    )" } });
    const Folder saves;
    mote::Simulation simulation(standard(), 2, 2, 1, scripts.path());
    simulation.set_saves_folder(saves.path());
    REQUIRE(simulation.start());
    simulation.write_save(saves / "s.save");
    run(simulation, "keep.n = 5 world.clear() world.fill_rect(20, 20, 29, 29, 'sand') x = 1");
    simulation.step();

    scripts.write("main.lua", "function on_load() error('no') end");
    std::string error;
    CHECK_FALSE(simulation.read_save(saves / "s.save", &error));
    CHECK_THAT(error, ContainsSubstring("on_load"));
    CHECK_THAT(error, ContainsSubstring("no"));
    CHECK(run(simulation, "keep.n, x, world.tick()") == "5, 1, 1");
    CHECK(standard()[simulation.world().material_at(25, 25)].name == "sand");
    CHECK(standard()[simulation.world().material_at(5, 5)].name == "air");
}

TEST_CASE("settings are kept as text in the saves folder, written after on_quit and read "
          "before main.lua",
          "[saves]")
{
    const Folder scripts({ { "main.lua", R"(
        seen = settings.volume
        function on_quit() settings.quits = (settings.quits or 0) + 1 end
    )" } });
    const Folder saves;
    {
        mote::Simulation simulation(standard(), 2, 2, 1, scripts.path());
        simulation.set_saves_folder(saves.path());
        REQUIRE(simulation.start());
        CHECK(run(simulation, "type(settings), seen") == "table, nil");
        run(simulation, "settings.volume = 0.5 settings.keys = { jump = 'Space', [1] = true }");
        run(simulation, "settings.keys.list = { 'a', 'b\\n' }");
        simulation.reload(); // a reload keeps them, as keep
        CHECK(run(simulation, "seen") == "0.5");
        simulation.quit();
    }
    CHECK(saves.read("settings.lua")
          == "-- The game's settings (design 0046, D8): plain data, read when the game starts.\n"
             "return {\n"
             "    keys = {\n"
             "        [1] = true,\n"
             "        jump = \"Space\",\n"
             "        list = {\n"
             "            [1] = \"a\",\n"
             "            [2] = \"b\\n\",\n"
             "        },\n"
             "    },\n"
             "    quits = 1,\n"
             "    volume = 0.5,\n"
             "}\n");
    {
        mote::Simulation simulation(standard(), 2, 2, 1, scripts.path());
        simulation.set_saves_folder(saves.path());
        REQUIRE(simulation.start());
        CHECK(run(simulation, "seen, settings.quits, settings.keys.list[2]") == "0.5, 1, b\n");
        // A cycle can't be text: saves.write_settings says so, and the file stays.
        CHECK_THAT(run(simulation, "settings.me = settings return saves.write_settings()"),
                   ContainsSubstring("settings.me holds itself"));
        CHECK_THAT(saves.read("settings.lua"), ContainsSubstring("quits = 1"));
    }
}

TEST_CASE("settings.lua is read as data only: it can call nothing and can't run on", "[saves]")
{
    const Folder scripts({ { "main.lua", "" } });
    const Folder saves;
    const auto start = [&](const std::string &text) {
        saves.write("settings.lua", text);
        mote::Simulation simulation(standard(), 2, 2, 1, scripts.path());
        simulation.set_saves_folder(saves.path());
        REQUIRE(simulation.start());
        return std::pair{ run(simulation, "next(settings) == nil"),
                          simulation.script_status().last_error };
    };
    auto [empty, error] = start("return { a = print('hi') }");
    CHECK(empty == "true");
    CHECK_THAT(error, ContainsSubstring("settings.lua"));
    std::tie(empty, error) = start("while true do end");
    CHECK(empty == "true");
    CHECK_THAT(error, ContainsSubstring("runs too long"));
    std::tie(empty, error) = start("return { a = ('x'):rep(3) }");
    CHECK(empty == "true");
    std::tie(empty, error) = start("return { a = 1, b = { 'two' } }");
    CHECK(empty == "false");
}
