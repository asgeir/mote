#pragma once

#include <mote/materials.h>

#include <cstdint>

namespace mote::detail {

/// One cell of the grid (design 0003, D1).
struct Cell
{
    MaterialId material = 0; ///< 0 is air.
    std::uint8_t variant = 0; ///< Picks the colour from the material's colours.
    std::uint8_t life = 0; ///< Ticks left, for a material with a lifetime.
    std::uint8_t flags = 0;
    std::int8_t vx = 0; ///< Coarse velocity, cells a tick.
    std::int8_t vy = 0;
    std::uint8_t body = 0; ///< Rigid body slot, 0 for none (milestone 2).
};
static_assert(sizeof(Cell) == 8);

/// The cell moved, or was moved, this tick, so the tick doesn't visit it again. Set when
/// it moves, and cleared at the end of the tick from the list of cells that set it
/// (design 0003, implementation notes).
constexpr std::uint8_t moved_flag = 1 << 0;
/// The cell belongs to a rigid body (milestone 2).
constexpr std::uint8_t body_flag = 1 << 1;

/// The most cells a cell moves in a tick (design 0003, D3), which bounds how far a
/// chunk's update reaches (D5).
constexpr int max_move = 32;

} // namespace mote::detail
