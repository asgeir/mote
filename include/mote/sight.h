#pragma once

#include <mote/ids.h>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace mote {

/// An extra place the player sees from (design 0020): farvision, clairvoyance. It sees
/// its field of view out to `radius`, lit or not; with `through_walls`, every cell within
/// it.
struct Viewpoint
{
    float x = 0;
    float y = 0;
    float radius = 24;
    int ticks = -1; ///< How long it lasts; -1 for ever.
    bool through_walls = false;
};

/// How a sight draws what is out of its view (design 0021, D7).
enum class Outside : std::uint8_t {
    remembered, ///< As remembered, and black where never seen: for the dark.
    dimmed, ///< As it is now, lit and dimmed: for a lit floor. Memory is still kept.
};

/// The player's sight and memory (design 0020, D5, D7), updated each tick. It sees from
/// its eye when it follows a body, and from its viewpoints. A cell is seen if its field
/// of view reaches it and it is lit, or nearer than `darkvision`; the cells it has seen
/// are remembered as they were last seen. A sight that follows nothing and has no
/// viewpoints is off: everything is drawn as seen.
class Sight
{
public:
    BodyId follow = BodyId::none;
    /// The eye, from the body's centre, in cells.
    float eye_x = 0;
    float eye_y = -4;
    float darkvision = 0; ///< Cells.
    float range = 256; ///< Cells; the eye sees no farther, however bright.
    /// To the eye, the fraction of light a solid cell passes on, so it sees as far into a
    /// wall as the light on its face allows (design 0021, D6): from 0 (faces only) to 1.
    float wall_clarity = 0.7f;
    Outside outside = Outside::remembered;
    std::vector<Viewpoint> viewpoints;

    /// Whether it saw the cell in the last tick. False outside the world.
    bool seen(int x, int y) const noexcept;
    /// How well it saw the cell in the last tick, from 0 (barely, or not at all) to 1: by
    /// its light, and fading at the range's end (design 0021, D6). It is drawn by it.
    float visibility(int x, int y) const noexcept;
    /// Whether it has ever seen the cell, since the last forget().
    bool remembered(int x, int y) const noexcept;
    /// Whether its field of view reached the cell in the last tick, lit or not: where a
    /// glowing visual particle shows (design 0025, D7). False outside the world.
    bool reached(int x, int y) const noexcept;
    /// Whether it sees at all: it follows a body or has a viewpoint.
    bool on() const noexcept { return follow != BodyId::none || !viewpoints.empty(); }
    /// Forgets everything seen.
    void forget() noexcept;
    std::size_t seen_count() const noexcept { return m_seen_count; }
    std::size_t remembered_count() const noexcept;

private:
    friend struct SightAccess;
    int m_width = 0;
    /// Each cell as last seen: its material, its variant << 16, and 1 << 24 once seen.
    std::vector<std::uint32_t> m_memory;
    /// The tick's mark where seen in the last tick, so nothing is cleared.
    std::vector<std::uint32_t> m_now;
    /// How well each cell seen in the last tick was seen, from 0 to 255.
    std::vector<std::uint8_t> m_clear;
    /// The tick's mark where its field of view reached in the last tick (design 0025, D7).
    std::vector<std::uint32_t> m_reached;
    std::uint32_t m_mark = 0;
    std::size_t m_seen_count = 0;
    /// Changed each time the memory is changed other than by seeing: a forget(), a clear,
    /// a load, remember_all(); the minimap is made again then (design 0078, D4).
    std::uint32_t m_generation = 0;
};

} // namespace mote
