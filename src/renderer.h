#pragma once

#include <cstdint>
#include <span>

namespace mote {

/// Where the world is drawn in the window, in pixels from the window's top left.
struct WorldView
{
    int x = 0;
    int y = 0;
    int scale = 1; ///< Pixels a cell.
};

/// Draws the world's colours as a texture on a quad, at the largest whole scale that fits
/// (design 0003, D8). Needs the window's GL context current.
class WorldRenderer
{
public:
    WorldRenderer(int width, int height);
    ~WorldRenderer();
    WorldRenderer(const WorldRenderer &) = delete;
    WorldRenderer &operator=(const WorldRenderer &) = delete;

    /// Where the world goes in a drawable of this size.
    WorldView layout(int pixels_wide, int pixels_high) const noexcept;
    /// Uploads `rgba` (the world's width × height, from the top row) and draws it.
    void draw(std::span<const std::uint32_t> rgba, int pixels_wide, int pixels_high);

private:
    int m_width;
    int m_height;
    unsigned m_texture = 0;
    unsigned m_vao = 0;
    unsigned m_program = 0;
};

} // namespace mote
