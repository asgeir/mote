#pragma once

#include <cstdint>
#include <functional>

namespace mote {

/// What the loop's controls share: the engine's panel, and Sonde's sim_stats.
struct LoopState
{
    bool paused = false;
    /// Runs one tick now, with its marks and the game's on_tick.
    std::function<void()> step;
    int ticks_last_frame = 0;
    bool show_chunks = false;
};

} // namespace mote
