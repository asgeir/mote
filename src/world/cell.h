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
    std::int8_t vx = 0; ///< Coarse velocity, cells a tick; a body cell's slot, with `body`.
    std::int8_t vy = 0;
    std::uint8_t body = 0;
};
static_assert(sizeof(Cell) == 8);

/// The cell moved, or was moved, this tick, so the tick doesn't visit it again. Set when
/// it moves, and cleared at the end of the tick from the list of cells that set it
/// (design 0003, implementation notes).
constexpr std::uint8_t moved_flag = 1 << 0;
/// The cell was stamped from a rigid body (design 0005, D1). The grid doesn't move such a
/// cell, so its velocity bytes hold the body's slot instead: see slot_of().
constexpr std::uint8_t body_flag = 1 << 1;

/// A liquid cell's `vx` is its restlessness (design 0028, D1 and D2): the sideways moves it
/// has left, `|vx|`, and the side it last went, its sign, + to the right. A fall or a slide
/// fills it to this many.
constexpr int restless_moves = 120;
/// A liquid with a yield's, so a lobe that has started keeps going a little (design 0080,
/// D5).
constexpr int thick_restless_moves = 6;
/// A cloud's gas cell's `vx` is its churn (design 0037, D6): from 1 to `churn_most`, from
/// smooth noise where it was made, so neighbouring cells start alike and the value moves
/// with the cell. Its cloud is denser or thinner by a pulse of it, `churn_ticks` long.
constexpr int churn_most = 126;
constexpr int churn_ticks = 126;
/// How far a liquid looks for a place to fall: past its `spread`, only along a surface of
/// its own liquid, so a gentle slope runs down too (design 0028, implementation notes).
constexpr int liquid_search = 64;

/// Bits 2 to 4 are the cell's coating, 1 to 7, and bits 5 to 7 its amount, 1 to 7; 0 for
/// none (design 0024, D2). They travel with the cell, as its material does.
constexpr std::uint8_t coating_shift = 2;
constexpr std::uint8_t amount_shift = 5;
constexpr std::uint8_t coating_bits = 0xfc;

/// A cell of the back layer (design 0042, D1): its material, its colour's variant, picked
/// when it was painted, and its coating in `flags`, laid out as a front cell's.
struct BackCell
{
    MaterialId material = 0;
    std::uint8_t variant = 0;
    std::uint8_t flags = 0;
};
static_assert(sizeof(BackCell) == 4);

template <typename C>
constexpr std::uint8_t coating_of(const C &cell) noexcept
{
    return static_cast<std::uint8_t>((unsigned{ cell.flags } >> coating_shift) & 7U);
}

template <typename C>
constexpr std::uint8_t amount_of(const C &cell) noexcept
{
    return static_cast<std::uint8_t>((unsigned{ cell.flags } >> amount_shift) & 7U);
}

/// Coats the cell; a coating or amount of 0 takes its coating off.
template <typename C>
constexpr void set_coating(C &cell, std::uint8_t coating, std::uint8_t amount) noexcept
{
    const unsigned rest = unsigned{ cell.flags } & ~unsigned{ coating_bits };
    if (coating == 0 || amount == 0) {
        cell.flags = static_cast<std::uint8_t>(rest);
        return;
    }
    cell.flags = static_cast<std::uint8_t>(rest | (unsigned{ coating } & 7U) << coating_shift
                                           | (unsigned{ amount } & 7U) << amount_shift);
}

/// The most bodies a world has at once: slots are 24 bits, and 0 is none.
constexpr std::uint32_t max_slots = (1U << 24) - 1;

/// The slot of the body a cell was stamped from; 0 for a cell of no body.
constexpr std::uint32_t slot_of(const Cell &cell) noexcept
{
    if ((cell.flags & body_flag) == 0)
        return 0;
    return std::uint32_t{ cell.body } | std::uint32_t{ static_cast<std::uint8_t>(cell.vx) } << 8
            | std::uint32_t{ static_cast<std::uint8_t>(cell.vy) } << 16;
}

/// Marks a cell as stamped from the body in `slot`.
constexpr void set_slot(Cell &cell, std::uint32_t slot) noexcept
{
    cell.flags = static_cast<std::uint8_t>(cell.flags | body_flag);
    cell.body = static_cast<std::uint8_t>(slot & 0xff);
    cell.vx = static_cast<std::int8_t>(static_cast<std::uint8_t>((slot >> 8) & 0xff));
    cell.vy = static_cast<std::int8_t>(static_cast<std::uint8_t>((slot >> 16) & 0xff));
}

/// The most cells a cell moves in a tick (design 0003, D3), which bounds how far a
/// chunk's update reaches (D5).
constexpr int max_move = 32;

} // namespace mote::detail
