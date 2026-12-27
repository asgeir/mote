#pragma once

#include <mote/world.h>

#include <functional>

namespace mote {

/// The engine's own view into a World, for the loop's debug overlay.
struct WorldAccess
{
    /// The rectangle (corners included, in cells) each awake chunk visited in the last
    /// tick.
    static void for_each_dirty_rect(const World &world,
                                    const std::function<void(int x0, int y0, int x1, int y1)> &f);
};

} // namespace mote
