// Effects (design 0040), through the public API.

#include <mote/world.h>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <numbers>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using mote::BodyId;
using mote::EffectDef;
using mote::EffectEvent;
using mote::EffectId;
using mote::EffectPart;
using mote::Materials;
using mote::World;
using Type = mote::EffectEvent::Type;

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

/// A 4 × 4 chunk world of air.
World empty_world()
{
    return { materials(), 4, 4, 1 };
}

EffectPart part(EffectPart::Action action)
{
    EffectPart p;
    p.action = std::move(action);
    return p;
}

EffectDef effect(std::vector<EffectPart> parts)
{
    return EffectDef{ std::move(parts) };
}

/// Marks where it is played with a cell of stone.
void define_marker(World &world)
{
    world.define_effect("marker", effect({ part(mote::SpawnPart{ .material = id("stone") }) }));
}

/// The events of `ticks` ticks, in order, each with the tick it came in.
std::vector<std::pair<std::uint64_t, EffectEvent>> run(World &world, int ticks)
{
    std::vector<std::pair<std::uint64_t, EffectEvent>> events;
    for (int i = 0; i < ticks; ++i) {
        world.step();
        for (const EffectEvent &e : world.effect_events())
            events.emplace_back(world.tick(), e);
    }
    return events;
}

std::size_t air_within(const World &world, int x, int y, int radius)
{
    return world.count(x, y, radius, 0);
}

mote::ProjectilePart bolt(float speed, int lifetime)
{
    mote::ProjectilePart p;
    p.speed = speed;
    p.lifetime = lifetime;
    return p;
}

std::vector<std::uint32_t> colours(const World &world)
{
    std::vector<std::uint32_t> rgba(static_cast<std::size_t>(world.width() * world.height()));
    world.colour(rgba);
    return rgba;
}

std::vector<mote::MaterialId> cells(const World &world)
{
    std::vector<mote::MaterialId> out;
    for (int y = 0; y < world.height(); ++y) {
        for (int x = 0; x < world.width(); ++x)
            out.push_back(world.material_at(x, y));
    }
    return out;
}

} // namespace

TEST_CASE("a blast carves sand to its radius, stone less, and nothing behind a wall harder "
          "than its strength",
          "[effects]")
{
    // D4: each cell costs a ray its material's hardness: sand 2, stone 20.
    const mote::ExplodePart blast{ .radius = 10, .strength = 100 };
    std::size_t carved_sand = 0;
    std::size_t carved_stone = 0;
    for (const char *material : { "sand", "stone" }) {
        World world = empty_world();
        world.fill_rect(98, 98, 158, 158, id(material));
        world.define_effect("blast", effect({ part(blast) }));
        REQUIRE(world.play("blast", { .x = 128.5f, .y = 128.5f }) != EffectId::none);
        world.step();
        (std::string(material) == "sand" ? carved_sand : carved_stone) =
                air_within(world, 128, 128, 10);
    }
    // A disc of radius 10 is 317 cells; strength 100 carves 50 cells of sand, 5 of stone.
    CHECK(carved_sand > 280);
    CHECK(carved_stone > 50);
    CHECK(carved_stone < 120);

    // A wall of three columns of stone, 60 in all, shelters the sand behind it from 40.
    World world = empty_world();
    world.fill_rect(130, 110, 132, 150, id("stone"));
    world.fill_rect(133, 110, 150, 150, id("sand"));
    world.fill_rect(100, 151, 160, 160, id("stone"));
    const std::size_t sand = world.count(id("sand"));
    world.define_effect("blast",
                        effect({ part(mote::ExplodePart{ .radius = 20, .strength = 40 }) }));
    world.play("blast", { .x = 122.5f, .y = 130.5f });
    world.step();
    CHECK(world.count(id("sand")) == sand);
    CHECK(world.material_at(130, 130) == 0); // two columns carved
    CHECK(world.material_at(131, 130) == 0);
    CHECK(world.material_at(132, 130) == id("stone")); // the third holds
}

TEST_CASE("what a blast carves is thrown, left or gone, and what it throws lands", "[effects]")
{
    // D5.
    World world = empty_world();
    world.fill_rect(80, 120, 176, 200, id("sand"));
    world.fill_rect(0, 201, world.width() - 1, world.height() - 1, id("wood"));
    const std::size_t sand = world.count(id("sand"));
    world.define_effect("blast",
                        effect({ part(mote::ExplodePart{ .radius = 12,
                                                         .strength = 100,
                                                         .throw_fraction = 0.5f,
                                                         .throw_speed = 60,
                                                         .leave = id("stone"),
                                                         .leave_chance = 0.2f }) }));
    world.play("blast", { .x = 128.5f, .y = 160.5f });
    world.step();
    const std::size_t carved = sand - world.count(id("sand"));
    const std::size_t thrown = world.particle_count();
    const std::size_t left = world.count(id("stone"));
    INFO("carved " << carved << ", thrown " << thrown << ", left " << left);
    CHECK(carved > 400);
    CHECK(thrown > carved * 4 / 10);
    CHECK(thrown < carved * 6 / 10);
    CHECK(left > carved / 10);
    CHECK(left < carved * 3 / 10);
    const std::size_t after = world.count(id("sand"));
    for (int i = 0; i < 300 && world.particle_count() > 0; ++i)
        world.step();
    CHECK(world.particle_count() == 0);
    INFO("sand after the blast " << after << ", at the end " << world.count(id("sand")));
    CHECK(world.count(id("sand")) == after + thrown); // every grain landed
}

TEST_CASE("a projectile flies as far as its speed and lifetime say, and plays on_end there",
          "[effects]")
{
    World world = empty_world();
    define_marker(world);
    mote::ProjectilePart p = bolt(60, 30); // a cell a tick, for 30 ticks
    p.on_end = "marker";
    world.define_effect("bolt", effect({ part(p) }));
    world.play("bolt", { .x = 20.5f, .y = 100.5f, .vx = 1 });
    run(world, 31); // the marker starts at the end of the tick the bolt ends in
    CHECK(world.material_at(50, 100) == id("stone"));
    CHECK(world.count(id("stone")) == 1);
    CHECK(world.effect_count() == 0);
}

TEST_CASE("a projectile bounces off stone, passes through what it is told to, and plays on_hit "
          "where it hit",
          "[effects]")
{
    SECTION("it hits the wood, or passes through it to the stone")
    {
        for (const bool through : { false, true }) {
            World world = empty_world();
            define_marker(world);
            world.fill_rect(40, 90, 40, 110, id("wood"));
            world.fill_rect(60, 90, 60, 110, id("stone"));
            mote::ProjectilePart p = bolt(120, 60);
            p.on_hit = "marker";
            if (through)
                p.through = { id("wood") };
            world.define_effect("bolt", effect({ part(p) }));
            world.play("bolt", { .x = 20.5f, .y = 100.5f, .vx = 1 });
            const auto events = run(world, 40);
            REQUIRE(events.size() == 3); // the hit, then the bolt's end, then the marker's
            CHECK(events[0].second.type == Type::hit);
            CHECK(events[0].second.material == id(through ? "stone" : "wood"));
            CHECK(events[0].second.x == (through ? 60.5f : 40.5f));
            CHECK(world.material_at(through ? 59 : 39, 100) == id("stone"));
            CHECK(world.count(id("wood")) == 21);
        }
    }
    SECTION("it bounces back from the stone, and ends between it and where it started")
    {
        World world = empty_world();
        define_marker(world);
        world.fill_rect(60, 90, 60, 110, id("stone"));
        mote::ProjectilePart p = bolt(60, 60);
        p.bounces = 1;
        p.bounce = 1;
        p.on_hit = "marker";
        p.on_end = "marker";
        world.define_effect("bolt", effect({ part(p) }));
        world.play("bolt", { .x = 20.5f, .y = 100.5f, .vx = 1 });
        const auto events = run(world, 70);
        for (const auto &[tick, e] : events)
            CHECK(e.type != Type::hit);
        CHECK(world.count(id("stone")) == 21 + 1);
        int marked = -1;
        for (int x = 0; x < 60; ++x) {
            if (world.material_at(x, 100) == id("stone"))
                marked = x;
        }
        CHECK(marked > 20);
        CHECK(marked < 59);
    }
}

TEST_CASE("a projectile hitting a body reports the body", "[effects]")
{
    World world = empty_world();
    world.fill_rect(0, 200, world.width() - 1, world.height() - 1, id("stone"));
    const BodyId box = world.spawn_box(60, 190, 8, 10, id("wood"));
    world.define_effect("bolt", effect({ part(bolt(120, 60)) }));
    world.play("bolt", { .x = 20.5f, .y = 195.5f, .vx = 1 });
    const auto events = run(world, 30);
    REQUIRE(!events.empty());
    CHECK(events[0].second.type == Type::hit);
    CHECK(events[0].second.body == box);
    CHECK(events[0].second.material == id("wood"));
}

TEST_CASE("a projectile misses the body that played it until it has left it", "[effects]")
{
    World world = empty_world();
    const BodyId box = world.spawn_box(20, 96, 8, 8, id("wood"));
    world.fill_rect(60, 90, 60, 110, id("stone"));
    world.define_effect("bolt", effect({ part(bolt(60, 60)) }));
    // From inside the box: it flies out of it, and on to the stone.
    world.play("bolt", { .x = 24.5f, .y = 100.5f, .vx = 1, .by = box });
    const auto events = run(world, 50);
    REQUIRE(!events.empty());
    CHECK(events[0].second.type == Type::hit);
    CHECK(events[0].second.material == id("stone"));
}

TEST_CASE("a trail runs every so many cells along the path", "[effects]")
{
    World world = empty_world();
    mote::ProjectilePart p = bolt(60, 20); // cells 21 to 40
    EffectPart mark = part(mote::SpawnPart{ .material = id("stone") });
    mark.every = 4;
    p.trail = { mark };
    world.define_effect("bolt", effect({ part(p) }));
    world.play("bolt", { .x = 20.5f, .y = 100.5f, .vx = 1 });
    run(world, 25);
    CHECK(world.count(id("stone")) == 5);
    for (const int x : { 24, 28, 32, 36, 40 })
        CHECK(world.material_at(x, 100) == id("stone"));
}

TEST_CASE("a part runs at its tick, then every so many, as many times as it says", "[effects]")
{
    World world = empty_world();
    EffectPart signal = part(mote::SignalPart{ "tick" });
    signal.at = 2;
    signal.every = 3;
    signal.times = 4;
    world.define_effect("clock", effect({ signal }));
    world.play("clock", { .x = 10, .y = 10 });
    const auto events = run(world, 20);
    std::vector<std::uint64_t> ticks;
    for (const auto &[tick, e] : events) {
        if (e.type == Type::signal) {
            CHECK(e.signal == "tick");
            CHECK(e.name == "clock");
            ticks.push_back(tick);
        }
    }
    CHECK(ticks == std::vector<std::uint64_t>{ 3, 6, 9, 12 });
    REQUIRE(events.size() == 5);
    CHECK(events.back().second.type == Type::end);
    CHECK(events.back().first == 12);
}

TEST_CASE("the events of a tick are hits and signals as they run, then the ends", "[effects]")
{
    World world = empty_world();
    world.fill_rect(25, 90, 25, 110, id("stone"));
    world.define_effect("shot", effect({ part(mote::SignalPart{ "bang" }), part(bolt(60, 60)) }));
    world.play("shot", { .x = 20.5f, .y = 100.5f, .vx = 1 });
    const auto events = run(world, 10);
    REQUIRE(events.size() == 3);
    CHECK(events[0].second.type == Type::signal);
    CHECK(events[0].first == 1);
    CHECK(events[1].second.type == Type::hit);
    CHECK(events[2].second.type == Type::end);
    CHECK(events[1].first == events[2].first);
}

TEST_CASE("an effect's events say who played it: its hits, signals and end", "[effects]")
{
    World world = empty_world();
    world.fill_rect(25, 90, 25, 110, id("stone"));
    const BodyId caster = world.spawn_box(100, 40, 8, 8, id("wood"));
    world.define_effect("shot", effect({ part(mote::SignalPart{ "bang" }), part(bolt(60, 60)) }));
    world.play("shot", { .x = 20.5f, .y = 100.5f, .vx = 1, .by = caster });
    const auto played = run(world, 10);
    REQUIRE(played.size() == 3);
    for (const auto &[tick, e] : played)
        CHECK(e.by == caster);

    // Played by no one: none.
    world.play("shot", { .x = 20.5f, .y = 100.5f, .vx = 1 });
    const auto unplayed = run(world, 10);
    REQUIRE(unplayed.size() == 3);
    for (const auto &[tick, e] : unplayed)
        CHECK(e.by == BodyId::none);
}

TEST_CASE("an effect's parts play other effects, fanned round its direction", "[effects]")
{
    World world = empty_world();
    define_marker(world);
    mote::ProjectilePart p = bolt(60, 10);
    p.on_end = "marker";
    world.define_effect("bolt", effect({ part(p) }));
    world.define_effect(
            "burst",
            effect({ part(mote::PlayPart{
                    .name = "bolt", .count = 3, .spread = std::numbers::pi_v<float> }) }));
    world.play("burst", { .x = 100.5f, .y = 100.5f, .vy = -1 }); // upwards
    run(world, 14);
    // Up, and to either side: left and right of the start, and above it.
    CHECK(world.count(id("stone")) == 3);
    CHECK(world.material_at(100, 90) == id("stone"));
    CHECK(world.material_at(90, 100) == id("stone"));
    CHECK(world.material_at(110, 100) == id("stone"));
}

TEST_CASE("a blast pushes a body away from it", "[effects]")
{
    World world = empty_world();
    world.fill_rect(0, 200, world.width() - 1, world.height() - 1, id("stone"));
    const BodyId box = world.spawn_box(110, 190, 10, 10, id("wood"));
    run(world, 30); // settled
    world.define_effect(
            "blast",
            effect({ part(mote::ExplodePart{ .radius = 20, .strength = 0, .push = 60 }) }));
    world.play("blast", { .x = 106.5f, .y = 195.5f }); // 9 cells from the box's centre
    world.step();
    REQUIRE(world.body(box));
    INFO("vx " << world.body(box)->vx << ", vy " << world.body(box)->vy);
    CHECK(world.body(box)->vx > 15); // about 60 × (1 − 9 / 20) = 33, less the floor's friction
    CHECK(world.body(box)->cells == 100); // strength 0 carves nothing
}

TEST_CASE("an effect's light shines for its ticks, fading, and the effect ends with it",
          "[effects]")
{
    World world = empty_world();
    world.define_effect("flash", effect({ part(mote::LightPart{ .radius = 30, .ticks = 4 }) }));
    world.play("flash", { .x = 50, .y = 50 });
    world.step();
    CHECK(world.light_count() == 1);
    CHECK(world.effect_count() == 1);
    const auto events = run(world, 4);
    CHECK(world.light_count() == 0);
    REQUIRE(events.size() == 1);
    CHECK(events[0].second.type == Type::end);
    CHECK(events[0].first == 4);
}

TEST_CASE("a saved world keeps the effects in flight, and they go on the same", "[effects]")
{
    World world = empty_world();
    mote::ProjectilePart p = bolt(90, 120);
    p.gravity = 0.2f;
    p.bounces = 3;
    // Nothing drawn at random: a load doesn't rewind the tick, which the draws depend on.
    p.trail = { part(mote::SpawnPart{ .material = id("stone") }) };
    p.light = { .colour = { 1, 0.5f, 0.2f }, .radius = 20 };
    world.fill_rect(0, 200, world.width() - 1, world.height() - 1, id("wood"));
    world.define_effect("lob", effect({ part(p) }));
    world.play("lob", { .x = 20.5f, .y = 100.5f, .vx = 1, .vy = -0.5f });
    run(world, 10);
    REQUIRE(world.projectile_count() == 1);
    const World::Saved saved = world.save();
    const auto events = run(world, 60);
    const auto first = cells(world);
    REQUIRE(world.projectile_count() == 1);

    world.load(saved);
    CHECK(world.projectile_count() == 1);
    CHECK(world.effect_count() == 1);
    CHECK(world.light_count() == 1); // the bolt's own
    const auto again = run(world, 60);
    CHECK(cells(world) == first);
    CHECK(again.size() == events.size());
}

TEST_CASE("an effect defined again goes on as the new definition says; a stopped one ends",
          "[effects]")
{
    World world = empty_world();
    EffectPart tick = part(mote::SignalPart{ "a" });
    tick.every = 1;
    tick.times = 0; // until stopped
    world.define_effect("pulse", effect({ tick }));
    const EffectId pulse = world.play("pulse", { });
    auto events = run(world, 2);
    REQUIRE(events.size() == 2);
    CHECK(events[1].second.signal == "a");
    std::get<mote::SignalPart>(tick.action).name = "b";
    world.define_effect("pulse", effect({ tick }));
    events = run(world, 1);
    REQUIRE(events.size() == 1);
    CHECK(events[0].second.signal == "b");
    CHECK(world.effect(pulse)->age == 3);
    CHECK(world.stop_effect(pulse));
    CHECK(run(world, 3).empty());
    CHECK_FALSE(world.effect(pulse));
    CHECK_FALSE(world.stop_effect(pulse));
}

TEST_CASE("the same plays give the same world", "[effects]")
{
    const auto make = [] {
        World world = empty_world();
        world.fill_rect(60, 120, 200, 200, id("sand"));
        world.fill_rect(0, 201, world.width() - 1, world.height() - 1, id("stone"));
        mote::ExplodePart blast{ .radius = 14,
                                 .strength = 80,
                                 .push = 30,
                                 .throw_fraction = 0.4f,
                                 .leave = id("fire"),
                                 .leave_chance = 0.1f };
        EffectPart smoke =
                part(mote::SpawnPart{ .material = id("smoke"), .radius = 6, .chance = 0.3f });
        smoke.at = 5;
        world.define_effect("blast", effect({ part(blast), smoke }));
        world.play("blast", { .x = 130.5f, .y = 150.5f });
        world.play("blast", { .x = 90.5f, .y = 170.5f });
        for (int i = 0; i < 90; ++i)
            world.step();
        return colours(world);
    };
    CHECK(make() == make());
}

TEST_CASE("a clear ends the effects in flight and keeps the definitions", "[effects]")
{
    World world = empty_world();
    world.define_effect("bolt", effect({ part(bolt(60, 60)) }));
    world.play("bolt", { .x = 10.5f, .y = 10.5f, .vx = 1 });
    run(world, 2);
    world.clear();
    CHECK(world.effect_count() == 0);
    CHECK(world.projectile_count() == 0);
    CHECK(world.effect_def("bolt") != nullptr);
    CHECK(world.effect_names() == std::vector<std::string>{ "bolt" });
}

TEST_CASE("define_effect refuses a part out of range, and play an unknown name", "[effects]")
{
    World world = empty_world();
    CHECK_THROWS_AS(world.define_effect("", { }), std::invalid_argument);
    CHECK_THROWS_AS(world.define_effect("x", effect({ part(mote::ExplodePart{ .radius = -1 }) })),
                    std::invalid_argument);
    CHECK_THROWS_AS(world.define_effect("x", effect({ part(mote::SpawnPart{ .material = 999 }) })),
                    std::out_of_range);
    EffectPart again = part(mote::SignalPart{ "s" });
    again.times = 3;
    CHECK_THROWS_AS(world.define_effect("x", effect({ again })), std::invalid_argument);
    mote::ProjectilePart p = bolt(60, 0);
    CHECK_THROWS_AS(world.define_effect("x", effect({ part(p) })), std::invalid_argument);
    CHECK(world.effect_names().empty());
    CHECK(world.play("nothing", { }) == EffectId::none);
}
