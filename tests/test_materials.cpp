#include <mote/materials.h>
#include <mote/world.h>

#include <catch2/catch_test_macros.hpp>

#include <limits>
#include <stdexcept>

TEST_CASE("Materials start with air, at id 0")
{
    const mote::Materials materials;
    REQUIRE(materials.size() == 1);
    CHECK(materials.id("air") == 0);
    CHECK(materials[0].state == mote::State::gas);
}

TEST_CASE("Materials get ids in the order they are added, and names are unique")
{
    mote::Materials materials;
    CHECK(materials.add({ .name = "sand", .state = mote::State::powder }) == 1);
    CHECK(materials.add({ .name = "rock" }) == 2);
    CHECK(materials.id("rock") == 2);
    CHECK_THROWS_AS(materials.add({ .name = "sand" }), std::invalid_argument);
    CHECK_THROWS_AS(materials.id("lava"), std::out_of_range);
    CHECK_THROWS_AS(materials[3], std::out_of_range);
}

TEST_CASE("A material needs a colour")
{
    mote::Materials materials;
    CHECK_THROWS_AS(materials.add({ .name = "glass", .colours = { } }), std::invalid_argument);
}

TEST_CASE("A material's haze is from 0 to 1")
{
    // Design 0021, D4.
    mote::Materials materials;
    CHECK_THROWS_AS(materials.add({ .name = "fog", .state = mote::State::gas, .haze = -0.1f }),
                    std::invalid_argument);
    CHECK_THROWS_AS(materials.add({ .name = "fog", .state = mote::State::gas, .haze = 1.5f }),
                    std::invalid_argument);
    materials.add({ .name = "fog", .state = mote::State::gas, .haze = 0.6f });
    CHECK(materials.contains("fog"));
}

TEST_CASE("A gas's rise and drift are from 0 to 1")
{
    // Design 0022, D4.
    mote::Materials materials;
    CHECK_THROWS_AS(materials.add({ .name = "fog", .state = mote::State::gas, .rise = -0.1f }),
                    std::invalid_argument);
    CHECK_THROWS_AS(materials.add({ .name = "fog", .state = mote::State::gas, .drift = 1.5f }),
                    std::invalid_argument);
    materials.add({ .name = "fog", .state = mote::State::gas, .rise = 0.5f, .drift = 0 });
    CHECK(materials.contains("fog"));
}

TEST_CASE("A material's ageing is above 0 and at most 1")
{
    // Design 0037, D2: 0 would keep a cell, and its chunk, alive for ever.
    mote::Materials materials;
    CHECK_THROWS_AS(materials.add({ .name = "fog", .state = mote::State::gas, .ageing = 0 }),
                    std::invalid_argument);
    CHECK_THROWS_AS(materials.add({ .name = "fog", .state = mote::State::gas, .ageing = 1.5f }),
                    std::invalid_argument);
    CHECK_THROWS_AS(materials.add({ .name = "fog",
                                    .state = mote::State::gas,
                                    .ageing = std::numeric_limits<float>::quiet_NaN() }),
                    std::invalid_argument);
    materials.add({ .name = "fog", .state = mote::State::gas, .lifetime = 100, .ageing = 0.25f });
    CHECK(materials.contains("fog"));
}

TEST_CASE("A powder's friction is from 0 to 1")
{
    // Design 0034, D4.
    mote::Materials materials;
    for (const float friction : { -0.1f, 1.5f, std::numeric_limits<float>::quiet_NaN() }) {
        CHECK_THROWS_AS(
                materials.add(
                        { .name = "gravel", .state = mote::State::powder, .friction = friction }),
                std::invalid_argument);
    }
    materials.add({ .name = "gravel", .state = mote::State::powder, .friction = 0.4f });
    CHECK(materials.contains("gravel"));
}

TEST_CASE("A flame needs two colours or more, finite and not negative, and a lifetime")
{
    // Design 0027, D6.
    mote::Materials materials;
    const mote::Flame two{ .colours = { { 2, 1, 0 }, { 0, 0, 0 } } };
    CHECK_THROWS_AS(materials.add({ .name = "fire",
                                    .lifetime = 10,
                                    .flame = mote::Flame{ .colours = { { 2, 1, 0 } } } }),
                    std::invalid_argument);
    CHECK_THROWS_AS(
            materials.add({ .name = "fire",
                            .lifetime = 10,
                            .flame = mote::Flame{ .colours = { { 2, 1, 0 }, { -1, 0, 0 } } } }),
            std::invalid_argument);
    CHECK_THROWS_AS(
            materials.add(
                    { .name = "fire",
                      .lifetime = 10,
                      .flame = mote::Flame{ .colours = { { std::numeric_limits<float>::quiet_NaN(),
                                                           1, 0 },
                                                         { 0, 0, 0 } } } }),
            std::invalid_argument);
    CHECK_THROWS_AS(materials.add({ .name = "fire", .flame = two }), std::invalid_argument);
    materials.add({ .name = "fire", .lifetime = 10, .flame = two });
    CHECK(materials.contains("fire"));
}

TEST_CASE("A world refuses names that aren't materials")
{
    mote::Materials materials;
    materials.add({ .name = "rock" });
    materials.add({ .material = "rock", .neighbour = "lava", .material_becomes = "air" });
    CHECK_THROWS_AS(mote::World(materials, 1, 1, 1), std::out_of_range);

    mote::Materials expiring;
    expiring.add({ .name = "spark", .lifetime = 3, .becomes = "ash" });
    CHECK_THROWS_AS(mote::World(expiring, 1, 1, 1), std::out_of_range);
}

TEST_CASE("The standard materials are the seven of milestone 1, with embers, smoke, steam "
          "and burning oil")
{
    const mote::Materials materials = mote::standard_materials();
    for (const char *name : { "air", "sand", "water", "oil", "stone", "wood", "acid", "fire",
                              "embers", "smoke", "steam", "burning oil" })
        CHECK(materials.contains(name));
    CHECK(materials.size() == 12);
}
