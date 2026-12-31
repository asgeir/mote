// Characters (design 0008), through the public API.

#include <mote/world.h>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cmath>
#include <stdexcept>

using mote::BodyId;
using mote::CharacterDef;
using mote::CharacterState;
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

/// A 4 × 4 chunk world with a stone floor from floor_y down.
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

CharacterState state(const World &world, BodyId id)
{
    const auto s = world.character(id);
    REQUIRE(s);
    return *s;
}

/// Where its feet are: its body's lowest cell's row, plus one.
int feet(const World &world, int x)
{
    for (int y = world.height() - 1; y >= 0; --y) {
        if (world.material_at(x, y) == id("flesh"))
            return y + 1;
    }
    return -1;
}

} // namespace

TEST_CASE("a character stands on the floor", "[characters]")
{
    World world = world_with_floor();
    const BodyId p = world.spawn_character(100, floor_y, player());
    REQUIRE(p != BodyId::none);
    run(world, 120);
    const CharacterState s = state(world, p);
    CHECK(s.on_ground);
    CHECK(std::fabs(s.x - 100) < 1);
    CHECK(std::fabs(s.vx) < 0.5f);
    CHECK(std::fabs(s.vy) < 0.5f);
    // Its legs reach the floor, give or take a cell.
    CHECK(std::abs(feet(world, 100) - floor_y) <= 1);
    const auto body = world.body(p);
    REQUIRE(body);
    CHECK(body->character);
    CHECK(body->angle == 0);
}

TEST_CASE("a character made in the floor is made standing on it", "[characters]")
{
    World world = world_with_floor();
    // Its feet asked for 10 cells into the stone: lifted until they are on it (design 0056).
    const BodyId p = world.spawn_character(100, floor_y + 10, player());
    REQUIRE(p != BodyId::none);
    CHECK(feet(world, 100) == floor_y);
    run(world, 60);
    const CharacterState s = state(world, p);
    CHECK(s.on_ground);
    CHECK(std::fabs(s.x - 100) < 1);
    CHECK(std::abs(feet(world, 100) - floor_y) <= 1);
}

TEST_CASE("a character moved keeps its id, and stands where it was moved to", "[characters]")
{
    World world = world_with_floor();
    const BodyId p = world.spawn_character(60, floor_y, player());
    REQUIRE(p != BodyId::none);
    run(world, 60);
    REQUIRE(state(world, p).on_ground);
    world.steer(p, 1.0f, false);
    run(world, 10); // walking right

    // Above the floor further on, by its centre (design 0059, D4): it arrives stopped (D5).
    REQUIRE(world.move_body(p, 180.0f, 150.0f));
    CharacterState s = state(world, p);
    CHECK(std::fabs(s.x - 180.0f) < 0.01f);
    CHECK(std::fabs(s.y - 150.0f) < 0.01f);
    CHECK(s.vx == 0);
    CHECK(s.vy == 0);
    CHECK_FALSE(s.on_ground);

    // It falls, and stands there: its pogo let go of the floor it left.
    world.steer(p, 0.0f, false);
    run(world, 120);
    s = state(world, p);
    CHECK(s.on_ground);
    CHECK(std::fabs(s.x - 180.0f) < 1);
    CHECK(std::abs(feet(world, 180) - floor_y) <= 1);
    CHECK(feet(world, 60) == -1);
    CHECK(world.body_count() == 1);
}

TEST_CASE("a character's feet are where spawn_character puts it back", "[characters]")
{
    // Design 0062, D3.
    World world = world_with_floor();
    const BodyId p = world.spawn_character(60, floor_y, player());
    world.steer(p, 1.0f, false);
    run(world, 17); // walking right, to no whole cell
    world.steer(p, 0.0f, false);
    run(world, 60);
    const CharacterState was = state(world, p);
    REQUIRE(was.on_ground);
    REQUIRE(was.left != std::floor(was.left));
    CHECK(was.feet_y == floor_y);
    CHECK(std::abs(static_cast<float>(was.feet_x) - was.x) <= 0.5f);

    world.remove_body(p);
    const BodyId again = world.spawn_character(was.feet_x, was.feet_y, player());
    const CharacterState is = state(world, again);
    // Made where it stood, to the nearest cell: not in the floor and lifted out of it.
    CHECK(std::fabs(is.left - was.left) <= 0.5f);
    CHECK(std::fabs(is.top - was.top) <= 0.5f);
    CHECK(is.feet_x == was.feet_x);
    CHECK(is.feet_y == was.feet_y);
}

TEST_CASE("a character walks where it is steered", "[characters]")
{
    World world = world_with_floor();
    const BodyId p = world.spawn_character(100, floor_y, player());
    run(world, 30);
    REQUIRE(world.steer(p, 1, false));
    run(world, 60);
    CharacterState s = state(world, p);
    CHECK(s.throttle == 1);
    CHECK(s.x > 140);
    CHECK(s.vx > 50);
    CHECK(s.on_ground);
    REQUIRE(world.steer(p, 0, false));
    run(world, 60);
    s = state(world, p);
    CHECK(std::fabs(s.vx) < 0.5f);
    const float stopped = s.x;
    world.steer(p, -1, false);
    run(world, 60);
    CHECK(state(world, p).x < stopped - 40);
}

TEST_CASE("a character walks up a low step but not a wall", "[characters]")
{
    World world = world_with_floor();
    // A 3-cell step at x 140, and a 10-cell wall at x 200.
    world.fill_rect(140, floor_y - 3, 255, floor_y - 1, id("stone"));
    world.fill_rect(200, floor_y - 13, 255, floor_y - 4, id("stone"));
    const BodyId p = world.spawn_character(100, floor_y, player());
    run(world, 30);
    world.steer(p, 1, false);
    run(world, 180);
    const CharacterState s = state(world, p);
    CHECK(s.x > 150);
    CHECK(s.x < 200);
    CHECK(s.on_ground);
    CHECK(std::abs(feet(world, static_cast<int>(s.x)) - (floor_y - 3)) <= 1);
}

TEST_CASE("a character jumps from the ground, and lands", "[characters]")
{
    World world = world_with_floor();
    const BodyId p = world.spawn_character(100, floor_y, player());
    run(world, 30);
    const float standing = state(world, p).y;
    world.steer(p, 0, true);
    float highest = standing;
    for (int i = 0; i < 60; ++i) {
        world.step();
        highest = std::fmin(highest, state(world, p).y);
    }
    CHECK(standing - highest > 8);
    run(world, 60);
    CHECK(state(world, p).on_ground);
    CHECK(std::fabs(state(world, p).y - standing) < 1);
}

TEST_CASE("a character floats in water and sinks in oil", "[characters]")
{
    World world(materials(), 4, 4, 1);
    world.fill_rect(0, 200, world.width() - 1, world.height() - 1, id("stone"));
    world.fill_rect(0, 100, 99, 199, id("water"));
    world.fill_rect(100, 0, 103, 199, id("stone"));
    world.fill_rect(104, 100, 255, 199, id("oil"));
    run(world, 60);
    const BodyId swimmer = world.spawn_character(50, 150, player());
    const BodyId sinker = world.spawn_character(180, 150, player());
    run(world, 600);
    const CharacterState a = state(world, swimmer);
    const CharacterState b = state(world, sinker);
    INFO("in water at " << a.y << ", in oil at " << b.y);
    CHECK(a.y < 110);
    CHECK(a.submerged > 0.3f);
    CHECK(b.y > 180);
    CHECK(b.on_ground);
}

TEST_CASE("a character swims up", "[characters]")
{
    World world(materials(), 4, 4, 1);
    world.fill_rect(0, 200, world.width() - 1, world.height() - 1, id("stone"));
    world.fill_rect(0, 60, world.width() - 1, 199, id("water"));
    run(world, 60);
    // Heavier than water, so it sinks unless it swims.
    const BodyId p = world.spawn_character(100, 199, { .material = id("stone"), .jump_speed = 55 });
    run(world, 120);
    const float bottom = state(world, p).y;
    float highest = bottom;
    for (int i = 0; i < 120; ++i) {
        world.steer(p, 0, true);
        world.step();
        highest = std::fmin(highest, state(world, p).y);
    }
    INFO("from " << bottom << " up to " << highest);
    CHECK(bottom - highest > 20);
}

TEST_CASE("a character dives to the bottom, and floats up when it stops", "[characters]")
{
    World world(materials(), 4, 4, 1);
    world.fill_rect(0, 200, world.width() - 1, world.height() - 1, id("stone"));
    world.fill_rect(0, 100, world.width() - 1, 199, id("water"));
    run(world, 60);
    // Flesh floats in water (design 0014, D1).
    const BodyId p = world.spawn_character(100, 120, player());
    run(world, 300);
    const float floating = state(world, p).y;
    float deepest = floating;
    for (int i = 0; i < 300; ++i) {
        world.steer(p, 0, false, true);
        world.step();
        deepest = std::fmax(deepest, state(world, p).y);
    }
    INFO("floating at " << floating << ", down to " << deepest);
    CHECK(deepest > 185); // its middle 8 cells above its feet, on the bottom at 200
    // Let go, it floats back up: slowly, as it is only a little lighter than water.
    int ticks = 0;
    while (state(world, p).y > floating + 2 && ticks < 1800) {
        world.step();
        ++ticks;
    }
    INFO("back up in " << ticks << " ticks");
    CHECK(ticks < 1800);
}

TEST_CASE("a dive does nothing on dry ground", "[characters]")
{
    World world = world_with_floor();
    const BodyId p = world.spawn_character(100, floor_y, player());
    run(world, 30);
    const CharacterState before = state(world, p);
    for (int i = 0; i < 30; ++i) {
        world.steer(p, 0, false, true);
        world.step();
    }
    const CharacterState after = state(world, p);
    CHECK(after.on_ground);
    CHECK(std::abs(after.y - before.y) < 0.1f);
    CHECK(std::abs(after.vy) < 0.1f);
}

TEST_CASE("a character pushes a crate", "[characters]")
{
    World world = world_with_floor();
    const BodyId crate = world.spawn_box(130, floor_y - 10, 10, 10, id("wood"));
    const BodyId p = world.spawn_character(100, floor_y, player());
    run(world, 30);
    const float crate_x = world.body(crate)->x;
    world.steer(p, 1, false);
    run(world, 120);
    INFO("the crate from " << crate_x << " to " << world.body(crate)->x);
    CHECK(world.body(crate)->x > crate_x + 20);
    CHECK(state(world, p).x < world.body(crate)->x);
}

TEST_CASE("a character's cells aren't carved", "[characters]")
{
    World world = world_with_floor();
    const BodyId p = world.spawn_character(100, floor_y, player());
    run(world, 30);
    const std::size_t cells = world.body(p)->cells;
    world.carve_circle(100, floor_y - 8, 5);
    run(world, 5);
    CHECK(world.body(p)->cells == cells);
    CHECK(world.count(100, floor_y - 8, 2, id("flesh")) > 0);
}

TEST_CASE("a character rises while steered to, from the ground, and falls back", "[characters]")
{
    // Design 0053, D2.
    World world = world_with_floor();
    CharacterDef def = player();
    def.levitate_speed = 40;
    const BodyId p = world.spawn_character(100, floor_y, def);
    run(world, 30);
    const float standing = state(world, p).y;
    for (int i = 0; i < 60; ++i) {
        world.steer(p, 0, false, false, true);
        world.step();
    }
    const CharacterState risen = state(world, p);
    INFO("from " << standing << " to " << risen.y << ", at " << risen.vy);
    CHECK(risen.rising);
    CHECK_FALSE(risen.on_ground);
    // A second at 40 cells a second, less the time to reach it.
    CHECK(standing - risen.y > 30);
    CHECK(standing - risen.y < 41);
    CHECK(std::fabs(risen.vy + 40) < 2);
    world.steer(p, 0, false, false, false);
    run(world, 120);
    CHECK_FALSE(state(world, p).rising);
    CHECK(state(world, p).on_ground);
    CHECK(std::fabs(state(world, p).y - standing) < 1);
}

TEST_CASE("a character without a levitate speed doesn't rise", "[characters]")
{
    World world = world_with_floor();
    const BodyId p = world.spawn_character(100, floor_y, player());
    run(world, 30);
    const float standing = state(world, p).y;
    for (int i = 0; i < 60; ++i) {
        world.steer(p, 0, false, false, true);
        world.step();
    }
    CHECK_FALSE(state(world, p).rising);
    CHECK(state(world, p).on_ground);
    CHECK(std::fabs(state(world, p).y - standing) < 1);
}

TEST_CASE("a character doesn't levitate while it swims", "[characters]")
{
    World world(materials(), 4, 4, 1);
    world.fill_rect(0, 200, world.width() - 1, world.height() - 1, id("stone"));
    world.fill_rect(0, 60, world.width() - 1, 199, id("water"));
    run(world, 60);
    // Heavier than water, so it lies on the bottom.
    const BodyId p =
            world.spawn_character(100, 199, { .material = id("stone"), .levitate_speed = 40 });
    run(world, 120);
    const float bottom = state(world, p).y;
    for (int i = 0; i < 60; ++i) {
        world.steer(p, 0, false, false, true);
        world.step();
    }
    CHECK_FALSE(state(world, p).rising);
    CHECK(std::fabs(state(world, p).y - bottom) < 1);
}

TEST_CASE("characters are checked", "[characters]")
{
    World world = world_with_floor();
    const BodyId box = world.spawn_box(10, 10, 4, 4, id("wood"));
    CHECK_FALSE(world.steer(box, 1, false));
    CHECK_FALSE(world.character(box));
    CHECK_FALSE(world.steer(BodyId{ 999 }, 1, false));
    CHECK_THROWS_AS(world.spawn_character(50, 50, { .material = id("water") }),
                    std::invalid_argument);
    CHECK_THROWS_AS(world.spawn_character(50, 50, { .material = 999 }), std::out_of_range);
    CHECK_THROWS_AS(world.spawn_character(50, 50, { .material = id("flesh"), .height = 8 }),
                    std::invalid_argument);
    CHECK_THROWS_AS(
            world.spawn_character(50, 50, { .material = id("flesh"), .levitate_speed = -1 }),
            std::invalid_argument);
    int characters = 0;
    world.spawn_character(60, floor_y, player());
    world.for_each_character([&](BodyId, const CharacterState &) { ++characters; });
    CHECK(characters == 1);
}

TEST_CASE("a character as short as it is wide is stopped by a wall", "[characters]")
{
    // height - step == width: its capsule is a circle, which Box2D 3.2 refuses as a
    // capsule. It had no shape, and walked through walls (design 0013, implementation
    // notes).
    World world = world_with_floor();
    world.fill_rect(150, 100, 157, floor_y - 1, id("stone"));
    const BodyId rat = world.spawn_character(
            120, floor_y,
            { .material = id("flesh"), .width = 4, .height = 6, .step = 2, .max_speed = 70 });
    run(world, 10);
    world.steer(rat, 1, false);
    run(world, 90);
    CHECK(std::abs(state(world, rat).x - 148.0f) < 0.5f);
}

namespace {

/// A goblin's size (the roguelike's), which the first notch held.
CharacterDef goblin()
{
    return { .material = id("flesh"), .width = 6, .height = 14, .step = 4, .max_speed = 45 };
}

} // namespace

TEST_CASE("a character walks through a notch narrower than itself, either way", "[characters]")
{
    // A notch as the roguelike's rough floors have: a bite of radius 2 out of the floor's
    // top, about 4 cells wide and 2 deep (design 0011).
    for (const float way : { 1.0f, -1.0f }) {
        for (const CharacterDef &def : { player(), goblin() }) {
            World world = world_with_floor();
            world.carve_circle(128, floor_y, 2);
            const int from = way > 0 ? 100 : 156;
            const BodyId p = world.spawn_character(from, floor_y, def);
            run(world, 30);
            world.steer(p, way, false);
            run(world, 180);
            const CharacterState s = state(world, p);
            INFO("going " << way << ", " << def.height << " tall, at " << s.x << ", " << s.y);
            CHECK(std::fabs(s.x - static_cast<float>(from)) > 56);
            CHECK(s.on_ground);
        }
    }
}

TEST_CASE("a character standing in a notch walks out of it", "[characters]")
{
    for (const float way : { 1.0f, -1.0f }) {
        World world = world_with_floor();
        world.carve_circle(128, floor_y, 2);
        const BodyId p = world.spawn_character(128, floor_y + 1, goblin());
        run(world, 30);
        world.steer(p, way, false);
        run(world, 120);
        const CharacterState s = state(world, p);
        INFO("going " << way << ", at " << s.x << ", " << s.y);
        CHECK(std::fabs(s.x - 128) > 30);
    }
}

TEST_CASE("a character on another's shoulder walks off it", "[characters]")
{
    // As the roguelike's adventurer (design 0018) came down on the player after jumping
    // them: its feet 10 cells over the player's, 4 cells to one side, steered over them.
    for (const float way : { 1.0f, -1.0f }) {
        World world = world_with_floor();
        REQUIRE(world.spawn_character(100, floor_y, player()) != BodyId::none);
        run(world, 30);
        const CharacterDef adventurer{
            .material = id("flesh"), .width = 6, .height = 14, .step = 4, .max_speed = 55
        };
        const int x = way > 0 ? 96 : 104;
        const BodyId above = world.spawn_character(x, floor_y - 10, adventurer);
        world.steer(above, way, false);
        run(world, 180);
        const CharacterState s = state(world, above);
        INFO("going " << way << ", at " << s.x << ", " << s.y);
        CHECK(std::fabs(s.x - 100) > 10);
        CHECK(s.on_ground);
    }
}

TEST_CASE("a character walks over the roguelike's rough floor", "[characters]")
{
    // The top of floor 2's stone at x 100 to 150 in the roguelike's first run, where a
    // goblin walking left from x 126 stuck for good in the bite at x 120 to 124.
    const std::array<const char *, 3> rows = {
        "######.....#########.....#####..........######...##",
        "#######...###########...#######...##...########.###",
        "########.#############.#########.####.#############",
    };
    for (const float way : { -1.0f, 1.0f }) {
        World w = world_with_floor();
        for (std::size_t r = 0; r < rows.size(); ++r) {
            for (int i = 0; rows.at(r)[i] != 0; ++i) {
                if (rows.at(r)[i] == '.')
                    w.carve_circle(100 + i, floor_y + static_cast<int>(r), 0);
            }
        }
        const BodyId p = w.spawn_character(126, floor_y, goblin());
        w.steer(p, way, false);
        run(w, 120);
        const CharacterState s = state(w, p);
        INFO("going " << way << ", at " << s.x << ", " << s.y);
        CHECK(std::fabs(s.x - 126) > 40);
    }
}
