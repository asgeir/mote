// How a material's surface is drawn (design 0023): patterns anchored to the world, rims
// along exposed faces, and relief that shades the light.

#include <mote/materials.h>
#include <mote/world.h>

#include <catch2/benchmark/catch_benchmark.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdint>
#include <map>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

const mote::Materials &surfaces()
{
    static const mote::Materials materials = [] {
        mote::Materials m;
        // A pattern of four colours, with no rim or relief.
        m.add({ .name = "tiles",
                .colours = { mote::rgb(10, 0, 0), mote::rgb(20, 0, 0), mote::rgb(30, 0, 0),
                             mote::rgb(40, 0, 0) },
                .pattern = { "0123", "3210" } });
        // Lit twice as bright along its top, one cell deep.
        m.add({ .name = "rimmed",
                .colours = { mote::rgb(50, 50, 50) },
                .rim = { .top = { .tint = { 2, 2, 2 }, .depth = 1 } } });
        // A ramp across x, in threes: heights 0, 0.5 and 1.
        m.add({ .name = "ramp",
                .colours = { mote::rgb(90, 90, 90), mote::rgb(100, 100, 100),
                             mote::rgb(110, 110, 110) },
                .pattern = { "012" },
                .heights = { 0, 0.5f, 1 },
                .relief = 1 });
        m.add({ .name = "flat", .colours = { mote::rgb(100, 100, 100) } });
        return m;
    }();
    return materials;
}

mote::MaterialId id(const char *name)
{
    return surfaces().id(name);
}

std::vector<std::uint32_t> colours(const mote::World &world)
{
    std::vector<std::uint32_t> rgba(static_cast<std::size_t>(world.width() * world.height()));
    world.colour(rgba);
    return rgba;
}

std::uint32_t at(const mote::World &world, const std::vector<std::uint32_t> &rgba, int x, int y)
{
    return rgba[static_cast<std::size_t>(y * world.width() + x)];
}

/// The relief's shading over the whole world, a byte a cell, 128 for none.
std::vector<std::uint8_t> relief(const mote::World &world)
{
    const auto n = static_cast<std::size_t>(world.width() * world.height());
    std::vector<std::uint32_t> rgba(n);
    std::vector<std::uint16_t> light(4 * n);
    std::vector<std::uint8_t> shade(n);
    world.shown(0, 0, world.width(), world.height(), rgba, light, shade);
    return shade;
}

int shade_at(const mote::World &world, const std::vector<std::uint8_t> &shade, int x, int y)
{
    return shade[static_cast<std::size_t>(y * world.width() + x)];
}

} // namespace

TEST_CASE("a pattern is anchored to the world where its cells are made", "[surface]")
{
    // Design 0023, D2.
    mote::World world(surfaces(), 2, 2, 1);
    world.fill_rect(3, 5, 20, 12, id("tiles"));
    world.fill_rect(70, 90, 90, 100, id("tiles"));
    const auto rgba = colours(world);
    const auto &palette = surfaces()[id("tiles")].colours;
    const auto expected = [&](int x, int y) {
        const std::string &row = surfaces()[id("tiles")].pattern[static_cast<std::size_t>(y % 2)];
        return palette[static_cast<std::size_t>(row[static_cast<std::size_t>(x % 4)] - '0')];
    };
    for (const auto &[x, y] :
         { std::pair{ 3, 5 }, { 4, 5 }, { 10, 6 }, { 20, 12 }, { 70, 90 }, { 83, 97 } }) {
        INFO("cell " << x << ", " << y);
        CHECK(at(world, rgba, x, y) == expected(x, y));
    }
    CHECK_THROWS_AS(mote::Materials().add({ .name = "bad", .pattern = { "01" } }),
                    std::invalid_argument); // one colour only
    CHECK_THROWS_AS(
            mote::Materials().add({ .name = "bad", .colours = { 1, 2 }, .pattern = { "01", "0" } }),
            std::invalid_argument);
    CHECK_THROWS_AS(mote::Materials().add({ .name = "bad", .relief = 2 }), std::invalid_argument);
    CHECK_THROWS_AS(mote::Materials().add({ .name = "bad", .bevel = 5 }), std::invalid_argument);
}

TEST_CASE("a body keeps its pattern's colours as it falls", "[surface]")
{
    // Design 0023, D2: a body's cells keep their variants.
    mote::World world(surfaces(), 2, 2, 1);
    world.fill_rect(0, 120, 127, 127, id("flat"));
    std::vector<mote::MaterialId> cells(std::size_t{ 12 } * 6, id("tiles"));
    REQUIRE(world.spawn_body(40, 20, 12, 6, cells) != mote::BodyId::none);
    const auto count = [&] {
        std::map<std::uint32_t, int> n;
        const auto rgba = colours(world);
        for (int y = 0; y < world.height(); ++y) {
            for (int x = 0; x < world.width(); ++x) {
                if (world.material_at(x, y) == id("tiles"))
                    ++n[at(world, rgba, x, y)];
            }
        }
        return n;
    };
    const auto before = count();
    for (int i = 0; i < 120; ++i)
        world.step();
    CHECK(count() == before);
}

TEST_CASE("an exposed face has its rim, and a face dug into a wall gets one", "[surface]")
{
    // Design 0023, D3.
    mote::World world(surfaces(), 2, 2, 1);
    world.fill_rect(10, 10, 30, 30, id("rimmed"));
    auto rgba = colours(world);
    CHECK(at(world, rgba, 20, 10) == mote::rgb(100, 100, 100)); // the top: twice as bright
    CHECK(at(world, rgba, 20, 11) == mote::rgb(50, 50, 50));
    CHECK(at(world, rgba, 10, 20) == mote::rgb(50, 50, 50)); // a side: no rim
    world.carve_circle(20, 20, 0);
    rgba = colours(world);
    CHECK(at(world, rgba, 20, 21) == mote::rgb(100, 100, 100));
    // Its rectangle's colours as the whole world's.
    std::vector<std::uint32_t> part(std::size_t{ 5 } * 5);
    world.colour(18, 19, 5, 5, part);
    CHECK(part[2 * 5 + 2] == mote::rgb(100, 100, 100));
}

TEST_CASE("relief shades the light by where it comes from, and from in front without", "[surface]")
{
    // Design 0023, D4 and D5.
    mote::World world(surfaces(), 2, 2, 1);
    world.fill_rect(40, 40, 70, 70, id("ramp"));
    world.fill_rect(10, 40, 20, 50, id("flat"));
    world.step();
    auto shade = relief(world);
    // Under the ambient light, from in front: a flat cell as before, a slope darker.
    CHECK(shade_at(world, shade, 15, 45) == 128);
    // 50 % 3 == 2, between heights 0.5 and 0: a gentle slope; 52 % 3 == 1, between 0 and
    // 1: a steep one, darker still.
    CHECK(shade_at(world, shade, 50, 50) < 128);
    CHECK(shade_at(world, shade, 52, 50) < shade_at(world, shade, 50, 50));
    // Lit from the left, the wall's left face, which slopes to the left, is brighter.
    world.set_ambient({ 0, 0, 0 });
    world.add_light({ .x = 30.5f, .y = 55.5f, .colour = { 1, 1, 1 }, .radius = 20 });
    world.step();
    shade = relief(world);
    CHECK(shade_at(world, shade, 40, 55) > 128); // 40 % 3 == 1: sloping to the left
    // Nothing shaded where nothing has relief.
    CHECK(shade_at(world, shade, 15, 45) == 128);
}

TEST_CASE("Benchmark: World::shown of 640x384 cells of walls, with and without relief",
          "[.][benchmark]")
{
    // Design 0023's cost: rims, heights and shading for each cell drawn.
    static const mote::Materials materials = [] {
        mote::Materials m = mote::standard_materials();
        m.add({ .name = "brick",
                .colours = { mote::rgb(62, 58, 56), mote::rgb(112, 82, 70), mote::rgb(100, 74, 64),
                             mote::rgb(122, 90, 76) },
                .pattern = { "1111111033333330", "1131111033333330", "0000000000000000",
                             "2220111111102222", "2220111111102222", "0000000000000000" },
                .heights = { 0.15f, 1, 1, 0.95f },
                .relief = 0.6f,
                .bevel = 1,
                .rim = { .top = { .tint = { 1.12f, 1.1f, 1.08f }, .depth = 1 },
                         .bottom = { .tint = { 0.75f, 0.75f, 0.78f }, .depth = 1 } } });
        m.add({ .name = "plain", .colours = { mote::rgb(100, 74, 64) } });
        return m;
    }();
    for (const char *wall : { "brick", "plain" }) {
        mote::World world(materials, 10, 6, 1);
        // Rooms of 24 × 16 in walls, as a floor's are.
        world.fill_rect(0, 0, 639, 383, materials.id(wall));
        for (int y = 8; y < 376; y += 24) {
            for (int x = 8; x < 632; x += 32)
                world.fill_rect(x, y, x + 23, y + 15, 0);
        }
        world.step();
        const std::size_t n = std::size_t{ 640 } * 384;
        std::vector<std::uint32_t> rgba(n);
        std::vector<std::uint16_t> light(4 * n);
        std::vector<std::uint8_t> shade(n);
        BENCHMARK(std::string("World::shown, ") + wall)
        {
            world.shown(0, 0, 640, 384, rgba, light, shade);
            return rgba[0];
        };
    }
}
