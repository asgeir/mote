// The run saved on quitting and gone on with on starting (design 0046, D11), through the
// game's own scripts.

#include "game.h"

#include <catch2/catch_test_macros.hpp>

#include <atomic>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <string>

using roguelike::testing::Game;
using roguelike::testing::Player;

namespace {

/// A folder for the saves, removed at the end of the test.
class Folder
{
public:
    Folder()
    {
        static std::atomic<int> next = 0;
        m_path = std::filesystem::temp_directory_path()
                / ("roguelike-saves-" + std::to_string(next++) + "-"
                   + std::to_string(reinterpret_cast<std::uintptr_t>(this)));
        std::filesystem::remove_all(m_path);
        std::filesystem::create_directories(m_path);
    }
    ~Folder() { std::filesystem::remove_all(m_path); }
    Folder(const Folder &) = delete;
    Folder &operator=(const Folder &) = delete;

    const std::filesystem::path &path() const { return m_path; }
    bool has_run() const { return std::filesystem::exists(m_path / "run.save"); }

private:
    std::filesystem::path m_path;
};

void down_the_stairs(Game &game)
{
    game.stairs_to_player();
    game.press("Down");
    game.release("Down");
    game.run(1);
    REQUIRE(game.lua("game.depth") == "1");
}

} // namespace

TEST_CASE("quitting saves the run, and the next start goes on with it", "[roguelike][saves]")
{
    const Folder saves;
    std::string where;
    std::string health;
    {
        Game game(saves.path());
        CHECK(game.lua("game.run") == "1");
        down_the_stairs(game);
        game.lua("game.health = 61 game.gold = 77");
        game.run(60);
        where = game.lua("math.floor(world.character(game.player).x), world.tick()");
        health = game.lua("game.health");
        game.simulation().quit();
        REQUIRE(saves.has_run());
    }
    Game game(saves.path());
    CHECK(game.lua("game.run, game.depth, game.gold") == "1, 1, 77");
    CHECK(game.lua("game.health") == health);
    CHECK(game.lua("math.floor(world.character(game.player).x), world.tick()") == where);
    // The camera and sight follow the player read back, and the first level is kept.
    CHECK(game.lua("camera.follow == game.player, sight.follow == game.player") == "true, true");
    CHECK(game.lua("game.floors[0] ~= nil") == "true");
    game.run(60);
    const Player p = game.player();
    CHECK(p.on_ground);
}

TEST_CASE("a death or a win removes the save, and quitting then saves nothing",
          "[roguelike][saves]")
{
    const Folder saves;
    {
        Game game(saves.path());
        game.simulation().quit();
        REQUIRE(saves.has_run());
    }
    {
        Game game(saves.path());
        game.lua("game.health = 0");
        game.run(1);
        CHECK_FALSE(saves.has_run());
        game.simulation().quit();
        CHECK_FALSE(saves.has_run());
        // R starts the next run, which is saved again on quitting.
        game.press("R");
        game.release("R");
        game.run(1);
        CHECK(game.lua("game.run") == "2");
        game.simulation().quit();
        CHECK(saves.has_run());
    }
    Game game(saves.path());
    CHECK(game.lua("game.run") == "2");
    game.lua("game.won = 100");
    game.run(1);
    CHECK_FALSE(saves.has_run());
}
