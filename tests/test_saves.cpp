// Saving to disk (design 0046), through mote::Simulation and the scripts' `saves`.

#include <mote/materials.h>
#include <mote/simulation.h>
#include <mote/world.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <algorithm>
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

    // A save of another size gives the world its size (design 0048, D1).
    mote::Simulation d(standard(), 3, 2, 1, { });
    REQUIRE(d.read_save(saves / "a.save", &error));
    CHECK(d.world().chunks_x() == 2);
    CHECK(cells(d.world(), standard()) == cells(a.world(), standard()));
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

TEST_CASE("a trigger that counts no materials is never filled, after a save read back too",
          "[saves]")
{
    // From C++, at_least 0 is allowed with no materials: there is nothing to count, so it
    // never fills. Lua asks for 1 or more.
    const Folder scripts({ { "main.lua", "" } });
    const Folder saves;
    mote::Simulation a(standard(), 2, 2, 1, scripts.path());
    a.set_saves_folder(saves.path());
    REQUIRE(a.start());
    mote::TriggerDef def;
    def.x1 = 9;
    def.y1 = 9;
    def.at_least = 0;
    const mote::TriggerId plate = a.world().add_trigger(def);
    a.step();
    a.write_save(saves / "plate.save");
    REQUIRE(a.read_save(saves / "plate.save"));
    a.step();
    CHECK(a.world().trigger_events().empty());
    CHECK_FALSE(a.world().trigger(plate)->filled);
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
        // Nor a table reached twice: a chain of them would double the text at each link,
        // a billion copies for a chain 30 long. It is refused at once.
        CHECK_THAT(run(simulation, R"(settings.me = nil
            local t = {}
            for _ = 1, 30 do t = { a = t, b = t } end
            settings.chain = t
            return saves.write_settings())"),
                   ContainsSubstring("is the same table as settings.chain"));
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

TEST_CASE("a world's file read in a new session brings back its tick and the next body's id",
          "[saves][places]")
{
    const Folder scripts({ { "main.lua", "" } });
    const Folder saves;
    std::string gone;
    {
        mote::Simulation before(standard(), 2, 2, 1, scripts.path());
        before.set_saves_folder(saves.path());
        REQUIRE(before.start());
        for (int i = 0; i < 500; ++i)
            before.step();
        // A body made and taken away before the write: its id is never given again.
        gone = run(before,
                   "local id = world.spawn_box(10, 10, 4, 4, 'stone') "
                   "world.remove_body(id) return id");
        REQUIRE(run(before, "return saves.write_world('vale/floor')") == "vale/floor.1, nil");
    }
    mote::Simulation after(standard(), 2, 2, 1, scripts.path());
    after.set_saves_folder(saves.path());
    REQUIRE(after.start());
    REQUIRE(after.world().tick() < 500);
    CHECK(run(after, "return saves.read_world('vale/floor.1')") == "true, nil");
    CHECK(after.world().tick() == 500); // forward to the file's (design 0068, D1)
    CHECK(std::stoul(run(after, "return world.spawn_box(10, 10, 4, 4, 'stone')"))
          > std::stoul(gone)); // D2
    // A file from earlier never takes the tick back.
    for (int i = 0; i < 100; ++i)
        after.step();
    CHECK(run(after, "return saves.read_world('vale/floor.1')") == "true, nil");
    CHECK(after.world().tick() == 600);
}

TEST_CASE("a file written before NEXT is read as before; a whole save keeps the next id too",
          "[saves][places]")
{
    const Folder scripts({ { "main.lua", "" } });
    const Folder saves;
    std::string kept;
    std::string gone;
    {
        mote::Simulation before(standard(), 2, 2, 1, scripts.path());
        before.set_saves_folder(saves.path());
        REQUIRE(before.start());
        kept = run(before, "return world.spawn_box(10, 10, 4, 4, 'stone')");
        gone = run(before,
                   "local id = world.spawn_box(30, 10, 4, 4, 'stone') "
                   "world.remove_body(id) return id");
        REQUIRE(run(before, "return saves.write_world('old')") == "old.1, nil");
        before.write_save(saves / "whole.save");
    }
    // The file as it was before design 0068: the NEXT section, its last 17 bytes, cut off.
    std::string bytes = saves.read("old.1.world");
    REQUIRE(bytes.substr(bytes.size() - 17, 4) == "NEXT");
    bytes.resize(bytes.size() - 17);
    saves.write("old.2.world", bytes);
    {
        mote::Simulation after(standard(), 2, 2, 1, scripts.path());
        after.set_saves_folder(saves.path());
        REQUIRE(after.start());
        CHECK(run(after, "return saves.read_world('old.2')") == "true, nil");
        // One past the highest body loaded, as before.
        CHECK(run(after, "return world.spawn_box(50, 10, 4, 4, 'stone')")
              == std::to_string(std::stoul(kept) + 1));
    }
    mote::Simulation after(standard(), 2, 2, 1, scripts.path());
    after.set_saves_folder(saves.path());
    REQUIRE(after.start());
    REQUIRE(after.read_save(saves / "whole.save"));
    CHECK(std::stoul(run(after, "return world.spawn_box(50, 10, 4, 4, 'stone')"))
          > std::stoul(gone));
}

TEST_CASE("saves.write_world writes a new file each time, and read_world loads it, its size too",
          "[saves][places]")
{
    const Folder scripts({ { "main.lua", "" } });
    const Folder saves;
    mote::Simulation simulation(standard(), 2, 2, 1, scripts.path());
    simulation.set_saves_folder(saves.path());
    REQUIRE(simulation.start());

    CHECK(run(simulation,
              "world.clear(3, 2) world.fill_rect(0, 100, 191, 127, 'stone') "
              "return saves.write_world('Amber Vale/places/floor 3', { depth = 3 })")
          == "Amber Vale/places/floor 3.1, nil");
    CHECK(std::filesystem::is_regular_file(saves / "Amber Vale/places/floor 3.1.world"));
    CHECK(run(simulation, "return saves.write_world('Amber Vale/places/floor 3')")
          == "Amber Vale/places/floor 3.2, nil");

    CHECK(run(simulation, "world.clear(2, 2) return world.width(), world.chunks_x()") == "128, 2");
    simulation.step();
    const std::uint64_t tick = simulation.world().tick();
    CHECK(run(simulation, "return saves.read_world('Amber Vale/places/floor 3.1')") == "true, nil");
    CHECK(simulation.world().width() == 192);
    CHECK(standard()[simulation.world().material_at(150, 110)].name == "stone");
    CHECK(simulation.world().tick() == tick); // the clock goes on (design 0048, D1)

    // Failures are nil and a message, and leave the world as it was.
    simulation.world().fill_rect(0, 0, 3, 3, standard().id("sand"));
    CHECK_THAT(run(simulation, "return saves.read_world('nope.1')"),
               ContainsSubstring("nil, saves.read_world: can't open"));
    CHECK_THAT(run(simulation, "return saves.read_world('Amber Vale/places/floor 3')"),
               ContainsSubstring("isn't a world file's name"));
    std::string damaged = saves.read("Amber Vale/places/floor 3.2.world");
    // A byte of the world's section, before NEXT's 17 (tag, compression, length, CRC, id).
    const std::size_t at = damaged.size() - 17 - 10;
    damaged[at] = static_cast<char>(static_cast<unsigned char>(damaged[at]) ^ 0x55U);
    saves.write("Amber Vale/places/floor 3.9.world", damaged);
    CHECK_THAT(run(simulation, "return saves.read_world('Amber Vale/places/floor 3.9')"),
               ContainsSubstring("damaged"));
    simulation.write_save(saves / "whole.save");
    std::filesystem::copy_file(saves / "whole.save", saves / "whole.1.world");
    CHECK_THAT(run(simulation, "return saves.read_world('whole.1')"),
               ContainsSubstring("a save, not a world's file"));
    CHECK(simulation.world().width() == 192);
    CHECK(standard()[simulation.world().material_at(1, 1)].name == "sand");
    CHECK_THAT(run(simulation, "return saves.write_world('a/b/c/d/e')"),
               ContainsSubstring("in up to four parts"));

    // The same in C++, to a file the caller names.
    simulation.write_world(saves / "here.world");
    simulation.world().clear(5, 1);
    std::string error;
    REQUIRE(simulation.read_world(saves / "here.world", &error));
    CHECK(simulation.world().width() == 192);
    CHECK_FALSE(simulation.read_world(saves / "none.world", &error));
    CHECK_THAT(error, ContainsSubstring("reading the world none.world"));
}

TEST_CASE("saves.write_data keeps plain data; list shows folders and kinds; remove takes a "
          "folder",
          "[saves][places]")
{
    const Folder scripts({ { "main.lua", "" } });
    const Folder saves;
    mote::Simulation simulation(standard(), 2, 2, 1, scripts.path());
    simulation.set_saves_folder(saves.path());
    REQUIRE(simulation.start());

    CHECK(run(simulation,
              "local who = { name = 'Ilse' } "
              "local index = { places = { cave = 'Amber Vale/places/cave.1' }, "
              "  history = { { year = 3, by = who }, { year = 5, by = who } } } "
              "index.self = index "
              "return saves.write_data('Amber Vale/world', index)")
          == "true, nil");
    CHECK(run(simulation,
              "local i = saves.read_data('Amber Vale/world') "
              "return i.places.cave, i.history[2].by.name, "
              "i.history[1].by == i.history[2].by, i.self == i")
          == "Amber Vale/places/cave.1, Ilse, true, true");
    CHECK_THAT(run(simulation, "return saves.read_data('Amber Vale/none')"),
               ContainsSubstring("nil, saves.read_data: can't open"));
    CHECK_THAT(run(simulation, "return saves.write_data('x', { f = print })"),
               ContainsSubstring("the data.f is a function"));

    CHECK(run(simulation, "return saves.write_world('Amber Vale/places/cave')")
          == "Amber Vale/places/cave.1, nil");
    CHECK(run(simulation, "saves.write('run')") == "true, nil");
    CHECK(run(simulation,
              "local l = saves.list() table.sort(l, function(a, b) return a.name < "
              "b.name end) return #l, l[1].name, l[1].kind, l[2].name, l[2].kind")
          == "2, Amber Vale, folder, run, save");
    CHECK(run(simulation,
              "local l = saves.list('Amber Vale') table.sort(l, function(a, b) "
              "return a.name < b.name end) return #l, l[1].name, l[1].kind, "
              "l[2].name, l[2].kind")
          == "2, Amber Vale/places, folder, Amber Vale/world, data");
    CHECK(run(simulation,
              "local l = saves.list('Amber Vale/places') "
              "return #l, l[1].name, l[1].kind, l[1].bytes > 0")
          == "1, Amber Vale/places/cave.1, world, true");

    CHECK(run(simulation, "return saves.remove('Amber Vale/places/cave.1')") == "true");
    CHECK(run(simulation, "return #saves.list('Amber Vale/places')") == "0");
    CHECK(run(simulation, "return saves.remove('Amber Vale')") == "true");
    CHECK_FALSE(std::filesystem::exists(saves / "Amber Vale"));
    CHECK(run(simulation, "return saves.remove('Amber Vale')") == "false");
    CHECK(run(simulation, "return #saves.list()") == "1");
}

TEST_CASE("a world's index and its places stay in step through a crash at any step",
          "[saves][places]")
{
    // The way design 0048 (D4) gives: a place written to a new file, the index after it,
    // the old file removed last; and on start, what a crash left tidied away.
    const Folder scripts({ { "main.lua", R"(
        function leave(name, crash_after)
            local file = assert(saves.write_world('W/places/' .. name))
            if crash_after == 'place' then return end
            local old = index.places[name]
            index.places[name] = file
            assert(saves.write_data('W/index', index))
            if crash_after == 'index' then return end
            if old then saves.remove(old) end
        end
        function start_again()
            index = assert(saves.read_data('W/index'))
            local keep = {}
            for _, file in pairs(index.places) do keep[#keep + 1] = file end
            return saves.tidy('W/places', keep)
        end
        function on_start() index = { places = {} } end
    )" } });
    const Folder saves;
    const auto material_at = [](mote::Simulation &s, int x, int y) {
        return standard()[s.world().material_at(x, y)].name;
    };
    {
        mote::Simulation game(standard(), 2, 2, 1, scripts.path());
        game.set_saves_folder(saves.path());
        REQUIRE(game.start());
        run(game, "world.fill_rect(0, 0, 9, 9, 'stone') leave('cave')");
        CHECK(run(game, "return index.places.cave") == "W/places/cave.1");
        // The crash comes after the place's new file, before the index names it.
        run(game, "world.fill_rect(0, 0, 9, 9, 'water') leave('cave', 'place')");
        CHECK(std::filesystem::exists(saves / "W/places/cave.2.world"));
    }
    {
        mote::Simulation game(standard(), 2, 2, 1, scripts.path());
        game.set_saves_folder(saves.path());
        REQUIRE(game.start());
        CHECK(run(game, "return start_again()") == "1, nil");
        CHECK(run(game, "return saves.read_world(index.places.cave)") == "true, nil");
        CHECK(material_at(game, 5, 5) == "stone"); // the place as the index knew it
        CHECK_FALSE(std::filesystem::exists(saves / "W/places/cave.2.world"));
        // Now the crash comes after the index, before the old file goes.
        run(game, "world.fill_rect(0, 0, 9, 9, 'sand') leave('cave', 'index')");
        CHECK(run(game, "return index.places.cave") == "W/places/cave.2");
    }
    {
        mote::Simulation game(standard(), 2, 2, 1, scripts.path());
        game.set_saves_folder(saves.path());
        REQUIRE(game.start());
        // And a write never finished, as a crash in the middle of one leaves it.
        saves.write("W/places/cave.3.world.tmp", "half");
        CHECK(run(game, "return start_again()") == "2, nil");
        CHECK(run(game, "return saves.read_world(index.places.cave)") == "true, nil");
        CHECK(material_at(game, 5, 5) == "sand");
        CHECK(run(game, "local l = saves.list('W/places') return #l, l[1].name")
              == "1, W/places/cave.2");

        // A write that fails is nil and a message, and the index and the place are as
        // they were: here a folder is where its temporary file goes.
        std::filesystem::create_directories(saves / "W/places/cave.3.world.tmp");
        CHECK_THAT(run(game, "return saves.write_world('W/places/cave')"),
                   ContainsSubstring("nil, saves.write_world: can't write"));
        CHECK(run(game, "return saves.read_data('W/index').places.cave") == "W/places/cave.2");
        CHECK(run(game, "return start_again()") == "1, nil");
        CHECK(run(game, "return saves.read_world(index.places.cave)") == "true, nil");
    }
}

TEST_CASE("a save read is counted apart from a reload, in the scripts' status", "[saves]")
{
    const Folder scripts({ { "main.lua", "started = (started or 0) + 1" } });
    const Folder saves;
    mote::Simulation simulation(standard(), 2, 2, 1, scripts.path());
    simulation.set_saves_folder(saves.path());
    REQUIRE(simulation.start());
    CHECK(run(simulation, "return saves.write('one')") == "true, nil");
    CHECK(run(simulation, "return saves.read('one')") == "true, nil");
    // Read before the next tick, as the scripts' hook that asked has returned.
    CHECK(simulation.script_status().reads == 0);
    simulation.step();
    CHECK(simulation.script_status().reads == 1);
    CHECK(simulation.script_status().reloads == 0);
    CHECK(run(simulation, "return started") == "1"); // main.lua ran afresh
    REQUIRE(simulation.reload());
    CHECK(simulation.script_status().reads == 1);
    CHECK(simulation.script_status().reloads == 1);
}

namespace {

/// A game that defines its spell only when it casts it, as the roguelike does (design
/// 0057): a bolt that hits a wall, an effect played where it hits, one that plays in turn,
/// and a part of the spell's own that runs after the save.
const char *const caster = R"(
    function on_start()
        world.fill_rect(0, 200, 255, 255, "stone")
        world.fill_rect(240, 100, 245, 199, "stone")
    end
    function cast(hit)
        world.define_effect("spell", {
            { projectile = { speed = 60, lifetime = 200, on_hit = "spell:hit" } },
            { at = 30, spawn = { material = "sand", radius = 2 } },
        })
        world.define_effect("spell:hit", {
            { spawn = { material = hit, radius = 1 } },
            { effect = "spell:glow" },
        })
        world.define_effect("spell:glow", { { light = { radius = 10, ticks = 5 } } })
        world.define_effect("unused", { { light = { radius = 10 } } })
        return world.play("spell", 200.5, 180.5, { angle = 0 })
    end
)";

} // namespace

TEST_CASE("a save keeps the definitions its effects in flight need, and a fresh game runs them",
          "[saves]")
{
    const Folder scripts({ { "main.lua", caster } });
    const Folder saves;
    {
        mote::Simulation a(standard(), 4, 4, 1, scripts.path());
        a.set_saves_folder(saves.path());
        REQUIRE(a.start());
        run(a, "cast('water')");
        for (int i = 0; i < 5; ++i)
            a.step();
        REQUIRE(run(a, "return world.count('sand'), world.count('water')") == "0, 0");
        a.write_save(saves / "cast.save");
    }
    // Another run, which never cast the spell: the save brings what is in flight needs.
    mote::Simulation b(standard(), 4, 4, 1, scripts.path());
    b.set_saves_folder(saves.path());
    REQUIRE(b.start());
    REQUIRE(b.read_save(saves / "cast.save"));
    const std::vector<std::string> names = b.world().effect_names();
    CHECK(names == std::vector<std::string>{ "spell", "spell:glow", "spell:hit" });
    for (int i = 0; i < 80; ++i)
        b.step();
    CHECK(b.script_status().errors == 0);
    CHECK(b.world().count(standard().id("sand")) > 0); // the spell's later part ran
    CHECK(b.world().count(standard().id("water")) > 0); // and its hit played

    // A game that has a definition of its own of a name keeps it (design 0075, D2).
    mote::Simulation c(standard(), 4, 4, 1, scripts.path());
    c.set_saves_folder(saves.path());
    REQUIRE(c.start());
    run(c, "world.define_effect('spell:hit', { { spawn = { material = 'oil', radius = 1 } } })");
    REQUIRE(c.read_save(saves / "cast.save"));
    for (int i = 0; i < 80; ++i)
        c.step();
    CHECK(c.world().count(standard().id("water")) == 0);
    CHECK(c.world().count(standard().id("oil")) > 0);
    // A name the game hasn't is still filled in, as the save's own hit played it.
    CHECK(c.world().effect_def("spell:glow") != nullptr);
}

TEST_CASE("a world's file keeps its effects' definitions; one with nothing in flight has no "
          "EFCT, as before",
          "[saves][places]")
{
    const Folder scripts({ { "main.lua", caster } });
    const Folder saves;
    {
        mote::Simulation a(standard(), 4, 4, 1, scripts.path());
        a.set_saves_folder(saves.path());
        REQUIRE(a.start());
        REQUIRE(run(a, "return saves.write_world('still')") == "still.1, nil");
        run(a, "cast('water')");
        a.step();
        REQUIRE(run(a, "return saves.write_world('flying')") == "flying.1, nil");
    }
    CHECK(saves.read("still.1.world").find("EFCT") == std::string::npos);
    CHECK(saves.read("flying.1.world").find("EFCT") != std::string::npos);
    mote::Simulation b(standard(), 4, 4, 1, scripts.path());
    b.set_saves_folder(saves.path());
    REQUIRE(b.start());
    CHECK(run(b, "return saves.read_world('flying.1')") == "true, nil");
    for (int i = 0; i < 80; ++i)
        b.step();
    CHECK(b.world().count(standard().id("water")) > 0);
}

namespace {

/// The CRC-32 of zlib and PNG, as a section's is (design 0046, D4).
std::uint32_t crc32(std::string_view bytes)
{
    std::uint32_t crc = 0xffffffffU;
    for (const char c : bytes) {
        crc ^= static_cast<unsigned char>(c);
        for (int k = 0; k < 8; ++k)
            crc = (crc >> 1U) ^ (0xedb88320U & (0U - (crc & 1U)));
    }
    return ~crc;
}

void put_u32(std::string &bytes, std::size_t at, std::uint32_t v)
{
    for (int i = 0; i < 4; ++i)
        bytes[at + static_cast<std::size_t>(i)] = static_cast<char>((v >> (8U * i)) & 0xffU);
}

} // namespace

TEST_CASE("a world's file keeps its temperatures; one written before heat is at the ambient",
          "[saves][heat]")
{
    const Folder scripts({ { "main.lua", "" } });
    const Folder saves;
    {
        mote::Simulation before(standard(), 2, 2, 1, scripts.path());
        before.set_saves_folder(saves.path());
        REQUIRE(before.start());
        // A file at the ambient everywhere, then one with a hot stone and a cold ambient.
        REQUIRE(run(before, "return saves.write_world('cool')") == "cool.1, nil");
        run(before,
            "world.fill_rect(20, 20, 30, 30, 'stone') world.set_ambient_temperature(-5) "
            "world.heat(25, 25, 2, 600)");
        REQUIRE(run(before, "return saves.write_world('hot')") == "hot.1, nil");
    }
    // The cool file as it was before design 0080: its world section without the ambient
    // temperature and the empty list of cells that differ from it, its last 8 bytes.
    std::string bytes = saves.read("cool.1.world");
    const std::size_t tag = bytes.find("WRLD");
    REQUIRE(tag != std::string::npos);
    const std::size_t length_at = tag + 5;
    std::uint32_t length = 0;
    for (int i = 3; i >= 0; --i) {
        length = (length << 8U)
                | static_cast<unsigned char>(bytes[length_at + static_cast<std::size_t>(i)]);
    }
    const std::size_t payload = length_at + 8;
    bytes.erase(payload + length - 8, 8);
    put_u32(bytes, length_at, length - 8);
    put_u32(bytes, length_at + 4, crc32(std::string_view(bytes).substr(payload, length - 8)));
    saves.write("cool.2.world", bytes);

    mote::Simulation after(standard(), 2, 2, 1, scripts.path());
    after.set_saves_folder(saves.path());
    REQUIRE(after.start());
    CHECK(run(after, "return saves.read_world('hot.1')") == "true, nil");
    CHECK(after.world().ambient_temperature() == -5);
    CHECK(after.world().temperature_at(25, 25) == 595);
    CHECK(after.world().temperature_at(5, 5) == -5);
    CHECK(run(after, "return saves.read_world('cool.2')") == "true, nil");
    CHECK(after.world().ambient_temperature() == 20);
    CHECK(after.world().temperature_at(25, 25) == 20);
}

TEST_CASE("a world's file keeps the heat of its cells in flight", "[saves][heat][lava]")
{
    const Folder scripts({ { "main.lua", "" } });
    const Folder saves;
    {
        mote::Simulation before(standard(), 2, 2, 1, scripts.path());
        before.set_saves_folder(saves.path());
        REQUIRE(before.start());
        // A pool of lava a little cooler than it is made, still hot enough to throw blobs.
        run(before,
            "world.fill_rect(0, 70, world.width() - 1, world.height() - 1, 'stone') "
            "world.fill_rect(10, 60, 110, 69, 'lava') world.heat(60, 65, 60, -30)");
        for (int i = 0; i < 60 && before.world().particle_count() == 0; ++i)
            before.world().step();
        REQUIRE(before.world().particle_count() > 0);
        REQUIRE(run(before, "return saves.write_world('spatter')") == "spatter.1, nil");
    }
    mote::Simulation after(standard(), 2, 2, 1, scripts.path());
    after.set_saves_folder(saves.path());
    REQUIRE(after.start());
    CHECK(run(after, "return saves.read_world('spatter.1')") == "true, nil");
    REQUIRE(after.world().particle_count() > 0);
    // The blobs land as cool as they left, not at the 1150 °C lava is made at.
    for (int i = 0; i < 120 && after.world().particle_count() > 0; ++i)
        after.world().step();
    float hottest = 0;
    for (int y = 0; y < 70; ++y) {
        for (int x = 0; x < after.world().width(); ++x)
            hottest = std::max(hottest, after.world().temperature_at(x, y));
    }
    CHECK(hottest > 1000);
    CHECK(hottest <= 1120);
}
