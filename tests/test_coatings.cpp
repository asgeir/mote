// Coatings (design 0024): a layer on a cell that grows over open faces, reacts, goes with
// its cell and is drawn over its colour.

#include <mote/materials.h>
#include <mote/world.h>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <set>
#include <stdexcept>
#include <vector>

namespace {

const mote::Materials &coated()
{
    static const mote::Materials materials = [] {
        mote::Materials m;
        m.add({ .name = "rock", .colours = { mote::rgb(100, 100, 100) } });
        m.add({ .name = "sand",
                .state = mote::State::powder,
                .density = 1.5f,
                .colours = { mote::rgb(200, 180, 100) } });
        m.add({ .name = "fire",
                .state = mote::State::gas,
                .density = 0.0005f,
                .colours = { mote::rgb(255, 120, 0) },
                .lifetime = 200 });
        // Grows as fast as it can, so a test sees it within a few hundred ticks.
        m.add_coating({ .name = "moss",
                        .colours = { mote::rgb(0, 200, 0) },
                        .grows_on = { "rock" },
                        .growth = 1 });
        m.add_coating({ .name = "lichen",
                        .colours = { mote::rgb(0, 0, 200) },
                        .grows_on = { "rock" },
                        .glow = { 1, 1, 1 } });
        m.add({ .coating = "moss",
                .neighbour = "fire",
                .coating_becomes = "none",
                .probability = 1 });
        return m;
    }();
    return materials;
}

mote::MaterialId id(const char *name)
{
    return coated().id(name);
}

mote::CoatingId coating(const char *name)
{
    return coated().coating(name);
}

int count_coated(const mote::World &world, mote::CoatingId c)
{
    int n = 0;
    for (int y = 0; y < world.height(); ++y) {
        for (int x = 0; x < world.width(); ++x)
            n += world.coating_at(x, y).coating == c ? 1 : 0;
    }
    return n;
}

} // namespace

TEST_CASE("a coating goes with its cell, and goes when its material changes", "[coatings]")
{
    // Design 0024, D2 and D6.
    mote::World world(coated(), 2, 2, 1);
    world.fill_rect(0, 120, 127, 127, id("rock"));

    SECTION("a powder that falls")
    {
        world.fill_rect(40, 10, 49, 19, id("sand"));
        REQUIRE(world.coat_rect(40, 10, 49, 19, coating("moss"), 3) == 0); // doesn't grow on sand
        for (int y = 10; y < 20; ++y) {
            for (int x = 40; x < 50; ++x)
                REQUIRE(world.coat(x, y, coating("lichen"), 3));
        }
        for (int i = 0; i < 200; ++i)
            world.step();
        int on_sand = 0;
        for (int y = 0; y < world.height(); ++y) {
            for (int x = 0; x < world.width(); ++x) {
                const auto c = world.coating_at(x, y);
                if (c.coating == coating("lichen")) {
                    CHECK(world.material_at(x, y) == id("sand"));
                    CHECK(c.amount == 3);
                    ++on_sand;
                }
            }
        }
        CHECK(on_sand == 100);
        CHECK(world.material_at(45, 15) == 0); // it fell
    }
    SECTION("a body that falls")
    {
        std::vector<mote::MaterialId> cells(std::size_t{ 12 } * 6, id("rock"));
        REQUIRE(world.spawn_body(40, 20, 12, 6, cells) != mote::BodyId::none);
        world.step();
        int coats = 0;
        for (int y = 0; y < 60; ++y) {
            for (int x = 0; x < 128; ++x) {
                coats += world.material_at(x, y) == id("rock")
                        && world.coat(x, y, coating("lichen"), 2);
            }
        }
        REQUIRE(coats == 72);
        for (int i = 0; i < 120; ++i)
            world.step();
        CHECK(count_coated(world, coating("lichen")) == 72);
    }
    SECTION("a save and a load")
    {
        world.coat(5, 120, coating("lichen"), 4);
        const mote::World::Saved saved = world.save();
        world.clear();
        CHECK(world.coating_at(5, 120).coating == 0);
        world.load(saved);
        CHECK(world.coating_at(5, 120).coating == coating("lichen"));
        CHECK(world.coating_at(5, 120).amount == 4);
    }
    SECTION("a change of material")
    {
        world.coat(5, 120, coating("lichen"), 4);
        world.fill_rect(5, 120, 5, 120, id("sand"));
        CHECK(world.coating_at(5, 120).coating == 0);
    }
}

TEST_CASE("a coating grows over open faces only, in a sleeping chunk, the same each run",
          "[coatings]")
{
    // Design 0024, D3 and D4.
    const auto grown = [](std::uint64_t seed) {
        mote::World world(coated(), 2, 2, seed);
        world.fill_rect(20, 20, 59, 59, id("rock"));
        world.set_coating_picks(4096);
        for (int i = 0; i < 4; ++i)
            world.step();
        REQUIRE(world.awake_chunks() == 0);
        REQUIRE(world.coat(20, 20, coating("moss"), 1));
        // Coating it by hand wakes it, for its reactions, for the next tick; growth
        // never does.
        std::size_t grew = 0;
        for (int i = 0; i < 2; ++i) {
            world.step();
            grew += world.coatings_grown();
        }
        REQUIRE(world.awake_chunks() == 0);
        for (int i = 0; i < 300; ++i) {
            world.step();
            grew += world.coatings_grown();
            CHECK(world.awake_chunks() == 0);
        }
        CHECK(grew > 0);
        std::vector<int> amounts;
        for (int y = 0; y < world.height(); ++y) {
            for (int x = 0; x < world.width(); ++x)
                amounts.push_back(world.coating_at(x, y).amount);
        }
        // Inside, away from the air, it never grows.
        for (int y = 21; y < 59; ++y) {
            for (int x = 21; x < 59; ++x)
                CHECK(world.coating_at(x, y).coating == 0);
        }
        // Along the faces it does: the whole top, from its corner.
        for (int x = 20; x < 60; ++x)
            CHECK(world.coating_at(x, 20).coating == coating("moss"));
        return amounts;
    };
    CHECK(grown(7) == grown(7));
}

TEST_CASE("a world with no coatings picks nothing", "[coatings]")
{
    mote::Materials plain;
    plain.add({ .name = "rock" });
    mote::World world(plain, 2, 2, 1);
    world.fill_rect(0, 0, 127, 127, plain.id("rock"));
    world.step();
    CHECK(world.coatings_picked() == 0);
}

TEST_CASE("a coating's reactions: moss beside fire burns off", "[coatings]")
{
    // Design 0024, D5.
    mote::World world(coated(), 2, 2, 1);
    world.fill_rect(10, 100, 100, 127, id("rock"));
    world.coat_rect(10, 100, 100, 100, coating("moss"), 7);
    world.coat(60, 101, coating("moss"), 7); // inside: never beside the fire
    world.fill_rect(30, 99, 30, 99, id("fire"));
    world.step();
    CHECK(world.coating_at(30, 100).coating == 0);
    CHECK(world.coating_at(60, 101).coating == coating("moss"));
}

TEST_CASE("two of a coating's reactions with one neighbour each have their own chance",
          "[coatings]")
{
    // A rarer reaction after a likelier one with the same neighbour never fired: they
    // shared one draw (the rough edge of 2026-12-28), as materials' did before design 0037.
    mote::Materials materials;
    materials.add({ .name = "rock", .colours = { mote::rgb(100, 100, 100) } });
    materials.add({ .name = "flame", .state = mote::State::solid });
    materials.add({ .name = "fume", .state = mote::State::solid });
    materials.add_coating(
            { .name = "moss", .colours = { mote::rgb(0, 200, 0) }, .grows_on = { "rock" } });
    materials.add({ .coating = "moss",
                    .neighbour = "air",
                    .neighbour_becomes = "flame",
                    .probability = 0.5f });
    materials.add({ .coating = "moss",
                    .neighbour = "air",
                    .neighbour_becomes = "fume",
                    .probability = 0.1f });
    mote::World world(materials, 1, 1, 1);
    for (int y = 1; y < 64; y += 4) {
        world.fill_rect(0, y, 63, y, materials.id("rock"));
        CHECK(world.coat_rect(0, y, 63, y, materials.coating("moss"), 7) == 64);
    }
    world.step();
    const std::size_t flames = world.count(materials.id("flame"));
    const std::size_t fumes = world.count(materials.id("fume"));
    INFO(flames << " flames, " << fumes << " fumes");
    // 1024 coated cells, each with air above and below: about 75% light one neighbour as
    // flame, and about 7% one as fume.
    CHECK(flames > 600);
    CHECK(fumes > 30);
    CHECK(fumes < 120);
}

TEST_CASE("a coating is drawn patchy by its amount, in its colours or its cell's", "[coatings]")
{
    // Design 0024, D7.
    mote::World world(coated(), 2, 2, 1);
    world.fill_rect(0, 0, 127, 127, id("rock"));
    std::vector<std::uint32_t> rgba(std::size_t{ 128 } * 128);
    const auto mossy = [&](int amount) {
        world.coat_rect(0, 0, 127, 127, coating("moss"), amount);
        world.colour(rgba);
        int n = 0;
        const std::set<std::uint32_t> seen(rgba.begin(), rgba.end());
        CHECK(seen.size() <= 2);
        for (const std::uint32_t c : rgba)
            n += c == mote::rgb(0, 200, 0) ? 1 : 0;
        return static_cast<double>(n) / static_cast<double>(rgba.size());
    };
    const double thin = mossy(1);
    const double half = mossy(4);
    CHECK(thin > 0.1);
    CHECK(thin < 0.2);
    CHECK(half > 0.5);
    CHECK(half < 0.65);
    CHECK(mossy(7) == 1.0);
}

TEST_CASE("a glowing coating lights round its cell", "[coatings]")
{
    // Design 0024, D7.
    mote::World world(coated(), 2, 2, 1);
    world.set_ambient({ 0, 0, 0 });
    world.fill_rect(0, 64, 127, 127, id("rock"));
    world.step();
    CHECK(world.light_at(64, 60).colour.r == 0);
    world.coat(64, 64, coating("lichen"), 7);
    world.step();
    CHECK(world.light_at(64, 60).colour.r > 0);
}

TEST_CASE("coatings are checked when added and placed", "[coatings]")
{
    mote::Materials m;
    CHECK_THROWS_AS(m.add_coating({ .name = "none" }), std::invalid_argument);
    CHECK_THROWS_AS(m.add_coating({ .name = "a", .most = 0 }), std::invalid_argument);
    CHECK_THROWS_AS(m.add_coating({ .name = "a", .most = 8 }), std::invalid_argument);
    CHECK_THROWS_AS(m.add_coating({ .name = "a", .growth = 2 }), std::invalid_argument);
    CHECK_THROWS_AS(m.add_coating({ .name = "a", .colours = { } }), std::invalid_argument);
    for (const char *name : { "a", "b", "c", "d", "e", "f", "g" })
        m.add_coating({ .name = name });
    CHECK_THROWS_AS(m.add_coating({ .name = "a" }), std::invalid_argument);
    CHECK_THROWS_AS(m.add_coating({ .name = "h" }), std::length_error);
    CHECK(m.coating("g") == 7);
    CHECK_THROWS_AS(m.coating("h"), std::out_of_range);

    mote::World world(coated(), 2, 2, 1);
    world.fill_rect(0, 0, 3, 3, id("rock"));
    CHECK_THROWS_AS(world.coat(0, 0, 0, 1), std::out_of_range);
    CHECK_THROWS_AS(world.coat(0, 0, 3, 1), std::out_of_range);
    CHECK_FALSE(world.coat(-1, 0, coating("moss"), 1));
    CHECK_FALSE(world.coat(10, 10, coating("moss"), 1)); // air
    CHECK(world.coat(0, 0, coating("moss"), 99));
    CHECK(world.coating_at(0, 0).amount == 7);
    CHECK(world.coat(0, 0, coating("moss"), 0));
    CHECK(world.coating_at(0, 0).coating == 0);
}
