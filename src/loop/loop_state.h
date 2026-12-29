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
    /// The wireframe of the bodies' shapes and the terrain's chains (design 0005, D10).
    bool show_shapes = false;
    /// The trigger volumes' outlines (design 0039, D7).
    bool show_triggers = false;
    bool hide_behind = false; ///< The back layer and the backdrops (design 0042, D10).
};

} // namespace mote
