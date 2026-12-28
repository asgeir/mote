// How a material's surface is drawn (design 0023): rims along its exposed faces (D3), and
// relief, which shades the light on a cell by the heights round it and the direction the
// light comes from (D4, D5).

#include "world/world_impl.h"

#include <algorithm>
#include <cmath>

namespace mote {

namespace {

/// How high a light is lifted off the world's plane, as Godot's 2D lights are, so that it
/// falls on a slope rather than grazing it (D4).
constexpr float light_height = 0.5f;

std::uint32_t tinted(std::uint32_t rgba, const Colour &tint) noexcept
{
    const auto channel = [&](unsigned shift, float by) {
        const float v = static_cast<float>((rgba >> shift) & 0xffU) * by;
        return static_cast<std::uint32_t>(std::lround(std::clamp(v, 0.0f, 255.0f))) << shift;
    };
    return (rgba & 0xff000000U) | channel(0U, tint.r) | channel(8U, tint.g) | channel(16U, tint.b);
}

} // namespace

/// Whether the eye sees into (x, y), so that a face against it is exposed (D3).
bool World::Impl::open_to_eye(int x, int y) const noexcept
{
    return inside(x, y) && compiled.clarity(at(x, y).material) > 0;
}

/// How many cells from (x, y), in the direction (dx, dy), its material's nearest exposed
/// face is, up to `most`: 0 if none, or if another opaque material comes first.
int World::Impl::face(int x, int y, int dx, int dy, int most) const noexcept
{
    const MaterialId material = at(x, y).material;
    for (int k = 1; k <= most; ++k) {
        const int nx = x + dx * k;
        const int ny = y + dy * k;
        if (!inside(nx, ny))
            return 0;
        if (open_to_eye(nx, ny))
            return k;
        if (at(nx, ny).material != material)
            return 0;
    }
    return 0;
}

std::uint32_t World::Impl::rimmed(int x, int y, std::uint32_t rgba) const noexcept
{
    const detail::Surface &s = compiled.surface(at(x, y).material);
    if (!s.rimmed || open_to_eye(x, y))
        return rgba;
    // Top over side over bottom where they meet (D3).
    if (s.rim.top.depth > 0 && face(x, y, 0, -1, s.rim.top.depth) > 0)
        return tinted(rgba, s.rim.top.tint);
    if (s.rim.side.depth > 0
        && (face(x, y, -1, 0, s.rim.side.depth) > 0 || face(x, y, 1, 0, s.rim.side.depth) > 0))
        return tinted(rgba, s.rim.side.tint);
    if (s.rim.bottom.depth > 0 && face(x, y, 0, 1, s.rim.bottom.depth) > 0)
        return tinted(rgba, s.rim.bottom.tint);
    return rgba;
}

/// A cell's height for relief: its colour's, lowered towards a face within its bevel; 0
/// where the eye sees in (D4).
float World::Impl::height_at(int x, int y) const noexcept
{
    if (!inside(x, y) || open_to_eye(x, y))
        return 0;
    const detail::Cell &cell = at(x, y);
    const detail::Surface &s = compiled.surface(cell.material);
    const float h = s.heights[cell.variant % s.heights.size()];
    if (s.bevel == 0)
        return h;
    int nearest = s.bevel + 1;
    for (const auto &[dx, dy] : { std::pair{ 0, -1 }, { 0, 1 }, { -1, 0 }, { 1, 0 } }) {
        const int k = face(x, y, dx, dy, s.bevel);
        if (k > 0)
            nearest = std::min(nearest, k);
    }
    return h * static_cast<float>(nearest) / static_cast<float>(s.bevel + 1);
}

/// How the relief at (x, y) shades its light, 1 for flat (D4, D5): its normal, from the
/// heights to its left, right, above and below, against the light's direction lifted off
/// the plane; light with no direction comes from in front.
float World::Impl::shading(int x, int y, const Around &h) const noexcept
{
    const detail::Cell &cell = at(x, y);
    const float relief = compiled.surface(cell.material).relief;
    if (relief <= 0 || open_to_eye(x, y))
        return 1;
    const float nx = -(h.right - h.left) * relief;
    const float ny = -(h.down - h.up) * relief;
    const float length = std::sqrt(nx * nx + ny * ny + 1);
    const float front = 1 / length; // n · (0, 0, 1)

    // The light's direction, as light_at gives it: towards where it comes from, as long as
    // it is directional.
    const auto i = static_cast<std::size_t>(index(x, y));
    const detail::Lighting &l = lighting;
    float dx = 0;
    float dy = 0;
    if (i < l.lit.size() && l.lit[i] == l.mark) {
        const Colour c = l.at(i);
        const float brightness = 0.2126f * c.r + 0.7152f * c.g + 0.0722f * c.b;
        if (brightness > 1e-6f) {
            dx = l.dir[2 * i] / brightness;
            dy = l.dir[2 * i + 1] / brightness;
        }
    }
    const float directional = std::min(1.0f, std::sqrt(dx * dx + dy * dy));
    float shade = front;
    if (directional > 1e-3f) {
        const float lx = dx / directional;
        const float ly = dy / directional;
        const float ll = std::sqrt(lx * lx + ly * ly + light_height * light_height);
        const float lit = (nx * lx + ny * ly + light_height) / (length * ll);
        const float flat = light_height / ll;
        shade = front + (lit / flat - front) * directional;
    }
    return std::clamp(shade, 0.0f, 1.5f);
}

/// The heights of the cells from (x - 1, y - 1), `wide` × `high` of them, row by row,
/// each found once for the relief round them (D4).
void World::Impl::relief_heights(int x, int y, int wide, int high,
                                 std::vector<float> &heights) const
{
    heights.resize(static_cast<std::size_t>(wide) * static_cast<std::size_t>(high));
    for (int j = 0; j < high; ++j) {
        for (int i = 0; i < wide; ++i)
            heights[static_cast<std::size_t>(j * wide + i)] = height_at(x + i - 1, y + j - 1);
    }
}

/// The shading at (cx, cy) from `heights`, as relief_heights() filled them from (x, y),
/// `wide` across.
float World::Impl::shading_in(const std::vector<float> &heights, int x, int y, int wide, int cx,
                              int cy) const noexcept
{
    const auto h = [&](int hx, int hy) {
        return heights[static_cast<std::size_t>((hy - y + 1) * wide + (hx - x + 1))];
    };
    return shading(cx, cy, { h(cx - 1, cy), h(cx + 1, cy), h(cx, cy - 1), h(cx, cy + 1) });
}

} // namespace mote
