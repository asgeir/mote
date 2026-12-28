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
    std::vector<Viewpoint> viewpoints;

    /// Whether it saw the cell in the last tick. False outside the world.
    bool seen(int x, int y) const noexcept;
    /// Whether it has ever seen the cell, since the last forget().
    bool remembered(int x, int y) const noexcept;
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
    std::uint32_t m_mark = 0;
    std::size_t m_seen_count = 0;
};

} // namespace mote
