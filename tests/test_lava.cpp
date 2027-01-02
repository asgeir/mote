// Lava (design 0080, D5 to D7): a liquid with a yield holds a mound and a slope, runs faster
// down a steep slope than a gentle one, sets into a crust and the crust into basalt, and
// throws blobs of itself that carry their heat.

#include <mote/materials.h>
#include <mote/world.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <stdexcept>

using Catch::Matchers::ContainsSubstring;

namespace {

/// Rock, water, and a goo with a yield of 4 that doesn't cling, all at the ambient.
const mote::Materials &thick()
{
    static const mote::Materials materials = [] {
        mote::Materials m;
        m.add({ .name = "rock", .state = mote::State::solid });
        m.add({ .name = "water", .state = mote::State::liquid, .density = 1, .spread = 15 });
        m.add({ .name = "goo",
                .state = mote::State::liquid,
                .density = 2,
                .spread = 1,
                .yield = 4 });
        return m;
    }();
    return materials;
}

mote::MaterialId id(const char *name)
{
    return thick().id(name);
}

void run(mote::World &world, int ticks)
{
    for (int i = 0; i < ticks; ++i)
        world.step();
}

/// The topmost row holding `material` in columns x0 to x1, or -1.
int top(const mote::World &world, mote::MaterialId material, int x0, int x1)
{
    for (int y = 0; y < world.height(); ++y) {
        for (int x = x0; x <= x1; ++x) {
            if (world.material_at(x, y) == material)
                return y;
        }
    }
    return -1;
}

/// The farthest right column holding `material`, or -1.
int rightmost(const mote::World &world, mote::MaterialId material)
{
    for (int x = world.width() - 1; x >= 0; --x) {
        for (int y = 0; y < world.height(); ++y) {
            if (world.material_at(x, y) == material)
                return x;
        }
    }
    return -1;
}

/// A world of rock below y = 100, and a column of `material` 40 cells high on it.
int mound_height(mote::MaterialId material)
{
    mote::World world(thick(), 4, 2, 1);
    world.fill_rect(0, 100, world.width() - 1, world.height() - 1, id("rock"));
    world.fill_rect(120, 60, 124, 99, material);
    run(world, 900);
    return 100 - top(world, material, 0, world.width() - 1);
}

/// How far right the front of a block of `material` gets in `ticks` down a slope of rock
/// that drops `down` cells for each `across`.
int run_down(const mote::Materials &materials, mote::MaterialId material, int down, int across,
             int ticks)
{
    mote::World world(materials, 8, 4, 1);
    const mote::MaterialId rock = materials.id(materials.contains("rock") ? "rock" : "stone");
    for (int x = 0; x < world.width(); ++x) {
        const int surface = 20 + (x / across) * down;
        if (surface < world.height())
            world.fill_rect(x, surface, x, world.height() - 1, rock);
    }
    world.fill_rect(0, 0, 3, 19, rock);
    world.fill_rect(4, 8, 13, 19, material);
    run(world, ticks);
    return rightmost(world, material);
}

} // namespace

TEST_CASE("a liquid with a yield holds a mound; water levels out", "[lava]")
{
    // A yield of 4 holds one cell across for each three down, so 200 cells of it stand
    // well above the floor; water spreads into a film.
    CHECK(mound_height(id("goo")) >= 8);
    CHECK(mound_height(id("water")) <= 2);
}

TEST_CASE("a liquid with a yield runs farther down a steep slope than along a gentle one", "[lava]")
{
    const int steep = run_down(thick(), id("goo"), 2, 1, 120);
    const int gentle = run_down(thick(), id("goo"), 1, 4, 120);
    CHECK(steep > gentle + 20);
}

TEST_CASE("a yield's stickiness holds a liquid to a wall as it falls", "[lava]")
{
    mote::Materials m;
    m.add({ .name = "rock", .state = mote::State::solid });
    m.add({ .name = "honey",
            .state = mote::State::liquid,
            .density = 2,
            .yield = 2,
            .stickiness = 0.9f });
    mote::World world(m, 2, 4, 1);
    world.fill_rect(0, 0, 9, world.height() - 1, m.id("rock"));
    // One cell against the wall, one out in the air: after 20 ticks the one on the wall
    // has fallen well short of the free one.
    world.fill_rect(10, 10, 10, 10, m.id("honey"));
    world.fill_rect(40, 10, 40, 10, m.id("honey"));
    run(world, 20);
    int wall = 0;
    int free = 0;
    for (int y = 0; y < world.height(); ++y) {
        if (world.material_at(10, y) == m.id("honey"))
            wall = y;
        if (world.material_at(40, y) == m.id("honey"))
            free = y;
    }
    CHECK(free > 100);
    CHECK(wall < free - 30);
}

TEST_CASE("lava cools into crust, and crust at rest into basalt", "[lava][heat]")
{
    // Without bursts, whose blobs would land hot after the pool is cooled.
    mote::Materials m = mote::standard_materials();
    mote::MaterialDef calm = m[m.id("lava")];
    calm.bursts = 0;
    m.replace(calm);
    mote::World world(m, 2, 2, 1);
    // In a basin, so it stays under its crust.
    world.fill_rect(0, 50, world.width() - 1, world.height() - 1, m.id("stone"));
    world.fill_rect(9, 30, 9, 49, m.id("stone"));
    world.fill_rect(41, 30, 41, 49, m.id("stone"));
    world.fill_rect(10, 40, 40, 49, m.id("lava"));
    CHECK(world.temperature_at(20, 45) == 1150);
    // Cooled below its freezing point, and below the crust's, its top sets into crust,
    // which rides on the lava still molten under it and doesn't set into basalt there.
    for (int x = 10; x <= 40; ++x)
        world.set_temperature(x, 40, 200);
    run(world, 60);
    CHECK(world.count(m.id("lava crust")) > 10);
    CHECK(world.count(m.id("basalt")) == 0);
    // All of it cold: the crust on the stone sets into basalt.
    for (int y = 30; y < 50; ++y) {
        for (int x = 0; x < world.width(); ++x)
            world.set_temperature(x, y, 100);
    }
    run(world, 120);
    CHECK(world.count(m.id("lava")) == 0);
    CHECK(world.count(m.id("basalt")) > 100);
}

TEST_CASE("lava doesn't melt stone, and something hotter does", "[lava][heat]")
{
    const mote::Materials m = mote::standard_materials();
    mote::World world(m, 2, 2, 1);
    world.fill_rect(0, 40, world.width() - 1, world.height() - 1, m.id("stone"));
    world.set_temperature(20, 45, 1150);
    world.set_temperature(40, 45, 1300);
    run(world, 30);
    CHECK(world.material_at(20, 45) == m.id("stone"));
    CHECK(world.material_at(40, 45) == m.id("lava"));
}

TEST_CASE("hot lava throws blobs that carry their heat and land as lava; cooler lava none",
          "[lava][heat]")
{
    mote::Materials m = mote::standard_materials();
    mote::MaterialDef lava = m[m.id("lava")];
    lava.bursts = 0.02f;
    m.replace(lava);
    const auto pool = [&](float t) {
        mote::World world(m, 4, 4, 1);
        world.fill_rect(0, 100, world.width() - 1, world.height() - 1, m.id("stone"));
        world.fill_rect(0, 90, world.width() - 1, 99, m.id("lava"));
        for (int y = 90; y < 100; ++y) {
            for (int x = 0; x < world.width(); ++x)
                world.set_temperature(x, y, t);
        }
        return world;
    };
    mote::World hot = pool(1140);
    bool flew = false;
    bool carried = false;
    for (int i = 0; i < 60; ++i) {
        hot.step();
        flew = flew || hot.particle_count() > 0;
        // A blob that has landed above the pool is lava, cooled a little on the way, not
        // made anew at lava's temperature.
        for (int y = 0; y < 90; ++y) {
            for (int x = 0; x < hot.width(); ++x) {
                if (hot.material_at(x, y) == m.id("lava")) {
                    const float t = hot.temperature_at(x, y);
                    carried = carried || (t < 1140 && t > 900);
                }
            }
        }
    }
    CHECK(flew);
    CHECK(carried);
    CHECK(hot.count(m.id("smoke")) > 0);

    mote::World cool = pool(1000);
    for (int i = 0; i < 60; ++i) {
        cool.step();
        REQUIRE(cool.particle_count() == 0);
    }
}

TEST_CASE("a liquid's yield and the rest are checked", "[lava]")
{
    mote::Materials m;
    const auto fails = [&](mote::MaterialDef def, const char *what) {
        CHECK_THROWS_WITH(m.add(std::move(def)), ContainsSubstring(what));
    };
    fails({ .name = "a", .state = mote::State::powder, .yield = 2 }, "for a liquid with a yield");
    fails({ .name = "b", .state = mote::State::liquid, .stickiness = 0.5f },
          "for a liquid with a yield");
    fails({ .name = "c", .state = mote::State::liquid, .yield = 0.5f }, "yield must be from 1");
    fails({ .name = "d", .state = mote::State::liquid, .yield = 2, .stickiness = 2 },
          "stickiness must be from 0 to 1");
    fails({ .name = "e", .state = mote::State::liquid, .yield = 2, .hot = mote::Thickness{ } },
          "hot and cold go together");
    fails({ .name = "f",
            .state = mote::State::liquid,
            .yield = 2,
            .hot = mote::Thickness{ .at = 100 },
            .cold = mote::Thickness{ .at = 200 } },
          "hot must be at a higher temperature");
    fails({ .name = "g", .state = mote::State::liquid, .yield = 2, .bursts = -1 },
          "bursts must be from 0 to 1");
    m.add({ .name = "h", .state = mote::State::liquid, .yield = 2, .bursts_gas = "h" });
    CHECK_THROWS_WITH(mote::World(m, 1, 1, 1), ContainsSubstring("isn't a gas"));
}
