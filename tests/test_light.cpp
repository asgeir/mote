// Light, sight and memory (design 0020), through the public API.

#include <mote/materials.h>
#include <mote/world.h>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <algorithm>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <vector>

using Catch::Approx;

namespace {

/// Materials that keep still, so what is lit doesn't change: stone, a pane of glass, a
/// frosted pane that lets half through, and a lamp that glows.
const mote::Materials &still()
{
    static const mote::Materials materials = [] {
        mote::Materials m;
        m.add({ .name = "stone", .state = mote::State::solid });
        m.add({ .name = "glass", .state = mote::State::solid, .clarity = 1.0f });
        m.add({ .name = "frosted", .state = mote::State::solid, .clarity = 0.5f });
        m.add({ .name = "lamp", .state = mote::State::solid, .glow = { 1.0f, 0.5f, 0.25f } });
        m.add({ .name = "candle",
                .state = mote::State::solid,
                .glow = { 1.0f, 1.0f, 1.0f },
                .flicker = { .amount = 0.5f, .rate = 8, .size = 2 } });
        // A flame that stays put, red from 4 to nothing over its 100 ticks (design 0027).
        m.add({ .name = "torch",
                .state = mote::State::solid,
                .lifetime = 100,
                .glow = { 1.0f, 0, 0 },
                .flame = mote::Flame{ .colours = { { 4, 0, 0 }, { 0, 0, 0 } } } });
        return m;
    }();
    return materials;
}

mote::MaterialId id(const char *name)
{
    return still().id(name);
}

/// A dark world: no ambient light.
mote::World dark(std::uint64_t seed = 1)
{
    mote::World world(still(), 4, 4, seed);
    world.set_ambient({ 0, 0, 0 });
    return world;
}

/// A half float's bits as a float, for the images World::shown gives.
float from_half(std::uint16_t bits)
{
    const unsigned b = bits;
    const auto exponent = static_cast<int>((b >> 10U) & 0x1fU);
    const auto mantissa = static_cast<float>(b & 0x3ffU);
    const float value =
            exponent == 0 ? std::ldexp(mantissa, -24) : std::ldexp(1024 + mantissa, exponent - 25);
    return (b & 0x8000U) != 0 ? -value : value;
}

float lum(const mote::World &world, int x, int y)
{
    return mote::luminance(world.light_at(x, y).colour);
}

} // namespace

TEST_CASE("the ambient light lights every cell, and is white unless set", "[light]")
{
    mote::World world(still(), 2, 2, 1);
    CHECK(world.ambient().r == 1);
    world.step();
    CHECK(lum(world, 10, 10) == Approx(1));
    world.set_ambient({ 0.2f, 0.2f, 0.2f });
    world.step();
    CHECK(lum(world, 10, 10) == Approx(0.2f));
    CHECK_THROWS_AS(world.set_ambient({ -1, 0, 0 }), std::invalid_argument);
}

TEST_CASE("a light falls off to nothing at its radius, and a wall throws a shadow", "[light]")
{
    mote::World world = dark();
    const mote::LightId torch =
            world.add_light({ .x = 60.5f, .y = 60.5f, .colour = { 1, 1, 1 }, .radius = 20 });
    world.fill_rect(70, 50, 71, 70, id("stone"));
    world.step();
    CHECK(lum(world, 60, 60) == Approx(1).margin(0.05));
    CHECK(lum(world, 50, 60) == Approx(0.5f).margin(0.05));
    CHECK(lum(world, 60, 81) == 0);
    // The wall is lit on the face the light reaches, and the far side is dark.
    CHECK(lum(world, 70, 60) > 0.4f);
    CHECK(lum(world, 72, 60) == 0);
    CHECK(lum(world, 75, 60) == 0);
    // Light comes from the light: at a cell to its left, from the right.
    CHECK(world.light_at(50, 60).dx > 0.9f);
    REQUIRE(world.move_light(torch, 80.5f, 60.5f));
    world.step();
    CHECK(lum(world, 75, 60) > 0.5f);
    CHECK(lum(world, 50, 60) == 0);
    REQUIRE(world.remove_light(torch));
    CHECK_FALSE(world.remove_light(torch));
    world.step();
    CHECK(lum(world, 75, 60) == 0);
}

TEST_CASE("a material's clarity lets that much light through", "[light]")
{
    mote::World world = dark();
    world.add_light({ .x = 40.5f, .y = 60.5f, .colour = { 1, 1, 1 }, .radius = 40 });
    world.fill_rect(50, 40, 50, 59, id("glass"));
    world.fill_rect(50, 61, 50, 80, id("frosted"));
    world.step();
    // A cell beyond each pane, at the same distance from the light as a cell in the open.
    const float open = lum(world, 30, 60);
    CHECK(lum(world, 52, 50) == Approx(lum(world, 28, 50)).margin(0.02));
    CHECK(lum(world, 52, 70) == Approx(0.5f * lum(world, 28, 70)).margin(0.03));
    CHECK(open > 0.5f);
}

TEST_CASE("a glowing material lights round it, round corners, and a flicker varies it", "[light]")
{
    mote::World world = dark();
    world.fill_rect(60, 60, 61, 61, id("lamp"));
    world.step();
    CHECK(world.glowing_cells() == 4);
    const mote::LightAt next_to = world.light_at(62, 60);
    CHECK(next_to.colour.r > next_to.colour.g);
    CHECK(next_to.colour.g > next_to.colour.b);
    CHECK(lum(world, 62, 60) > lum(world, 66, 60));
    CHECK(lum(world, 66, 60) > 0);
    CHECK(lum(world, 120, 60) == 0);
    // Round a corner: behind a wall, light that went round it.
    world.fill_rect(64, 58, 64, 62, id("stone"));
    world.step();
    CHECK(lum(world, 66, 60) > 0);
    CHECK(lum(world, 66, 60) < lum(world, 62, 60));

    // A flicker: the same each run, and not the same each tick.
    const auto candle = [](std::uint64_t seed) {
        mote::World w = dark(seed);
        w.spawn_circle(60, 60, 0, id("candle"));
        std::vector<float> seen;
        for (int i = 0; i < 60; ++i) {
            w.step();
            seen.push_back(lum(w, 62, 60));
        }
        return seen;
    };
    const std::vector<float> one = candle(3);
    CHECK(one == candle(3));
    float least = 1e9f;
    float most = 0;
    for (const float v : one) {
        least = std::min(least, v);
        most = std::max(most, v);
    }
    CHECK(most - least > 0.05f);
}

TEST_CASE("a light on a body rides on it, and goes when it does", "[light]")
{
    mote::World world = dark();
    world.fill_rect(0, world.height() - 4, world.width() - 1, world.height() - 1, id("stone"));
    const mote::BodyId box = world.spawn_box(40, world.height() - 12, 4, 4, id("stone"));
    const mote::LightId torch =
            world.add_light({ .body = box, .colour = { 1, 1, 1 }, .radius = 16 });
    world.step();
    // Its own body doesn't hide it.
    CHECK(lum(world, 41, world.height() - 20) > 0.3f);
    REQUIRE(world.light(torch));
    world.remove_body(box);
    world.step();
    CHECK_FALSE(world.light(torch));
    CHECK(world.light_count() == 0);
    CHECK(lum(world, 41, world.height() - 20) == 0);
    CHECK_THROWS_AS(world.add_light({ .radius = -1 }), std::invalid_argument);
}

TEST_CASE("sees is the same both ways, stops at walls, and needs light or darkvision", "[light]")
{
    mote::World world = dark();
    world.fill_rect(70, 40, 71, 60, id("stone"));
    world.step();
    // In the dark, only darkvision sees.
    CHECK_FALSE(world.sees(40, 50, 60, 55));
    CHECK(world.sees(40, 50, 60, 55, { .darkvision = 30 }));
    CHECK(world.sees(60, 55, 40, 50, { .darkvision = 30 }));
    CHECK_FALSE(world.sees(40, 50, 60, 55, { .range = 10, .darkvision = 30 }));
    // A wall between.
    CHECK_FALSE(world.sees(60, 50, 80, 50, { .darkvision = 30 }));
    CHECK_FALSE(world.sees(80, 50, 60, 50, { .darkvision = 30 }));
    // Lit, it is seen from anywhere in range.
    world.add_light({ .x = 60.5f, .y = 55.5f, .colour = { 1, 1, 1 }, .radius = 10 });
    world.step();
    CHECK(world.sees(40, 50, 60, 55));
    CHECK_FALSE(world.sees(60, 55, 40, 50)); // the looker is lit; the target isn't
    // Symmetry over many pairs, with darkvision: the line is the same both ways.
    world.fill_rect(50, 30, 52, 32, id("stone"));
    for (int i = 0; i < 400; ++i) {
        const int x0 = 30 + i * 7 % 50;
        const int y0 = 20 + i * 13 % 40;
        const int x1 = 30 + i * 11 % 50;
        const int y1 = 20 + i * 17 % 40;
        const mote::SeeFilter f{ .darkvision = 100 };
        INFO(x0 << "," << y0 << " to " << x1 << "," << y1);
        CHECK(world.sees(x0, y0, x1, y1, f) == world.sees(x1, y1, x0, y0, f));
    }
}

TEST_CASE("the sight sees its field of view, lit or within darkvision, and remembers it", "[light]")
{
    mote::World world = dark();
    world.fill_rect(0, world.height() - 4, world.width() - 1, world.height() - 1, id("stone"));
    world.fill_rect(80, 0, 81, world.height() - 1, id("stone"));
    const mote::BodyId box = world.spawn_box(40, world.height() - 8, 4, 4, id("stone"));
    mote::Sight &sight = world.sight();
    CHECK_FALSE(sight.on());
    sight.follow = box;
    sight.darkvision = 10;
    world.step();
    const int floor = world.height() - 5;
    CHECK(sight.seen(46, floor));
    CHECK_FALSE(sight.seen(70, floor)); // dark and far
    CHECK(sight.seen_count() > 0);
    // A light beyond the darkvision shows what it lights, but not past the wall.
    const float row = static_cast<float>(floor) + 0.5f;
    world.add_light({ .x = 70.5f, .y = row, .colour = { 1, 1, 1 }, .radius = 8 });
    world.add_light({ .x = 90.5f, .y = row, .colour = { 1, 1, 1 }, .radius = 8 });
    world.step();
    CHECK(sight.seen(70, floor));
    CHECK_FALSE(sight.seen(90, floor));
    CHECK(sight.remembered(70, floor));
    // Remembered once out of sight.
    world.set_ambient({ 0, 0, 0 });
    sight.darkvision = 0;
    world.step();
    CHECK_FALSE(sight.seen(46, floor));
    CHECK(sight.remembered(46, floor));
    sight.forget();
    CHECK_FALSE(sight.remembered(46, floor));
    CHECK(sight.remembered_count() == 0);
    // A viewpoint sees through walls, for as long as it lasts.
    sight.viewpoints.push_back({ .x = 90,
                                 .y = static_cast<float>(floor),
                                 .radius = 4,
                                 .ticks = 2,
                                 .through_walls = true });
    world.step();
    CHECK(sight.seen(90, floor));
    world.step();
    world.step();
    CHECK(sight.viewpoints.empty());
    CHECK_FALSE(sight.seen(90, floor));
    CHECK(sight.remembered(90, floor));
    world.remember_all();
    CHECK(sight.remembered_count()
          == static_cast<std::size_t>(world.width()) * static_cast<std::size_t>(world.height()));
}

TEST_CASE("shown draws seen cells lit, remembered ones as they were, and the rest unknown",
          "[light]")
{
    mote::World world = dark();
    world.fill_rect(0, world.height() - 4, world.width() - 1, world.height() - 1, id("stone"));
    const mote::BodyId box = world.spawn_box(40, world.height() - 8, 4, 4, id("stone"));
    world.sight().follow = box;
    world.sight().darkvision = 10;
    world.step();
    const int floor = world.height() - 3;
    std::vector<std::uint32_t> rgba(3);
    std::vector<std::uint16_t> light(12);
    // A cell seen, one far off and unknown.
    world.shown(46, floor - 2, 1, 1, std::span(rgba).first(1), std::span(light).first(4));
    CHECK(light[3] == 0x3c00); // seen: 1.0
    world.shown(120, floor, 1, 1, std::span(rgba).first(1), std::span(light).first(4));
    CHECK(light[3] == 0);
    CHECK(rgba[0] == 0); // black, and no haze (design 0021, D4)
    // Remembered: drawn as it was, at a light of 1, half known.
    world.sight().follow = mote::BodyId::none;
    world.sight().viewpoints.push_back({ .x = 0, .y = 0, .radius = 0 });
    world.step();
    world.shown(46, floor - 2, 1, 1, std::span(rgba).first(1), std::span(light).first(4));
    CHECK(light[3] == 0x3800); // 0.5
    CHECK(light[0] == 0x3c00);
    // With the sight off, everything is shown, as lit.
    world.sight().viewpoints.clear();
    world.step();
    world.shown(120, floor, 1, 1, std::span(rgba).first(1), std::span(light).first(4));
    CHECK(light[3] == 0x3c00);
}

TEST_CASE("glowing cells crowded together shine further than one alone, and stay warm", "[light]")
{
    // Design 0021, D1 and D2: one lamp, and a tile of 8 × 8 lamps.
    mote::World one = dark();
    one.fill_rect(60, 60, 60, 60, id("lamp"));
    mote::World crowd = dark();
    crowd.fill_rect(64, 64, 71, 71, id("lamp"));
    one.step();
    crowd.step();
    CHECK(crowd.glowing_cells() == 64);
    // 25 cells off, the crowd's glow reaches, and the lone lamp's doesn't.
    CHECK(lum(one, 85, 60) == 0);
    CHECK(lum(crowd, 96, 67) > 0);
    // A glow keeps a fraction a cell, so 10 cells off it still has green: it was all red
    // when a glow lost a fixed step a cell.
    const mote::Colour ten = one.light_at(70, 60).colour;
    CHECK(ten.g > 0);
    CHECK(ten.r > ten.g);
}

namespace {

/// A dark world with a crowd of candles and a light near (40, 40), and another crowd and
/// light far off, near (200, 200): the same in every world made by it.
mote::World lamps()
{
    mote::World world = dark(7);
    world.fill_rect(30, 30, 37, 37, id("candle"));
    world.fill_rect(10, 60, 60, 61, id("stone"));
    world.add_light({ .x = 50.5f, .y = 45.5f, .colour = { 1, 0.8f, 0.6f }, .radius = 20 });
    world.fill_rect(200, 200, 207, 207, id("candle"));
    world.add_light({ .x = 220.5f, .y = 190.5f, .colour = { 1, 1, 1 }, .radius = 20 });
    return world;
}

/// Cells within `radius` of (x, y) whose light differs between the two worlds; with
/// `open_only`, only those of air, as an eye writes the light it sees into a wall's cells
/// (design 0021, D6) and a world without one doesn't.
int differing(const mote::World &a, const mote::World &b, int x, int y, int radius,
              bool open_only = false)
{
    int n = 0;
    for (int cy = y - radius; cy <= y + radius; ++cy) {
        for (int cx = x - radius; cx <= x + radius; ++cx) {
            if ((cx - x) * (cx - x) + (cy - y) * (cy - y) > radius * radius)
                continue;
            if (open_only && a.material_at(cx, cy) != 0)
                continue;
            const mote::Colour p = a.light_at(cx, cy).colour;
            const mote::Colour q = b.light_at(cx, cy).colour;
            n += p.r != q.r || p.g != q.g || p.b != q.b;
        }
    }
    return n;
}

} // namespace

TEST_CASE("the light reaches what the sight can see as if all were lit, and leaves the rest "
          "dark",
          "[light][sight]")
{
    // Design 0063: a viewpoint of 30 cells at (40, 40), against a world whose sight is off.
    mote::World seen = lamps();
    seen.sight().viewpoints.push_back({ .x = 40.5f, .y = 40.5f, .radius = 30 });
    mote::World all = lamps();
    seen.step();
    all.step();
    CHECK(all.light_skipped() == 0);
    CHECK(seen.glowing_cells() == all.glowing_cells());
    // The far crowd's 64 candles and the far light are left out.
    CHECK(seen.light_skipped() == 65);

    // In the area, cell for cell the same; the far crowd and light leave their cells dark.
    CHECK(differing(seen, all, 40, 40, 31) == 0);
    CHECK(lum(all, 210, 204) > 0);
    CHECK(lum(seen, 210, 204) == 0);
    CHECK(lum(all, 220, 190) > 0);
    CHECK(lum(seen, 220, 190) == 0);

    // The area moves to the far crowd: lit again in that tick, and the near one left out.
    seen.sight().viewpoints[0].x = 205.5f;
    seen.sight().viewpoints[0].y = 200.5f;
    seen.step();
    all.step();
    CHECK(differing(seen, all, 205, 200, 31) == 0);
    CHECK(lum(seen, 210, 204) > 0);
    CHECK(lum(seen, 34, 34) == 0);
}

TEST_CASE("the sight's area follows its eye, as far as its range", "[light][sight]")
{
    mote::World seen = lamps();
    mote::World all = lamps();
    for (mote::World *w : { &seen, &all })
        w->fill_rect(0, 250, w->width() - 1, w->height() - 1, id("stone"));
    const mote::BodyId box = seen.spawn_box(40, 244, 4, 4, id("stone"));
    all.spawn_box(40, 244, 4, 4, id("stone"));
    seen.sight().follow = box;
    seen.sight().range = 60;
    for (int i = 0; i < 30; ++i) {
        seen.step();
        all.step();
    }
    // The near crowd, 200 cells up, and the light beside it are out of reach; the far
    // ones too.
    CHECK(seen.light_skipped() == 130);
    CHECK(lum(seen, 34, 34) == 0);
    CHECK(lum(all, 34, 34) > 0);
    // A lamp near the box is lit as if all were.
    seen.fill_rect(60, 240, 61, 241, id("lamp"));
    all.fill_rect(60, 240, 61, 241, id("lamp"));
    seen.step();
    all.step();
    CHECK(seen.light_skipped() == 130);
    CHECK(differing(seen, all, 42, 238, 60, true) == 0);
}

TEST_CASE("a crowd of flickering cells wavers as a whole", "[light]")
{
    // Design 0021, D5: a tile of candles, seen from 6 cells off, over two seconds.
    mote::World world = dark();
    world.fill_rect(64, 64, 71, 71, id("candle"));
    float least = 1e9f;
    float most = 0;
    for (int t = 0; t < 120; ++t) {
        world.step();
        least = std::min(least, lum(world, 77, 67));
        most = std::max(most, lum(world, 77, 67));
    }
    REQUIRE(most > 0);
    CHECK(least < 0.8f * most);
}

TEST_CASE("the eye sees into a wall as far as the light on its face allows", "[light][sight]")
{
    // Design 0021, D6: stone from y 200 down, lit by the ambient light only, and the eye
    // straight above x 42.
    mote::World world = dark();
    world.fill_rect(0, 200, world.width() - 1, world.height() - 1, id("stone"));
    const mote::BodyId box = world.spawn_box(40, 192, 4, 4, id("stone"));
    mote::Sight &sight = world.sight();
    sight.follow = box;
    sight.eye_y = -6;
    world.set_ambient({ 1, 1, 1 });
    world.step();
    // At a light of 1, 0.7 a cell: 1, 0.7 ... 0.168 at 5 deep, 0.118 at 6.
    CHECK(sight.seen(42, 200));
    CHECK(sight.seen(42, 205));
    CHECK_FALSE(sight.seen(42, 206));
    // Seen less well the deeper.
    CHECK(sight.visibility(42, 200) == Approx(1));
    CHECK(sight.visibility(42, 205) < sight.visibility(42, 202));
    CHECK(sight.visibility(42, 205) > 0);
    // Lit as its face is.
    CHECK(lum(world, 42, 203) == Approx(1));
    // A candle's worth: 0.25 on the face, 0.175 and 0.1225 behind it, then too dim.
    world.set_ambient({ 0.25f, 0.25f, 0.25f });
    world.step();
    CHECK(sight.seen(42, 202));
    CHECK_FALSE(sight.seen(42, 203));
    // Faces only.
    sight.wall_clarity = 0;
    world.step();
    CHECK(sight.seen(42, 200));
    CHECK_FALSE(sight.seen(42, 201));
    // Within darkvision, unlit, one deep.
    sight.wall_clarity = 0.7f;
    sight.darkvision = 30;
    world.set_ambient({ 0, 0, 0 });
    world.step();
    CHECK(sight.seen(42, 201));
    CHECK_FALSE(sight.seen(42, 202));
}

TEST_CASE("sight fades over the end of its range, and with too little light", "[light][sight]")
{
    mote::World world = dark();
    const mote::BodyId box = world.spawn_box(40, 100, 4, 4, id("stone"));
    mote::Sight &sight = world.sight();
    sight.follow = box;
    sight.eye_y = 0;
    sight.range = 40;
    world.set_ambient({ 1, 1, 1 });
    world.step();
    const std::optional<mote::BodyState> state = world.body(box);
    REQUIRE(state);
    const int eye = static_cast<int>(std::floor(state->x));
    // Well lit and near: fully seen. Within the range's last 16 cells: less, then not at
    // all past it.
    CHECK(sight.visibility(eye + 10, 102) == Approx(1));
    const float near_end = sight.visibility(eye + 32, 102);
    CHECK(near_end > 0);
    CHECK(near_end < 0.6f);
    CHECK_FALSE(sight.seen(eye + 42, 102));
    // Dim light: seen, barely, at just above the threshold.
    world.set_ambient({ 0.15f, 0.15f, 0.15f });
    world.step();
    CHECK(sight.seen(eye + 10, 102));
    CHECK(sight.visibility(eye + 10, 102) < 0.2f);
}

TEST_CASE("shown takes how well a cell is seen, its haze, and what is out of view on a lit floor",
          "[light][sight]")
{
    mote::World world = dark();
    world.fill_rect(0, 200, world.width() - 1, world.height() - 1, id("stone"));
    world.fill_rect(80, 150, 81, 199, id("stone")); // a wall, to be out of view behind
    const mote::BodyId box = world.spawn_box(40, 192, 4, 4, id("stone"));
    mote::Sight &sight = world.sight();
    sight.follow = box;
    world.set_ambient({ 0.6f, 0.6f, 0.6f });
    world.step();
    std::vector<std::uint32_t> rgba(1);
    std::vector<std::uint16_t> light(4);
    // Air, seen well: its haze (0.08 for a gas by default) in alpha, and alpha 1.
    world.shown(50, 190, 1, 1, rgba, light);
    CHECK(rgba[0] >> 24 == 20);
    CHECK(light[3] == 0x3c00);
    // Stone, seen: no haze.
    world.shown(50, 200, 1, 1, rgba, light);
    CHECK(rgba[0] >> 24 == 0);
    // Behind the wall, out of view: unknown.
    REQUIRE_FALSE(sight.seen(100, 190));
    world.shown(100, 190, 1, 1, rgba, light);
    CHECK(light[3] == 0);
    // Dimmed: drawn as it is now, lit, half known (design 0021, D7).
    sight.outside = mote::Outside::dimmed;
    world.step();
    world.shown(100, 200, 1, 1, rgba, light);
    CHECK(light[3] == 0x3800);
    CHECK((rgba[0] & 0xffffffU) != 0);
    CHECK(light[0] == 0x38cd); // 0.6, the ambient light
}

TEST_CASE("shown gives what a seen cell gives off, and black where the eye doesn't reach",
          "[light][sight][glow]")
{
    // Design 0026, D2.
    mote::World world = dark();
    world.fill_rect(0, 200, world.width() - 1, world.height() - 1, id("stone"));
    world.fill_rect(80, 150, 81, 199, id("stone")); // a wall
    world.fill_rect(40, 199, 41, 199, id("lamp"));
    world.fill_rect(100, 199, 101, 199, id("lamp")); // behind the wall
    world.step();
    std::vector<std::uint32_t> rgba(1);
    std::vector<std::uint16_t> light(4);
    std::vector<std::uint16_t> glow(4);
    // The red half float's bits: 0 for none, more for more.
    const auto glow_red = [&](int x, int y) {
        world.shown(x, y, 1, 1, rgba, light, { }, glow);
        return glow[0];
    };
    // With the sight off, every cell is seen: the lamp glows, air and stone don't.
    CHECK(glow_red(40, 199) == 0x3c00); // 1
    CHECK(glow[3] == 0x3c00);
    CHECK(glow_red(50, 199) == 0);
    CHECK(glow_red(40, 200) == 0);
    // With the eye on the left of the wall, the lamp behind it gives nothing.
    const mote::BodyId box = world.spawn_box(30, 192, 4, 4, id("stone"));
    world.sight().follow = box;
    world.step();
    REQUIRE(world.sight().seen(40, 199));
    REQUIRE_FALSE(world.sight().seen(100, 199));
    CHECK(glow_red(40, 199) == 0x3c00);
    CHECK(glow_red(100, 199) == 0);
    CHECK(glow[3] == 0);
}

TEST_CASE("shown gives a flame by its age, where it is seen, out of view on a lit "
          "floor too, and its cell as air",
          "[light][sight][flame]")
{
    // Design 0027, D1 to D4.
    mote::World world = dark();
    world.fill_rect(0, 200, world.width() - 1, world.height() - 1, id("stone"));
    world.fill_rect(80, 150, 81, 199, id("stone")); // a wall
    world.fill_rect(40, 199, 40, 199, id("torch"));
    world.fill_rect(100, 199, 100, 199, id("torch")); // behind the wall
    std::vector<std::uint32_t> rgba(1);
    std::vector<std::uint16_t> light(4);
    std::vector<std::uint16_t> glow(4);
    std::vector<std::uint16_t> flames(4);
    const auto shown = [&](int x, int y) {
        world.shown(x, y, 1, 1, rgba, light, { }, glow, { }, flames);
    };
    // Young: the first colour, 4, and light by it: twice the mean, so twice its glow.
    world.step();
    shown(40, 199);
    CHECK(from_half(flames[0]) == Approx(3.96).margin(0.01)); // 4, less a tick's age
    CHECK(from_half(flames[3]) == 1);
    CHECK(from_half(glow[0]) == Approx(1.98).margin(0.01));
    const std::uint32_t as_flame = rgba[0];
    shown(50, 199);
    CHECK(as_flame == rgba[0]); // drawn as the air beside it
    CHECK(flames[0] == 0);
    // Half way: 2, and as much light as its glow.
    for (int i = 0; i < 49; ++i)
        world.step();
    shown(40, 199);
    CHECK(from_half(flames[0]) == Approx(2).margin(0.01));
    CHECK(from_half(glow[0]) == Approx(1).margin(0.01));
    // With the eye on the left of the wall, the flame behind it gives nothing.
    const mote::BodyId box = world.spawn_box(30, 192, 4, 4, id("stone"));
    world.sight().follow = box;
    world.step();
    REQUIRE(world.sight().seen(40, 199));
    REQUIRE_FALSE(world.sight().seen(100, 199));
    shown(40, 199);
    CHECK(flames[0] != 0);
    shown(100, 199);
    CHECK(flames[0] == 0);
    CHECK(flames[3] == 0);
    // Out of view on a lit floor, as bright: a flame is a light (design 0020, D7).
    world.sight().outside = mote::Outside::dimmed;
    shown(40, 199);
    const float seen_red = from_half(flames[0]);
    shown(100, 199);
    CHECK(from_half(flames[0]) == Approx(seen_red).margin(0.01));
    CHECK(from_half(flames[3]) == 1);
}

TEST_CASE("lights, the ambient light and the memory are saved with the world", "[light][saved]")
{
    mote::World world = dark();
    world.set_ambient({ 0.1f, 0.2f, 0.3f });
    world.add_light({ .x = 30, .y = 30, .colour = { 1, 0, 0 }, .radius = 12 });
    world.sight().viewpoints.push_back({ .x = 30, .y = 30, .radius = 6 });
    world.step();
    REQUIRE(world.sight().remembered(30, 30));
    const mote::World::Saved saved = world.save();
    mote::World other = dark(2);
    other.load(saved);
    CHECK(other.ambient().b == Approx(0.3f));
    CHECK(other.light_count() == 1);
    CHECK(other.sight().remembered(30, 30));
    other.step();
    CHECK(other.light_at(32, 30).colour.r > 0.5f);
    // A new light's id is not one the saved world used.
    const mote::LightId next = other.add_light({ .x = 1, .y = 1 });
    CHECK(static_cast<std::uint32_t>(next) == 2);
    other.clear();
    CHECK(other.light_count() == 0);
    CHECK(other.sight().remembered_count() == 0);
}
