// Trigger volumes (design 0039), through the public API.

#include <mote/world.h>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <vector>

using mote::BodyId;
using mote::Materials;
using mote::TriggerDef;
using mote::TriggerEvent;
using mote::TriggerId;
using mote::World;
using Type = mote::TriggerEvent::Type;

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

/// A 4 × 4 chunk world with a stone floor from y = 200 down.
World world_with_floor()
{
    World world(materials(), 4, 4, 1);
    world.fill_rect(0, 200, world.width() - 1, world.height() - 1, id("stone"));
    return world;
}

/// The events of `ticks` ticks, in order.
std::vector<TriggerEvent> run(World &world, int ticks)
{
    std::vector<TriggerEvent> events;
    for (int i = 0; i < ticks; ++i) {
        world.step();
        events.insert(events.end(), world.trigger_events().begin(), world.trigger_events().end());
    }
    return events;
}

TriggerDef rect(int x0, int y0, int x1, int y1)
{
    TriggerDef def;
    def.x0 = x0;
    def.y0 = y0;
    def.x1 = x1;
    def.y1 = y1;
    return def;
}

std::string text(const std::vector<TriggerEvent> &events)
{
    static const std::array<const char *, 4> names = { "enter", "leave", "filled", "emptied" };
    std::string out;
    for (const TriggerEvent &e : events) {
        if (!out.empty())
            out += ' ';
        out += std::to_string(static_cast<std::uint32_t>(e.trigger));
        out += ':';
        out += names[static_cast<std::size_t>(e.type)];
        if (e.type == Type::enter || e.type == Type::leave) {
            out += ':';
            out += std::to_string(static_cast<std::uint32_t>(e.body));
        }
    }
    return out;
}

} // namespace

TEST_CASE("a box dropped through a trigger enters it, then leaves it, once each", "[triggers]")
{
    World world = world_with_floor();
    const TriggerId band = world.add_trigger(rect(0, 100, 255, 110));
    const BodyId box = world.spawn_box(100, 40, 10, 10, id("stone"));
    const std::vector<TriggerEvent> events = run(world, 300);
    const std::string b = std::to_string(static_cast<std::uint32_t>(box));
    CHECK(text(events) == std::string("1:enter:").append(b).append(" 1:leave:").append(b));
    CHECK(world.trigger(band)->bodies.empty());
    CHECK(world.body(box)->y > 190); // on the floor, below it
}

TEST_CASE("what is in a trigger when it is made enters at the next tick", "[triggers]")
{
    World world = world_with_floor();
    const BodyId box = world.spawn_box(100, 190, 10, 10, id("stone"));
    run(world, 30);
    const TriggerId t = world.add_trigger(rect(90, 180, 120, 199));
    CHECK(world.trigger(t)->bodies.empty());
    world.step();
    REQUIRE(world.trigger_events().size() == 1);
    CHECK(world.trigger_events()[0].type == Type::enter);
    CHECK(world.trigger_events()[0].body == box);
    CHECK(world.trigger(t)->bodies == std::vector<BodyId>{ box });
    CHECK(run(world, 30).empty()); // resting in it, nothing changes
}

TEST_CASE("a plank lying across a trigger, its centre outside, is in it", "[triggers]")
{
    // D1: a body is in a trigger when one of its cells is.
    World world = world_with_floor();
    const BodyId plank = world.spawn_box(60, 180, 120, 6, id("wood"));
    const TriggerId plate = world.add_trigger(rect(170, 190, 200, 199));
    run(world, 120);
    const auto state = world.body(plank);
    REQUIRE(state);
    CHECK(state->x < 170); // its centre, off the plate
    CHECK(world.trigger(plate)->bodies == std::vector<BodyId>{ plank });
}

TEST_CASE("a trigger's mask picks out characters from bodies", "[triggers]")
{
    World world = world_with_floor();
    TriggerDef def = rect(40, 150, 200, 199);
    def.mask = mote::category::character;
    const TriggerId t = world.add_trigger(def);
    const BodyId box = world.spawn_box(60, 180, 10, 10, id("stone"));
    mote::CharacterDef character;
    character.material = id("wood");
    const BodyId walker = world.spawn_character(150, 200, character);
    run(world, 60);
    CHECK(world.body(box));
    CHECK(world.trigger(t)->bodies == std::vector<BodyId>{ walker });
}

TEST_CASE("a body taken away inside a trigger leaves it; one cut in two stays, and its other "
          "piece enters",
          "[triggers]")
{
    World world = world_with_floor();
    const BodyId plank = world.spawn_box(60, 194, 120, 6, id("wood"));
    const BodyId box = world.spawn_box(20, 190, 10, 10, id("stone"));
    const TriggerId t = world.add_trigger(rect(0, 150, 255, 199));
    run(world, 60);
    REQUIRE(world.trigger(t)->bodies.size() == 2);

    world.remove_body(box);
    world.step();
    REQUIRE(world.trigger_events().size() == 1);
    CHECK(world.trigger_events()[0].type == Type::leave);
    CHECK(world.trigger_events()[0].body == box);

    world.carve_circle(140, 197, 4); // a third of the way along
    world.step();
    REQUIRE(world.body_count() == 2);
    REQUIRE(world.trigger_events().size() == 1);
    CHECK(world.trigger_events()[0].type == Type::enter);
    CHECK(world.trigger_events()[0].body != plank); // the smaller piece, a new body
    const std::vector<BodyId> in = world.trigger(t)->bodies;
    REQUIRE(in.size() == 2);
    CHECK(in[0] == plank); // the bigger piece keeps the id, and stays in
}

TEST_CASE("water poured into a trigger fills it once, and empties it when it drains", "[triggers]")
{
    // D2: filled when the count reaches at_least, emptied when it falls below.
    World world = world_with_floor();
    world.fill_rect(100, 150, 103, 199, id("stone")); // a basin, 20 wide
    world.fill_rect(124, 150, 127, 199, id("stone"));
    TriggerDef def = rect(104, 190, 123, 199);
    def.materials = { id("water") };
    def.at_least = 100;
    const TriggerId pit = world.add_trigger(def);

    world.spawn_circle(114, 120, 6, id("water")); // about 113 cells
    std::vector<TriggerEvent> events = run(world, 300);
    REQUIRE(events.size() == 1);
    CHECK(events[0].type == Type::filled);
    CHECK(events[0].count >= 100);
    CHECK(world.trigger(pit)->filled);
    CHECK(world.trigger(pit)->count == world.count(id("water")));

    world.fill_rect(104, 150, 123, 199, 0); // drained
    world.step();
    REQUIRE(world.trigger_events().size() == 1);
    CHECK(world.trigger_events()[0].type == Type::emptied);
    CHECK(world.trigger_events()[0].count == 0);
    CHECK_FALSE(world.trigger(pit)->filled);
}

TEST_CASE("a trigger counts the grid's cells, not a body's", "[triggers]")
{
    World world = world_with_floor();
    TriggerDef def = rect(0, 150, 255, 199);
    def.materials = { id("wood") };
    const TriggerId t = world.add_trigger(def);
    const BodyId crate = world.spawn_box(100, 180, 10, 10, id("wood"));
    run(world, 30);
    CHECK(world.trigger(t)->bodies == std::vector<BodyId>{ crate });
    CHECK(world.trigger(t)->count == 0);
    CHECK_FALSE(world.trigger(t)->filled);
}

TEST_CASE("a moved trigger finds what is where it is now", "[triggers]")
{
    World world = world_with_floor();
    const BodyId box = world.spawn_box(150, 190, 10, 10, id("stone"));
    TriggerDef def;
    def.x0 = 40;
    def.y0 = 195;
    def.radius = 8;
    const TriggerId reach = world.add_trigger(def);
    CHECK(run(world, 30).empty());
    REQUIRE(world.move_trigger(reach, 155, 195));
    world.step();
    REQUIRE(world.trigger_events().size() == 1);
    CHECK(world.trigger_events()[0].body == box);
    CHECK(world.trigger(reach)->def.x0 == 155);
    CHECK(world.trigger(reach)->def.radius == 8);
    CHECK(world.remove_trigger(reach));
    CHECK_FALSE(world.trigger(reach));
    CHECK_FALSE(world.move_trigger(reach, 0, 0));
    CHECK(run(world, 5).empty());
}

TEST_CASE("triggers are kept by a saved world, and cleared with the world", "[triggers]")
{
    // D6.
    World world = world_with_floor();
    const BodyId box = world.spawn_box(100, 190, 10, 10, id("stone"));
    const TriggerId t = world.add_trigger(rect(90, 180, 120, 199));
    run(world, 30);
    const World::Saved saved = world.save();

    world.clear();
    CHECK(world.trigger_count() == 0);
    CHECK_FALSE(world.trigger(t));

    world.load(saved);
    REQUIRE(world.trigger(t));
    CHECK(world.trigger(t)->bodies == std::vector<BodyId>{ box });
    CHECK(run(world, 10).empty()); // nothing changed, so nothing is reported
    // A new trigger has an id no saved one had.
    CHECK(world.add_trigger(rect(0, 0, 1, 1)) != t);
}

TEST_CASE("trigger events come in the same order in two runs", "[triggers]")
{
    const auto events = [] {
        World world = world_with_floor();
        world.add_trigger(rect(0, 120, 255, 199));
        TriggerDef sand = rect(0, 180, 255, 199);
        sand.materials = { id("sand") };
        sand.at_least = 50;
        world.add_trigger(sand);
        for (int i = 0; i < 6; ++i)
            world.spawn_box(20 + i * 35, 40 + i * 9, 8 + i, 6, id("stone"));
        world.spawn_circle(128, 60, 10, id("sand"));
        return text(run(world, 400));
    };
    const std::string first = events();
    CHECK(first.find("filled") != std::string::npos);
    CHECK(events() == first);
}

TEST_CASE("a trigger refuses a negative radius, a nought at_least and an unknown material",
          "[triggers]")
{
    World world = world_with_floor();
    TriggerDef def = rect(0, 0, 10, 10);
    def.radius = -1;
    CHECK_THROWS_AS(world.add_trigger(def), std::invalid_argument);
    def.radius = 0;
    def.materials = { id("water") };
    def.at_least = 0;
    CHECK_THROWS_AS(world.add_trigger(def), std::invalid_argument);
    def.at_least = 1;
    def.materials = { static_cast<mote::MaterialId>(materials().size()) };
    CHECK_THROWS_AS(world.add_trigger(def), std::out_of_range);
    CHECK(world.trigger_count() == 0);
}
