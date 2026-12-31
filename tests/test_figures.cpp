// Figures: animated characters (design 0043), through the public API.

#include <mote/world.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <cmath>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

using Catch::Matchers::ContainsSubstring;
using mote::AnimationEvent;
using mote::BodyId;
using mote::CharacterDef;
using mote::CharacterState;
using mote::FigureDef;
using mote::Materials;
using mote::Playback;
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
constexpr int stride = 3;

World world_with_floor()
{
    World world(materials(), 4, 4, 1);
    world.fill_rect(0, floor_y, world.width() - 1, world.height() - 1, id("stone"));
    return world;
}

/// A frame of 8 × 16 cells from rows: f is flesh, w wood (its eye, on its right).
mote::FigureFrame frame(const std::string &name, const std::vector<std::string> &rows)
{
    mote::FigureFrame f{ name, { } };
    for (const std::string &row : rows) {
        for (const char c : row) {
            mote::MaterialId m = 0;
            if (c == 'f') {
                m = id("flesh");
            } else if (c == 'w') {
                m = id("wood");
            }
            f.cells.push_back(m);
        }
    }
    return f;
}

std::vector<std::string> body_rows(const char *legs)
{
    std::vector<std::string> rows(12, " ffffff ");
    rows[2] = " ffffwf ";
    for (int k = 0; k < 4; ++k)
        rows.emplace_back(legs);
    return rows;
}

/// A figure a cell wider each side than the capsule, and as tall: stand, a walk of four
/// frames, jump, fall, swim, and a swing played once with a hit.
FigureDef figure()
{
    FigureDef def;
    def.width = 8;
    def.height = 16;
    def.frames = { frame("stand", body_rows(" ff  ff ")), frame("step1", body_rows("ff    ff")),
                   frame("step2", body_rows("  ff ff ")), frame("step3", body_rows(" ff ff  ")),
                   frame("step4", body_rows(" f    f ")), frame("up", body_rows("  ffff  ")),
                   frame("down", body_rows("f      f")),  frame("swim", body_rows("ff  ff  ")),
                   frame("swing", body_rows(" ff  ff ")) };
    def.frames.back().cells[2 * 8 + 7] = id("flesh"); // its arm out
    def.animations = {
        { .name = "stand", .frames = { { .frame = "stand" } } },
        { .name = "walk",
          .frames = { { .frame = "step1" },
                      { .frame = "step2" },
                      { .frame = "step3" },
                      { .frame = "step4" } },
          .stride = stride },
        { .name = "jump", .frames = { { .frame = "up" } } },
        { .name = "fall", .frames = { { .frame = "down" } } },
        { .name = "swim", .frames = { { .frame = "swim" } } },
        { .name = "attack",
          .frames = { { .frame = "swing" },
                      { .frame = "stand", .ticks = 3, .event = "hit" },
                      { .frame = "swing" } },
          .ticks = 2,
          .play = Playback::once },
    };
    return def;
}

CharacterDef player(const char *with_figure = "")
{
    return { .material = id("flesh"), .figure = with_figure };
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

/// The columns of the world's cells of a material, lowest and highest; none if it has none.
std::optional<std::pair<int, int>> columns(const World &world, const char *material)
{
    std::optional<std::pair<int, int>> found;
    for (int y = 0; y < floor_y; ++y) {
        for (int x = 0; x < world.width(); ++x) {
            if (world.material_at(x, y) != id(material))
                continue;
            if (!found)
                found = { x, x };
            found->first = std::min(found->first, x);
            found->second = std::max(found->second, x);
        }
    }
    return found;
}

} // namespace

TEST_CASE("a figure doesn't change how a character moves", "[figures]")
{
    World plain = world_with_floor();
    World posed = world_with_floor();
    posed.define_figure("p", figure());
    const BodyId a = plain.spawn_character(100, floor_y, player());
    const BodyId b = posed.spawn_character(100, floor_y, player("p"));
    run(plain, 60);
    run(posed, 60);
    for (int tick = 0; tick < 120; ++tick) {
        const float throttle = tick < 60 ? 1.0f : -0.5f;
        const bool jump = tick == 30;
        plain.steer(a, throttle, jump, false);
        posed.steer(b, throttle, jump, false);
        plain.step();
        posed.step();
        CHECK(state(plain, a).x == state(posed, b).x);
        CHECK(state(plain, a).y == state(posed, b).y);
    }
    CHECK(state(plain, a).animation.empty());
    CHECK(state(plain, a).frame.empty());
    CHECK(plain.body(a)->mass == posed.body(b)->mass);
}

TEST_CASE("a figure's frame is its cells, mirrored when it faces left", "[figures]")
{
    World world = world_with_floor();
    world.define_figure("p", figure());
    const BodyId p = world.spawn_character(100, floor_y, player("p"));
    run(world, 60);
    CHECK(state(world, p).facing == 1);
    auto flesh = columns(world, "flesh");
    auto eye = columns(world, "wood");
    REQUIRE(flesh);
    REQUIRE(eye);
    CHECK(flesh->second - flesh->first == 5); // standing: legs and body six wide
    CHECK(eye->first == flesh->second - 1);

    // Steered left, it faces left, and its eye is on its left.
    world.steer(p, -1, false, false);
    run(world, 2);
    world.steer(p, 0, false, false);
    run(world, 60);
    CHECK(state(world, p).facing == -1);
    flesh = columns(world, "flesh");
    eye = columns(world, "wood");
    REQUIRE(flesh);
    REQUIRE(eye);
    CHECK(eye->first == flesh->first + 1);

    // Turned by the game, it faces right again.
    CHECK(world.face(p, 1));
    run(world, 1);
    flesh = columns(world, "flesh");
    eye = columns(world, "wood");
    REQUIRE(eye);
    CHECK(eye->first == flesh->second - 1);
    CHECK_FALSE(world.face(p, 0));
}

TEST_CASE("the engine picks a figure's animation by the character's state", "[figures]")
{
    World world = world_with_floor();
    world.define_figure("p", figure());
    const BodyId p = world.spawn_character(100, floor_y, player("p"));
    run(world, 60);
    CHECK(state(world, p).animation == "stand");
    CHECK(state(world, p).frame == "stand");

    world.steer(p, 1, false, false);
    run(world, 20);
    CHECK(state(world, p).animation == "walk");

    world.steer(p, 0, true, false);
    bool rose = false;
    bool fell = false;
    for (int tick = 0; tick < 120; ++tick) {
        world.step();
        const CharacterState s = state(world, p);
        rose = rose || (s.animation == "jump" && s.vy < 0);
        fell = fell || (rose && s.animation == "fall" && s.vy > 0);
    }
    CHECK(rose);
    CHECK(fell);
    CHECK(state(world, p).animation == "stand");

    // In water up to over its head, it swims.
    world.fill_rect(150, floor_y - 30, 250, floor_y - 1, id("water"));
    const BodyId swimmer = world.spawn_character(200, floor_y - 2, player("p"));
    run(world, 30);
    CHECK(state(world, swimmer).animation == "swim");
}

TEST_CASE("a figure missing an animation uses the next it has", "[figures]")
{
    World world = world_with_floor();
    FigureDef def = figure();
    std::erase_if(def.animations,
                  [](const auto &a) { return a.name == "fall" || a.name == "walk"; });
    world.define_figure("p", def);
    const BodyId p = world.spawn_character(100, floor_y, player("p"));
    run(world, 60);
    world.steer(p, 1, false, false);
    run(world, 20);
    CHECK(state(world, p).animation == "stand"); // no walk
    world.steer(p, 0, true, false);
    world.step();
    CHECK(state(world, p).animation == "jump");
    while (state(world, p).vy <= 0)
        world.step();
    world.step();
    CHECK(state(world, p).animation == "stand"); // falling, with no fall
}

TEST_CASE("a walk's frame goes by the distance walked, at any speed", "[figures]")
{
    for (const float throttle : { 1.0f, 0.4f }) {
        World world = world_with_floor();
        world.define_figure("p", figure());
        const BodyId p = world.spawn_character(100, floor_y, player("p"));
        run(world, 60);
        const float x0 = state(world, p).x;
        const std::vector<std::string> steps = { "step1", "step2", "step3", "step4" };
        int checked = 0;
        world.steer(p, throttle, false, false);
        for (int tick = 0; tick < 90; ++tick) {
            world.step();
            const CharacterState s = state(world, p);
            const float walked = (s.x - x0) / stride;
            const float within = walked - std::floor(walked);
            if (s.animation != "walk" || within < 0.2f || within > 0.8f)
                continue;
            const auto k = static_cast<std::size_t>(std::floor(walked)) % steps.size();
            CHECK(s.frame == steps[k]);
            ++checked;
        }
        CHECK(checked > 10);
    }
}

TEST_CASE("an animation played once ends, with its events, and gives the choice back", "[figures]")
{
    World world = world_with_floor();
    world.define_figure("p", figure());
    const BodyId p = world.spawn_character(100, floor_y, player("p"));
    run(world, 60);
    CHECK_FALSE(world.animate(p, "dance"));
    REQUIRE(world.animate(p, "attack"));
    CHECK(state(world, p).animation == "attack");
    std::vector<std::string> frames;
    int hits = 0;
    int ends = 0;
    for (int tick = 0; tick < 20; ++tick) {
        world.step();
        frames.push_back(state(world, p).frame);
        for (const AnimationEvent &e : world.animation_events()) {
            CHECK(e.body == p);
            CHECK(e.animation == "attack");
            hits += e.type == AnimationEvent::Type::event && e.event == "hit" ? 1 : 0;
            ends += e.type == AnimationEvent::Type::end ? 1 : 0;
        }
    }
    CHECK(hits == 1);
    CHECK(ends == 1);
    // Two ticks of swing, three of the hit, two of swing, then standing again.
    const std::vector<std::string> expected = { "swing", "swing", "stand", "stand",
                                                "stand", "swing", "swing", "stand" };
    CHECK(std::vector<std::string>(frames.begin(), frames.begin() + 8) == expected);
    CHECK(state(world, p).animation == "stand");

    // A looping one plays until it is given back.
    REQUIRE(world.animate(p, "swim"));
    run(world, 30);
    CHECK(state(world, p).animation == "swim");
    REQUIRE(world.animate(p, ""));
    run(world, 1);
    CHECK(state(world, p).animation == "stand");
}

TEST_CASE("figures are checked", "[figures]")
{
    World world = world_with_floor();
    const auto refused = [&world](FigureDef def, const char *why) {
        CHECK_THROWS_WITH(world.define_figure("bad", std::move(def)), ContainsSubstring(why));
    };
    FigureDef def = figure();
    def.frames[1].cells.pop_back();
    refused(def, R"(frame "step1" has 127 cells, not 8 by 16)");
    def = figure();
    def.frames[0].cells.assign(def.frames[0].cells.size(), 0);
    refused(def, R"(frame "stand" has no cells)");
    def = figure();
    def.frames[0].cells[0] = id("water");
    refused(def, "a figure's cells must be solid, and water isn't");
    def = figure();
    def.animations.erase(def.animations.begin());
    refused(def, R"(has no "stand" animation)");
    def = figure();
    def.animations[0].frames[0].frame = "sit";
    refused(def, R"(animation "stand" names no frame "sit")");
    def = figure();
    def.frames[2].name = "stand";
    refused(def, R"(has two frames named "stand")");
    def = figure();
    def.animations[1].stride = std::nanf("");
    refused(def, "must have a stride of 0 or more");
    CHECK_THROWS_AS(world.define_figure("", figure()), std::invalid_argument);
    CHECK(world.figure_names().empty());

    // A character's figure must be known, and mirror about its capsule's middle.
    CHECK_THROWS_WITH(world.spawn_character(100, floor_y, player("nobody")),
                      ContainsSubstring(R"(no figure "nobody")"));
    def = figure();
    def.width = 7;
    for (mote::FigureFrame &f : def.frames) {
        std::vector<mote::MaterialId> cells;
        for (std::size_t k = 0; k < f.cells.size(); ++k) {
            if (k % 8 != 7)
                cells.push_back(f.cells[k]);
        }
        f.cells = cells;
    }
    world.define_figure("odd", def);
    CHECK_THROWS_WITH(world.spawn_character(100, floor_y, player("odd")),
                      ContainsSubstring("both be odd or both even"));
}

TEST_CASE("a save keeps a character's animation, and a replay plays the same frames", "[figures]")
{
    World world = world_with_floor();
    world.define_figure("p", figure());
    const BodyId p = world.spawn_character(100, floor_y, player("p"));
    run(world, 60);
    world.steer(p, -1, false, false);
    run(world, 10);
    const World::Saved saved = world.save();
    const CharacterState before = state(world, p);

    const auto replay = [&world, p] {
        std::vector<std::string> frames;
        for (int tick = 0; tick < 60; ++tick) {
            world.steer(p, tick < 30 ? -1.0f : 1.0f, tick == 40, false);
            world.step();
            frames.push_back(state(world, p).frame + " " + std::to_string(state(world, p).facing));
        }
        return frames;
    };
    const std::vector<std::string> first = replay();
    world.load(saved);
    const CharacterState after = state(world, p);
    CHECK(after.animation == before.animation);
    CHECK(after.frame == before.frame);
    CHECK(after.facing == -1);
    World plain = world_with_floor();
    const BodyId q = plain.spawn_character(100, floor_y, player());
    CHECK(world.body(p)->mass == plain.body(q)->mass); // its capsule's, after a load too
    CHECK(replay() == first);
}

TEST_CASE("a figure doesn't change how deep a character floats", "[figures]")
{
    // Its frame holds fewer cells than its capsule, whose mass it keeps: unscaled, their
    // buoyancy floated it lower (design 0043, implementation notes).
    World plain = world_with_floor();
    World posed = world_with_floor();
    posed.define_figure("p", figure());
    for (World *w : { &plain, &posed }) {
        w->fill_rect(0, floor_y - 100, w->width() - 1, floor_y - 1, id("water"));
        run(*w, 60);
    }
    const BodyId a = plain.spawn_character(100, floor_y - 50, player());
    const BodyId b = posed.spawn_character(100, floor_y - 50, player("p"));
    run(plain, 600);
    run(posed, 600);
    INFO("without a figure at " << state(plain, a).y << ", with one at " << state(posed, b).y);
    CHECK(state(plain, a).y < floor_y - 90); // afloat
    CHECK(std::fabs(state(plain, a).y - state(posed, b).y) < 0.25f);
}

TEST_CASE("a still character jumps straight up, however lopsided its figure", "[figures]")
{
    // A frame's cells have no shape: only the capsule collides, and swapping frames moves
    // nothing. Its jump and fall frames here lean all to one side, facing either way.
    FigureDef lopsided = figure();
    lopsided.frames[5] = frame("up", body_rows("    ffff"));
    lopsided.frames[6] = frame("down", body_rows("ffff    "));
    for (const int facing : { 1, -1 }) {
        World world = world_with_floor();
        world.define_figure("p", lopsided);
        const BodyId p = world.spawn_character(100, floor_y, player("p"));
        world.face(p, facing);
        run(world, 60);
        const float x = state(world, p).x;
        world.steer(p, 0, true, false);
        bool rose = false;
        bool fell = false;
        for (int tick = 0; tick < 90; ++tick) {
            world.step();
            const CharacterState s = state(world, p);
            rose = rose || s.frame == "up";
            fell = fell || s.frame == "down";
            INFO("facing " << facing << ", tick " << tick << ": " << s.frame);
            CHECK(std::fabs(s.vx) < 0.01f);
            CHECK(std::fabs(s.x - x) < 0.01f);
        }
        CHECK(rose);
        CHECK(fell);
        CHECK(state(world, p).on_ground);
    }
}

namespace {

/// The figure, with one material in place of another: the same character in other clothes.
FigureDef recoloured(const char *from, const char *to)
{
    FigureDef def = figure();
    for (mote::FigureFrame &f : def.frames) {
        for (mote::MaterialId &m : f.cells) {
            if (m == id(from))
                m = id(to);
        }
    }
    return def;
}

} // namespace

TEST_CASE("a character's figure can be changed, going on with its animation", "[figures]")
{
    World world = world_with_floor();
    world.define_figure("p", figure());
    world.define_figure("q", recoloured("wood", "stone"));
    const BodyId p = world.spawn_character(100, floor_y, player("p"));
    run(world, 60);
    CHECK(state(world, p).figure == "p");
    CHECK(columns(world, "wood"));
    REQUIRE(world.animate(p, "attack"));
    run(world, 1);
    const float mass = world.body(p)->mass;
    const auto wood = columns(world, "wood");
    REQUIRE(wood);

    REQUIRE(world.set_figure(p, "q"));
    CHECK(state(world, p).figure == "q");
    CHECK(state(world, p).animation == "attack");
    CHECK(state(world, p).frame == "swing");
    // Its cells are the new figure's at once, before the next tick.
    CHECK_FALSE(columns(world, "wood"));
    CHECK(columns(world, "stone") == wood); // its eye, where it was
    CHECK(world.body(p)->mass == mass);

    // The swing ends as it would have, and the engine's choice comes back.
    std::vector<std::string> events;
    for (int tick = 0; tick < 20; ++tick) {
        world.step();
        for (const AnimationEvent &e : world.animation_events())
            events.push_back(e.type == AnimationEvent::Type::end ? "end" : e.event);
    }
    CHECK(events == std::vector<std::string>{ "hit", "end" });
    CHECK(state(world, p).animation == "stand");

    // A save keeps the figure it was given.
    const World::Saved saved = world.save();
    REQUIRE(world.set_figure(p, "p"));
    world.load(saved);
    CHECK(state(world, p).figure == "q");
    CHECK_FALSE(columns(world, "wood"));
    CHECK(columns(world, "stone"));
}

TEST_CASE("a character's figure can be taken away, and one that doesn't fit is refused",
          "[figures]")
{
    World world = world_with_floor();
    world.define_figure("p", figure());
    FigureDef wide = figure();
    wide.width = 10;
    for (mote::FigureFrame &f : wide.frames) {
        std::vector<mote::MaterialId> cells;
        for (std::size_t k = 0; k < f.cells.size(); ++k) {
            if (k % 8 == 0)
                cells.push_back(0);
            cells.push_back(f.cells[k]);
            if (k % 8 == 7)
                cells.push_back(0);
        }
        f.cells = std::move(cells);
    }
    world.define_figure("wide", std::move(wide));
    const BodyId p = world.spawn_character(100, floor_y, player("p"));
    run(world, 60);

    CHECK_FALSE(world.set_figure(p, "wide")); // wider than the box it was made with
    CHECK_FALSE(world.set_figure(p, "none"));
    CHECK_FALSE(world.set_figure(BodyId{ 999 }, "p"));
    CHECK(state(world, p).figure == "p");

    REQUIRE(world.set_figure(p, ""));
    CHECK(state(world, p).figure.empty());
    CHECK(state(world, p).animation.empty());
    CHECK_FALSE(columns(world, "wood"));
    const auto flesh = columns(world, "flesh");
    REQUIRE(flesh);
    CHECK(flesh->second - flesh->first == 5); // its capsule's six cells
    // It stands where it stood, and still walks.
    world.steer(p, 1, false, false);
    run(world, 30);
    CHECK(state(world, p).x > 101);
    CHECK(state(world, p).on_ground);

    // Without a figure, it can have one again.
    REQUIRE(world.set_figure(p, "p"));
    CHECK(columns(world, "wood"));
}
