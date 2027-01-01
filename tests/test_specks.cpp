// Visual particles and the wind (design 0025): specks only looked at, that touch the
// grid, are emitted by materials in view and from calls, move in the wind, and are shown
// by the sight.

#include <mote/materials.h>
#include <mote/world.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {

const mote::Materials &specked()
{
    static const mote::Materials materials = [] {
        mote::Materials m;
        m.add({ .name = "rock", .colours = { mote::rgb(100, 100, 100) } });
        m.add({ .name = "water",
                .state = mote::State::liquid,
                .colours = { mote::rgb(0, 0, 200) },
                .spread = 3 });
        m.add({ .name = "mist",
                .state = mote::State::gas,
                .density = 0.0005f,
                .colours = { mote::rgb(200, 200, 200) } });
        // Emits a speck that stays where it is made, from where it faces the open.
        m.add({ .name = "coal",
                .colours = { mote::rgb(40, 40, 40) },
                .emits = mote::Emits{ .particle = "still", .chance = 1 } });
        m.add({ .name = "hot", .colours = { mote::rgb(200, 0, 0) }, .heat = 1 });
        // A gas that rises a row every tick and emits a speck where it is.
        m.add({ .name = "flare",
                .state = mote::State::gas,
                .density = 0.0005f,
                .colours = { mote::rgb(250, 120, 20) },
                .rise = 1,
                .drift = 0,
                .emits = mote::Emits{ .particle = "still", .chance = 1 } });
        // None of them move in the wind, so a test sees only what it is about.
        m.add_particle({ .name = "falls",
                         .life = 1000,
                         .gravity = 1,
                         .wind = 0,
                         .touch = mote::Touch::vanish });
        m.add_particle({ .name = "stops",
                         .life = 1000,
                         .gravity = 1,
                         .wind = 0,
                         .touch = mote::Touch::stop });
        m.add_particle({ .name = "bouncy",
                         .life = 1000,
                         .gravity = 1,
                         .drag = 0,
                         .wind = 0,
                         .touch = mote::Touch::bounce,
                         .bounce = 1,
                         .friction = 0 });
        m.add_particle({ .name = "still",
                         .colours = { mote::rgb(10, 20, 30) },
                         .life = 1000,
                         .drag = 0,
                         .wind = 0 });
        m.add_particle({ .name = "spark",
                         .colours = { mote::rgb(255, 200, 100) },
                         .life = 1000,
                         .drag = 0,
                         .wind = 0,
                         .glow = { 2, 1, 0.5f } });
        m.add_particle({ .name = "leaf", .life = 1000, .drag = 0, .wind = 1 });
        return m;
    }();
    return materials;
}

mote::MaterialId id(const char *name)
{
    return specked().id(name);
}

mote::ParticleId particle(const char *name)
{
    return specked().particle(name);
}

} // namespace

TEST_CASE("a speck falls through air and gases, and vanishes at a solid or a liquid", "[specks]")
{
    mote::World world(specked(), 2, 2, 1);
    world.fill_rect(10, 100, 30, 110, id("rock"));
    world.fill_rect(10, 60, 30, 70, id("mist"));
    REQUIRE(world.emit(12.5f, 20.5f, particle("falls"), 1) == 1);
    float last = 0;
    int ticks = 0;
    while (world.speck_count() == 1 && ticks < 600) {
        last = world.specks()[0].y;
        world.step();
        ++ticks;
    }
    CHECK(world.speck_count() == 0);
    CHECK(last > 90); // it fell past the mist, to the rock
    CHECK(last < 100);
    // Into a pool.
    world.fill_rect(40, 100, 60, 110, id("water"));
    world.emit(50.5f, 90.5f, particle("falls"), 1);
    for (int i = 0; i < 120 && world.speck_count() > 0; ++i)
        world.step();
    CHECK(world.speck_count() == 0);
}

TEST_CASE("a speck stops or bounces at a cell, as its kind says", "[specks]")
{
    mote::World world(specked(), 2, 2, 1);
    world.fill_rect(0, 100, 127, 110, id("rock"));
    world.emit(20.5f, 80.5f, particle("stops"), 1);
    world.emit(60.5f, 80.5f, particle("bouncy"), 1);
    float highest_after_bounce = 200;
    bool bounced = false;
    for (int i = 0; i < 240; ++i) {
        world.step();
        for (const mote::World::SpeckAt &s : world.specks()) {
            if (s.particle == particle("bouncy")) {
                bounced = bounced || s.vy < 0;
                if (bounced)
                    highest_after_bounce = std::min(highest_after_bounce, s.y);
            }
        }
    }
    const auto specks = world.specks();
    REQUIRE(specks.size() == 2);
    for (const mote::World::SpeckAt &s : specks) {
        if (s.particle == particle("stops")) {
            CHECK(std::floor(s.y) == 99); // lies on the rock
            CHECK(s.vx == 0);
            CHECK(s.vy == 0);
        }
    }
    CHECK(bounced);
    CHECK(highest_after_bounce < 90); // a bounce of 1 goes back up most of the way
}

TEST_CASE("the same seed, view and calls make the same specks", "[specks]")
{
    const auto run = [] {
        mote::World world(specked(), 2, 2, 7);
        world.fill_rect(0, 100, 127, 110, id("coal"));
        world.set_view(0, 60, 128, 68);
        world.emit_circle(64, 40, 6, particle("bouncy"), 0.5f, { .vy = -20, .spread = 10 });
        for (int i = 0; i < 90; ++i)
            world.step();
        return world.specks();
    };
    const auto a = run();
    const auto b = run();
    REQUIRE(a.size() == b.size());
    REQUIRE(!a.empty());
    for (std::size_t i = 0; i < a.size(); ++i) {
        CHECK(a[i].x == b[i].x);
        CHECK(a[i].y == b[i].y);
        CHECK(a[i].colour == b[i].colour);
        CHECK(a[i].life == b[i].life);
    }
}

TEST_CASE("at the cap, a new speck replaces the oldest, and is counted", "[specks]")
{
    mote::World world(specked(), 1, 1, 1);
    world.set_speck_cap(3);
    world.emit(10.5f, 10.5f, particle("still"), 2);
    world.emit(20.5f, 10.5f, particle("still"), 3);
    CHECK(world.speck_count() == 3);
    CHECK(world.specks_emitted() == 5);
    CHECK(world.specks_dropped() == 2);
    for (const mote::World::SpeckAt &s : world.specks())
        CHECK(s.x == 20.5f); // the first two went
    world.set_speck_cap(0);
    CHECK(world.speck_count() == 0);
    CHECK(world.emit(1, 1, particle("still"), 1) == 1);
    CHECK(world.speck_count() == 0);
}

TEST_CASE("a material emits only in the view, where it faces the open, while it sleeps", "[specks]")
{
    mote::World world(specked(), 2, 2, 3);
    world.fill_rect(0, 64, 127, 127, id("coal"));
    world.set_view(0, 40, 64, 40); // the coal's top face from x 0 to 63
    for (int i = 0; i < 5; ++i)
        world.step();
    CHECK(world.awake_chunks() == 0);
    for (int i = 0; i < 200; ++i)
        world.step();
    const auto specks = world.specks();
    REQUIRE(!specks.empty());
    for (const mote::World::SpeckAt &s : specks) {
        CHECK(s.x < 64);
        CHECK(std::floor(s.y) == 64); // the face, not inside
        CHECK(s.colour == mote::rgb(10, 20, 30));
    }
    // No view set is the whole world.
    mote::World whole(specked(), 2, 2, 3);
    whole.fill_rect(0, 64, 127, 127, id("coal"));
    for (int i = 0; i < 200; ++i)
        whole.step();
    CHECK(std::ranges::any_of(whole.specks(), [](const auto &s) { return s.x >= 64; }));
    // Picks of 0: nothing.
    mote::World none(specked(), 2, 2, 3);
    none.fill_rect(0, 64, 127, 127, id("coal"));
    none.set_emit_picks(0);
    for (int i = 0; i < 50; ++i)
        none.step();
    CHECK(none.speck_count() == 0);
    CHECK_THROWS_AS(none.set_emit_picks(-1), std::out_of_range);
}

TEST_CASE("the wind is still in walls, rises over heat, and is the breeze in the open", "[specks]")
{
    mote::World world(specked(), 4, 4, 5);
    world.fill_rect(100, 100, 115, 115, id("rock"));
    world.fill_rect(40, 200, 55, 215, id("hot"));
    world.set_view(0, 0, 256, 256);
    for (int i = 0; i < 120; ++i)
        world.step();
    const auto [rx, ry] = world.wind_at(108, 108);
    CHECK(rx == 0);
    CHECK(ry == 0);
    const auto [hx, hy] = world.wind_at(48, 197); // the square above the heat
    CHECK(hy < -2); // in the open, it neither rises nor falls (below)
    const auto [ox, oy] = world.wind_at(200, 40); // far from both
    CHECK(std::abs(ox) <= 2.0f);
    CHECK(std::abs(oy) < 0.5f);
    (void)hx;
    // A gust moves a leaf that rides the wind.
    world.emit(200.5f, 40.5f, particle("leaf"), 1);
    world.push_wind(200, 40, 20, 25, 0);
    for (int i = 0; i < 10; ++i)
        world.step();
    REQUIRE(world.speck_count() == 1);
    CHECK(world.specks()[0].x > 201);
}

TEST_CASE("a wall cleared away, or loaded away, no longer stills the wind", "[specks]")
{
    // The cleared chunks sleep, so nothing else would read their squares again.
    mote::World world(specked(), 4, 4, 5);
    const mote::World::Saved open = world.save();
    world.fill_rect(100, 100, 115, 115, id("rock"));
    world.set_view(0, 0, 256, 256);
    for (int i = 0; i < 120; ++i)
        world.step();
    REQUIRE(world.wind_at(108, 108) == std::pair(0.0f, 0.0f));
    const mote::World::Saved walled = world.save();
    world.clear();
    for (int i = 0; i < 120; ++i)
        world.step();
    CHECK(world.wind_at(108, 108) != std::pair(0.0f, 0.0f));

    world.load(walled);
    for (int i = 0; i < 120; ++i)
        world.step();
    REQUIRE(world.wind_at(108, 108) == std::pair(0.0f, 0.0f));
    world.load(open);
    for (int i = 0; i < 120; ++i)
        world.step();
    CHECK(world.wind_at(108, 108) != std::pair(0.0f, 0.0f));
}

TEST_CASE("the air over heat shimmers by whole cells, and nowhere else", "[specks][shimmer]")
{
    // Design 0026, D8: offsets are (dx + 1) + 3 × (dy + 1), 4 for none.
    mote::World world(specked(), 4, 4, 5);
    world.fill_rect(100, 100, 115, 115, id("rock"));
    world.fill_rect(20, 200, 75, 215, id("hot"));
    world.set_view(0, 0, 256, 256);
    for (int i = 0; i < 120; ++i)
        world.step();
    REQUIRE(world.wind_at(48, 197).second < -3); // just over the heat
    constexpr int w = 256;
    constexpr int h = 256;
    constexpr std::size_t n = std::size_t{ w } * h;
    std::vector<std::uint32_t> rgba(n);
    std::vector<std::uint16_t> light(4 * n);
    std::vector<std::uint8_t> offsets(n);
    int wavered = 0;
    for (int i = 0; i < 30; ++i) {
        world.step();
        world.shown(0, 0, w, h, rgba, light, { }, { }, offsets);
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                const std::uint8_t o = offsets[static_cast<std::size_t>(y * w + x)];
                if (o == 4)
                    continue;
                INFO("cell " << x << ", " << y << ": " << int{ o });
                // Sideways only, by a cell, and only where the wind rises faster than 1.5
                // cells a second.
                REQUIRE((o == 3 || o == 5));
                REQUIRE(world.wind_at(static_cast<float>(x), static_cast<float>(y)).second < -1.5f);
                ++wavered;
            }
        }
    }
    CHECK(wavered > 0);
}

TEST_CASE("a speck shows where its cell is seen, and a glowing one where the eye's view "
          "reaches; its glow lights the look and not the world",
          "[specks]")
{
    mote::World world(specked(), 4, 4, 1);
    world.set_ambient({ 0, 0, 0 });
    const int floor = world.height() - 4;
    world.fill_rect(0, floor, world.width() - 1, world.height() - 1, id("rock"));
    const mote::BodyId box = world.spawn_box(40, floor - 4, 4, 4, id("rock"));
    world.sight().follow = box;
    world.sight().darkvision = 6;
    world.emit(43.5f, static_cast<float>(floor) - 6.5f, particle("still"), 1); // near: seen
    world.emit(80.5f, static_cast<float>(floor) - 6.5f, particle("still"), 1); // dark
    world.emit(90.5f, static_cast<float>(floor) - 6.5f, particle("spark"), 1); // dark, glows
    world.step();
    const mote::LightAt before = world.light_at(90, floor - 7);
    std::vector<std::uint32_t> rgba(1);
    std::vector<std::uint16_t> light(4);
    const auto shown = [&](int x, int y) {
        world.shown(x, y, 1, 1, rgba, light);
        return rgba[0] & 0x00ffffffU;
    };
    CHECK(world.sight().reached(80, floor - 7));
    CHECK(!world.sight().seen(80, floor - 7));
    CHECK(shown(43, floor - 7) == (mote::rgb(10, 20, 30) & 0x00ffffffU));
    CHECK(shown(80, floor - 7) == 0); // in the dark: unknown, speck or not
    CHECK(shown(90, floor - 7) == (mote::rgb(255, 200, 100) & 0x00ffffffU));
    CHECK(light[0] != 0); // by its own light
    CHECK(light[3] == 0x3c00);
    // Round it, its glow is in the look only.
    CHECK(mote::luminance(world.light_at(90, floor - 7).colour) == mote::luminance(before.colour));
    CHECK(mote::luminance(world.light_at(90, floor - 7).colour) < 0.01f);
    // Behind a wall, nothing shows, glowing or not.
    world.fill_rect(100, 0, 104, floor - 1, id("rock"));
    world.emit(110.5f, static_cast<float>(floor) - 6.5f, particle("spark"), 1);
    world.step();
    CHECK(!world.sight().reached(110, floor - 7));
    CHECK(shown(110, floor - 7) == 0);
}

TEST_CASE("a speck a material emits starts with the rise of the gas round it", "[specks]")
{
    // Design 0027's implementation notes: a spark rises with the flame it leaves.
    mote::World world(specked(), 2, 2, 3);
    world.fill_rect(20, 40, 40, 60, id("flare")); // rises a row a tick: 60 cells a second
    world.fill_rect(0, 100, 127, 127, id("coal")); // in still air
    world.step();
    const auto specks = world.specks();
    REQUIRE(!specks.empty());
    bool in_flare = false;
    bool in_air = false;
    for (const mote::World::SpeckAt &s : specks) {
        if (s.y < 80) { // from the gas
            CHECK(s.vy < -15); // at least a quarter round it rose
            CHECK(s.vy >= -60.01f);
            in_flare = in_flare || s.vy < -59.99f; // all round it rose
        } else { // from the coal, into air
            CHECK(s.vy == 0);
            in_air = true;
        }
    }
    CHECK(in_flare);
    CHECK(in_air);
}

TEST_CASE("a glowing speck is drawn as its own colour, whatever the light where it is", "[specks]")
{
    // Design 0027's implementation notes: a spark is a light, not a lit surface.
    mote::World world(specked(), 2, 2, 1);
    world.set_ambient({ 5, 5, 5 });
    world.emit(20.5f, 20.5f, particle("spark"), 1);
    world.emit(30.5f, 20.5f, particle("still"), 1);
    world.step();
    std::vector<std::uint32_t> rgba(1);
    std::vector<std::uint16_t> light(4);
    world.shown(20, 20, 1, 1, rgba, light);
    CHECK(rgba[0] == (mote::rgb(255, 200, 100) & 0x00ffffffU)); // its colour, and no haze
    CHECK(light[0] == 0x3c00); // at a light of 1
    CHECK(light[1] == 0x3c00);
    CHECK(light[2] == 0x3c00);
    world.shown(30, 20, 1, 1, rgba, light);
    CHECK((rgba[0] & 0x00ffffffU) == (mote::rgb(10, 20, 30) & 0x00ffffffU));
    CHECK(light[0] == 0x4500); // lit, at 5, as any cell
}

TEST_CASE("specks change nothing in the simulation, and aren't saved", "[specks]")
{
    const auto run = [](bool specks) {
        mote::World world(specked(), 2, 2, 9);
        world.fill_rect(0, 120, 127, 127, id("rock"));
        world.fill_rect(30, 20, 60, 40, id("water"));
        world.set_view(0, 0, 128, 128);
        if (specks)
            world.emit_rect(0, 0, 127, 60, particle("bouncy"), 0.5f, { .spread = 30 });
        for (int i = 0; i < 120; ++i)
            world.step();
        std::vector<mote::MaterialId> cells;
        for (int y = 0; y < world.height(); ++y) {
            for (int x = 0; x < world.width(); ++x)
                cells.push_back(world.material_at(x, y));
        }
        return cells;
    };
    CHECK(run(true) == run(false));
    mote::World world(specked(), 1, 1, 1);
    world.emit(10, 10, particle("still"), 4);
    const mote::World::Saved saved = world.save();
    world.load(saved);
    CHECK(world.speck_count() == 0);
}

TEST_CASE("emitting from a stencil, a shape or a material's cells", "[specks]")
{
    mote::World world(specked(), 1, 1, 1);
    const std::vector<std::string_view> rows = { "x.x", " x ", "..." };
    CHECK(world.emit_stencil(10, 10, rows, particle("still")) == 3);
    world.fill_rect(30, 30, 32, 31, id("rock"));
    CHECK(world.emit_from(0, 0, 63, 63, id("rock"), particle("still"), 1) == 6);
    CHECK(world.emit_rect(40, 40, 42, 41, particle("still"), 1) == 6);
    CHECK(world.emit_circle(50, 50, 0, particle("still"), 1) == 1);
    CHECK(world.emit_rect(40, 40, 42, 41, particle("still"), 0) == 0);
    for (const mote::World::SpeckAt &s : world.specks()) {
        if (s.x >= 30 && s.x < 33 && s.y >= 30 && s.y < 32)
            CHECK(s.colour == mote::rgb(100, 100, 100)); // the rock's own
    }
    CHECK_THROWS_AS(world.emit(1, 1, 99, 1), std::out_of_range);
}

TEST_CASE("particles and emission are checked when added", "[specks]")
{
    mote::Materials m;
    m.add_particle({ .name = "dust" });
    CHECK_THROWS_AS(m.add_particle({ .name = "dust" }), std::invalid_argument);
    CHECK_THROWS_AS(m.add_particle({ .name = "" }), std::invalid_argument);
    CHECK_THROWS_AS(m.add_particle({ .name = "x", .colours = { } }), std::invalid_argument);
    CHECK_THROWS_AS(m.add_particle({ .name = "y", .drag = 2 }), std::invalid_argument);
    CHECK_THROWS_AS(m.add_particle({ .name = "z", .gravity = NAN }), std::invalid_argument);
    CHECK_THROWS_AS(m.add({ .name = "a",
                            .colours = { 0 },
                            .emits = mote::Emits{ .particle = "dust", .chance = 2 } }),
                    std::invalid_argument);
    CHECK(m.particle("dust") == 0);
    CHECK_THROWS_AS(m.particle("nothing"), std::out_of_range);
    // A material that emits a particle that isn't there fails when the world is made.
    m.add({ .name = "b", .colours = { 0 }, .emits = mote::Emits{ .particle = "nothing" } });
    CHECK_THROWS(mote::World(m, 1, 1, 1));
}
