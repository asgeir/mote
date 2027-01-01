// Input as actions (design 0045): bindings, the tick's edges, gamepads, listening, and the
// scripts' `input`.

#include <mote/input.h>
#include <mote/materials.h>
#include <mote/simulation.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>

using Catch::Matchers::ContainsSubstring;
using Catch::Matchers::WithinAbs;

namespace {

/// A folder with a main.lua, removed at the end of the test.
class Folder
{
public:
    explicit Folder(const std::string &main)
    {
        static std::atomic<int> next = 0;
        m_path = std::filesystem::temp_directory_path()
                / ("mote-input-" + std::to_string(next++) + "-"
                   + std::to_string(reinterpret_cast<std::uintptr_t>(this)));
        std::filesystem::remove_all(m_path);
        std::filesystem::create_directories(m_path);
        std::ofstream(m_path / "main.lua") << main;
    }
    ~Folder() { std::filesystem::remove_all(m_path); }
    Folder(const Folder &) = delete;
    Folder &operator=(const Folder &) = delete;
    const std::filesystem::path &path() const { return m_path; }

private:
    std::filesystem::path m_path;
};

} // namespace

TEST_CASE("a press is seen by the next tick only, and a tap between ticks still counts")
{
    mote::Input input;
    input.define("jump", { .bind = { "key:Space", "pad:south" } });

    input.key("Space", true);
    CHECK_FALSE(input.down("jump")); // not until a tick takes it
    input.take();
    CHECK(input.down("jump"));
    CHECK(input.pressed("jump"));
    input.take(); // a frame's second tick: still down, not pressed again
    CHECK(input.down("jump"));
    CHECK_FALSE(input.pressed("jump"));
    input.key("Space", false);
    input.take();
    CHECK_FALSE(input.down("jump"));
    CHECK(input.released("jump"));
    input.take();
    CHECK_FALSE(input.released("jump"));

    // Down and up again before a tick: pressed and released on it, never down.
    input.pad_button(7, "south", true);
    input.pad_button(7, "south", false);
    input.take();
    CHECK(input.pressed("jump"));
    CHECK(input.released("jump"));
    CHECK_FALSE(input.down("jump"));

    // Held, let go and pressed again between two ticks: pressed again.
    input.key("Space", true);
    input.take();
    input.key("Space", false);
    input.key("Space", true);
    input.take();
    CHECK(input.down("jump"));
    CHECK(input.pressed("jump"));
}

TEST_CASE("a key binding in any case fires for the key SDL names in its own case")
{
    // SDL finds "space" and "left shift", but sends "Space" and "Left Shift".
    mote::Input input;
    input.define("jump", { .bind = { "key:space" } });
    input.define("run", { .bind = { "key:left shift" } });
    input.key("Space", true);
    input.key("Left Shift", true);
    input.take();
    CHECK(input.down("jump"));
    CHECK(input.down("run"));
    CHECK(input.bindings("jump") == std::vector<std::string>{ "key:space" }); // as written
}

TEST_CASE("an axis is read the same from keys and from a stick, past its dead zone")
{
    mote::Input input;
    input.define("walk",
                 { .axis = true, .bind = { "key:A-", "key:D", "pad:left_x", "pad:dpad_left-" } });
    input.define("dive", { .bind = { "key:S", "pad:left_y+" }, .dead_zone = 0.5f });

    input.key("A", true);
    input.take();
    CHECK(input.value("walk") == -1);
    input.key("D", true);
    input.take();
    CHECK(input.value("walk") == 0); // both: as the roguelike did
    input.key("A", false);
    input.key("D", false);

    input.pad_axis(1, "left_x", 0.1f); // inside the dead zone of 0.2
    input.take();
    CHECK(input.value("walk") == 0);
    CHECK_FALSE(input.down("walk"));
    input.pad_axis(1, "left_x", 0.6f); // (0.6 - 0.2) / 0.8
    input.take();
    CHECK_THAT(input.value("walk"), WithinAbs(0.5, 1e-6));
    CHECK(input.pressed("walk"));
    input.pad_axis(1, "left_x", 0);
    input.pad_button(1, "dpad_left", true);
    input.take();
    CHECK(input.value("walk") == -1);

    // Half an axis on a button, with its own dead zone.
    input.pad_axis(1, "left_y", 0.4f);
    input.take();
    CHECK_FALSE(input.down("dive"));
    input.pad_axis(1, "left_y", -0.9f); // up, the other half
    input.take();
    CHECK_FALSE(input.down("dive"));
    input.pad_axis(1, "left_y", 0.9f);
    input.take();
    CHECK(input.down("dive"));
    CHECK(input.value("dive") == 1);
}

TEST_CASE("every gamepad drives the actions, and one that goes lets go of its buttons")
{
    mote::Input input;
    input.define("swing", { .bind = { "pad:west" } });
    input.define("walk", { .axis = true, .bind = { "pad:left_x" } });
    input.pad_added(3, "first");
    input.pad_added(9, "second");
    CHECK(input.pads() == std::vector<std::string>{ "first", "second" });

    input.pad_axis(3, "left_x", 0.6f);
    input.pad_axis(9, "left_x", -1);
    input.pad_button(9, "west", true);
    input.take();
    CHECK(input.value("walk") == -1); // the largest, whichever pad
    CHECK(input.down("swing"));

    input.pad_removed(9);
    input.take();
    CHECK_FALSE(input.down("swing"));
    CHECK(input.released("swing"));
    CHECK_THAT(input.value("walk"), WithinAbs(0.5, 1e-6));
    CHECK(input.pads() == std::vector<std::string>{ "first" });
}

TEST_CASE("a binding that can't be read is refused, saying why")
{
    mote::Input input;
    CHECK_THROWS_WITH(input.define("jump", { .bind = { "Space" } }),
                      ContainsSubstring("a device and a control"));
    CHECK_THROWS_WITH(input.define("jump", { .bind = { "key:Spcae" } }),
                      ContainsSubstring("SDL has no key \"Spcae\""));
    CHECK_THROWS_WITH(input.define("jump", { .bind = { "pad:a" } }),
                      ContainsSubstring("a gamepad has no \"a\""));
    CHECK_THROWS_WITH(input.define("jump", { .bind = { "mouse:4" } }),
                      ContainsSubstring("a mouse button is left"));
    CHECK_THROWS_WITH(input.define("jump", { .bind = { "joy:1" } }),
                      ContainsSubstring("the device is key, mouse or pad"));
    CHECK_THROWS_WITH(input.define("big jump", { }), ContainsSubstring("isn't an action's name"));
    CHECK_THROWS_WITH(input.down("jump"), ContainsSubstring("no action \"jump\""));
    CHECK(mote::Input::readable("key:-")); // the minus key, not a side
    CHECK(mote::Input::readable("pad:right_trigger"));
}

TEST_CASE("listening takes the next input as a binding, and no action sees it")
{
    mote::Input input;
    input.define("jump", { .bind = { "key:Space" } });
    CHECK_FALSE(input.listen().has_value());
    input.key("Space", true);
    input.take();
    CHECK_FALSE(input.down("jump"));
    CHECK(input.listen() == "key:Space");
    input.key("Space", false);

    CHECK_FALSE(input.listen().has_value());
    input.pad_axis(2, "right_x", 0.3f); // not past a half
    CHECK_FALSE(input.listen().has_value());
    input.pad_axis(2, "right_x", -0.8f);
    CHECK(input.listen() == "pad:right_x-");

    CHECK_FALSE(input.listen().has_value());
    input.stop_listening();
    input.key("Space", true);
    input.take();
    CHECK(input.down("jump")); // no longer listening: it reaches the action
}

TEST_CASE("an action held for some ticks, as Sonde's press and push do, comes out as a pad's")
{
    mote::Input input;
    input.define("jump", { .bind = { "key:Space" } });
    input.define("walk", { .axis = true, .bind = { "key:D" } });
    input.hold("jump", 1, 2);
    input.hold("walk", -0.5f, 1);
    input.take();
    CHECK(input.pressed("jump"));
    CHECK(input.value("walk") == -0.5f);
    input.take();
    CHECK(input.down("jump"));
    CHECK_FALSE(input.pressed("jump"));
    CHECK(input.value("walk") == 0);
    input.take();
    CHECK(input.released("jump"));
    CHECK_THROWS_WITH(input.hold("fly", 1, 1), ContainsSubstring("no action \"fly\""));
}

TEST_CASE("the scripts read actions at each tick's start, and their mistakes say what is wrong")
{
    const Folder folder(R"(
input.define({
    jump = { bind = { "key:Space" } },
    walk = { axis = true, bind = { "key:A-", "key:D" }, dead_zone = 0.3 },
})
seen = {}
function on_tick()
    if input.pressed("jump") then seen[#seen + 1] = "jump@" .. world.tick() end
    if input.released("jump") then seen[#seen + 1] = "up@" .. world.tick() end
    walked = input.value("walk")
end
)");
    mote::Simulation simulation(mote::standard_materials(), 2, 2, 1, folder.path());
    REQUIRE(simulation.start());
    simulation.input().key("Space", true);
    simulation.input().key("D", true);
    simulation.step();
    simulation.step(); // a frame of two ticks: pressed on the first only
    simulation.input().key("Space", false);
    simulation.step();
    CHECK(simulation.lua("table.concat(seen, ' ')") == "jump@1 up@3");
    CHECK(simulation.lua("walked") == "1");
    CHECK(simulation.lua("input.down('jump'), input.value('walk')") == "false, 1");

    CHECK(simulation.lua("table.concat(input.bindings('walk'), ' ')") == "key:A- key:D");
    simulation.lua("input.bind('walk', { 'pad:left_x' })");
    CHECK(simulation.lua("table.concat(input.bindings('walk'), ' ')") == "pad:left_x");
    CHECK(simulation.lua("input.listen()") == "nil");
    simulation.input().key("J", true);
    CHECK(simulation.lua("input.listen()") == "key:J");
    CHECK(simulation.lua("#input.pads()") == "0");

    CHECK_THROWS_WITH(simulation.lua("input.pressed('jmup')"),
                      ContainsSubstring("input.pressed: no action \"jmup\""));
    CHECK_THROWS_WITH(simulation.lua("input.define({ fly = { bind = { 'key:Nope' } } })"),
                      ContainsSubstring("SDL has no key \"Nope\""));
    CHECK_THROWS_WITH(simulation.lua("input.define({ fly = { binds = {} } })"),
                      ContainsSubstring("input.define: fly has no field \"binds\""));
    CHECK_THROWS_WITH(simulation.lua("input.bind('jump', 'key:J')"),
                      ContainsSubstring("must be a list of bindings"));
}

TEST_CASE("the pointer is the cell the loop last said the mouse is over, as each tick starts, "
          "or nil off the window")
{
    // Design 0058, D3: the loop says each frame where the mouse points, through that
    // frame's camera; a tick takes it as it takes the actions.
    const Folder folder("function on_tick() seen = input.pointer() end");
    mote::Simulation simulation(mote::standard_materials(), 2, 2, 1, folder.path());
    REQUIRE(simulation.start());
    mote::Input &input = simulation.input();
    CHECK_FALSE(input.pointer().has_value());
    input.point(mote::Pointer{ .x = 12.5f, .y = 40.0f });
    CHECK_FALSE(input.pointer().has_value()); // not until a tick starts
    simulation.step();
    REQUIRE(input.pointer().has_value());
    CHECK_THAT(input.pointer()->x, WithinAbs(12.5, 1e-6));
    CHECK(simulation.lua("seen.x, seen.y") == "12.5, 40");
    // It stays while the loop says so, and goes when the mouse leaves.
    simulation.step();
    CHECK(simulation.lua("seen.x") == "12.5");
    input.point(std::nullopt);
    simulation.step();
    CHECK(simulation.lua("seen") == "nil");
    CHECK_FALSE(input.pointer().has_value());
}
