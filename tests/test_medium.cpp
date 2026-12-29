// What World::shown's medium image covers (design 0031): a liquid's own cells, and the
// cells of a body inside it along their row, never the terrain (D1, D2). And its cloud
// image (design 0036): a gas's cells, drawn as air, and where a cloud may lie (D2, D4).

#include <mote/materials.h>
#include <mote/world.h>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <vector>

using Catch::Approx;

namespace {

/// A pool that covers by half, in blue; a gas that covers a little; stone; and a lamp.
const mote::Materials &materials()
{
    static const mote::Materials all = [] {
        mote::Materials m;
        m.add({ .name = "stone", .state = mote::State::solid, .density = 2.5f });
        m.add({ .name = "pool",
                .state = mote::State::liquid,
                .colours = { mote::rgb(0, 0, 200), mote::rgb(0, 0, 100) },
                .spread = 4,
                .covering = 0.5f });
        m.add({ .name = "fog",
                .state = mote::State::gas,
                .density = 0.0006f,
                .colours = { mote::rgb(255, 255, 255) },
                .covering = 0.2f });
        m.add({ .name = "lamp", .state = mote::State::solid, .glow = { 1, 1, 1 } });
        return m;
    }();
    return all;
}

mote::MaterialId id(const char *name)
{
    return materials().id(name);
}

float from_half(std::uint16_t bits)
{
    const unsigned b = bits;
    const auto exponent = static_cast<int>((b >> 10U) & 0x1fU);
    const auto mantissa = static_cast<float>(b & 0x3ffU);
    const float value =
            exponent == 0 ? std::ldexp(mantissa, -24) : std::ldexp(1024 + mantissa, exponent - 25);
    return (b & 0x8000U) != 0 ? -value : value;
}

/// A cell of World::shown's medium image: its colour times its covering, and its covering.
struct Covered
{
    float r, g, b, a;
};

/// A cell of World::shown's cloud image, and its colour in the cell image.
struct Clouded
{
    Covered cloud;
    std::uint32_t rgba;
};

Clouded clouded(const mote::World &world, int x, int y)
{
    std::vector<std::uint32_t> rgba(1);
    std::vector<std::uint16_t> light(4);
    std::vector<std::uint16_t> cloud(4);
    world.shown(x, y, 1, 1, rgba, light, { }, { }, { }, { }, { }, cloud);
    return { { from_half(cloud[0]), from_half(cloud[1]), from_half(cloud[2]), from_half(cloud[3]) },
             rgba[0] & 0x00ffffffU };
}

Covered covered(const mote::World &world, int x, int y)
{
    std::vector<std::uint32_t> rgba(1);
    std::vector<std::uint16_t> light(4);
    std::vector<std::uint16_t> medium(4);
    world.shown(x, y, 1, 1, rgba, light, { }, { }, { }, { }, medium);
    return { from_half(medium[0]), from_half(medium[1]), from_half(medium[2]),
             from_half(medium[3]) };
}

/// A pool between two walls on a stone floor, 128 × 128 cells: the walls at x 20 and 80,
/// up to row 10; the floor from row 100; the pool from row 60.
mote::World pool()
{
    mote::World world(materials(), 2, 2, 1);
    world.fill_rect(0, 100, 127, 127, id("stone"));
    world.fill_rect(20, 10, 21, 99, id("stone"));
    world.fill_rect(80, 10, 81, 99, id("stone"));
    world.fill_rect(22, 60, 79, 99, id("pool"));
    return world;
}

/// The first row from the top where (x, y) is the pool.
int surface(const mote::World &world, int x)
{
    for (int y = 0; y < world.height(); ++y) {
        if (world.material_at(x, y) == id("pool"))
            return y;
    }
    return -1;
}

} // namespace

TEST_CASE("a covering must be from 0 to 1", "[medium][materials]")
{
    for (const float covering : { -0.1f, 1.1f, NAN }) {
        mote::Materials m;
        CHECK_THROWS_AS(
                m.add({ .name = "bad", .state = mote::State::liquid, .covering = covering }),
                std::invalid_argument);
    }
}

TEST_CASE("a medium covers its own cells, in its mean colour, brighter at a liquid's surface",
          "[medium]")
{
    mote::World world = pool();
    world.step();
    const Covered deep = covered(world, 40, 90);
    CHECK(deep.a == Approx(0.5).margin(0.001));
    CHECK(deep.r == 0);
    CHECK(deep.b == Approx(0.5 * 150.0 / 255).margin(0.002)); // the mean blue, by half
    const int top = surface(world, 40);
    REQUIRE(top > 0);
    CHECK(covered(world, 40, top).b == Approx(1.35 * deep.b).margin(0.002));
    CHECK(covered(world, 40, top + 1).b == Approx(deep.b).margin(0.002));
    // The terrain round it, and the air above it, aren't covered.
    CHECK(covered(world, 20, 90).a == 0);
    CHECK(covered(world, 40, 102).a == 0);
    CHECK(covered(world, 40, top - 1).a == 0);
    // A gas doesn't: it is drawn as a cloud (design 0036).
    world.fill_rect(100, 50, 110, 60, id("fog"));
    CHECK(covered(world, 105, 55).a == 0);
}

TEST_CASE("a gas that covers is drawn as a cloud: its cells as air, its covering in the "
          "cloud image",
          "[medium][cloud]")
{
    mote::World world = pool();
    world.fill_rect(100, 50, 110, 60, id("fog"));
    const Clouded fog = clouded(world, 105, 55);
    CHECK(fog.cloud.a == Approx(0.2).margin(0.001));
    CHECK(fog.cloud.r == Approx(0.2).margin(0.001)); // white, lit by the ambient, by 0.2
    CHECK(fog.rgba == (materials()[0].colours.front() & 0x00ffffffU)); // as air (D2)
    // Air is open, and so is a body's cell: 0. The terrain, and a liquid, are not: −1 (D4).
    CHECK(clouded(world, 105, 40).cloud.a == 0);
    CHECK(clouded(world, 0, 110).cloud.a == -1);
    CHECK(clouded(world, 40, 90).cloud.a == -1);
    const mote::BodyId box = world.spawn_box(120, 90, 4, 10, id("stone"));
    for (int i = 0; i < 10; ++i)
        world.step();
    REQUIRE(world.body_at(121, 95) == box);
    CHECK(clouded(world, 121, 95).cloud.a == 0);
}

TEST_CASE("a cloud is drawn where seen, and not where only remembered", "[medium][cloud][sight]")
{
    mote::World world = pool();
    world.fill_rect(30, 40, 40, 50, id("fog"));
    // The eye, on the floor outside the pool, behind its right wall.
    const mote::BodyId eye = world.spawn_box(100, 90, 4, 10, id("stone"));
    world.sight().follow = eye;
    world.step();
    world.remember_all();
    world.step();
    const int x = 35;
    int y = 40;
    while (y < 60 && world.material_at(x, y) != id("fog"))
        ++y;
    REQUIRE(world.material_at(x, y) == id("fog"));
    REQUIRE_FALSE(world.sight().seen(x, y));
    CHECK(clouded(world, x, y).cloud.a == 0);
    // Out of view on a lit floor, as it is now.
    world.sight().outside = mote::Outside::dimmed;
    CHECK(clouded(world, x, y).cloud.a == Approx(0.2).margin(0.001));
}

TEST_CASE("a body's cells are covered where the medium is on both sides of their row, or on "
          "one side with a wall on the other",
          "[medium][bodies]")
{
    mote::World world = pool();
    // Under the surface; through it; against the left wall; and on the floor outside.
    world.spawn_box(40, 80, 6, 20, id("stone"));
    world.spawn_box(60, 30, 6, 70, id("stone"));
    world.spawn_box(22, 80, 4, 20, id("stone"));
    world.spawn_box(100, 90, 6, 10, id("stone"));
    for (int i = 0; i < 30; ++i)
        world.step();
    const int top = surface(world, 50);
    REQUIRE(top > 30);
    REQUIRE(top < 80);
    CHECK(covered(world, 43, 90).a == Approx(0.5).margin(0.001));
    CHECK(covered(world, 63, 90).a == Approx(0.5).margin(0.001));
    CHECK(covered(world, 63, top - 3).a == 0); // its part out of the pool
    CHECK(covered(world, 24, 90).a == Approx(0.5).margin(0.001));
    CHECK(covered(world, 103, 95).a == 0);
    // The body's cells aren't surface cells, but the pool's above it are.
    CHECK(covered(world, 43, 90).b == Approx(covered(world, 30, 90).b).margin(0.002));
}

TEST_CASE("where a medium is remembered, it covers as remembered, with no body in it",
          "[medium][sight]")
{
    mote::World world = pool();
    world.spawn_box(40, 80, 6, 20, id("stone"));
    // The eye, on the floor outside the pool, behind its right wall.
    const mote::BodyId eye = world.spawn_box(100, 90, 4, 10, id("stone"));
    world.sight().follow = eye;
    for (int i = 0; i < 30; ++i)
        world.step();
    world.remember_all();
    world.step();
    REQUIRE_FALSE(world.sight().seen(30, 90));
    CHECK(covered(world, 30, 90).a == Approx(0.5).margin(0.001));
    CHECK(covered(world, 43, 90).a == 0);
    // Out of view on a lit floor, as it is now.
    world.sight().outside = mote::Outside::dimmed;
    CHECK(covered(world, 43, 90).a == Approx(0.5).margin(0.001));
}

TEST_CASE("a body's covered cells are lit as the medium beside them, not as the body",
          "[medium][light]")
{
    // Design 0031, D3: in the dark, a lamp in the pool; a stone box's cells pass no light,
    // but the water over them is lit as the water beside the box is.
    mote::World world = pool();
    world.set_ambient({ 0, 0, 0 });
    world.fill_rect(30, 85, 31, 86, id("lamp"));
    world.spawn_box(40, 80, 8, 20, id("stone"));
    for (int i = 0; i < 30; ++i)
        world.step();
    REQUIRE(world.material_at(39, 90) == id("pool"));
    REQUIRE(mote::luminance(world.light_at(44, 90).colour) < 0.01f);
    const Covered beside = covered(world, 39, 90);
    REQUIRE(beside.b > 0.01f);
    const Covered inside = covered(world, 44, 90);
    CHECK(inside.a == Approx(0.5).margin(0.001));
    CHECK(inside.b == Approx(beside.b).margin(0.002));
}
