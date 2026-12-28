#pragma once

// Smooth noise in space and time (design 0021, D5; design 0022, D2): a function of the
// seed, the tick and the place only, so it is the same each run.

#include "base/hash.h"

#include <cmath>
#include <cstdint>

namespace mote::detail {

inline float smooth(float t) noexcept
{
    return t * t * (3 - 2 * t);
}

inline float lerp(float a, float b, float t) noexcept
{
    return a + (b - a) * t;
}

/// A value in [0, 1) at a lattice point of space and time.
inline float lattice(std::uint64_t seed, std::int64_t x, std::int64_t y, std::int64_t t) noexcept
{
    const std::uint64_t position = static_cast<std::uint64_t>(static_cast<std::uint32_t>(x))
            | static_cast<std::uint64_t>(static_cast<std::uint32_t>(y)) << 32;
    return unit(mix(mix(mix(seed) ^ static_cast<std::uint64_t>(t)) ^ position));
}

/// Smooth noise in [0, 1), in patches `size` cells across, changing `rate` times a second.
inline float noise(std::uint64_t seed, std::uint64_t tick, float x, float y, float size,
                   float rate) noexcept
{
    const double t = static_cast<double>(tick) * static_cast<double>(rate) / 60.0;
    const auto t0 = static_cast<std::int64_t>(std::floor(t));
    const float ft = smooth(static_cast<float>(t - static_cast<double>(t0)));
    const float sx = x / size;
    const float sy = y / size;
    const auto x0 = static_cast<std::int64_t>(std::floor(sx));
    const auto y0 = static_cast<std::int64_t>(std::floor(sy));
    const float fx = smooth(sx - static_cast<float>(x0));
    const float fy = smooth(sy - static_cast<float>(y0));
    const auto at = [&](std::int64_t when) {
        const float top = lerp(lattice(seed, x0, y0, when), lattice(seed, x0 + 1, y0, when), fx);
        const float bottom =
                lerp(lattice(seed, x0, y0 + 1, when), lattice(seed, x0 + 1, y0 + 1, when), fx);
        return lerp(top, bottom, fy);
    };
    return lerp(at(t0), at(t0 + 1), ft);
}

} // namespace mote::detail
