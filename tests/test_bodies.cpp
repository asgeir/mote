// Rigid bodies made of cells (design 0005), through the public API.

#include <mote/world.h>

#include <catch2/benchmark/catch_benchmark.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <string_view>
#include <vector>

using mote::BodyId;
using mote::BodyState;
using mote::Materials;
using mote::World;

namespace {

const Materials &materials()
{
    static const Materials m = mote::standard_materials();
    return m;
}

mote::MaterialId id(const char *name)
{
    return materials().id(name);
}

/// A 4 × 4 chunk world with a stone floor from y = floor_y down.
World world_with_floor(int floor_y = 200)
{
    World world(materials(), 4, 4, 1);
    world.fill_rect(0, floor_y, world.width() - 1, world.height() - 1, id("stone"));
    return world;
}

void run(World &world, int ticks)
{
    for (int i = 0; i < ticks; ++i)
        world.step();
}

/// Steps until no particle is in flight, at most `ticks`.
void settle_particles(World &world, int ticks)
{
    for (int i = 0; i < ticks && world.particle_count() > 0; ++i)
        world.step();
}

/// A pool walled in, its surface at y = 160 and its floor at 220, settled.
World pool()
{
    World world = world_with_floor(220);
    world.fill_rect(0, 0, 3, 255, id("stone"));
    world.fill_rect(252, 0, 255, 255, id("stone"));
    world.fill_rect(4, 160, 251, 219, id("water"));
    run(world, 200);
    return world;
}

/// How far the material is above y = 160 anywhere, in cells: 0 if it is flat.
int rise(const World &world, const char *material)
{
    for (int y = 100; y < 160; ++y) {
        for (int x = 4; x < 252; ++x) {
            if (world.material_at(x, y) == id(material))
                return 160 - y;
        }
    }
    return 0;
}

struct Wake
{
    int rise = 0; ///< The most the surface rose, in cells.
    std::size_t particles = 0; ///< The most cells in flight at once.
};

/// Holds the body still where it is, for `ticks`.
void hold(World &world, BodyId body, int ticks)
{
    for (int i = 0; i < ticks; ++i) {
        const BodyState b = *world.body(body);
        world.push_body(body, -b.mass * b.vx, -b.mass * b.vy);
        world.step();
    }
}

/// Pushes the body along at 40 cells a second for `ticks`, holding it at its depth, and
/// watches the water's surface: in open water, so it stops short of the far wall, where
/// water heaps up against it.
Wake push_along(World &world, BodyId body, int ticks)
{
    Wake wake;
    for (int i = 0; i < ticks; ++i) {
        const BodyState b = *world.body(body);
        if (b.x > 200)
            break;
        world.push_body(body, b.mass * (40.0f - b.vx), -b.mass * b.vy);
        world.step();
        wake.rise = std::max(wake.rise, rise(world, "water"));
        wake.particles = std::max(wake.particles, world.particle_count());
    }
    return wake;
}

} // namespace

// Design 0015: what a body pushes into goes into the cells it leaves. Before it, the
// block under water threw water 27 cells up, 142 cells of it in flight at once.
TEST_CASE("a block pushed along under water leaves the surface flat, and keeps the water",
          "[bodies]")
{
    World world = pool();
    const std::size_t water = world.count(id("water"));
    const BodyId block = world.spawn_box(20, 183, 12, 12, id("stone"));
    hold(world, block, 300);
    REQUIRE(world.particle_count() == 0);
    const int before = rise(world, "water");
    const Wake wake = push_along(world, block, 240);
    INFO("the surface from " << before << " to " << wake.rise << ", with " << wake.particles
                             << " in flight");
    CHECK(world.body(block)->x > 150);
    CHECK(wake.rise <= before + 2);
    CHECK(wake.particles <= 20);
    hold(world, block, 600);
    CHECK(world.particle_count() == 0);
    CHECK(world.count(id("water")) == water);
}

TEST_CASE("a block pushed along the surface makes a small bow wave", "[bodies]")
{
    World world = pool();
    const BodyId block = world.spawn_box(20, 156, 12, 12, id("stone"));
    hold(world, block, 300);
    REQUIRE(world.particle_count() == 0);
    const int before = rise(world, "water");
    const Wake wake = push_along(world, block, 240);
    INFO("the surface from " << before << " to " << wake.rise << ", with " << wake.particles
                             << " in flight");
    CHECK(wake.particles > 0);
    CHECK(wake.particles < 150);
    CHECK(wake.rise <= before + 3);
}

TEST_CASE("a block dropped into water still splashes", "[bodies]")
{
    World world = pool();
    const BodyId block = world.spawn_box(120, 100, 12, 12, id("stone"));
    std::size_t most = 0;
    for (int i = 0; i < 120; ++i) {
        world.step();
        most = std::max(most, world.particle_count());
    }
    INFO(most << " in flight at most");
    CHECK(world.body(block)->y > 170);
    CHECK(most >= 8);
}

TEST_CASE("a box dropped on a stone floor comes to rest on it, and sleeps", "[bodies]")
{
    World world = world_with_floor();
    const BodyId box = world.spawn_box(100, 50, 16, 16, id("wood"));
    REQUIRE(box != BodyId::none);
    CHECK(world.count(id("wood")) == 256);

    run(world, 300);
    const auto state = world.body(box);
    REQUIRE(state);
    CHECK_FALSE(state->awake);
    CHECK(std::fabs(state->y - 192.0f) < 0.2f); // its bottom on the floor at y = 200
    CHECK(std::fabs(state->angle) < 0.01f);
    // Its cells are where the body is.
    CHECK(world.count(id("wood")) == 256);
    CHECK(world.material_at(108, 199) == id("wood"));
    CHECK(world.material_at(108, 183) == 0);
}

TEST_CASE("a ball rolls down a slope", "[bodies]")
{
    World world = world_with_floor(240);
    for (int x = 0; x < 160; ++x) // a slope, down to the right, one in two
        world.fill_rect(x, 160 + x / 2, x, 239, id("stone"));
    const BodyId ball = world.spawn_ball(20, 150, 6, id("stone"));
    run(world, 30);
    const float start = world.body(ball)->x;
    run(world, 120);
    const auto state = world.body(ball);
    REQUIRE(state);
    CHECK(state->x > start + 20.0f);
    CHECK(std::fabs(state->spin) > 0.5f); // rolling, not sliding
}

TEST_CASE("a wooden box floats on water, a stone one sinks, and no water is lost", "[bodies]")
{
    for (const char *material : { "wood", "stone" }) {
        World world = world_with_floor(220);
        world.fill_rect(0, 0, 3, 255, id("stone"));
        world.fill_rect(252, 0, 255, 255, id("stone"));
        world.fill_rect(4, 160, 251, 219, id("water"));
        run(world, 200);
        const std::size_t water = world.count(id("water"));

        const BodyId box = world.spawn_box(100, 100, 20, 12, id(material));
        run(world, 900);
        settle_particles(world, 600);
        const auto state = world.body(box);
        REQUIRE(state);
        if (material == std::string_view("wood")) {
            // Afloat: its bottom (state->y + 6) below the surface, its top above.
            CHECK(state->y + 6.0f > 160.0f);
            CHECK(state->y - 6.0f < 159.0f);
        } else {
            CHECK(std::fabs(state->y - 214.0f) < 0.5f); // on the floor
        }
        CHECK(world.particle_count() == 0);
        CHECK(world.count(id("water")) == water);
    }
}

TEST_CASE("a box dropped on a sand pile rests on it", "[bodies]")
{
    World world = world_with_floor(220);
    world.fill_rect(60, 160, 200, 219, id("sand"));
    run(world, 300);
    const BodyId box = world.spawn_box(110, 60, 16, 16, id("stone"));
    run(world, 300);
    const auto state = world.body(box);
    REQUIRE(state);
    CHECK(state->y + 8.0f < 161.0f); // its bottom on the sand's top, at y = 160
    CHECK_FALSE(state->awake);
}

TEST_CASE("a plank carved through the middle becomes two bodies", "[bodies]")
{
    World world = world_with_floor();
    const BodyId plank = world.spawn_box(60, 180, 120, 6, id("wood"));
    run(world, 120);
    const std::size_t before = world.count(id("wood"));
    REQUIRE(before == 720);

    world.carve_circle(120, 197, 4);
    const std::size_t carved = before - world.count(id("wood"));
    world.step();
    CHECK(world.body_count() == 2);
    std::size_t cells = 0;
    world.for_each_body([&](BodyId, const BodyState &state) {
        cells += state.cells;
        CHECK(state.cells > 300);
    });
    CHECK(cells == before - carved);
    CHECK(world.body(plank)); // the bigger half keeps the id
    CHECK(world.count(id("wood")) == cells);
}

TEST_CASE("a burning wooden box loses cells, and is gone when they are", "[bodies]")
{
    World world = world_with_floor();
    const BodyId box = world.spawn_box(100, 180, 20, 20, id("wood"));
    run(world, 60);
    world.spawn_circle(99, 190, 2, id("fire")); // against its left side
    std::size_t last = world.body(box)->cells;
    bool lost_cells = false;
    for (int t = 0; t < 4000 && world.body(box); ++t) {
        world.step();
        if (const auto state = world.body(box)) {
            lost_cells = lost_cells || state->cells < last;
            last = state->cells;
        }
    }
    CHECK(lost_cells);
    CHECK_FALSE(world.body(box));
    CHECK(world.count(id("wood")) == 0);
}

namespace {

/// A plank dropped with one end on a stone pillar, stepped until it has tipped off and
/// falls clear, spinning (design 0038).
BodyId spinning_plank(World &world)
{
    world.fill_rect(100, 150, 103, 199, id("stone"));
    const BodyId plank = world.spawn_box(96, 120, 40, 6, id("wood"));
    float last = 0;
    for (int t = 0; t < 600; ++t) {
        world.step();
        const auto state = world.body(plank);
        REQUIRE(state);
        // Spinning, and nothing touching it: its spin is steady from one tick to the next.
        if (std::fabs(state->spin) > 2 && std::fabs(state->spin - last) < 0.01f && state->y < 170)
            return plank;
        last = state->spin;
    }
    FAIL("the plank didn't tip off the pillar");
    return plank;
}

} // namespace

TEST_CASE("a spinning body that loses a cell keeps moving as it was", "[bodies]")
{
    // Design 0038, D1: a rebuilt body took its centre's velocity as its origin's, so a
    // spinning one that lost a cell was thrown, by its spin times the 20 cells between.
    World world = world_with_floor();
    const BodyId plank = spinning_plank(world);
    const BodyState before = *world.body(plank);
    world.fill_rect(static_cast<int>(before.x), static_cast<int>(before.y),
                    static_cast<int>(before.x), static_cast<int>(before.y), 0);
    world.step();
    const auto after = world.body(plank);
    REQUIRE(after);
    REQUIRE(after->cells < before.cells);
    INFO("before: " << before.vx << ", " << before.vy << " spin " << before.spin
                    << "; after: " << after->vx << ", " << after->vy << " spin " << after->spin);
    // A tick of falling: gravity, 98 cells a second squared, adds 1.6 cells a second.
    CHECK(std::fabs(after->vx - before.vx) < 1);
    CHECK(std::fabs(after->vy - (before.vy + 98.0f / 60)) < 1);
    CHECK(std::fabs(after->spin - before.spin) < 0.2f);
}

TEST_CASE("the pieces of a spinning body leave as their cells were moving", "[bodies]")
{
    // Design 0038, D1: each piece at the old body's velocity at its own centre of mass, so
    // they part by the spin times the distance between their centres.
    World world = world_with_floor();
    const BodyId plank = spinning_plank(world);
    const BodyState before = *world.body(plank);
    // Cut it across, a quarter of the way along, where it is now.
    const float along = 10;
    const float cx = before.x - along * std::cos(before.angle);
    const float cy = before.y - along * std::sin(before.angle);
    world.carve_circle(static_cast<int>(std::lround(cx)), static_cast<int>(std::lround(cy)), 4);
    world.step();
    REQUIRE(world.body_count() == 2);
    std::vector<BodyState> pieces;
    world.for_each_body([&](BodyId, const BodyState &state) { pieces.push_back(state); });
    const BodyState &a = pieces[0];
    const BodyState &b = pieces[1];
    // Positive spin turns clockwise on screen, with y down: v = spin × (−dy, dx), where
    // (dx, dy) is from one centre to the other when they parted, a step before now.
    const float dx = (b.x - a.x) - (b.vx - a.vx) / 60;
    const float dy = (b.y - a.y) - (b.vy - a.vy) / 60;
    const float spin = 0.5f * (a.spin + b.spin);
    INFO("a: " << a.vx << ", " << a.vy << "; b: " << b.vx << ", " << b.vy << "; spin " << spin
               << "; apart " << dx << ", " << dy);
    CHECK(std::fabs((b.vx - a.vx) - (-spin * dy)) < 2);
    CHECK(std::fabs((b.vy - a.vy) - (spin * dx)) < 2);
}

TEST_CASE("a floating body that loses a cell every tick stays afloat", "[bodies]")
{
    // Design 0038, D2: a rebuilt body was a new Box2D body, without the buoyancy and drag
    // its stamp had given the old one, so a body rebuilt every tick sank.
    World world = pool();
    const BodyId box = world.spawn_box(100, 140, 20, 12, id("wood"));
    run(world, 600);
    const BodyState floating = *world.body(box);
    REQUIRE(std::fabs(floating.y - 160) < 6);
    float deepest = floating.y;
    for (int t = 0; t < 120; ++t) {
        const BodyState now = *world.body(box);
        // A cell of its top row, above the water, along it a tick at a time.
        const int x = static_cast<int>(now.x) - 9 + t % 18;
        int y = static_cast<int>(now.y) - 8;
        while (y < 160 && world.body_at(x, y) != box)
            ++y;
        world.fill_rect(x, y, x, y, 0);
        world.step();
        deepest = std::max(deepest, world.body(box)->y);
    }
    INFO("afloat at " << floating.y << "; deepest " << deepest);
    CHECK(deepest < floating.y + 2);
}

TEST_CASE("a body resting on a floor that is carved away falls", "[bodies]")
{
    World world = world_with_floor(240);
    world.fill_rect(90, 150, 130, 159, id("stone")); // a ledge
    const BodyId box = world.spawn_box(100, 120, 16, 16, id("wood"));
    run(world, 240);
    REQUIRE_FALSE(world.body(box)->awake);
    const float resting = world.body(box)->y;

    world.fill_rect(90, 150, 130, 159, 0);
    run(world, 60);
    CHECK(world.body(box)->y > resting + 20.0f);
}

TEST_CASE("a turning body leaves no holes", "[bodies]")
{
    // A box dropped on the corner of a pillar tips off it, turning as it falls.
    World world = world_with_floor(240);
    world.fill_rect(100, 150, 110, 239, id("stone"));
    const BodyId box = world.spawn_box(104, 100, 30, 10, id("wood"));
    float most_turned = 0;
    for (int t = 0; t < 200; ++t) {
        world.step();
        const auto state = world.body(box);
        REQUIRE(state);
        most_turned = std::fmax(most_turned, std::fabs(state->angle));
        // Every cell whose centre is well inside the box (a cell from its edge) is the
        // box's: the stamp maps world cells back into the body.
        const float c = std::cos(state->angle);
        const float s = std::sin(state->angle);
        for (int y = static_cast<int>(state->y) - 20; y <= static_cast<int>(state->y) + 20; ++y) {
            for (int x = static_cast<int>(state->x) - 20; x <= static_cast<int>(state->x) + 20;
                 ++x) {
                const float dx = static_cast<float>(x) + 0.5f - state->x;
                const float dy = static_cast<float>(y) + 0.5f - state->y;
                const float u = c * dx + s * dy;
                const float v = -s * dx + c * dy;
                if (std::fabs(u) < 14.0f && std::fabs(v) < 4.0f
                    && world.material_at(x, y) != id("stone"))
                    REQUIRE(world.material_at(x, y) == id("wood"));
            }
        }
    }
    CHECK(most_turned > 0.5f);
}

TEST_CASE("the world's edges hold bodies in", "[bodies]")
{
    World world(materials(), 2, 2, 1); // 128 × 128, all air
    const BodyId box = world.spawn_box(50, 60, 8, 8, id("stone"));
    run(world, 180);
    const auto state = world.body(box);
    REQUIRE(state);
    CHECK(std::fabs(state->y - 124.0f) < 0.2f); // on the bottom edge
    CHECK(world.count(id("stone")) == 64);

    // One asked for wholly outside isn't made: the world's outside counts as terrain, and
    // there is no room within reach (design 0056, D4).
    CHECK(world.spawn_box(-100, -100, 8, 8, id("stone")) == BodyId::none);
    CHECK(world.body_count() == 1);
}

TEST_CASE("a body moved is at once where it was asked to be, stopped, with its cells", "[bodies]")
{
    World world = world_with_floor(200);
    const BodyId box = world.spawn_box(40, 100, 16, 16, id("wood"));
    run(world, 20); // falling
    auto before = world.body(box);
    REQUIRE(before);
    REQUIRE(before->vy > 10);

    // Its centre of mass to (150, 120), as body() gives it (design 0059, D4).
    REQUIRE(world.move_body(box, 150.0f, 120.0f));
    const auto after = world.body(box);
    REQUIRE(after);
    CHECK(std::fabs(after->x - 150.0f) < 0.01f);
    CHECK(std::fabs(after->y - 120.0f) < 0.01f);
    CHECK(after->angle == before->angle);
    // Stopped, and awake (D5).
    CHECK(after->vx == 0);
    CHECK(after->vy == 0);
    CHECK(after->spin == 0);
    CHECK(after->awake);
    // Its cells went with it, none left behind, none lost.
    CHECK(world.body_at(150, 120) == box);
    CHECK(world.material_at(static_cast<int>(before->x), static_cast<int>(before->y)) == 0);
    CHECK(world.count(id("wood")) == 256);
    // It falls from there.
    run(world, 120);
    const auto landed = world.body(box);
    REQUIRE(landed);
    CHECK(std::fabs(landed->x - 150.0f) < 0.5f);
    CHECK(std::fabs(landed->y - 192.0f) < 0.2f);
}

TEST_CASE("a body moved into terrain goes where it fits, or stays", "[bodies]")
{
    World world = world_with_floor(200);
    const BodyId box = world.spawn_box(40, 100, 16, 16, id("wood"));
    // Half in the floor: up onto it, as a body made there would be (design 0056).
    REQUIRE(world.move_body(box, 100.0f, 200.0f));
    auto state = world.body(box);
    REQUIRE(state);
    CHECK(std::fabs(state->x - 100.0f) < 0.01f);
    CHECK(std::fabs(state->y - 192.0f) < 0.01f); // its bottom row at 199
    CHECK(world.count(id("wood")) == 256);

    // Deep in the stone, more than 32 cells from room: it stays where it was.
    CHECK_FALSE(world.move_body(box, 100.0f, 248.0f));
    state = world.body(box);
    REQUIRE(state);
    CHECK(std::fabs(state->y - 192.0f) < 0.01f);
    CHECK(world.body_at(100, 192) == box);
    CHECK(world.count(id("wood")) == 256);

    // Gone, or asked for nowhere.
    CHECK_THROWS_AS(world.move_body(box, std::nanf(""), 0.0f), std::invalid_argument);
    REQUIRE(world.remove_body(box));
    CHECK_FALSE(world.move_body(box, 100.0f, 100.0f));
}

TEST_CASE("a body made in terrain is made at the nearest place where it fits, up first", "[bodies]")
{
    // A body's centre comes back from Box2D a rounding step from where it was made (design
    // 0028's row in reviewing.md), so positions are checked to a hundredth of a cell.
    World world = world_with_floor(200);
    // Half in the stone floor: lifted onto it, its cells all there.
    const BodyId box = world.spawn_box(100, 195, 16, 16, id("wood"));
    REQUIRE(box != BodyId::none);
    auto state = world.body(box);
    REQUIRE(state);
    CHECK(std::fabs(state->x - 108.0f) < 0.01f);
    CHECK(std::fabs(state->y - 192.0f) < 0.01f); // its bottom row at 199, on the floor
    CHECK(world.count(id("wood")) == 256);
    CHECK(world.body_at(108, 199) == box);

    // In a bar a cell thick, as near above as below: above.
    world.fill_rect(0, 100, 255, 100, id("stone"));
    const BodyId plank = world.spawn_box(40, 100, 4, 1, id("wood"));
    state = world.body(plank);
    REQUIRE(state);
    CHECK(std::fabs(state->y - 99.5f) < 0.01f);

    // Powder counts as terrain; a liquid doesn't, and is pushed aside as before.
    world.fill_rect(150, 190, 190, 199, id("sand"));
    const BodyId in_sand = world.spawn_box(160, 195, 4, 4, id("wood"));
    state = world.body(in_sand);
    REQUIRE(state);
    CHECK(std::fabs(state->y - 188.0f) < 0.01f); // its bottom row at 189, on the sand
    world.fill_rect(200, 190, 240, 199, id("water"));
    const BodyId in_water = world.spawn_box(210, 195, 4, 4, id("wood"));
    state = world.body(in_water);
    REQUIRE(state);
    CHECK(std::fabs(state->y - 197.0f) < 0.01f);
}

TEST_CASE("a body made in a wall moves out of its side, and one with no room near isn't made",
          "[bodies]")
{
    World world(materials(), 4, 4, 1); // 256 × 256
    world.fill_rect(60, 0, 255, 255, id("stone")); // a wall from x = 60 to the edge
    // A cell in: no room above, below or to the right, so out to the left.
    const BodyId near_face = world.spawn_box(61, 100, 8, 8, id("wood"));
    const auto state = world.body(near_face);
    REQUIRE(state);
    CHECK(std::fabs(state->x - 56.0f) < 0.01f); // its right column at 59
    CHECK(std::fabs(state->y - 104.0f) < 0.01f);
    // Deep in it, beyond the reach of 32 cells, it isn't made; nor is a character.
    CHECK(world.spawn_box(150, 100, 8, 8, id("wood")) == BodyId::none);
    CHECK(world.spawn_character(150, 120, { .material = id("wood") }) == BodyId::none);
    CHECK(world.body_count() == 1);
    CHECK(world.count(id("wood")) == 64);
}

TEST_CASE("bodies are deterministic", "[bodies]")
{
    const auto make = [] {
        World world(materials(), 4, 4, 7);
        world.fill_rect(0, 220, 255, 255, id("stone"));
        world.fill_rect(130, 170, 251, 219, id("water"));
        world.fill_rect(20, 190, 90, 219, id("sand"));
        for (int i = 0; i < 6; ++i) {
            world.spawn_box(30 + 30 * i, 40 + 7 * i, 10 + i, 8, id(i % 2 ? "wood" : "stone"));
            world.spawn_ball(40 + 30 * i, 10 + 5 * i, 4 + i, id("stone"));
        }
        return world;
    };
    World a = make();
    World b = make();
    run(a, 1000);
    run(b, 1000);
    std::vector<std::uint32_t> ca(static_cast<std::size_t>(a.width() * a.height()));
    std::vector<std::uint32_t> cb(ca.size());
    a.colour(ca);
    b.colour(cb);
    CHECK(ca == cb);
    std::vector<BodyState> sa;
    std::vector<BodyState> sb;
    a.for_each_body([&](BodyId, const BodyState &s) { sa.push_back(s); });
    b.for_each_body([&](BodyId, const BodyState &s) { sb.push_back(s); });
    REQUIRE(sa.size() == sb.size());
    for (std::size_t i = 0; i < sa.size(); ++i) {
        CHECK(sa[i].x == sb[i].x);
        CHECK(sa[i].y == sb[i].y);
        CHECK(sa[i].angle == sb[i].angle);
        CHECK(sa[i].cells == sb[i].cells);
    }
}

TEST_CASE("bodies are made only of solids, and of as many cells as they say", "[bodies]")
{
    World world(materials(), 2, 2, 1);
    CHECK_THROWS_AS(world.spawn_box(10, 10, 4, 4, id("sand")), std::invalid_argument);
    CHECK_THROWS_AS(world.spawn_box(10, 10, 0, 4, id("wood")), std::invalid_argument);
    CHECK_THROWS_AS(world.spawn_box(10, 10, 4, 4, 999), std::out_of_range);
    const std::vector<mote::MaterialId> three(3, id("wood"));
    CHECK_THROWS_AS(world.spawn_body(10, 10, 2, 2, three), std::invalid_argument);
    CHECK(world.spawn_body(10, 10, 2, 2, std::vector<mote::MaterialId>(4, 0)) == BodyId::none);
    CHECK(world.body_count() == 0);
    // Cells not joined side to side are separate bodies.
    const std::vector<mote::MaterialId> diagonal{ id("wood"), 0, 0, id("wood") };
    world.spawn_body(10, 10, 2, 2, diagonal);
    CHECK(world.body_count() == 2);
    CHECK_FALSE(world.push_body(BodyId{ 12345 }, 1, 1));
    world.clear();
    CHECK(world.body_count() == 0);
    CHECK(world.count(id("wood")) == 0);
}

TEST_CASE("a tick with 100 bodies falling into a pool", "[.][benchmark]")
{
    World world(materials(), 10, 6, 1);
    world.fill_rect(0, 360, world.width() - 1, world.height() - 1, id("stone"));
    world.fill_rect(0, 260, world.width() - 1, 359, id("water"));
    for (int i = 0; i < 100; ++i) {
        world.spawn_box(10 + (i % 25) * 25, 20 + (i / 25) * 40, 12, 10,
                        id(i % 2 ? "wood" : "stone"));
    }
    // A tick's cost, averaged over the first 600 ticks: the fall, the splash and the rest.
    const auto start = std::chrono::steady_clock::now();
    run(world, 600);
    const std::chrono::duration<double, std::milli> took = std::chrono::steady_clock::now() - start;
    std::printf("%.2f ms a tick over 600 ticks, %zu bodies, %zu awake, %zu shapes\n",
                took.count() / 600, world.body_count(), world.awake_bodies(), world.shape_count());
    BENCHMARK("a tick after they settle")
    {
        world.step();
    };
}

TEST_CASE("a body in the air falls by the world's gravity, as the scripts are told it", "[bodies]")
{
    // Design 0058, D9: a throw's arc is stepped under World::gravity(), so it must be what
    // a body falls by, with no drag in air.
    World world = world_with_floor();
    const BodyId block = world.spawn_box(120, 20, 4, 4, id("stone"));
    REQUIRE(world.body(block).has_value());
    world.step();
    const float vy0 = world.body(block)->vy;
    for (int i = 0; i < 30; ++i)
        world.step();
    const float vy = world.body(block)->vy;
    INFO("from " << vy0 << " to " << vy << " in 30 ticks; gravity " << World::gravity());
    CHECK(World::gravity() == 98.0f);
    CHECK(std::fabs(vy - (vy0 + World::gravity() * 30.0f / 60.0f)) < 0.5f);
}
