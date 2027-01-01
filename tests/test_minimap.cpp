// The minimap's picture (design 0078, D3, D4).

#include <mote/materials.h>
#include <mote/world.h>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>

namespace {

const mote::Materials &still()
{
    static const mote::Materials materials = [] {
        mote::Materials m;
        m.add({ .name = "stone", .state = mote::State::solid, .colours = { 0xff808080U } });
        m.add({ .name = "water", .state = mote::State::liquid, .colours = { 0xffc04000U } });
        return m;
    }();
    return materials;
}

mote::MaterialId id(const char *name)
{
    return still().id(name);
}

/// A dark world, 256 × 256 cells, with its minimap in the corner at 4 cells a pixel.
mote::World dark()
{
    mote::World world(still(), 4, 4, 1);
    world.set_ambient({ 0, 0, 0 });
    world.minimap().shown = mote::MinimapShown::corner;
    return world;
}

std::uint32_t pixel(const mote::MinimapPicture &p, int bx, int by)
{
    return p.rgba[static_cast<std::size_t>(by * p.width + bx)];
}

std::uint32_t alpha(std::uint32_t c)
{
    return c >> 24U;
}

} // namespace

TEST_CASE("the minimap's picture is a pixel a block, and kept only while it shows", "[minimap]")
{
    mote::World world = dark();
    world.minimap().shown = mote::MinimapShown::hidden;
    CHECK(world.update_minimap().width == 0);
    world.minimap().shown = mote::MinimapShown::corner;
    const mote::MinimapPicture &p = world.update_minimap();
    CHECK(p.width == 64);
    CHECK(p.height == 64);
    CHECK(p.rows == 64); // made whole
    CHECK(p.blocks_seen == 0);
    world.minimap().cells = 5;
    world.update_minimap();
    CHECK(p.width == 52); // 256 / 5, rounded up
    CHECK(p.cells == 5);
}

TEST_CASE("a block is drawn solid only where most of what is remembered of it is", "[minimap]")
{
    mote::World world = dark();
    // Rock from x 0 to 127, with a passage 3 cells high through it at y 100 to 102.
    world.fill_rect(0, 0, 127, 255, id("stone"));
    world.fill_rect(0, 100, 127, 102, 0);
    world.fill_rect(160, 160, 163, 163, id("water")); // the block at (40, 40)
    world.remember_all();
    const mote::MinimapPicture &p = world.update_minimap();
    const std::uint32_t rock = pixel(p, 10, 10);
    CHECK(alpha(rock) == 129); // remembered, not seen now: the sight is off; solid
    CHECK((rock & 0xffffffU) == 0x808080U);
    // Blocks 25 (y 100 to 103) holds 3 rows of the passage's air, and 1 of rock: open,
    // which the alpha's low bit says (design 0079, D2).
    CHECK((pixel(p, 10, 25) & 0xffffffU) != 0x808080U);
    CHECK(alpha(pixel(p, 10, 25)) == 128);
    // Above and below it, rock.
    CHECK((pixel(p, 10, 24) & 0xffffffU) == 0x808080U);
    CHECK((pixel(p, 10, 26) & 0xffffffU) == 0x808080U);
    // A liquid is open, and drawn in its colour.
    CHECK((pixel(p, 40, 40) & 0xffffffU) == 0xc04000U);
    CHECK(alpha(pixel(p, 40, 40)) == 128);
    CHECK(p.blocks_seen == static_cast<std::size_t>(p.width * p.height));
}

TEST_CASE("the minimap draws only what the sight saw, lit while it sees it", "[minimap]")
{
    mote::World world = dark();
    world.fill_rect(0, 240, 255, 255, id("stone"));
    const mote::BodyId box = world.spawn_box(40, 232, 4, 4, id("stone"));
    mote::Sight &sight = world.sight();
    sight.follow = box;
    sight.darkvision = 10;
    world.step();
    const mote::MinimapPicture &p = world.update_minimap();
    CHECK(alpha(pixel(p, 0, 0)) == 0); // never seen
    CHECK(alpha(pixel(p, 11, 59)) == 254); // the air beside the box, seen now: open
    CHECK(alpha(pixel(p, 10, 58)) == 255); // the box's block, seen now: solid
    CHECK(p.blocks_seen > 0);
    CHECK(p.blocks_seen < 40);
    // A tick later, only the rows near the box are drawn again.
    world.step();
    world.update_minimap();
    CHECK(p.rows > 0);
    CHECK(p.first_row >= 50);
    CHECK(p.first_row + p.rows <= 64);
    // Out of its sight, what it saw is remembered, not lit.
    sight.darkvision = 0;
    world.step();
    world.update_minimap();
    CHECK(alpha(pixel(p, 11, 59)) == 128); // remembered, open
    // Nothing seen, nothing to draw again.
    world.step();
    world.update_minimap();
    CHECK(p.rows == 0);
}

TEST_CASE("a forget, a clear and remember_all make the minimap's picture again", "[minimap]")
{
    mote::World world = dark();
    world.fill_rect(0, 0, 255, 255, id("stone"));
    world.remember_all();
    const mote::MinimapPicture &p = world.update_minimap();
    CHECK(alpha(pixel(p, 5, 5)) == 129);
    world.sight().forget();
    world.update_minimap();
    CHECK(p.rows == 64);
    CHECK(alpha(pixel(p, 5, 5)) == 0);
    CHECK(p.blocks_seen == 0);
    world.remember_all();
    world.update_minimap();
    CHECK(alpha(pixel(p, 5, 5)) == 129);
    world.clear(2, 1);
    world.update_minimap();
    CHECK(p.width == 32);
    CHECK(p.height == 16);
    CHECK(p.blocks_seen == 0);
}
