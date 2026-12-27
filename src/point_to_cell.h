#pragma once

#include "renderer.h"

namespace mote {

/// Turns window points into world cells and back, through the frame's layout.
struct PointToCell
{
    float density = 1; ///< Pixels a point.
    WorldView view;

    void map(float px, float py, float &x, float &y) const noexcept
    {
        x = (px * density - static_cast<float>(view.x)) / static_cast<float>(view.scale);
        y = (py * density - static_cast<float>(view.y)) / static_cast<float>(view.scale);
    }

    /// The point at world position (x, y), in cells.
    void unmap(float x, float y, float &px, float &py) const noexcept
    {
        px = (x * static_cast<float>(view.scale) + static_cast<float>(view.x)) / density;
        py = (y * static_cast<float>(view.scale) + static_cast<float>(view.y)) / density;
    }
};

} // namespace mote
