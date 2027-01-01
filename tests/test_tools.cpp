// What the player's tools need from the engine (design 0009): what characters touch,
// impacts, breaking bodies, and finding and cutting them. Through the public API.

#include <mote/world.h>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <vector>

using mote::BodyGone;
using mote::BodyId;
using mote::CharacterDef;
using mote::Hit;
using mote::Materials;
using mote::World;

namespace {

/// The standard materials, and flesh: a solid a little lighter than water.
const Materials &materials()
{
    static const Materials all = [] {
        Materials m = mote::standard_materials();
        m.add({ .name = "flesh", .density = 0.9f, .colours = { mote::rgb(220, 170, 140) } });
        return m;
    }();
    return all;
}

mote::MaterialId id(const char *name)
{
    return materials().id(name);
}

constexpr int floor_y = 200;

World world_with_floor()
{
    World world(materials(), 4, 4, 1);
    world.fill_rect(0, floor_y, world.width() - 1, world.height() - 1, id("stone"));
    return world;
}

CharacterDef player()
{
    return { .material = id("flesh") };
}

void run(World &world, int ticks)
{
    for (int i = 0; i < ticks; ++i)
        world.step();
}

/// How many of a character's touching cells are of `material`: 0 if none.
std::uint32_t touching(const World &world, BodyId character, const char *material)
{
    const auto c = world.character(character);
    REQUIRE(c);
    for (const auto &[m, cells] : c->touching) {
        if (m == id(material))
            return cells;
    }
    return 0;
}

} // namespace

TEST_CASE("a character touches the floor it stands on, and the water it stands in", "[tools]")
{
    World world = world_with_floor();
    const BodyId dry = world.spawn_character(60, floor_y, player());
    const BodyId wet = world.spawn_character(180, floor_y, player());
    // A pool round the second, as deep as its legs and a little more.
    world.fill_rect(150, floor_y - 30, 152, floor_y - 1, id("stone"));
    world.fill_rect(208, floor_y - 30, 210, floor_y - 1, id("stone"));
    world.fill_rect(153, floor_y - 6, 207, floor_y - 1, id("water"));
    run(world, 120);

    CHECK(touching(world, dry, "stone") > 0);
    CHECK(touching(world, dry, "water") == 0);
    CHECK(touching(world, wet, "water") > 0);
    // Air and its own cells aren't counted.
    CHECK(touching(world, dry, "air") == 0);
    CHECK(touching(world, dry, "flesh") == 0);
    // In the order of the materials' ids.
    const auto c = world.character(wet);
    REQUIRE(c);
    CHECK(std::is_sorted(c->touching.begin(), c->touching.end()));
}

TEST_CASE("a watched body's impact is a hit; an unwatched body's isn't", "[tools]")
{
    World world = world_with_floor();
    const BodyId watched = world.spawn_box(60, 100, 6, 6, id("wood"));
    const BodyId unwatched = world.spawn_box(160, 100, 6, 6, id("wood"));
    REQUIRE(world.watch_hits(watched, 30));

    std::vector<Hit> hits;
    for (int i = 0; i < 180; ++i) {
        world.step();
        hits.insert(hits.end(), world.hits().begin(), world.hits().end());
    }
    REQUIRE_FALSE(hits.empty());
    // It fell about 100 cells: some 140 cells a second when it hit.
    const Hit &first = hits.front();
    CHECK(first.body == watched);
    CHECK(first.other == BodyId::none); // the terrain
    CHECK(first.speed >= 100);
    CHECK(first.y > floor_y - 4);
    CHECK(first.y < floor_y + 4);
    CHECK(first.x > 58);
    CHECK(first.x < 68);
    for (const Hit &hit : hits) {
        CHECK(hit.body == watched);
        CHECK(hit.speed >= 30);
    }
    CHECK(std::none_of(hits.begin(), hits.end(),
                       [&](const Hit &hit) { return hit.body == unwatched; }));
    CHECK(world.hits().empty()); // a tick after it settled

    // At 0, it isn't watched.
    REQUIRE(world.watch_hits(watched, 0));
    REQUIRE(world.push_body(watched, 0, -36 * 100));
    bool any = false;
    for (int i = 0; i < 120; ++i) {
        world.step();
        any = any || !world.hits().empty();
    }
    CHECK_FALSE(any);
}

TEST_CASE("a hit slower than Box2D's own threshold is reported at the watched speed", "[tools]")
{
    // Box2D reports hits from 1 m/s, 10 cells a second, unless told otherwise.
    World world = world_with_floor();
    const BodyId box = world.spawn_box(60, floor_y - 4, 6, 6, id("wood"));
    for (int i = 0; i < 120; ++i)
        world.step();
    REQUIRE(world.watch_hits(box, 1));
    // Up at 11 cells a second: it lands at about 8.6, below Box2D's 10.
    REQUIRE(world.push_body(box, 0, -11 * world.body(box)->mass));
    float fastest = 0;
    for (int i = 0; i < 60; ++i) {
        world.step();
        for (const Hit &hit : world.hits())
            fastest = std::max(fastest, hit.speed);
    }
    CHECK(fastest >= 1);
    CHECK(fastest < 10);
}

TEST_CASE("a body watched while it rests reports a slow landing there", "[tools]")
{
    // Box2D keeps a contact whose bodies have barely moved, and with it whether the
    // contact reports hits: watched at rest, a small hop used to land unreported.
    World world = world_with_floor();
    const BodyId box = world.spawn_box(60, floor_y - 4, 6, 6, id("wood"));
    for (int i = 0; i < 120; ++i)
        world.step();
    REQUIRE(world.watch_hits(box, 1));
    // Up at 3 cells a second: it lands at about 1.9.
    REQUIRE(world.push_body(box, 0, -3 * world.body(box)->mass));
    float fastest = 0;
    for (int i = 0; i < 60; ++i) {
        world.step();
        for (const Hit &hit : world.hits())
            fastest = std::max(fastest, hit.speed);
    }
    CHECK(fastest >= 1);
    CHECK(fastest < 3);
}

TEST_CASE("a hit between two watched bodies is each one's, and names the other", "[tools]")
{
    World world = world_with_floor();
    const BodyId below = world.spawn_box(60, floor_y - 6, 12, 6, id("stone"));
    const BodyId above = world.spawn_box(62, 120, 6, 6, id("wood"));
    REQUIRE(world.watch_hits(below, 30));
    REQUIRE(world.watch_hits(above, 30));
    run(world, 30); // the bottom box settles, under the threshold
    std::vector<Hit> hits;
    for (int i = 0; i < 120 && hits.empty(); ++i) {
        world.step();
        hits.assign(world.hits().begin(), world.hits().end());
    }
    REQUIRE(hits.size() == 2);
    CHECK(((hits[0].body == above && hits[0].other == below && hits[1].body == below
            && hits[1].other == above)
           || (hits[0].body == below && hits[0].other == above && hits[1].body == above
               && hits[1].other == below)));
    CHECK(hits[0].speed == hits[1].speed);
}

TEST_CASE("a watched body that breaks keeps the watch on the piece with its id", "[tools]")
{
    World world = world_with_floor();
    const BodyId plank = world.spawn_box(60, 100, 40, 4, id("wood"));
    REQUIRE(world.watch_hits(plank, 30));
    world.step();
    world.carve_circle(80, 101, 3);
    world.step();
    REQUIRE(world.body_count() == 2);
    std::vector<Hit> hits;
    for (int i = 0; i < 180; ++i) {
        world.step();
        hits.insert(hits.end(), world.hits().begin(), world.hits().end());
    }
    REQUIRE_FALSE(hits.empty());
    CHECK(std::all_of(hits.begin(), hits.end(), [&](const Hit &hit) { return hit.body == plank; }));
}

TEST_CASE("a shattered body's cells fly off and land; a removed body leaves none", "[tools]")
{
    World world = world_with_floor();
    const BodyId glass = world.spawn_box(60, 150, 6, 6, id("wood"));
    const BodyId gone = world.spawn_box(160, 150, 6, 6, id("stone"));
    run(world, 5);
    const std::size_t stone = world.count(id("stone"));

    REQUIRE(world.shatter_body(glass));
    CHECK_FALSE(world.body(glass));
    CHECK(world.particle_count() > 0);
    REQUIRE(world.remove_body(gone));
    CHECK_FALSE(world.body(gone));
    CHECK(world.body_count() == 0);
    // Gone, so both say no again.
    CHECK_FALSE(world.shatter_body(glass));
    CHECK_FALSE(world.remove_body(gone));

    run(world, 240);
    CHECK(world.particle_count() == 0);
    CHECK(world.count(id("wood")) == 36);
    CHECK(world.count(id("stone")) == stone - 36);
    // Scattered: on the floor, wider than the box was.
    int x0 = world.width();
    int x1 = -1;
    for (int y = 0; y < floor_y; ++y) {
        for (int x = 0; x < world.width(); ++x) {
            if (world.material_at(x, y) == id("wood")) {
                x0 = std::min(x0, x);
                x1 = std::max(x1, x);
                CHECK(y > floor_y - 12);
            }
        }
    }
    CHECK(x1 - x0 + 1 > 6);
}

TEST_CASE("a body that goes is reported once, with why and where; one taken between steps, "
          "after the next step",
          "[tools]")
{
    // Design 0076, D2 to D4.
    World world = world_with_floor();
    const BodyId burnt = world.spawn_box(60, 150, 6, 6, id("wood"));
    const BodyId removed = world.spawn_box(120, 150, 6, 6, id("stone"));
    const BodyId shattered = world.spawn_box(180, 150, 6, 6, id("wood"));
    run(world, 60);
    const mote::BodyState b = *world.body(burnt);
    const mote::BodyState r = *world.body(removed);
    const mote::BodyState s = *world.body(shattered);
    CHECK(world.bodies_gone().empty());

    REQUIRE(world.remove_body(removed));
    REQUIRE(world.shatter_body(shattered));
    // Every cell of the first cut away: the next step finds nothing left to keep its id.
    world.carve_circle(static_cast<int>(b.x), static_cast<int>(b.y), 7);
    CHECK(world.bodies_gone().empty()); // not until the next step
    world.step();
    CHECK_FALSE(world.body(burnt));
    const std::vector<BodyGone> gone(world.bodies_gone().begin(), world.bodies_gone().end());
    REQUIRE(gone.size() == 3);
    // Those taken between steps first, in the order they were, then the step's own.
    CHECK(gone[0].body == removed);
    CHECK(gone[0].why == BodyGone::Why::removed);
    CHECK(gone[0].x == r.x);
    CHECK(gone[0].y == r.y);
    CHECK(gone[1].body == shattered);
    CHECK(gone[1].why == BodyGone::Why::shattered);
    CHECK(gone[1].x == s.x);
    CHECK(gone[1].y == s.y);
    CHECK(gone[2].body == burnt);
    CHECK(gone[2].why == BodyGone::Why::lost);
    CHECK(gone[2].x == b.x);
    CHECK(gone[2].y == b.y);
    world.step();
    CHECK(world.bodies_gone().empty()); // each once
}

TEST_CASE("a clear or a load reports no body, and drops those waiting to be", "[tools]")
{
    // Design 0076, D2.
    World world = world_with_floor();
    const BodyId box = world.spawn_box(60, 150, 6, 6, id("wood"));
    world.spawn_box(120, 150, 6, 6, id("wood"));
    run(world, 5);
    const World::Saved saved = world.save();

    REQUIRE(world.remove_body(box));
    world.clear();
    world.step();
    CHECK(world.bodies_gone().empty());

    world.load(saved);
    REQUIRE(world.remove_body(box));
    world.load(saved);
    world.step();
    CHECK(world.bodies_gone().empty());
    CHECK(world.body_count() == 2);
}

TEST_CASE("bodies_in finds bodies and characters; cut_circle cuts only bodies", "[tools]")
{
    World world = world_with_floor();
    const BodyId plank = world.spawn_box(60, floor_y - 4, 40, 4, id("wood"));
    const BodyId p = world.spawn_character(83, floor_y - 4, player());
    const BodyId far = world.spawn_box(200, floor_y - 6, 6, 6, id("wood"));
    run(world, 60);

    const std::vector<BodyId> found = world.bodies_in(80, floor_y - 6, 10);
    CHECK(found == std::vector<BodyId>{ plank, p });
    CHECK(world.bodies_in(80, 50, 10).empty());
    (void)far;

    const std::size_t stone = world.count(id("stone"));
    const std::size_t flesh = world.count(id("flesh"));
    world.cut_circle(74, floor_y - 2, 3);
    world.cut_circle(86, floor_y - 2, 4); // through the character's legs too
    run(world, 2);
    CHECK(world.count(id("stone")) == stone);
    CHECK(world.count(id("flesh")) == flesh);
    CHECK(world.body_count() >= 4); // the plank in pieces, the far box and the character
    CHECK(world.character(p));
}

TEST_CASE("watching is checked", "[tools]")
{
    World world = world_with_floor();
    const BodyId box = world.spawn_box(60, 100, 6, 6, id("wood"));
    CHECK_THROWS_AS(world.watch_hits(box, -1), std::invalid_argument);
    CHECK_FALSE(world.watch_hits(BodyId{ 999 }, 10));
}
