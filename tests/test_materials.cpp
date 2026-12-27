#include <mote/materials.h>
#include <mote/world.h>

#include <catch2/catch_test_macros.hpp>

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

TEST_CASE("The standard materials are the seven of milestone 1, with embers, smoke and steam")
{
    const mote::Materials materials = mote::standard_materials();
    for (const char *name : { "air", "sand", "water", "oil", "stone", "wood", "acid", "fire",
                              "embers", "smoke", "steam" })
        CHECK(materials.contains(name));
    CHECK(materials.size() == 11);
}
