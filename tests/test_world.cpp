#include <mote/materials.h>
#include <mote/world.h>

#include <catch2/benchmark/catch_benchmark.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <stdexcept>
#include <utility>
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
    // Within 2 across the basin's 248 columns, and at rest (design 0028, D5).
    CHECK(lowest - highest <= 2);
    CHECK(world.awake_chunks() == 0);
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

TEST_CASE("A heap of water under oil levels out")
{
    // The showcase's Water and oil bay kept peaks of water in its oil for 4,300 ticks
    // (design 0032, implementation notes): a heap of water under oil, here.
    mote::World world = basin(2, 2);
    const int w = world.width();
    const int floor = world.height() - 4;
    world.fill_rect(4, floor - 20, w - 5, floor - 1, id("water"));
    world.fill_rect(4, floor - 50, w - 5, floor - 21, id("oil"));
    for (int i = 0; i < 20; ++i) // a heap of water 20 high, its sides at 45°
        world.fill_rect(60 - i, floor - 40 + i, 60 + i, floor - 40 + i, id("water"));
    world.fill_rect(4, floor - 50, w - 5, floor - 41, id("oil"));
    run(world, 2400);
    int highest = world.height();
    int lowest = 0;
    for (int x = 4; x < w - 4; ++x) {
        const int top = top_of(world, x, id("water"));
        highest = std::min(highest, top);
        lowest = std::max(lowest, top);
    }
    INFO("the water's top is from row " << highest << " to row " << lowest);
    std::string tops;
    for (int x = 4; x < w - 4; ++x)
        tops += std::to_string(top_of(world, x, id("water")) - highest) + " ";
    INFO(tops);
    // Within 2, and at rest, as one liquid under air (design 0028, D5).
    CHECK(lowest - highest <= 2);
    CHECK(world.awake_chunks() == 0);
}

/// The biggest difference in the height of `material`'s top between neighbouring
/// columns from x0 to x1, over `floor`.
int steepest_step(const mote::World &world, int x0, int x1, int floor, mote::MaterialId material)
{
    int steepest = 0;
    int previous = -1;
    for (int x = x0; x < x1; ++x) {
        const int top = top_of(world, x, material);
        const int height = top < 0 ? 0 : floor - top;
        if (previous >= 0)
            steepest = std::max(steepest, std::abs(height - previous));
        previous = height;
    }
    return steepest;
}

TEST_CASE("Water against a chunk's edge spreads as it does inside a chunk")
{
    // A block of water collapsing against the edge at x 128 used to keep a cliff 20
    // cells high there, where inside a chunk it slumps (design 0033, D1).
    const auto collapse = [](int x0) {
        mote::World world = basin(4, 3);
        const int floor = world.height() - 4;
        world.fill_rect(x0, floor - 60, x0 + 19, floor - 1, id("water"));
        run(world, 60);
        return steepest_step(world, 40, 200, floor, id("water"));
    };
    const int inside = collapse(80);
    const int at_edge = collapse(108);
    INFO("the steepest step is " << inside << " inside a chunk and " << at_edge << " at its edge");
    CHECK(std::abs(at_edge - inside) <= 2);
}

TEST_CASE("Sand falls through a chunk row's edge as one stream")
{
    // Sand poured as the sandbox's brush does in the dev build, at 4 ticks a frame: a
    // disc every 4 ticks. Below the edge at y 64 it used to break into bars, a row of 7 to
    // 16 grains with empty rows above and below it, 8 rows apart (design 0033, D2). The
    // discs fall as puffs, with gaps between them, which are the brush's rhythm (design
    // 0034, D2): count the bars.
    mote::World world = basin(4, 3);
    for (int t = 0; t < 80; ++t) {
        if (t % 4 == 0)
            world.spawn_circle(100, 20, 6, id("sand"));
        world.step();
    }
    const auto grains = [&](int y) {
        int n = 0;
        for (int x = 70; x < 130; ++x)
            n += world.material_at(x, y) == id("sand") ? 1 : 0;
        return n;
    };
    int bars = 0;
    for (int y = 30; y < 160; ++y)
        bars += grains(y) >= 5 && grains(y - 1) == 0 && grains(y + 1) == 0 ? 1 : 0;
    INFO(bars << " bars in the stream's 130 rows");
    CHECK(bars == 0);
}

/// How many of the `rows` below `y0` have no `material` from x0 to x1.
int empty_rows(const mote::World &world, int y0, int rows, int x0, int x1,
               mote::MaterialId material)
{
    int empty = 0;
    for (int y = y0; y < y0 + rows; ++y) {
        bool any = false;
        for (int x = x0; x <= x1; ++x)
            any = any || world.material_at(x, y) == material;
        empty += any ? 0 : 1;
    }
    return empty;
}

TEST_CASE("A stream poured every tick falls as a stream, not in layers")
{
    // Every falling cell gained speed in step, so a steady pour fell as layers 8 rows
    // apart: 97 of these 260 rows were empty (design 0034, D2).
    mote::World world = basin(10, 6);
    for (int t = 0; t < 120; ++t) {
        world.spawn_circle(320, 20, 6, id("water"));
        world.step();
    }
    const int empty = empty_rows(world, 40, 260, 300, 340, id("water"));
    INFO(empty << " of the stream's 260 rows are empty");
    CHECK(empty <= 50);
}

TEST_CASE("Poured water runs out flat as it lands")
{
    // It heaped as sand does: 31 cells higher 8 cells from the stream than 40 from it
    // (design 0034, D3).
    mote::World world = basin(10, 6);
    const int floor = world.height() - 4;
    for (int t = 0; t < 300; ++t) {
        world.spawn_circle(160, 60, 6, id("water"));
        world.step();
    }
    const int near = floor - top_of(world, 168, id("water"));
    const int far = floor - top_of(world, 200, id("water"));
    INFO("8 cells from the stream it is " << near << " deep, 40 cells from it " << far);
    CHECK(near - far <= 6);
}

TEST_CASE("Water poured in a chunk levels across its edges")
{
    // Water poured in the middle of the chunk from x 128 to 191 stood as a mesa on it,
    // with a drop of 10 at x 192, 100 ticks after the pour (design 0034, D1).
    mote::World world = basin(10, 6);
    const int floor = world.height() - 4;
    for (int t = 0; t < 500; ++t) {
        if (t < 300)
            world.spawn_circle(160, 60, 6, id("water"));
        world.step();
    }
    const int steepest = steepest_step(world, 100, 230, floor, id("water"));
    INFO("the steepest step is " << steepest);
    CHECK(steepest <= 2);
}

TEST_CASE("A poured heap of sand is loose, with no bars down its sides")
{
    // Grains slid off a heap in step, a row at a time, and left bars: 22 of a heap's 44
    // rows stepped out by 3 cells or more (design 0034, D4).
    mote::World world = basin(10, 6);
    const int floor = world.height() - 4;
    for (int t = 0; t < 300; ++t) {
        world.spawn_circle(320, 40, 4, id("sand"));
        world.step();
    }
    int top = 0;
    while (world.material_at(320, floor - 1 - top) == id("sand"))
        ++top;
    std::vector<int> edge; // the heap's right edge, row by row, from its top down
    for (int y = floor - top + 2; y < floor - 2; ++y) {
        int x = 320;
        while (world.material_at(x + 1, y) == id("sand"))
            ++x;
        edge.push_back(x);
    }
    int bars = 0;
    for (std::size_t i = 1; i < edge.size(); ++i)
        bars += edge[i] - edge[i - 1] >= 3 ? 1 : 0;
    INFO(bars << " of the heap's " << edge.size() << " rows step out by 3 or more");
    REQUIRE(edge.size() > 20);
    CHECK(bars <= 12);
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

TEST_CASE("Fire painted under water goes out in it, and none reaches the surface")
{
    // Water falling or flowing into the fire carried it up through the pool, out of its
    // turn: 1026 cell-ticks of this fire stood above the surface (design 0035, D1, D2).
    mote::World world = basin(4, 3);
    const int floor = world.height() - 4;
    const int surface = floor - 40;
    world.fill_rect(4, surface, world.width() - 5, floor - 1, id("water"));
    run(world, 60);
    world.spawn_circle(128, surface + 12, 8, id("fire"));
    std::size_t above = 0;
    for (int t = 0; t < 120; ++t) {
        world.step();
        for (int y = 0; y < surface - 1; ++y) {
            for (int x = 100; x < 156; ++x)
                above += world.material_at(x, y) == id("fire") ? 1 : 0;
        }
    }
    INFO(above << " cell-ticks of fire above the surface");
    CHECK(above == 0);
    CHECK(world.count(id("fire")) == 0);
}

namespace {

/// A pool of oil 120 cells wide and `depth` deep, in a basin.
mote::World oil_pool(int depth)
{
    mote::World world = basin(4, 3);
    const int floor = world.height() - 4;
    world.fill_rect(60, floor - 60, 63, floor - 1, id("stone"));
    world.fill_rect(184, floor - 60, 187, floor - 1, id("stone"));
    world.fill_rect(64, floor - depth, 183, floor - 1, id("oil"));
    run(world, 60);
    return world;
}

/// Ticks until less than a tenth of the oil is left, or -1 past `limit`; and the most fire
/// at once.
std::pair<int, std::size_t> burn_down(mote::World &world, int limit,
                                      const std::function<void(int)> &light)
{
    const std::size_t oil = world.count(id("oil"));
    std::size_t peak = 0;
    for (int t = 0; t < limit; ++t) {
        light(t);
        world.step();
        peak = std::max(peak, world.count(id("fire")));
        if (world.count(id("oil")) < oil / 10)
            return { t, peak };
    }
    return { -1, peak };
}

} // namespace

TEST_CASE("A pool of oil lit at its surface burns down, however deep")
{
    // Oil that caught became fire, a gas, which left the pool before lighting the next
    // cell: lit from above, it went out at once (design 0035, D3).
    for (const int depth : { 4, 16 }) {
        mote::World world = oil_pool(depth);
        const int top = world.height() - 4 - depth;
        const auto [ticks, peak] = burn_down(world, 3000, [&](int t) {
            if (t < 10)
                world.fill_rect(65, top - 2, 72, top - 1, id("fire"));
        });
        INFO("a pool " << depth << " deep: nine tenths burnt in " << ticks << " ticks");
        CHECK(ticks > 0);
    }
}

TEST_CASE("A pool of oil lit inside burns at its surface, not all at once")
{
    // Fire rising through the oil lit what it passed, in a flash of 1124 cells of fire at
    // once, which then went out with most of the pool unburnt (design 0035, D3).
    mote::World world = oil_pool(32);
    const int floor = world.height() - 4;
    const auto [ticks, peak] = burn_down(world, 3000, [&](int t) {
        if (t == 0)
            world.spawn_circle(100, floor - 16, 3, id("fire"));
    });
    INFO("nine tenths burnt in " << ticks << " ticks, with at most " << peak << " fire");
    CHECK(ticks > 0);
    CHECK(peak < 700);
}

TEST_CASE("Burning oil beside water burns out, and leaves no fire behind")
{
    // Fire that burning oil made was moved aside by water in the same tick and kept its
    // mark as moved for good, so it sat on the water and never went out (found
    // implementing design 0035).
    mote::World world = basin(4, 3);
    const int floor = world.height() - 4;
    world.fill_rect(4, floor - 20, 120, floor - 1, id("water"));
    world.fill_rect(121, floor - 12, 250, floor - 1, id("oil"));
    world.fill_rect(124, floor - 15, 130, floor - 13, id("fire"));
    const std::size_t oil = world.count(id("oil"));
    run(world, 100);
    REQUIRE(world.count(id("burning oil")) > 0);
    for (int t = 0; t < 6000 && world.count(id("burning oil")) > 0; ++t)
        world.step();
    REQUIRE(world.count(id("burning oil")) == 0);
    CHECK(world.count(id("oil")) < oil / 20);
    // Fire lives 16 to 32 ticks.
    run(world, 40);
    CHECK(world.count(id("fire")) == 0);
}

TEST_CASE("A block of wood burns for the better part of a minute")
{
    // It burnt in 1023 ticks, 17 seconds (design 0035, D4).
    mote::World world = basin(4, 3);
    const int floor = world.height() - 4;
    world.fill_rect(100, floor - 40, 139, floor - 1, id("wood"));
    const std::size_t wood = world.count(id("wood"));
    int gone = -1;
    for (int t = 0; t < 6000 && gone < 0; ++t) {
        if (t < 30)
            world.spawn_circle(98, floor - 3, 2, id("fire"));
        world.step();
        if (world.count(id("wood")) + world.count(id("embers")) < wood / 20)
            gone = t;
    }
    INFO("it burnt in " << gone << " ticks");
    CHECK(gone > 30 * 60);
    CHECK(gone < 60 * 60);
}

TEST_CASE("A puff of steam keeps together as it rises")
{
    // It spread 2 cells sideways each tick it didn't rise, and fluttered apart: 137 of
    // these 317 cells were alone after 2 seconds (design 0035, D5).
    mote::World world = basin(4, 3);
    world.spawn_circle(128, 150, 10, id("steam"));
    run(world, 120);
    int cells = 0;
    int alone = 0;
    for (int y = 1; y < world.height() - 1; ++y) {
        for (int x = 1; x < world.width() - 1; ++x) {
            if (world.material_at(x, y) != id("steam"))
                continue;
            ++cells;
            alone += world.material_at(x - 1, y) != id("steam")
                            && world.material_at(x + 1, y) != id("steam")
                            && world.material_at(x, y - 1) != id("steam")
                            && world.material_at(x, y + 1) != id("steam")
                    ? 1
                    : 0;
        }
    }
    INFO(alone << " of its " << cells << " cells are alone");
    REQUIRE(cells > 250);
    CHECK(alone * 4 < cells);
}

TEST_CASE("Steam under a ceiling spreads into a layer, rather than heaping")
{
    // Design 0037, D1: it spreads only when it has no room above, as a liquid flows only
    // when it can't fall. With no spread it piled up as a drift, upside down.
    mote::World world = basin(4, 3);
    const int ceiling = 40;
    world.fill_rect(4, ceiling - 4, world.width() - 5, ceiling, id("stone"));
    world.spawn_circle(128, 100, 12, id("steam"));
    run(world, 300);
    int wide = 0;
    int deepest = 0;
    for (int x = 4; x < world.width() - 4; ++x) {
        if (world.material_at(x, ceiling + 1) != id("steam"))
            continue;
        ++wide;
        int y = ceiling + 1;
        while (y < world.height() && world.material_at(x, y) == id("steam"))
            ++y;
        deepest = std::max(deepest, y - ceiling - 1);
    }
    INFO(wide << " columns touch the ceiling; the deepest is " << deepest);
    CHECK(wide > 6 * deepest);
}

TEST_CASE("A lifetime counts down by its material's ageing")
{
    // Design 0037, D2: 100 ticks of life, counted down a quarter of the ticks, lasts 400
    // ticks on average; at 1, it would all be gone after 101.
    mote::Materials materials;
    materials.add({ .name = "stone", .state = mote::State::solid });
    materials.add(
            { .name = "slow", .state = mote::State::solid, .lifetime = 100, .ageing = 0.25f });
    mote::World world(materials, 1, 1, 1);
    const mote::MaterialId slow = materials.id("slow");
    world.fill_rect(0, 0, 63, 63, slow);
    run(world, 300);
    const std::size_t left = world.count(slow);
    run(world, 200);
    const std::size_t later = world.count(slow);
    INFO(left << " cells after 300 ticks, " << later << " after 500");
    CHECK(left > 64 * 64 * 95 / 100);
    CHECK(later < 64 * 64 * 5 / 100);
}

TEST_CASE("Two reactions with one neighbour each have their own chance")
{
    // A rarer reaction after a likelier one with the same neighbour never fired: they
    // shared one draw (design 0037, implementation notes).
    mote::Materials materials;
    materials.add({ .name = "fuel", .state = mote::State::solid });
    materials.add({ .name = "flame", .state = mote::State::solid });
    materials.add({ .name = "fume", .state = mote::State::solid });
    materials.add({ .material = "fuel",
                    .neighbour = "air",
                    .neighbour_becomes = "flame",
                    .probability = 0.5f });
    materials.add({ .material = "fuel",
                    .neighbour = "air",
                    .neighbour_becomes = "fume",
                    .probability = 0.1f });
    mote::World world(materials, 1, 1, 1);
    for (int y = 1; y < 64; y += 4)
        world.fill_rect(0, y, 63, y, materials.id("fuel"));
    world.step();
    const std::size_t flames = world.count(materials.id("flame"));
    const std::size_t fumes = world.count(materials.id("fume"));
    INFO(flames << " flames, " << fumes << " fumes");
    // 1024 cells of fuel, each with air above and below: about 75% light one neighbour as
    // flame, and about 7% one as fume.
    CHECK(flames > 600);
    CHECK(fumes > 30);
    CHECK(fumes < 120);
}

TEST_CASE("Fire leaves no smoke of its own; what burns gives it off")
{
    // Design 0037, D4: so a brazier's flames don't fill a room with smoke, but a wood fire
    // does.
    mote::World alone = basin(2, 2);
    alone.fill_rect(40, 60, 80, 80, id("fire"));
    run(alone, 60);
    CHECK(alone.count(id("fire")) == 0);
    CHECK(alone.count(id("smoke")) == 0);

    mote::World burning = basin(2, 2);
    burning.fill_rect(40, 60, 80, 100, id("wood"));
    burning.spawn_circle(60, 58, 2, id("fire"));
    run(burning, 600);
    CHECK(burning.count(id("embers")) > 0);
    CHECK(burning.count(id("smoke")) > 100);
}

namespace {

/// The standard materials and a still gas, "vapour", that doesn't spread sideways and
/// lasts: what design 0022's tests release and count.
const mote::Materials &with_vapour()
{
    static const mote::Materials materials = [] {
        mote::Materials m = mote::standard_materials();
        m.add({ .name = "vapour", .state = mote::State::gas, .density = 0.0005f, .drift = 0 });
        m.add({ .name = "quick_vapour",
                .state = mote::State::gas,
                .density = 0.0005f,
                .rise = 1,
                .drift = 0 });
        return m;
    }();
    return materials;
}

/// How many cells of `material` each row from y0 to y1 holds, across the world.
std::vector<int> rows(const mote::World &world, mote::MaterialId material, int y0, int y1)
{
    std::vector<int> counts;
    for (int y = y0; y <= y1; ++y) {
        int n = 0;
        for (int x = 0; x < world.width(); ++x)
            n += world.material_at(x, y) == material ? 1 : 0;
        counts.push_back(n);
    }
    return counts;
}

} // namespace

TEST_CASE("A block of gas rises as a block, without striping")
{
    // Design 0022, D3: gases go top row first, so a cell finds the one above it gone.
    mote::World world(with_vapour(), 2, 2, 1);
    const mote::MaterialId vapour = with_vapour().id("quick_vapour");
    world.fill_rect(60, 100, 65, 105, vapour);
    run(world, 20);
    CHECK(rows(world, vapour, 70, 95) == std::vector<int>{ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 6, 6, 6,
                                                           6, 6, 6, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 });
}

TEST_CASE("A gas rises at its rise's rate on average, straight up when it doesn't drift")
{
    // Design 0022, D1 and D4: with no rise of its own, vapour, at half air's density,
    // rises half a row a tick on average; with no drift, it stays in its column.
    mote::World world(with_vapour(), 4, 3, 1);
    const mote::MaterialId vapour = with_vapour().id("vapour");
    constexpr int cells = 60;
    constexpr int start = 180;
    for (int i = 0; i < cells; ++i)
        world.spawn_circle(10 + 4 * i, start, 0, vapour);
    run(world, 100);
    int risen = 0;
    int found = 0;
    for (int i = 0; i < cells; ++i) {
        for (int y = 0; y <= start; ++y) {
            if (world.material_at(10 + 4 * i, y) == vapour) {
                risen += start - y;
                ++found;
            }
        }
    }
    REQUIRE(found == cells);
    const double mean = static_cast<double>(risen) / cells;
    CHECK(mean > 45);
    CHECK(mean < 55);
}

TEST_CASE("Gas let off in rows breaks up as it rises")
{
    // Design 0022, D1: a row every third tick, as the brazier was, rose in bands three
    // cells apart; rising by chance, the rows run into each other.
    mote::World world(with_vapour(), 2, 4, 1);
    const mote::MaterialId vapour = with_vapour().id("vapour");
    constexpr int source = 240;
    for (int tick = 0; tick < 180; ++tick) {
        if (tick % 3 == 0)
            world.fill_rect(60, source, 64, source, vapour);
        world.step();
    }
    const std::vector<int> counts = rows(world, vapour, source - 60, source - 20);
    int empty = 0;
    for (const int n : counts)
        empty += n == 0 ? 1 : 0;
    CHECK(empty <= 2); // in bands, two rows in three would be empty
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

TEST_CASE("Poured water and oil come to rest, and sleep")
{
    // Design 0028: a liquid's restlessness runs out, and it rests.
    for (const char *liquid : { "water", "oil" }) {
        INFO(liquid);
        mote::World world = basin();
        world.fill_rect(10, 20, 40, 120, id(liquid));
        run(world, 2400);
        CHECK(world.awake_chunks() == 0);
        CHECK(world.updated_cells() == 0);
    }
}

TEST_CASE("A drop on a floor comes to rest near where it lands")
{
    mote::World world = basin();
    const int floor = world.height() - 4;
    world.fill_rect(100, floor - 20, 100, floor - 20, id("water"));
    run(world, 40); // falls, lands, and rests
    int at = -1;
    for (int x = 4; x < world.width() - 4; ++x) {
        if (world.material_at(x, floor - 1) == id("water"))
            at = x;
    }
    REQUIRE(at >= 0);
    run(world, 5);
    CHECK(world.awake_chunks() == 0);
    run(world, 600);
    CHECK(world.material_at(at, floor - 1) == id("water"));
}

TEST_CASE("A pool at rest runs into a hole opened beside it")
{
    // Design 0028, D4: a resting liquid still moves to where it can fall.
    mote::World world = basin();
    const int floor = world.height() - 4;
    world.fill_rect(4, floor - 20, 120, floor - 1, id("stone"));
    world.fill_rect(20, floor - 30, 60, floor - 21, id("water")); // a pool on a ledge
    world.fill_rect(61, floor - 30, 64, floor - 21, id("stone")); // its wall
    run(world, 2400);
    REQUIRE(world.awake_chunks() == 0);
    const int before = top_of(world, 40, id("water"));
    world.fill_rect(61, floor - 30, 64, floor - 21, id("air")); // the wall goes
    run(world, 2400);
    CHECK(top_of(world, 40, id("water")) > before + 3); // the pool ran out over the edge
    bool below = false;
    for (int x = 121; x < world.width() - 4; ++x)
        below = below || world.material_at(x, floor - 1) == id("water");
    CHECK(below);
    CHECK(world.awake_chunks() == 0);
}

TEST_CASE("A pool's part-filled top row, once at rest, stays as it is")
{
    // The flip of design 0028's motivation: every cell of the row moved every tick.
    mote::World world = basin();
    const int floor = world.height() - 4;
    world.fill_rect(4, floor - 9, world.width() - 5, floor - 1, id("oil"));
    world.fill_rect(30, floor - 30, 140, floor - 30, id("oil")); // a part row, poured on
    run(world, 2400);
    std::vector<mote::MaterialId> row;
    for (int x = 4; x < world.width() - 4; ++x)
        row.push_back(world.material_at(x, floor - 10));
    REQUIRE(std::ranges::count(row, id("oil")) > 0);
    REQUIRE(std::ranges::count(row, mote::MaterialId{ 0 }) > 0);
    for (int t = 0; t < 10; ++t) {
        world.step();
        for (int x = 4; x < world.width() - 4; ++x)
            CHECK(world.material_at(x, floor - 10) == row[static_cast<std::size_t>(x - 4)]);
    }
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
    // The middle of a block, away from its faces' rims (design 0023, D3).
    mote::World world(standard(), 1, 1, 1);
    world.fill_rect(8, 8, 12, 12, id("stone"));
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

TEST_CASE("Benchmark: 300 ticks of a 640x384 room half full of smoke", "[.][benchmark]")
{
    // Design 0022's cost: each gas cell draws whether it rises and samples the breeze,
    // and gases get a sweep of their own. The smoke rises and thins as it goes, so each
    // run starts from the same room.
    BENCHMARK("World::step x 300")
    {
        mote::World world = basin(10, 6, 1);
        world.fill_rect(4, 190, 635, 379, id("smoke"));
        run(world, 300);
        return world.tick();
    };
}
