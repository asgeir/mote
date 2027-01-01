// Saving the world and loading it again (design 0016, D2), through the public API.

#include <mote/world.h>

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <vector>

using mote::BodyId;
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

/// Every cell's material, row by row.
std::vector<mote::MaterialId> grid(const World &world)
{
    std::vector<mote::MaterialId> all;
    all.reserve(static_cast<std::size_t>(world.width() * world.height()));
    for (int y = 0; y < world.height(); ++y) {
        for (int x = 0; x < world.width(); ++x)
            all.push_back(world.material_at(x, y));
    }
    return all;
}

/// A pool in a stone basin, a wooden box floating in it and a stone ball on the floor
/// beside it, settled.
World scene()
{
    World world(materials(), 4, 4, 1);
    world.fill_rect(0, 200, 255, 255, id("stone"));
    world.fill_rect(0, 150, 9, 199, id("stone"));
    world.fill_rect(120, 150, 129, 199, id("stone"));
    world.fill_rect(10, 170, 119, 199, id("water"));
    world.spawn_box(50, 150, 12, 8, id("wood"));
    world.spawn_ball(180, 180, 6, id("stone"));
    for (int i = 0; i < 300; ++i)
        world.step();
    return world;
}

} // namespace

TEST_CASE("a loaded world has the cells, bodies and ids it was saved with", "[saved]")
{
    World world = scene();
    const World::Saved saved = world.save();
    const std::vector<mote::MaterialId> cells = grid(world);
    std::vector<std::pair<BodyId, mote::BodyState>> bodies;
    world.for_each_body([&](BodyId b, const mote::BodyState &s) { bodies.emplace_back(b, s); });
    REQUIRE(bodies.size() == 2);
    CHECK(saved.bodies() == 2);
    CHECK(saved.bytes() >= cells.size() * 8);

    world.clear();
    world.spawn_circle(60, 60, 20, id("sand"));
    const BodyId other = world.spawn_box(200, 20, 6, 6, id("stone"));
    world.step();
    world.load(saved);

    CHECK(grid(world) == cells);
    CHECK(world.body_count() == 2);
    CHECK_FALSE(world.body(other).has_value());
    for (const auto &[body, was] : bodies) {
        const auto now = world.body(body);
        REQUIRE(now.has_value());
        // Box2D 3.2 moves a body's centre and derives its origin from it (solver.c); a
        // body made at its saved origin works its centre out again, which can come out a
        // rounding step away (design 0016, implementation notes). Within 1e-4 of a cell.
        CHECK(std::fabs(now->x - was.x) <= 1e-4f);
        CHECK(std::fabs(now->y - was.y) <= 1e-4f);
        CHECK(now->angle == was.angle);
        CHECK(now->cells == was.cells);
        CHECK(now->mass == was.mass);
    }
}

TEST_CASE("a loaded world goes on: what floated floats, and what lay still lies still", "[saved]")
{
    World world = scene();
    std::vector<std::pair<BodyId, mote::BodyState>> bodies;
    world.for_each_body([&](BodyId b, const mote::BodyState &s) { bodies.emplace_back(b, s); });
    const std::size_t water = world.count(id("water"));
    const World::Saved saved = world.save();
    world.clear();
    world.load(saved);
    for (int i = 0; i < 300; ++i)
        world.step();
    for (const auto &[body, was] : bodies) {
        const auto now = world.body(body);
        REQUIRE(now.has_value());
        INFO("from " << was.x << "," << was.y << " to " << now->x << "," << now->y);
        CHECK(std::abs(now->x - was.x) < 1.0f);
        CHECK(std::abs(now->y - was.y) < 1.0f);
    }
    CHECK(world.count(id("water")) == water);
}

TEST_CASE("a body falling when saved falls on when loaded, and its particles fly on", "[saved]")
{
    World world(materials(), 4, 4, 1);
    world.fill_rect(0, 200, 255, 255, id("stone"));
    world.fill_rect(0, 160, 255, 199, id("water"));
    const BodyId ball = world.spawn_ball(128, 40, 8, id("stone"));
    // Into the water, which splashes.
    std::size_t flying = 0;
    for (int i = 0; i < 200 && flying == 0; ++i) {
        world.step();
        flying = world.particle_count();
    }
    REQUIRE(flying > 0);
    const mote::BodyState was = *world.body(ball);
    const World::Saved saved = world.save();
    world.clear();
    world.load(saved);
    CHECK(world.particle_count() == flying);
    CHECK(world.body(ball)->vy == was.vy);
    world.step();
    CHECK(world.body(ball)->y > was.y);
}

TEST_CASE("a sleeping body cut just before a save breaks after the load, as it would have",
          "[saved]")
{
    // A plank across a gap between two pillars, asleep, is cut in the middle: its halves
    // are lifted at the next tick although they sleep, and fall. Which bodies wait to be
    // lifted isn't in the save, so the load finds them again.
    World world(materials(), 4, 4, 1);
    world.fill_rect(0, 220, 255, 255, id("stone"));
    world.fill_rect(60, 160, 79, 219, id("stone"));
    world.fill_rect(176, 160, 195, 219, id("stone"));
    const BodyId plank = world.spawn_box(128, 154, 140, 10, id("wood"));
    for (int i = 0; i < 600 && world.body(plank)->awake; ++i)
        world.step();
    REQUIRE_FALSE(world.body(plank)->awake);
    world.cut_circle(128, 154, 8);

    World loaded(materials(), 4, 4, 1);
    loaded.load(world.save());
    for (int i = 0; i < 120; ++i) {
        world.step();
        loaded.step();
    }
    CHECK(world.body_count() == 2); // the halves: the cut broke it
    CHECK(loaded.body_count() == world.body_count());
    CHECK(grid(loaded) == grid(world));
}

TEST_CASE("a character is loaded a character, with its id, and can be steered", "[saved]")
{
    World world(materials(), 4, 4, 1);
    world.fill_rect(0, 200, 255, 255, id("stone"));
    mote::CharacterDef def;
    def.material = id("wood");
    const BodyId walker = world.spawn_character(60, 200, def);
    for (int i = 0; i < 60; ++i)
        world.step();
    const World::Saved saved = world.save();
    world.clear();
    world.load(saved);
    REQUIRE(world.character(walker).has_value());
    const float x = world.character(walker)->x;
    CHECK(world.steer(walker, 1, false));
    for (int i = 0; i < 60; ++i)
        world.step();
    CHECK(world.character(walker)->x > x + 10);
    CHECK(world.character(walker)->on_ground);
}

TEST_CASE("a body made after a load has an id no saved body had", "[saved]")
{
    World world(materials(), 4, 4, 1);
    const BodyId first = world.spawn_box(10, 10, 4, 4, id("stone"));
    const World::Saved saved = world.save();
    const BodyId second = world.spawn_box(40, 10, 4, 4, id("stone"));
    world.load(saved);
    const BodyId third = world.spawn_box(70, 10, 4, 4, id("stone"));
    CHECK(third != first);
    CHECK(third != second);
    CHECK(world.body(first).has_value());
    CHECK_FALSE(world.body(second).has_value());
}

TEST_CASE("a Saved is a value: a copy loads, and loading twice gives the same world", "[saved]")
{
    World world = scene();
    const World::Saved saved = world.save();
    const World::Saved copy = saved; // NOLINT(performance-unnecessary-copy-initialization)
    const std::vector<mote::MaterialId> cells = grid(world);
    for (int i = 0; i < 2; ++i) {
        for (int k = 0; k < 60; ++k)
            world.step();
        world.load(copy);
        CHECK(grid(world) == cells);
    }
}

TEST_CASE("load refuses an empty Saved", "[saved]")
{
    World world(materials(), 4, 4, 1);
    CHECK(World::Saved{ }.empty());
    CHECK_THROWS_AS(world.load(World::Saved{ }), std::invalid_argument);
}

TEST_CASE("a world cleared to a new size keeps what was defined, and works at its size",
          "[saved][places]")
{
    World world(materials(), 4, 4, 1);
    const BodyId first = world.spawn_box(50, 50, 8, 8, id("wood"));
    for (int i = 0; i < 10; ++i)
        world.step();
    const std::uint64_t tick = world.tick();

    world.clear(6, 2); // design 0048, D1
    CHECK(world.width() == 6 * World::chunk_size);
    CHECK(world.height() == 2 * World::chunk_size);
    CHECK(world.chunks_x() == 6);
    CHECK(world.chunks_y() == 2);
    CHECK(world.tick() == tick);
    CHECK(world.seed() == 1);
    CHECK(world.body_count() == 0);
    CHECK(world.material_at(300, 100) == 0);

    // Bodies fall to a floor past the old size's edge, and stay inside the new one.
    world.fill_rect(0, 120, 383, 127, id("stone"));
    const BodyId box = world.spawn_box(340, 60, 8, 8, id("wood"));
    const BodyId edge = world.spawn_box(372, 60, 8, 8, id("wood"));
    CHECK(static_cast<std::uint32_t>(box) > static_cast<std::uint32_t>(first));
    for (int i = 0; i < 180; ++i)
        world.step();
    const auto b = world.body(box);
    REQUIRE(b);
    CHECK(b->y > 100);
    CHECK(b->y < 120);
    const auto e = world.body(edge);
    REQUIRE(e);
    CHECK(e->x < 384);
    CHECK(e->y < 120);

    // The light and the sight are made again at the new size.
    world.set_ambient({ 0, 0, 0 });
    world.add_light({ .x = 300, .y = 60, .radius = 40 });
    world.sight().viewpoints.push_back({ .x = 300, .y = 60, .radius = 30 });
    world.step();
    CHECK(mote::luminance(world.light_at(300, 70).colour) > 0.2f);
    CHECK(world.sight().seen(300, 70));
    CHECK_FALSE(world.sight().seen(20, 70));

    CHECK_THROWS_AS(world.clear(0, 2), std::invalid_argument);
    CHECK(world.width() == 6 * World::chunk_size); // as it was
}

TEST_CASE("a world of as many cells in another shape sees and lights where it should",
          "[saved][places]")
{
    // 6 × 2 and 2 × 6 chunks: the same count of cells, so only the shape tells them apart.
    World world(materials(), 6, 2, 1);
    world.set_ambient({ 0, 0, 0 });
    world.sight().viewpoints.push_back({ .x = 300, .y = 60, .radius = 20 });
    world.step();
    REQUIRE(world.sight().seen(300, 62));

    world.clear(2, 6);
    world.sight().viewpoints = { { .x = 60, .y = 300, .radius = 20 } };
    world.add_light({ .x = 60, .y = 300, .radius = 30 });
    world.step();
    CHECK(world.sight().seen(60, 302));
    CHECK_FALSE(world.sight().seen(60, 30));
    CHECK(mote::luminance(world.light_at(60, 305).colour) > 0.2f);
    CHECK(mote::luminance(world.light_at(60, 30).colour) == 0.0f);
}

TEST_CASE("a world loads a saved world of another size, and its own again", "[saved][places]")
{
    World world = scene();
    const World::Saved small = world.save();
    const std::vector<mote::MaterialId> small_cells = grid(world);
    const std::size_t small_bodies = world.body_count();

    World other(materials(), 6, 3, 1);
    other.fill_rect(0, 150, 383, 191, id("stone"));
    other.fill_rect(300, 100, 340, 149, id("water"));
    other.spawn_box(100, 120, 8, 8, id("wood"));
    for (int i = 0; i < 60; ++i)
        other.step();
    const World::Saved big = other.save();

    world.load(big);
    CHECK(world.width() == other.width());
    CHECK(world.height() == other.height());
    CHECK(grid(world) == grid(other));
    CHECK(world.body_count() == 1);
    for (int i = 0; i < 30; ++i)
        world.step();

    world.load(small);
    CHECK(world.chunks_x() == 4);
    CHECK(grid(world) == small_cells);
    CHECK(world.body_count() == small_bodies);
    world.step();
}
