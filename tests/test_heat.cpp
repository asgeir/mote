// Heat (design 0080): temperatures that move with cells, conduct between them, cool in the
// open air, change what they are in, and glow.

#include <mote/materials.h>
#include <mote/world.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <vector>

using Catch::Matchers::ContainsSubstring;

namespace {

/// Materials to heat: still rock, a metal, a liquid that freezes, its ice, a held coal, a
/// rock that doesn't glow, and the standard table's for fire and water.
const mote::Materials &hot()
{
    static const mote::Materials materials = [] {
        mote::Materials m;
        m.add({ .name = "rock", .state = mote::State::solid });
        m.add({ .name = "metal", .state = mote::State::solid, .conduction = 0.8f });
        m.add({ .name = "brine",
                .state = mote::State::liquid,
                .density = 1,
                .freezes = mote::Change{ .at = -1, .becomes = "rime" } });
        m.add({ .name = "rime",
                .state = mote::State::solid,
                .melts = mote::Change{ .at = 0, .becomes = "brine" } });
        m.add({ .name = "coal",
                .state = mote::State::solid,
                .temperature = 600,
                .melts = mote::Change{ .at = 100, .becomes = "rock" },
                .hold = true });
        m.add({ .name = "dull", .state = mote::State::solid, .glows_when_hot = false });
        m.add({ .name = "log",
                .state = mote::State::solid,
                .ignites = mote::Change{ .at = 300, .becomes = "ash" } });
        m.add({ .name = "ash", .state = mote::State::powder, .density = 1 });
        m.add({ .name = "grit", .state = mote::State::powder, .density = 1, .conduction = 0 });
        return m;
    }();
    return materials;
}

mote::MaterialId id(const char *name)
{
    return hot().id(name);
}

/// The heat above the ambient in a rectangle, summed.
double heat_in(const mote::World &world, int x0, int y0, int x1, int y1)
{
    double sum = 0;
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x)
            sum += world.temperature_at(x, y) - world.ambient_temperature();
    }
    return sum;
}

void run(mote::World &world, int ticks)
{
    for (int i = 0; i < ticks; ++i)
        world.step();
}

} // namespace

TEST_CASE("a cell is made at its material's temperature, or the ambient", "[heat]")
{
    mote::World world(hot(), 2, 2, 1);
    CHECK(world.ambient_temperature() == 20);
    CHECK(world.temperature_at(10, 10) == 20);
    world.fill_rect(10, 10, 12, 12, id("coal"));
    world.fill_rect(20, 10, 22, 12, id("rock"));
    CHECK(world.temperature_at(11, 11) == 600);
    CHECK(world.temperature_at(21, 11) == 20);
    CHECK(world.temperature_at(-5, 3) == 20); // outside, the ambient
}

TEST_CASE("heat conducts through rock, across chunks, making none and losing it only slowly, "
          "and then sleeps",
          "[heat]")
{
    mote::World world(hot(), 4, 4, 1);
    const int w = world.width();
    const int h = world.height();
    world.fill_rect(0, 0, w - 1, h - 1, id("rock"));
    // On the corner of four chunks, so each pair across their edges counts once.
    const int c = mote::World::chunk_size;
    world.set_temperature(c, c, 1000);
    world.set_temperature(c - 1, c - 1, 1000);
    const double before = heat_in(world, 0, 0, w - 1, h - 1);
    run(world, 200);
    // A ten-thousandth a tick goes to the ambient from the cells heat moves in, no more,
    // and none is made: so a steady source's warm place stops growing (implementation
    // notes).
    const double after = heat_in(world, 0, 0, w - 1, h - 1);
    CHECK(after >= before * std::pow(1 - 1e-4, 200) * (1 - 1e-6));
    CHECK(after <= before * (1 - 0.9e-4 * 200));
    CHECK(world.temperature_at(c, c) < 1000);
    CHECK(world.temperature_at(c + 3, c) > 20.5f); // it spread, into the next chunk too
    CHECK(world.temperature_at(c - 4, c - 1) > 20.5f);
    CHECK(world.temperature_at(c + 30, c) == 20); // rock conducts slowly
    CHECK(world.warm_cells() > 0);
    // Once no pair differs by much, nothing is visited.
    run(world, 6000);
    CHECK(world.warm_cells() == 0);
}

TEST_CASE("a metal carries heat faster than rock", "[heat]")
{
    mote::World world(hot(), 2, 2, 1);
    world.fill_rect(0, 10, 40, 10, id("rock"));
    world.fill_rect(0, 20, 40, 20, id("metal"));
    world.set_temperature(0, 10, 1000);
    world.set_temperature(0, 20, 1000);
    run(world, 100);
    CHECK(world.temperature_at(6, 20) > world.temperature_at(6, 10) + 5);
}

TEST_CASE("the open air cools to the ambient, and heat in the air lights nothing", "[heat]")
{
    mote::World world(hot(), 2, 2, 1);
    world.heat(30, 30, 3, 400);
    CHECK(world.temperature_at(30, 30) == 420);
    run(world, 300);
    CHECK(world.temperature_at(30, 30) == 20);
    CHECK(world.warm_cells() == 0);
    // A new ambient is where the air goes, and where cells at the old one are.
    world.set_ambient_temperature(-10);
    CHECK(world.temperature_at(5, 5) == -10);
    CHECK_THROWS_AS(world.set_ambient_temperature(-300), std::invalid_argument);
    CHECK_THROWS_AS(world.set_temperature(5, 5, 200000), std::invalid_argument);
}

TEST_CASE("a cell past its freezing point freezes, and past its melting point melts, keeping "
          "its temperature",
          "[heat]")
{
    mote::World world(hot(), 2, 2, 1);
    world.fill_rect(10, 40, 20, 50, id("rock"));
    world.fill_rect(12, 30, 18, 39, id("brine"));
    // Just past the point, a chance a tick: not all at once.
    for (int x = 12; x <= 18; ++x)
        world.set_temperature(x, 39, -1.5f);
    world.step();
    int frozen = 0;
    for (int x = 12; x <= 18; ++x)
        frozen += world.material_at(x, 39) == id("rime") ? 1 : 0;
    CHECK(frozen < 7);
    // Well past it, soon.
    world.heat(15, 35, 10, -60);
    run(world, 30);
    CHECK(world.material_at(15, 36) == id("rime"));
    CHECK(world.temperature_at(15, 36) < -1);
    // And back.
    world.heat(15, 35, 10, 200);
    run(world, 30);
    CHECK(world.material_at(15, 36) == id("brine"));
    CHECK(world.temperature_at(15, 36) > 0);
}

TEST_CASE("a cell hot enough catches fire", "[heat]")
{
    mote::World world(hot(), 2, 2, 1);
    world.fill_rect(10, 10, 20, 20, id("log"));
    world.heat(15, 15, 1, 250);
    run(world, 20);
    CHECK(world.material_at(15, 15) == id("log")); // 270: not yet
    world.heat(15, 15, 1, 300);
    run(world, 20);
    CHECK(world.material_at(15, 15) != id("log"));
}

TEST_CASE("a held cell keeps its temperature, and never melts, warming what is round it", "[heat]")
{
    mote::World world(hot(), 2, 2, 1);
    world.fill_rect(0, 0, world.width() - 1, world.height() - 1, id("rock"));
    world.fill_rect(30, 30, 31, 31, id("coal"));
    run(world, 300);
    CHECK(world.material_at(30, 30) == id("coal"));
    CHECK(world.temperature_at(30, 30) == 600);
    CHECK(world.temperature_at(32, 30) > 100);
    world.heat(30, 30, 0, -500);
    world.step();
    CHECK(world.temperature_at(30, 30) == 600);
}

TEST_CASE("a cell glows by its temperature, from red hot, unless its material says not", "[heat]")
{
    mote::World world(hot(), 4, 4, 1);
    world.set_ambient({ 0, 0, 0 });
    world.fill_rect(50, 50, 50, 50, id("rock"));
    world.fill_rect(80, 50, 80, 50, id("dull"));
    std::vector<std::uint32_t> before(static_cast<std::size_t>(world.width() * world.height()));
    world.colour(before);
    world.set_temperature(50, 50, 400);
    world.set_temperature(80, 50, 1400);
    world.step();
    CHECK(mote::luminance(world.light_at(52, 50).colour) == 0); // below red hot
    CHECK(mote::luminance(world.light_at(82, 50).colour) == 0); // dull doesn't glow
    world.set_temperature(50, 50, 1400);
    world.step();
    const mote::Colour lit = world.light_at(52, 50).colour;
    CHECK(lit.r > 0.1f);
    CHECK(lit.r > lit.b); // yellow-white, not blue
    std::vector<std::uint32_t> after(before.size());
    world.colour(after);
    const auto at = static_cast<std::size_t>(50 * world.width() + 50);
    const auto dull_at = static_cast<std::size_t>(50 * world.width() + 80);
    CHECK(after[at] != before[at]);
    CHECK(((after[at] >> 8U) & 0xffU) > 150); // bright
    CHECK(after[dull_at] == before[dull_at]);
}

TEST_CASE("a cell's temperature moves with it", "[heat]")
{
    mote::World world(hot(), 2, 2, 1);
    world.fill_rect(0, 60, world.width() - 1, 63, id("rock"));
    // Grit conducts nothing, so it keeps all its heat as it falls.
    world.fill_rect(20, 10, 20, 10, id("grit"));
    world.set_temperature(20, 10, 90);
    run(world, 40);
    REQUIRE(world.material_at(20, 59) == id("grit"));
    CHECK(world.temperature_at(20, 59) > 89.8f); // less what it lost to the ambient
    CHECK(world.temperature_at(20, 10) == 20);
}

TEST_CASE("a saved world keeps its temperatures and its ambient", "[heat][saved]")
{
    mote::World world(hot(), 2, 2, 1);
    world.fill_rect(0, 0, world.width() - 1, world.height() - 1, id("rock"));
    world.set_ambient_temperature(5);
    world.set_temperature(30, 30, 700);
    const mote::World::Saved saved = world.save();
    world.set_temperature(30, 30, 20);
    world.set_ambient_temperature(30);
    world.load(saved);
    CHECK(world.ambient_temperature() == 5);
    CHECK(world.temperature_at(30, 30) == 700);
    CHECK(world.temperature_at(10, 10) == 5);
    world.step();
    CHECK(world.temperature_at(31, 30) > 5); // and conducts on
}

TEST_CASE("a material's heat is checked", "[heat][materials]")
{
    const auto refused = [](mote::MaterialDef def) {
        mote::Materials m;
        m.add({ .name = "other", .state = mote::State::solid });
        m.add(std::move(def));
        (void)mote::World(m, 1, 1, 1);
    };
    CHECK_THROWS_WITH(refused({ .name = "x", .conduction = 2 }),
                      ContainsSubstring("conduction must be from 0 to 1"));
    CHECK_THROWS_WITH(refused({ .name = "x", .temperature = -300 }),
                      ContainsSubstring("temperature must be"));
    CHECK_THROWS_WITH(refused({ .name = "x", .hold = true }),
                      ContainsSubstring("hold needs a temperature"));
    CHECK_THROWS_WITH(refused({ .name = "x",
                                .melts = mote::Change{ .at = 0, .becomes = "other" },
                                .freezes = mote::Change{ .at = 5, .becomes = "other" } }),
                      ContainsSubstring("freezes must be at a lower temperature"));
    CHECK_THROWS_WITH(refused({ .name = "x", .ignites = mote::Change{ .at = 300 } }),
                      ContainsSubstring("ignites must name what it becomes"));
    CHECK_THROWS(refused({ .name = "x", .melts = mote::Change{ .at = 0, .becomes = "nothing" } }));
}

TEST_CASE("the standard table's water boils, its wood catches, and fire is hot",
          "[heat][materials]")
{
    const mote::Materials standard = mote::standard_materials();
    mote::World world(standard, 2, 2, 1);
    world.fill_rect(10, 10, 12, 12, standard.id("fire"));
    CHECK(world.temperature_at(11, 11) == 800);
    world.fill_rect(0, 60, world.width() - 1, 63, standard.id("stone"));
    world.fill_rect(30, 50, 40, 59, standard.id("water"));
    world.heat(35, 57, 2, 300);
    run(world, 20);
    CHECK(world.count(standard.id("steam")) > 0);
    world.fill_rect(50, 40, 55, 59, standard.id("wood"));
    world.heat(52, 50, 1, 500);
    run(world, 20);
    CHECK(world.material_at(52, 50) != standard.id("wood"));
}
