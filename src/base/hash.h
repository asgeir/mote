#pragma once

#include <cstdint>

namespace mote::detail {

/// What a random draw is for, so that two draws for one cell in one tick differ.
enum class Purpose : std::uint8_t {
    side,
    spread_side,
    reaction,
    lifetime,
    variant,
    neighbour,
    scatter,
    rise, ///< Whether a gas rises this tick (design 0022, D1).
    drift, ///< Whether the breeze sways it (D2).
    coating_pick, ///< Which cells of a chunk a tick picks to grow (design 0024, D3).
    coating_growth, ///< Whether a picked coating grows, and to which neighbour (D4).
    emit_pick, ///< Which cells in view a tick picks to emit (design 0025, D4).
    emit, ///< Whether a picked cell emits, and its speck's speed, colour and life (D3, D4).
    shimmer, ///< Whether the air over heat wavers, and which way (design 0026, D8).
    fall_short, ///< How far short of its speed a falling cell falls (design 0034, D2).
    friction, ///< Whether a powder that could slide holds (D4).
    long_slide, ///< Whether a sliding powder goes two cells sideways (D4).
    ageing, ///< Whether a cell's lifetime counts down this tick (design 0037, D2).
    effect, ///< An effect's chances and scatter (design 0040).
    back_growth, ///< Whether a back cell's coating grows, and where (design 0042, D2).
    back_reaction, ///< Whether a back cell's coating reacts with the cell in front.
    heat_change, ///< Whether a cell past a temperature changes this tick (design 0080, D3).
    stick, ///< Whether a liquid with a yield holds to what it touches (design 0080, D5).
    yield, ///< Whether a fractional yield rounds up this tick (D5).
    burst ///< Whether hot lava throws a blob, and how (D7).
};

/// SplitMix64's output function: a well-mixed 64-bit value from any 64-bit input.
constexpr std::uint64_t mix(std::uint64_t z) noexcept
{
    z += 0x9e3779b97f4a7c15ULL;
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

/// The world's randomness (design 0003, D6): a function of where and when, with no state,
/// so the order cells are visited in, or the thread, changes nothing.
constexpr std::uint64_t draw(std::uint64_t seed, std::uint64_t tick, int x, int y,
                             Purpose purpose) noexcept
{
    const std::uint64_t position = static_cast<std::uint64_t>(static_cast<std::uint32_t>(x))
            | static_cast<std::uint64_t>(static_cast<std::uint32_t>(y)) << 32;
    return mix(mix(mix(seed ^ static_cast<std::uint64_t>(purpose) << 56) ^ tick) ^ position);
}

/// A draw as a number in [0, 1).
constexpr float unit(std::uint64_t value) noexcept
{
    return static_cast<float>(value >> 40) * (1.0f / 16777216.0f);
}

} // namespace mote::detail
