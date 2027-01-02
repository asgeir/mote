// The roguelike (milestone 4, design 0008): its first level, and a player who walks, jumps
// and swims. The game is its Lua scripts; this starts them.
//
//     mote-roguelike [--start dungeon|temple|volcano|city|tower|guild] [--frames N] [--seed S]
//                    [--scripts DIR] [--saves DIR]
//
//     --start S       straight to dungeon 1, the temple, the temple as the fire temple
//                     (design 0081), the lost city, the necromancer's tower or the first
//                     guild, with a new adventurer, as an agent starts through Sonde
//     --frames N      quit after N frames, for a scripted run
//     --seed S        the world's seed (1 by default)
//     --scripts DIR   run the scripts in DIR, not the source folder's
//     --saves DIR     keep the saves and settings in DIR, not the user's own folder
//
// A and D or the arrows walk; Space, W or Up jumps, and in liquid swims up.

#include "materials.h"

#include <mote/game.h>

#include <charconv>
#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {

/// A wrong command line: main() says what, with the usage, and exits with 2.
struct Usage : std::runtime_error
{
    using std::runtime_error::runtime_error;
};

std::uint64_t number(std::string_view option, const char *text, bool allow_zero)
{
    const std::string_view value(text);
    std::uint64_t n = 0;
    const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), n);
    if (error != std::errc() || end != value.data() + value.size() || (n == 0 && !allow_zero)) {
        throw Usage(std::string(option) + " takes a number" + (allow_zero ? "" : " above 0")
                    + ", not \"" + std::string(value) + "\"");
    }
    return n;
}

/// What an option that takes a value is missing, when it comes last.
std::string_view needs(std::string_view option)
{
    if (option == "--scripts" || option == "--saves")
        return " needs a folder";
    if (option == "--start")
        return " needs dungeon, temple, volcano, city, tower or guild";
    return " needs a number";
}

/// Where --start goes: dungeon, temple, volcano, city, tower or guild.
std::string place(std::string_view value)
{
    if (value != "dungeon" && value != "temple" && value != "volcano" && value != "city"
        && value != "tower" && value != "guild") {
        throw Usage("--start takes dungeon, temple, volcano, city, tower or guild, not \""
                    + std::string(value) + "\"");
    }
    return std::string(value);
}

mote::RunConfig parse(int argc, char *const *argv)
{
    // The scripts' source folder, so an edit takes effect at F5 with no build (design
    // 0006, D9).
    mote::RunConfig config{ .title = "Mote roguelike",
                            .name = "mote-roguelike",
                            .scripts = MOTE_ROGUELIKE_SCRIPTS };
    for (int i = 1; i < argc; ++i) {
        const std::string_view option(argv[i]);
        const bool folder = option == "--scripts" || option == "--saves";
        const bool start = option == "--start";
        if (option != "--frames" && option != "--seed" && !folder && !start)
            throw Usage("unknown argument \"" + std::string(option) + "\"");
        if (i + 1 == argc) {
            throw Usage(std::string(option) + std::string(needs(option)));
        }
        if (start) {
            config.args["start"] = place(argv[++i]); // the scripts' args.start (design 0066)
        } else if (option == "--frames") {
            config.frame_limit = number(option, argv[++i], false);
        } else if (option == "--seed") {
            config.seed = number(option, argv[++i], true);
        } else if (option == "--saves") {
            config.saves = argv[++i];
        } else {
            config.scripts = argv[++i];
        }
    }
    return config;
}

/// The game is in its scripts; the engine's hooks have nothing to add yet.
class Roguelike : public mote::Game
{
};

} // namespace

int main(int argc, char *const *argv)
{
    mote::RunConfig config;
    try {
        config = parse(argc, argv);
    } catch (const Usage &problem) {
        (void)std::fprintf(stderr,
                           "mote-roguelike: %s\n"
                           "usage: mote-roguelike [--start "
                           "dungeon|temple|volcano|city|tower|guild] [--frames N] "
                           "[--seed S] [--scripts DIR] [--saves DIR]\n",
                           problem.what());
        return 2;
    }
    Roguelike game;
    return mote::run(game, roguelike::materials(), config);
}
