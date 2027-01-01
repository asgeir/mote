// Maths that is the same on every platform (design 0070): the scripts' `math` and `^`
// are Mote's, and one scene of everything ticks to the same world on every platform CI
// builds for, as Box2D's determinism test does for its own.

#include <mote/effects.h>
#include <mote/light.h>
#include <mote/materials.h>
#include <mote/simulation.h>
#include <mote/world.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <algorithm>
#include <atomic>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

using Catch::Matchers::ContainsSubstring;

namespace {

const mote::Materials &standard()
{
    static const mote::Materials materials = mote::standard_materials();
    return materials;
}

mote::MaterialId id(const char *name)
{
    return standard().id(name);
}

/// A folder holding one main.lua, removed at the end of the test.
class Scripts
{
public:
    explicit Scripts(const std::string &main)
    {
        static std::atomic<int> next = 0;
        m_path = std::filesystem::temp_directory_path()
                / ("mote-maths-" + std::to_string(next++) + "-"
                   + std::to_string(reinterpret_cast<std::uintptr_t>(this)));
        std::filesystem::remove_all(m_path);
        std::filesystem::create_directories(m_path);
        std::ofstream(m_path / "main.lua") << main;
    }
    ~Scripts() { std::filesystem::remove_all(m_path); }
    Scripts(const Scripts &) = delete;
    Scripts &operator=(const Scripts &) = delete;

    const std::filesystem::path &path() const { return m_path; }

private:
    std::filesystem::path m_path;
};

/// FNV-1a, 64 bits, over what the scene leaves.
class Hash
{
public:
    void add(std::uint64_t v)
    {
        for (unsigned shift = 0; shift < 64; shift += 8) {
            m_h ^= (v >> shift) & 0xffU;
            m_h *= 0x100000001b3ULL;
        }
    }
    void add(float v) { add(std::uint64_t{ std::bit_cast<std::uint32_t>(v) }); }
    std::uint64_t value() const { return m_h; }

private:
    std::uint64_t m_h = 0xcbf29ce484222325ULL;
};

} // namespace

TEST_CASE("the scripts' math is the same on every platform, and ^ is correctly rounded", "[maths]")
{
    const Scripts scripts("");
    mote::Simulation simulation(standard(), 1, 1, 7, scripts.path());
    REQUIRE(simulation.start());
    // x ^ 2 rounded once is x * x, and x ^ 0.5 is sqrt(x). The C libraries' pow isn't,
    // often enough: with these draws the old engine found 57 wrong on macOS and 36 with
    // glibc on arm64 Linux.
    CHECK(simulation.lua(R"(
        local wrong = 0
        for i = 1, 20000 do
            local x = (math.random() * 2 - 1) * 300
            if x ^ 2 ~= x * x or math.pow(x, 2) ~= x * x then wrong = wrong + 1 end
            if math.abs(x) ^ 0.5 ~= math.sqrt(math.abs(x)) then wrong = wrong + 1 end
        end
        return wrong)")
          == "0");
    CHECK(simulation.lua("math.sin(0), math.cos(0), math.atan2(0, -1) == math.pi, "
                         "math.atan(1) * 4 == math.pi, math.exp(0), math.log(1)")
          == "0, 1, true, true, 1, 0");
    CHECK(simulation.lua("math.log(1024, 2)") == "10");
    CHECK(simulation.lua("math.tan(0), math.sqrt(2) == 2 ^ 0.5") == "0, true");
    for (const char *removed : { "asin", "acos", "log10", "sinh", "cosh", "tanh" }) {
        INFO(removed);
        CHECK_THROWS_WITH(simulation.lua(std::string("math.") + removed + "(0.5)"),
                          ContainsSubstring(std::string("math.") + removed + " isn't offered"));
    }
}

TEST_CASE("one scene of everything ticks to the same world on every platform", "[maths]")
{
    // A script that aims a volley with math.atan2, math.sin and ^ every 25 ticks, and keeps
    // what each of its maths functions gives, exactly, for the hash: a sum would round
    // away a difference in the last bit.
    const Scripts scripts(R"(
        seen = {}
        function on_tick()
            local t = world.tick()
            for k = 1, 8 do
                local x = t * 0.37 + k * 1.9
                seen[#seen + 1] = string.format("%a %a %a %a %a %a %a", math.sin(x), math.cos(x * 3),
                    math.atan2(x, 7 - x), math.exp(x / 400), math.log(x + 1), (x / 13) ^ 1.7,
                    math.tan(x / 9))
            end
            if t % 25 == 0 and t <= 400 then
                local a = math.atan2(math.sin(t / 7), math.cos(t / 11)) + math.random() * 0.2
                world.play("volley", 128.5, 60.5, { angle = a, speed = 40 + (t / 25) ^ 1.5 })
            end
            if t == 150 then world.play("blast", 60.5, 170.5) end
            -- In flight and burning at the end, so the hash sees their floats: the
            -- projectiles' places and the light of the fire.
            if t == 580 then world.spawn_circle(70, 190, 4, "fire") end
            if t == 590 then world.play("volley", 30.5, 50.5, { angle = 0.3, speed = 50 }) end
        end
    )");
    mote::Simulation simulation(standard(), 4, 4, 20270101, scripts.path());
    mote::World &world = simulation.world();

    world.fill_rect(0, 236, 255, 255, id("stone"));
    world.fill_rect(0, 0, 3, 235, id("stone"));
    world.fill_rect(252, 0, 255, 235, id("stone"));
    world.fill_rect(20, 200, 90, 235, id("sand"));
    world.fill_rect(140, 180, 240, 235, id("water"));
    world.fill_rect(100, 150, 130, 235, id("wood"));
    world.spawn_circle(115, 148, 3, id("fire"));
    world.fill_rect(200, 120, 215, 135, id("acid"));
    for (int i = 0; i < 5; ++i) {
        world.spawn_box(30 + 40 * i, 40 + 9 * i, 8 + i, 6, id(i % 2 ? "wood" : "stone"));
        world.spawn_ball(50 + 40 * i, 20 + 7 * i, 3 + i, id("stone"));
    }
    REQUIRE(world.spawn_character(230, 100, { .material = id("stone") }) != mote::BodyId::none);
    world.add_light({ .x = 128, .y = 100, .radius = 80 });
    world.add_light({ .x = 40, .y = 180, .colour = { 0.3f, 0.5f, 1.0f }, .radius = 50 });

    mote::ProjectilePart bolt;
    bolt.speed = 80;
    bolt.lifetime = 60;
    bolt.spread = 0.6f;
    mote::EffectPart shot;
    shot.action = bolt;
    shot.times = 3;
    shot.every = 2;
    world.define_effect("volley", mote::EffectDef{ { shot } });
    mote::EffectPart blast;
    blast.action = mote::ExplodePart{ .radius = 12, .strength = 60, .push = 30 };
    world.define_effect("blast", mote::EffectDef{ { blast } });

    REQUIRE(simulation.start());
    std::size_t most_projectiles = 0;
    for (int i = 0; i < 600; ++i) {
        simulation.step();
        most_projectiles = std::max(most_projectiles, world.projectile_count());
    }
    REQUIRE(simulation.script_status().errors == 0);
    REQUIRE(most_projectiles >= 3); // the volleys flew

    // The world's file holds every float at full precision: the projectiles', the
    // particles', the bodies' and the lights'. From its world section on, past the header,
    // which holds Mote's version.
    const std::filesystem::path saves = scripts.path() / "saves";
    simulation.set_saves_folder(saves);
    REQUIRE(simulation.lua("saves.write_world('scene')") == "scene.1, nil");
    std::ifstream file(saves / "scene.1.world", std::ios::binary);
    const std::string bytes((std::istreambuf_iterator<char>(file)),
                            std::istreambuf_iterator<char>());
    const std::size_t from = bytes.find("WRLD");
    REQUIRE(from != std::string::npos);

    Hash hash;
    for (std::size_t i = from; i < bytes.size(); ++i)
        hash.add(std::uint64_t{ static_cast<unsigned char>(bytes[i]) });
    const std::string seen = simulation.lua("table.concat(seen, ' ')");
    REQUIRE(seen.starts_with("0x"));
    for (const char c : seen)
        hash.add(std::uint64_t{ static_cast<unsigned char>(c) });
    std::vector<std::uint32_t> rgba(static_cast<std::size_t>(world.width() * world.height()));
    world.colour(rgba);
    for (const std::uint32_t c : rgba)
        hash.add(std::uint64_t{ c });
    world.for_each_body([&](mote::BodyId body, const mote::BodyState &s) {
        hash.add(static_cast<std::uint64_t>(body));
        hash.add(s.x);
        hash.add(s.y);
        hash.add(s.angle);
        hash.add(static_cast<std::uint64_t>(s.cells));
    });
    for (int y = 0; y < world.height(); ++y) {
        for (int x = 0; x < world.width(); ++x) {
            const mote::LightAt l = world.light_at(x, y);
            hash.add(l.colour.r);
            hash.add(l.colour.g);
            hash.add(l.colour.b);
        }
    }
    hash.add(static_cast<std::uint64_t>(world.body_count()));
    hash.add(static_cast<std::uint64_t>(world.particle_count()));

    // A change to the simulation that changes the scene on purpose writes the new value
    // here: the test prints it.
    constexpr std::uint64_t expected = 0x37d068edd1378004ULL;
    if (hash.value() != expected)
        std::printf("the scene's hash: 0x%016llx\n", static_cast<unsigned long long>(hash.value()));
    CHECK(hash.value() == expected);
}
