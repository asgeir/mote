#pragma once

#include <mote/camera.h>

namespace mote {

/// Turns window points into world cells and back, through the camera's view of the frame
/// (design 0019, D9): its scale, shake and turn.
struct PointToCell
{
    float density = 1; ///< Pixels a point.
    View view;
    float pixels_wide = 1; ///< The window, in pixels.
    float pixels_high = 1;

    void map(float px, float py, float &x, float &y) const noexcept
    {
        const Vec cell = view.cell_at(px * density, py * density, pixels_wide, pixels_high);
        x = cell.x;
        y = cell.y;
    }

    /// The point at world position (x, y), in cells.
    void unmap(float x, float y, float &px, float &py) const noexcept
    {
        const Vec pixel = view.pixel_at(x, y, pixels_wide, pixels_high);
        px = pixel.x / density;
        py = pixel.y / density;
    }

    /// Whether world position (x, y) is in the window.
    bool shows(float x, float y) const noexcept
    {
        const Vec pixel = view.pixel_at(x, y, pixels_wide, pixels_high);
        return pixel.x >= 0 && pixel.y >= 0 && pixel.x < pixels_wide && pixel.y < pixels_high;
    }
};

} // namespace mote
