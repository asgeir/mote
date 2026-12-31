// The back layer and the backdrops (design 0042), through the public API: painted behind
// the grid, drawn darker where the front is air, kept by a save and emptied by clear(),
// and grown over by coatings.

#include <mote/materials.h>
#include <mote/world.h>

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace {

const mote::Materials &materials()
{
    static const mote::Materials m = [] {
        mote::Materials out;
        out.add({ .name = "rock", .colours = { mote::rgb(100, 100, 100) } });
        out.add({ .name = "brick", .colours = { mote::rgb(200, 80, 40) } });
        out.add({ .name = "fire",
                  .state = mote::State::gas,
                  .density = 0.0005f,
                  .colours = { mote::rgb(255, 120, 0) },
                  .lifetime = 200 });
        // Grows as fast as it can, so a test sees it within a few hundred ticks.
        out.add_coating({ .name = "moss",
                          .colours = { mote::rgb(0, 200, 0) },
                          .grows_on = { "rock", "brick" },
                          .growth = 1 });
        out.add({ .coating = "moss",
                  .neighbour = "fire",
                  .coating_becomes = "none",
                  .probability = 1 });
        return out;
    }();
    return m;
}

mote::MaterialId id(const char *name)
{
    return materials().id(name);
}

mote::CoatingId moss()
{
    return materials().coating("moss");
}

std::vector<std::uint32_t> colours(const mote::World &world)
{
    std::vector<std::uint32_t> rgba(static_cast<std::size_t>(world.width() * world.height()));
    world.colour(rgba);
    return rgba;
}

std::uint32_t at(const std::vector<std::uint32_t> &rgba, const mote::World &world, int x, int y)
{
    return rgba[static_cast<std::size_t>(y * world.width() + x)] & 0xffffffU;
}

int back_mossed(const mote::World &world)
{
    int n = 0;
    for (int y = 0; y < world.height(); ++y) {
        for (int x = 0; x < world.width(); ++x)
            n += world.back_coating_at(x, y).coating == moss() ? 1 : 0;
    }
    return n;
}

} // namespace

TEST_CASE("the back is drawn darker where the front is air, and not where it isn't", "[back]")
{
    // Design 0042, D3.
    mote::World world(materials(), 1, 1, 1);
    const std::uint32_t air = at(colours(world), world, 5, 5);
    CHECK_FALSE(world.has_back());
    world.paint_back(0, 0, 63, 63, id("brick"));
    world.fill_rect(0, 40, 63, 63, id("rock"));
    CHECK(world.has_back());
    CHECK(world.back_at(5, 5) == id("brick"));
    CHECK(world.back_at(-1, 5) == 0);
    const auto rgba = colours(world);
    // 200, 80, 40 times 0.55.
    CHECK(at(rgba, world, 5, 5) == (mote::rgb(110, 44, 22) & 0xffffffU));
    CHECK(at(rgba, world, 5, 50) == (mote::rgb(100, 100, 100) & 0xffffffU));

    world.set_back_shade(1);
    CHECK(at(colours(world), world, 5, 5) == (mote::rgb(200, 80, 40) & 0xffffffU));
    CHECK_THROWS_AS(world.set_back_shade(1.5f), std::out_of_range);
    CHECK_THROWS_AS(world.set_back_shade(-0.1f), std::out_of_range);
    CHECK_THROWS_AS(world.set_back_shade(std::nanf("")), std::out_of_range);

    // Hidden, for the panel's checkbox (D10): the air again, and the back is still there.
    world.set_back_drawn(false);
    CHECK(at(colours(world), world, 5, 5) == air);
    CHECK(world.back_at(5, 5) == id("brick"));
    world.set_back_drawn(true);

    // Air clears it.
    world.paint_back(0, 0, 9, 9, 0);
    CHECK(at(colours(world), world, 5, 5) == air);
    CHECK_THROWS_AS(world.paint_back(0, 0, 1, 1, 999), std::out_of_range);
}

TEST_CASE("a save keeps the back and the backdrops, and clear() empties the back only",
          "[back][saved]")
{
    // Design 0042, D9.
    mote::World world(materials(), 1, 1, 1);
    world.paint_back_circle(30, 30, 8, id("brick"));
    world.coat_back(30, 30, moss(), 5);
    world.set_back_shade(0.4f);
    world.set_backdrops({ { .image = "sky.png", .scroll_x = 0.2f, .texel = 2 } });
    const mote::World::Saved saved = world.save();

    world.paint_back(0, 0, 63, 63, id("rock"));
    world.set_back_shade(0.9f);
    world.set_backdrops({ });
    world.load(saved);
    CHECK(world.back_at(30, 30) == id("brick"));
    CHECK(world.back_at(30, 39) == 0);
    CHECK(world.back_coating_at(30, 30).coating == moss());
    CHECK(world.back_coating_at(30, 30).amount == 5);
    CHECK(world.back_shade() == 0.4f);
    REQUIRE(world.backdrops().size() == 1);
    CHECK(world.backdrops()[0].image == "sky.png");
    CHECK(world.backdrops()[0].scroll_x == 0.2f);

    world.clear();
    CHECK_FALSE(world.has_back());
    CHECK(world.back_at(30, 30) == 0);
    CHECK(world.backdrops().size() == 1);
}

TEST_CASE("clear() keeps the backdrops, for a new level; clear(chunks_x, chunks_y) ends them, "
          "for a new place",
          "[back]")
{
    // Design 0062, D2.
    mote::World world(materials(), 1, 1, 1);
    const std::vector<mote::Backdrop> sky = { { .image = "sky.png", .texel = 2 } };
    world.set_backdrops(sky);
    world.clear();
    CHECK(world.backdrops().size() == 1);

    // A new place, at the same size or another.
    world.clear(1, 1);
    CHECK(world.backdrops().empty());
    world.set_backdrops(sky);
    world.clear(2, 1);
    CHECK(world.backdrops().empty());

    // A place read back brings its own.
    world.set_backdrops(sky);
    const mote::World::Saved saved = world.save();
    world.clear(1, 1);
    world.load(saved);
    CHECK(world.backdrops().size() == 1);
}

TEST_CASE("set_backdrops refuses more than four, no image, a texel not above 0, and a "
          "scroll outside 0 to 1",
          "[back]")
{
    // Design 0042, "Errors".
    mote::World world(materials(), 1, 1, 1);
    const mote::Backdrop good{ .image = "a.png" };
    CHECK_THROWS_AS(world.set_backdrops(std::vector<mote::Backdrop>(5, good)),
                    std::invalid_argument);
    CHECK_THROWS_AS(world.set_backdrops({ { .image = "" } }), std::invalid_argument);
    CHECK_THROWS_AS(world.set_backdrops({ { .image = "a.png", .texel = 0 } }),
                    std::invalid_argument);
    CHECK_THROWS_AS(world.set_backdrops({ { .image = "a.png", .scroll_x = 1.5f } }),
                    std::invalid_argument);
    CHECK_THROWS_AS(world.set_backdrops({ { .image = "a.png", .scroll_y = -0.5f } }),
                    std::invalid_argument);
    CHECK(world.backdrops().empty());
    world.set_backdrops(std::vector<mote::Backdrop>(4, good));
    CHECK(world.backdrops().size() == 4);
}

TEST_CASE("moss grows over the back where the front is air, and not behind a wall",
          "[back][coatings]")
{
    // Design 0042, D2.
    mote::World world(materials(), 1, 1, 1);
    world.paint_back(0, 0, 63, 63, id("brick"));
    world.fill_rect(0, 32, 63, 63, id("rock"));
    world.set_coating_picks(4096);
    REQUIRE(world.coat_back(10, 10, moss(), 1));
    for (int i = 0; i < 300; ++i)
        world.step();
    CHECK(back_mossed(world) > 100);
    // Behind the rock it never grows: the front isn't air.
    for (int y = 33; y < 64; ++y) {
        for (int x = 0; x < 64; ++x)
            CHECK(world.back_coating_at(x, y).coating == 0);
    }
}

TEST_CASE("moss crosses from a wall's face to the back beside it, and back", "[back][coatings]")
{
    // Design 0042, D2: a front wall's face and the back wall beside it.
    SECTION("front to back")
    {
        mote::World world(materials(), 1, 1, 1);
        world.fill_rect(0, 0, 20, 63, id("rock"));
        world.paint_back(21, 0, 63, 63, id("brick"));
        world.set_coating_picks(4096);
        REQUIRE(world.coat(20, 30, moss(), 7));
        for (int i = 0; i < 200 && back_mossed(world) == 0; ++i)
            world.step();
        CHECK(back_mossed(world) > 0);
    }
    SECTION("back to front")
    {
        mote::World world(materials(), 1, 1, 1);
        world.fill_rect(0, 0, 20, 63, id("rock"));
        world.paint_back(21, 0, 63, 63, id("brick"));
        world.set_coating_picks(4096);
        REQUIRE(world.coat_back(21, 30, moss(), 7));
        bool crossed = false;
        for (int i = 0; i < 200 && !crossed; ++i) {
            world.step();
            for (int y = 0; y < 64; ++y)
                crossed = crossed || world.coating_at(20, y).coating == moss();
        }
        CHECK(crossed);
    }
}

TEST_CASE("fire in front burns the moss on the back behind it", "[back][coatings]")
{
    // Design 0042, D2: the back's coating reacts with the cell in front.
    mote::World world(materials(), 1, 1, 1);
    world.paint_back(0, 0, 63, 63, id("brick"));
    REQUIRE(world.coat_back(30, 30, moss(), 7));
    REQUIRE(world.coat_back(10, 10, moss(), 7));
    world.fill_rect(30, 30, 30, 30, id("fire"));
    // The back's reactions are tried before the gases move, so the fire is still there.
    world.step();
    CHECK(world.back_coating_at(30, 30).coating == 0);
    CHECK(world.back_coating_at(10, 10).coating == moss());
}
