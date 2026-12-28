#pragma once

#include <mote/ids.h>
#include <mote/materials.h>

#include <cstdint>

namespace mote {

/// A light's id (design 0020, D2): stable while the light lives, never reused. 0 is none.
enum class LightId : std::uint32_t { none = 0 };

/// A light that shines from a point (design 0020, D2): a torch, a glowstick, a spell.
/// It reaches the cells a straight line from it reaches, out to `radius`, falling to 0
/// there, and dimmed by what it passes through.
struct Light
{
    /// Where it is, in cells; with a body, from the body's centre.
    float x = 0;
    float y = 0;
    /// A body it rides on, or none. It moves with the body, its own cells don't block it,
    /// and it goes when the body does.
    BodyId body = BodyId::none;
    Colour colour = { 1.0f, 0.85f, 0.6f };
    float radius = 48; ///< Cells.
    Flicker flicker = { };
};

/// The light at a cell (design 0020): its colour, and where it comes from.
struct LightAt
{
    Colour colour = { };
    /// Towards where the light comes from, as long as the light is directional: 1 for
    /// one light, near 0 for light from all sides.
    float dx = 0;
    float dy = 0;
};

/// What World::sees() asks (design 0020, D6).
struct SeeFilter
{
    float range = 1e9f; ///< Cells; farther is never seen.
    float darkvision = 0; ///< Cells; nearer is seen lit or not.
    /// The categories whose solid cells block sight; characters don't, by default.
    std::uint32_t mask = category::terrain | category::body;
    BodyId through = BodyId::none; ///< A body whose cells don't block, such as the looker's.
};

/// How bright a light colour looks: its luminance.
constexpr float luminance(const Colour &c) noexcept
{
    return 0.2126f * c.r + 0.7152f * c.g + 0.0722f * c.b;
}

/// The light a cell needs to be seen without darkvision (design 0020, D5).
constexpr float seen_luminance = 0.12f;

} // namespace mote
