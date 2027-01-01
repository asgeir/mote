#pragma once

#include <mote/light.h>
#include <mote/sight.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace mote {

/// The engine's way into a Sight's state (design 0020, D7).
struct SightAccess
{
    static std::vector<std::uint32_t> &memory(Sight &s) noexcept { return s.m_memory; }
    static const std::vector<std::uint32_t> &memory(const Sight &s) noexcept { return s.m_memory; }
    static std::vector<std::uint32_t> &now(Sight &s) noexcept { return s.m_now; }
    static std::vector<std::uint8_t> &clear(Sight &s) noexcept { return s.m_clear; }
    static std::vector<std::uint32_t> &reached(Sight &s) noexcept { return s.m_reached; }
    static bool reached(const Sight &s, std::size_t i) noexcept
    {
        return s.m_mark != 0 && i < s.m_reached.size() && s.m_reached[i] == s.m_mark;
    }
    static const std::vector<std::uint8_t> &clear(const Sight &s) noexcept { return s.m_clear; }
    static std::uint32_t &mark(Sight &s) noexcept { return s.m_mark; }
    static std::uint32_t mark(const Sight &s) noexcept { return s.m_mark; }
    /// Whether the sight saw cell `i` in the last tick.
    static bool seen(const Sight &s, std::size_t i) noexcept
    {
        return s.m_mark != 0 && i < s.m_now.size() && s.m_now[i] == s.m_mark;
    }
    static std::size_t &seen_count(Sight &s) noexcept { return s.m_seen_count; }
    static int &width(Sight &s) noexcept { return s.m_width; }
    static std::uint32_t &generation(Sight &s) noexcept { return s.m_generation; }
    static std::uint32_t generation(const Sight &s) noexcept { return s.m_generation; }
};

} // namespace mote

namespace mote::detail {

/// A cell in a sight's memory: seen once (design 0020, D7).
constexpr std::uint32_t remembered_bit = 1U << 24;

struct LightSlot
{
    std::uint32_t id = 0;
    Light light;
};

/// The light of a world (design 0020): the sources, the light the last tick left, and
/// the scratch the passes reuse.
struct Lighting
{
    Colour ambient = { 1, 1, 1 };
    std::vector<LightSlot> lights; ///< In the order they were added.
    std::uint32_t next_id = 1;

    /// Light costs what is lit, not the world's size: a cell holds this tick's light only
    /// where `lit` has this tick's mark, and is the ambient light elsewhere.
    std::vector<float> rgb; ///< Three a cell.
    std::vector<float> dir; ///< Two a cell: where light comes from, as long as it is directional.
    std::vector<std::uint32_t> lit;
    std::uint32_t mark = 0; ///< This tick's.
    std::vector<std::uint32_t> glow_mark; ///< `glow` holds this tick's glow where marked.
    std::vector<std::uint8_t> chunk_glows; ///< Chunks with a glowing cell at the last look.
    bool look_everywhere = true; ///< After a load or a clear: every chunk is looked at.

    std::vector<std::uint32_t> stamp; ///< Marks, by generation, so nothing is cleared.
    std::uint32_t generation = 0;
    std::vector<float> trans; ///< What a path lets through, a cell.
    std::vector<int> queue;
    std::vector<float> glow; ///< Three a cell, for the glow fill.
    std::vector<std::uint8_t> queued;
    std::vector<std::vector<int>> buckets; ///< The glow fill's, by what is left.
    std::vector<int> glowed; ///< The cells the glow fill reached.
    std::vector<int> found; ///< The glowing cells found this tick.
    std::vector<std::uint8_t> crowd; ///< Glowing cells found, a tile (design 0021, D1).
    int crowd_width = 0; ///< Tiles across.

    /// Where the sight can see (design 0063, D1): circles of x, y and radius, the eye's
    /// and each viewpoint's. None: everything is lit.
    std::vector<std::array<float, 3>> area;
    std::size_t glowing = 0;
    std::size_t skipped = 0; ///< Glowing cells and lights left out, out of the area's reach.
    double seconds = 0;

    Colour at(std::size_t i) const noexcept
    {
        if (i >= lit.size() || lit[i] != mark)
            return ambient;
        return { rgb[3 * i], rgb[3 * i + 1], rgb[3 * i + 2] };
    }
    /// Cell i's light, made this tick's first.
    float *touch(std::size_t i) noexcept
    {
        if (lit[i] != mark) {
            lit[i] = mark;
            rgb[3 * i] = ambient.r;
            rgb[3 * i + 1] = ambient.g;
            rgb[3 * i + 2] = ambient.b;
            dir[2 * i] = 0;
            dir[2 * i + 1] = 0;
        }
        return &rgb[3 * i];
    }
    float *glow_at(std::size_t i) noexcept
    {
        if (glow_mark[i] != mark) {
            glow_mark[i] = mark;
            glow[3 * i] = glow[3 * i + 1] = glow[3 * i + 2] = 0;
        }
        return &glow[3 * i];
    }
};

/// A face of a wall the eye sees (design 0021, D6): where, which way from the eye, and the
/// light on it.
struct Face
{
    int i = 0;
    float ux = 0; ///< From the eye, a unit vector.
    float uy = 0;
    Colour colour = { };
    float light = 0; ///< Its luminance, through what lies between.
    float distance = 0; ///< From the eye.
    bool dark = false; ///< Within darkvision.
    std::uint32_t mask = 0;
    std::uint32_t through = 0;
};

/// How far a flicker dips at (x, y) in tick `tick`, from 0 to 1 (design 0020, D4).
float flicker_dip(std::uint64_t seed, std::uint64_t tick, float x, float y,
                  const Flicker &flicker) noexcept;
/// `colour`, as a flicker that dips by `dip` leaves it.
Colour flickered(const Colour &colour, const Flicker &flicker, float dip) noexcept;
/// A float as a half float's bits: the light image's format (design 0020, D8).
std::uint16_t to_half(float value) noexcept;
float from_half(std::uint16_t bits) noexcept;

} // namespace mote::detail
