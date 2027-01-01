#pragma once

// Maths that is the same on every platform (design 0070): CORE-MATH's correctly rounded
// functions, in place of the C library's, whose results differ between macOS and Linux
// and between versions of glibc. The simulation calls these, never std::sin and the rest
// ("simulation maths" in tools/checks.toml). sqrt needs none: IEEE 754 rounds it exactly.

#include <cmath>

extern "C" {
double cr_sin(double x);
double cr_cos(double x);
double cr_atan2(double y, double x);
double cr_exp(double x);
double cr_log(double x);
double cr_pow(double x, double y);
}

namespace mote::maths {

inline double sin(double x) noexcept
{
    return cr_sin(x);
}
inline double cos(double x) noexcept
{
    return cr_cos(x);
}
inline double atan2(double y, double x) noexcept
{
    return cr_atan2(y, x);
}
inline double exp(double x) noexcept
{
    return cr_exp(x);
}
inline double log(double x) noexcept
{
    return cr_log(x);
}
inline double pow(double x, double y) noexcept
{
    return cr_pow(x, y);
}

/// In float, for the engine's float code: correctly rounded in double, then rounded to
/// float, which is as much the same everywhere.
inline float sin(float x) noexcept
{
    return static_cast<float>(cr_sin(x));
}
inline float cos(float x) noexcept
{
    return static_cast<float>(cr_cos(x));
}
inline float atan2(float y, float x) noexcept
{
    return static_cast<float>(cr_atan2(y, x));
}
inline float log(float x) noexcept
{
    return static_cast<float>(cr_log(x));
}
inline float pow(float x, float y) noexcept
{
    return static_cast<float>(cr_pow(x, y));
}

/// The length of (x, y): in place of std::hypot, which C doesn't require to be the same
/// everywhere. Its values in the engine are far from float's range.
inline float length(float x, float y) noexcept
{
    return std::sqrt(x * x + y * y);
}

} // namespace mote::maths
