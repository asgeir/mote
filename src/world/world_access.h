#pragma once

#include <mote/world.h>

#include <functional>
#include <span>

namespace mote {

/// The engine's own view into a World, for the loop's debug overlay.
struct WorldAccess
{
    /// The rectangle (corners included, in cells) each awake chunk visited in the last
    /// tick.
    static void for_each_dirty_rect(const World &world,
                                    const std::function<void(int x0, int y0, int x1, int y1)> &f);
    /// Each Box2D polygon of each body, as x, y pairs in world cells.
    static void for_each_body_shape(const World &world,
                                    const std::function<void(std::span<const float> xy)> &f);
    /// Each chain round the terrain near bodies (design 0005, D5), as x, y pairs.
    static void for_each_terrain_loop(const World &world,
                                      const std::function<void(std::span<const float> xy)> &f);
};

} // namespace mote
