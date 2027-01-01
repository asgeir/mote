// What reading a save or a world's file checks (design 0069): a whole file is read, and one
// broken in any one way is refused, with a message naming what, and never read past.

#include "base/bytes.h"
#include "scripting/save_file.h"
#include "world/saved_file.h"
#include "world/world_access.h"
#include "world/world_impl.h"

#include <mote/figures.h>
#include <mote/world.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

using Catch::Matchers::ContainsSubstring;
using mote::World;
using mote::WorldAccess;

namespace {

const mote::Materials &materials()
{
    static const mote::Materials all = mote::standard_materials();
    return all;
}

mote::MaterialId id(const char *name)
{
    return materials().id(name);
}

/// A figure of 6 × 16 cells of stone, standing.
mote::FigureDef figure()
{
    mote::FigureDef def;
    def.width = 6;
    def.height = 16;
    def.frames = { { "stand", std::vector<mote::MaterialId>(std::size_t{ 6 } * 16, id("stone")) } };
    def.animations = { { .name = "stand", .frames = { { .frame = "stand" } } } };
    return def;
}

/// A world with something of each kind the checks look at: a box, a character with a
/// figure, a light and a backdrop. Ticked, so the chunks are awake.
World &world()
{
    static World w = [] {
        World made(materials(), 1, 1, 1);
        made.fill_rect(0, 50, 63, 63, id("stone"));
        made.spawn_box(20, 30, 6, 6, id("wood"));
        made.define_figure("p", figure());
        mote::CharacterDef def;
        def.material = id("stone");
        def.width = 6;
        def.height = 16;
        def.step = 4;
        def.figure = "p";
        made.spawn_character(45, 49, def);
        made.add_light({ .x = 10, .y = 10, .radius = 20 });
        mote::Backdrop backdrop;
        backdrop.image = "sky";
        made.set_backdrops({ backdrop });
        for (int i = 0; i < 5; ++i)
            made.step();
        return made;
    }();
    return w;
}

/// With MOTE_FUZZ_CORPUS set to a folder, each file a test makes is written there too, as
/// the fuzz target's corpus (tests/fuzz/corpus): `kind-N.world`.
void keep_for_fuzzing(const std::vector<std::byte> &bytes, const char *kind)
{
    const char *folder = std::getenv("MOTE_FUZZ_CORPUS"); // NOLINT(concurrency-mt-unsafe)
    if (folder == nullptr)
        return;
    static int n = 0;
    std::ofstream out(std::filesystem::path(folder)
                              / (std::string(kind) + "-" + std::to_string(++n) + ".world"),
                      std::ios::binary);
    out.write(reinterpret_cast<const char *>(bytes.data()),
              static_cast<std::streamsize>(bytes.size()));
}

/// What reading the world's file says, after `change` broke it: "read", or the error.
template <typename F>
std::string read_after(const F &change)
{
    World::Saved saved = world().save();
    change(WorldAccess::data(saved));
    const std::vector<std::byte> bytes = mote::encode_world({ }, world().seed(), world().tick(), 1,
                                                            saved, world().materials(), { });
    keep_for_fuzzing(bytes, "world");
    try {
        mote::decode_save(bytes, world());
        return "read";
    } catch (const std::runtime_error &e) {
        return e.what();
    }
}

template <typename D>
mote::detail::SavedBody &box(D &d)
{
    for (auto &b : d.bodies) {
        if (!b.character)
            return b;
    }
    FAIL("no box");
    return d.bodies.front();
}

template <typename D>
mote::detail::SavedBody &character(D &d)
{
    for (auto &b : d.bodies) {
        if (b.character)
            return b;
    }
    FAIL("no character");
    return d.bodies.front();
}

} // namespace

TEST_CASE("a whole world's file is read, and a whole save", "[saves][files]")
{
    REQUIRE(world().body_count() == 2);
    CHECK(read_after([](auto &) { }) == "read");
    mote::SaveData save;
    save.world = world().save();
    save.worlds.emplace("kept", world().save());
    const std::vector<std::byte> bytes = mote::encode_save(save, world().materials());
    keep_for_fuzzing(bytes, "save");
    CHECK(mote::decode_save(bytes, world()).worlds.size() == 1);
}

TEST_CASE("a chunk's rectangle outside its chunk is refused", "[saves][files]")
{
    CHECK_THAT(read_after([](auto &d) { d.chunks[0].first = { 0, 0, 100, 10 }; }),
               ContainsSubstring("chunk 0's rectangle outside it"));
    CHECK_THAT(read_after([](auto &d) { d.chunks[0].second = { 10, 10, 20, -5 }; }),
               ContainsSubstring("chunk 0's rectangle outside it"));
}

TEST_CASE("a body whose size, stamps or place don't agree with it is refused", "[saves][files]")
{
    CHECK_THAT(read_after([](auto &d) { box(d).cells.pop_back(); }),
               ContainsSubstring("whose cells aren't its size"));
    CHECK_THAT(read_after([](auto &d) {
                   auto &b = box(d);
                   b.width = 2000;
                   b.cells.resize(2000 * static_cast<std::size_t>(b.height));
               }),
               ContainsSubstring("of 2000 by"));
    CHECK_THAT(read_after([](auto &d) { box(d).stamped.front().world = 1 << 30; }),
               ContainsSubstring("stamped outside the world or itself"));
    CHECK_THAT(read_after([](auto &d) { box(d).stamped.front().local = -1; }),
               ContainsSubstring("stamped outside the world or itself"));
    CHECK_THAT(read_after([](auto &d) { mote::detail::set_slot(box(d).cells[0], 1 << 20); }),
               ContainsSubstring("of cells no body may have"));
    // Found by fuzzing: a body's cell of sand, which the grid moved, writing its speed into
    // the bytes that name its body, so that it named a body past the world's bodies.
    CHECK_THAT(read_after([](auto &d) { box(d).cells[0].material = id("sand"); }),
               ContainsSubstring("of cells no body may have"));
    CHECK_THAT(read_after([](auto &d) {
                   for (auto &cell : box(d).cells)
                       cell.material = 0;
               }),
               ContainsSubstring("of no cells"));
    CHECK_THAT(read_after([](auto &d) { box(d).was.push_back(-3); }),
               ContainsSubstring("was outside the world"));
    CHECK_THAT(
            read_after([](auto &d) { box(d).where.p.x = std::numeric_limits<float>::quiet_NaN(); }),
            ContainsSubstring("whose place or speed isn't finite"));
    CHECK_THAT(read_after([](auto &d) { box(d).spin = std::numeric_limits<float>::infinity(); }),
               ContainsSubstring("whose place or speed isn't finite"));
    // Found by fuzzing: a rotation Box2D refuses, as it isn't of length 1.
    CHECK_THAT(read_after([](auto &d) { box(d).where.q = { 3, 0 }; }),
               ContainsSubstring("whose place or speed isn't finite"));
}

TEST_CASE("a body's slot is below the world's cells, and each slot and id is one body's",
          "[saves][files]")
{
    CHECK_THAT(read_after([](auto &d) { box(d).slot = 64 * 64; }),
               ContainsSubstring("a body in slot 4096"));
    CHECK_THAT(read_after([](auto &d) { box(d).slot = 0; }), ContainsSubstring("a body in slot 0"));
    CHECK_THAT(read_after([](auto &d) { box(d).slot = character(d).slot; }),
               ContainsSubstring("two bodies in slot"));
    CHECK_THAT(read_after([](auto &d) { box(d).id = character(d).id; }),
               ContainsSubstring("two bodies with id"));
}

TEST_CASE("a cell naming a body the file hasn't is refused", "[saves][files]")
{
    CHECK_THAT(read_after([](auto &d) { mote::detail::set_slot(d.cells[5], 99); }),
               ContainsSubstring("a cell naming body slot 99, which the file hasn't"));
}

TEST_CASE("a character spawn_character would refuse, or outside its body, is refused",
          "[saves][files]")
{
    CHECK_THAT(read_after([](auto &d) { character(d).character->def.width = 1; }),
               ContainsSubstring("capsule must be at least 2"));
    CHECK_THAT(read_after([](auto &d) { character(d).character->offset_x = 5; }),
               ContainsSubstring("whose capsule is outside it"));
    CHECK_THAT(read_after([](auto &d) {
                   character(d).character->mass.mass = std::numeric_limits<float>::quiet_NaN();
               }),
               ContainsSubstring("whose character's numbers aren't finite"));
    // Found by fuzzing: a mass so small that Box2D's inverse of it was infinite.
    CHECK_THAT(read_after([](auto &d) { character(d).character->mass.mass = 2.4e-41f; }),
               ContainsSubstring("whose mass its capsule couldn't have"));
    CHECK_THAT(read_after([](auto &d) { character(d).character->mass.mass = 1e6f; }),
               ContainsSubstring("whose mass its capsule couldn't have"));
    CHECK_THAT(read_after([](auto &d) { character(d).character->mass.center.y = -1; }),
               ContainsSubstring("whose mass its capsule couldn't have"));
}

TEST_CASE("a character's animation names only what its figure has", "[saves][files]")
{
    const auto animated = [](auto &d) -> mote::detail::Animated & {
        REQUIRE(character(d).character->animated);
        return *character(d).character->animated;
    };
    CHECK(read_after([&](auto &d) { REQUIRE(animated(d).figure); }) == "read");
    CHECK_THAT(read_after([&](auto &d) { animated(d).shown_frame = 7; }),
               ContainsSubstring("animation or frame its figure hasn't"));
    CHECK_THAT(read_after([&](auto &d) { animated(d).animation = 3; }),
               ContainsSubstring("animation or frame its figure hasn't"));
    CHECK_THAT(read_after([&](auto &d) {
                   animated(d).animation = 0;
                   animated(d).step = 4;
               }),
               ContainsSubstring("step its animation hasn't"));
    CHECK_THAT(
            read_after([&](auto &d) { mote::detail::set_slot(animated(d).frames.front()[0], 1); }),
            ContainsSubstring("a character's frame of cells no body may have"));
    CHECK_THAT(read_after([&](auto &d) { animated(d).frames.front()[0].material = id("water"); }),
               ContainsSubstring("a character's frame of cells no body may have"));
    CHECK_THAT(read_after([&](auto &d) { animated(d).frames.front().pop_back(); }),
               ContainsSubstring("frame of another size than its body"));
}

TEST_CASE("particles, lights, backdrops, triggers, effects and projectiles are checked",
          "[saves][files]")
{
    CHECK_THAT(read_after([](auto &d) {
                   mote::detail::Particle p;
                   p.vx = std::numeric_limits<float>::infinity();
                   d.particles.push_back(p);
               }),
               ContainsSubstring("a particle whose place or speed isn't finite"));
    CHECK_THAT(read_after([](auto &d) {
                   mote::detail::Particle p;
                   mote::detail::set_slot(p.cell, 5);
                   d.particles.push_back(p);
               }),
               ContainsSubstring("a particle's cell marked as a body's"));
    CHECK_THAT(read_after([](auto &d) { d.lights.front().light.flicker.size = 0; }),
               ContainsSubstring("a light's flicker needs"));
    CHECK_THAT(read_after([](auto &d) { d.backdrops.front().texel = 0; }),
               ContainsSubstring("texel"));
    CHECK_THAT(read_after([](auto &d) {
                   mote::detail::Trigger t;
                   t.def.radius = -1;
                   d.triggers.emplace(1, t);
               }),
               ContainsSubstring("trigger 1 of a radius below 0"));
    CHECK_THAT(read_after([](auto &d) {
                   mote::detail::Effect e;
                   e.x = std::numeric_limits<float>::quiet_NaN();
                   d.effects.emplace(4, e);
               }),
               ContainsSubstring("effect 4 not finite"));
    CHECK_THAT(read_after([](auto &d) { d.projectiles.emplace_back(); }),
               ContainsSubstring("a projectile with no part"));
    CHECK_THAT(read_after([](auto &d) {
                   const auto part = std::make_shared<mote::ProjectilePart>();
                   part->trail.emplace_back();
                   mote::detail::Projectile p;
                   p.def = part;
                   d.projectiles.push_back(p);
               }),
               ContainsSubstring("a projectile whose trail isn't its part's"));
}

TEST_CASE("a list's count is checked against its items' least size, not a byte each",
          "[saves][files]")
{
    // The world's section by hand, up to its bodies: a count of 500 bodies and 1000 bytes
    // after it. A byte a body, it would pass; a body is far more than 2 bytes.
    mote::detail::ByteWriter out;
    const int width = 64;
    const int height = 64;
    out.put(width);
    out.put(height);
    out.put(static_cast<std::uint32_t>(width * height));
    for (int i = 0; i < width * height; ++i)
        out.put(std::uint64_t{ 0 }); // an air cell
    out.put(std::uint32_t{ 1 });
    for (int i = 0; i < 8; ++i)
        out.put(i % 4 < 2 ? 1 : 0); // two empty rectangles
    out.put(std::uint32_t{ 500 });
    for (int i = 0; i < 1000; ++i)
        out.put(std::uint8_t{ 0 });
    const auto remap = mote::detail::remap(mote::detail::palette_of(materials()), materials());
    keep_for_fuzzing(out.bytes(), "section"); // not a file: the fuzz target refuses it
    mote::detail::ByteReader in(out.bytes());
    CHECK_THROWS_WITH(WorldAccess::read_saved(in, remap, world()),
                      ContainsSubstring("a count of 500 past the end"));
}
