#pragma once

namespace mote {

/// Whether this build of the engine has Sonde in it (design 0002, D4). With it, mote::run()
/// starts Sonde's server, and agents see the game's loop as the port "game-loop", with
/// the objects sim_stats and world_debug (design 0003, D9).
constexpr bool introspection_available() noexcept
{
#if MOTE_WITH_SONDE
    return true;
#else
    return false;
#endif
}

} // namespace mote
