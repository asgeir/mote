#include <mote/materials.h>
#include <mote/world.h>

#include <catch2/benchmark/catch_benchmark.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <stdexcept>
#include <vector>

namespace {

const mote::Materials &standard()
{
    static const mote::Materials materials = mote::standard_materials();
    return materials;
}

mote::MaterialId id(const char *name)
{
    return standard().id(name);
}

/// A world with a stone floor and walls: a basin to fill.
mote::World basin(int chunks_x = 4, int chunks_y = 3, std::uint64_t seed = 1)
{
    mote::World world(standard(), chunks_x, chunks_y, seed);
    const int w = world.width();
    const int h = world.height();
    world.fill_rect(0, h - 4, w - 1, h - 1, id("stone"));
    world.fill_rect(0, 0, 3, h - 1, id("stone"));
    world.fill_rect(w - 4, 0, w - 1, h - 1, id("stone"));
    return world;
}

void run(mote::World &world, int ticks)
{
    for (int i = 0; i < ticks; ++i)
        world.step();
}

/// The highest row (smallest y) with `material` in column x, or -1.
int top_of(const mote::World &world, int x, mote::MaterialId material)
{
    for (int y = 0; y < world.height(); ++y) {
        if (world.material_at(x, y) == material)
            return y;
    }
    return -1;
}

std::vector<std::uint32_t> colours(const mote::World &world)
{
    std::vector<std::uint32_t> rgba(static_cast<std::size_t>(world.width() * world.height()));
    world.colour(rgba);
    return rgba;
}

} // namespace

TEST_CASE("A world is its chunks' size, all air, and air outside")
{
    const mote::World world(standard(), 3, 2, 1);
    CHECK(world.width() == 192);
    CHECK(world.height() == 128);
    CHECK(world.count(0) == 192u * 128u);
    CHECK(world.material_at(-1, 0) == 0);
    CHECK(world.material_at(0, 128) == 0);
    CHECK_THROWS_AS(mote::World(standard(), 0, 1, 1), std::invalid_argument);
}

TEST_CASE("A world with more cells than an int indexes is refused")
{
    // 725 x 725 chunks of 64 x 64 is 2,152,960,000 cells; 724 x 724 would fit.
    CHECK_THROWS_AS(mote::World(standard(), 725, 725, 1), std::invalid_argument);
    CHECK_THROWS_AS(mote::World(standard(), 1000000, 1000000, 1), std::invalid_argument);
}

TEST_CASE("Circles are drawn and carved within the world only")
{
    mote::World world(standard(), 1, 1, 1);
    world.spawn_circle(0, 0, 3, id("stone"));
    // The quarter of a radius-3 disc that is inside: 11 cells.
    CHECK(world.count(id("stone")) == 11);
    CHECK(world.count(0, 0, 3, id("stone")) == 11);
    world.carve_circle(0, 0, 1);
    CHECK(world.count(id("stone")) == 8);
    CHECK_THROWS_AS(world.spawn_circle(10, 10, 1, 999), std::out_of_range);
    // A radius far beyond the world fills it, at the world's cost; no overflow.
    world.spawn_circle(10, 10, 2'000'000'000, id("stone"));
    CHECK(world.count(id("stone")) == 64u * 64u);
    CHECK(world.count(10, 10, 2'000'000'000, id("stone")) == 64u * 64u);
    CHECK(world.count(10, 10, -1, id("stone")) == 0);
    world.clear();
    CHECK(world.count(id("stone")) == 0);
}

TEST_CASE("Sand falls, and stops on stone")
{
    mote::World world = basin(1, 1);
    world.spawn_circle(32, 10, 0, id("sand"));
    world.step();
    CHECK(world.material_at(32, 10) == 0);
    run(world, 60);
    CHECK(world.material_at(32, 59) == id("sand")); // the floor's top is row 60
}

TEST_CASE("Moving materials are conserved")
{
    mote::World world = basin();
    world.fill_rect(20, 10, 60, 40, id("sand"));
    world.fill_rect(100, 10, 140, 40, id("water"));
    world.fill_rect(180, 10, 220, 40, id("oil"));
    const std::size_t sand = world.count(id("sand"));
    const std::size_t water = world.count(id("water"));
    const std::size_t oil = world.count(id("oil"));
    run(world, 600);
    CHECK(world.count(id("sand")) == sand);
    CHECK(world.count(id("water")) == water);
    CHECK(world.count(id("oil")) == oil);
}

TEST_CASE("A column of sand becomes a pile no steeper than 45 degrees")
{
    mote::World world = basin();
    world.fill_rect(124, 0, 131, 100, id("sand"));
    run(world, 600);
    const mote::MaterialId sand = id("sand");
    int previous = top_of(world, 4, sand);
    for (int x = 5; x < world.width() - 4; ++x) {
        const int top = top_of(world, x, sand);
        const int a = previous < 0 ? world.height() - 4 : previous;
        const int b = top < 0 ? world.height() - 4 : top;
        INFO("columns " << x - 1 << " and " << x);
        CHECK(std::abs(a - b) <= 1);
        previous = top;
    }
}

TEST_CASE("Water finds its level")
{
    mote::World world = basin();
    world.fill_rect(10, 20, 40, 120, id("water"));
    run(world, 2400);
    const mote::MaterialId water = id("water");
    int highest = world.height();
    int lowest = 0;
    for (int x = 4; x < world.width() - 4; ++x) {
        const int top = top_of(world, x, water);
        REQUIRE(top >= 0);
        highest = std::min(highest, top);
        lowest = std::max(lowest, top);
    }
    CHECK(lowest - highest <= 1);
}

TEST_CASE("Oil poured under water ends above it")
{
    mote::World world = basin(2, 2);
    const int w = world.width();
    const int floor = world.height() - 4;
    world.fill_rect(4, floor - 10, w - 5, floor - 1, id("oil"));
    world.fill_rect(4, floor - 30, w - 5, floor - 11, id("water"));
    run(world, 1200);
    for (int x = 4; x < w - 4; ++x) {
        INFO("column " << x);
        CHECK(world.material_at(x, floor - 1) == id("water"));
        const int oil = top_of(world, x, id("oil"));
        const int water = top_of(world, x, id("water"));
        CHECK(oil >= 0);
        CHECK(oil < water);
    }
}

TEST_CASE("Fire burns a box of wood away, and its smoke clears")
{
    mote::World world = basin(2, 2);
    world.fill_rect(40, 60, 80, 100, id("wood"));
    world.spawn_circle(60, 58, 2, id("fire"));
    run(world, 4000);
    CHECK(world.count(id("wood")) == 0);
    CHECK(world.count(id("embers")) == 0);
    CHECK(world.count(id("fire")) == 0);
    CHECK(world.count(id("smoke")) == 0);
}

TEST_CASE("Acid eats through a slab of stone")
{
    mote::World world(standard(), 1, 1, 1);
    world.fill_rect(0, 40, 63, 43, id("stone"));
    world.fill_rect(0, 10, 63, 39, id("acid"));
    run(world, 2000);
    CHECK(world.count(id("stone")) < 64 * 4);
    CHECK(world.count(id("acid")) < 64 * 30);
    // Some of it got through.
    std::size_t below = 0;
    for (int y = 44; y < 64; ++y) {
        for (int x = 0; x < 64; ++x)
            below += world.material_at(x, y) == id("acid");
    }
    CHECK(below > 0);
}

TEST_CASE("Water puts fire out, as steam")
{
    mote::World world(standard(), 1, 1, 1);
    world.fill_rect(0, 50, 63, 63, id("fire"));
    world.fill_rect(0, 20, 63, 40, id("water"));
    run(world, 20);
    CHECK(world.count(id("steam")) > 0);
}

TEST_CASE("A tick is deterministic: the same seed gives the same world")
{
    const auto scenario = [](std::uint64_t seed) {
        mote::World world = basin(4, 3, seed);
        world.fill_rect(20, 10, 60, 40, id("sand"));
        world.fill_rect(100, 10, 140, 40, id("water"));
        world.fill_rect(150, 50, 200, 90, id("wood"));
        world.spawn_circle(175, 48, 3, id("fire"));
        world.fill_rect(200, 10, 220, 30, id("acid"));
        run(world, 1000);
        return colours(world);
    };
    CHECK(scenario(7) == scenario(7));
    CHECK(scenario(7) != scenario(8));
}

TEST_CASE("A settled world sleeps")
{
    mote::World world = basin();
    world.fill_rect(60, 10, 120, 60, id("sand"));
    run(world, 2);
    CHECK(world.awake_chunks() > 0);
    run(world, 600);
    CHECK(world.awake_chunks() == 0);
    CHECK(world.updated_cells() == 0);
    world.spawn_circle(100, 20, 2, id("sand"));
    world.step();
    CHECK(world.awake_chunks() > 0);
}

TEST_CASE("Colours come from each material's palette")
{
    mote::World world(standard(), 1, 1, 1);
    world.spawn_circle(10, 10, 0, id("stone"));
    const auto rgba = colours(world);
    const auto &stone = standard()[id("stone")].colours;
    CHECK(std::find(stone.begin(), stone.end(), rgba[10 * 64 + 10]) != stone.end());
    CHECK(rgba[0] == standard()[0].colours[0]);
    std::vector<std::uint32_t> small(10);
    CHECK_THROWS_AS(world.colour(small), std::invalid_argument);
}

TEST_CASE("Benchmark: one tick of a busy 640x384 world", "[.][benchmark]")
{
    mote::World world = basin(10, 6, 1);
    for (int x = 10; x < 630; x += 40) {
        world.fill_rect(x, 10, x + 15, 200, id("sand"));
        world.fill_rect(x + 20, 10, x + 35, 200, id("water"));
    }
    run(world, 30);
    BENCHMARK("World::step")
    {
        world.step();
        return world.tick();
    };
}
