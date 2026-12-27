#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <span>
#include <vector>

namespace mote::detail {

/// A point in cells: (x, y) is the top left corner of cell (x, y); y grows downwards.
struct Point
{
    float x = 0;
    float y = 0;

    friend bool operator==(const Point &, const Point &) = default;
};

/// A closed outline; the last point joins the first.
using Ring = std::vector<Point>;

/// The outlines of the set cells (non-zero) of a width × height mask, row by row, on the
/// cells' edges (design 0005, D4). Each ring has the set cells on its left, as y grows
/// downwards, so an island's outline and its holes' turn opposite ways, and a Box2D chain
/// along it faces away from the cells. Cells that touch only at a corner are kept apart:
/// the ring through such a corner is pulled a little into the cell it goes round, so no
/// ring touches itself or another.
std::vector<Ring> outline(std::span<const std::uint8_t> mask, int width, int height);

/// Ramer–Douglas–Peucker: drops the points of `ring` within `tolerance` of the line its
/// neighbours left keep. A point for which `pinned` is true is kept. A ring that would
/// fall below 3 points is returned as it was.
Ring simplify(const Ring &ring, float tolerance,
              const std::function<bool(const Point &)> &pinned = { });

/// Twice the ring's signed area: positive when it turns the way an island's outline does.
float signed_area2(const Ring &ring) noexcept;

/// Triangles covering an island: `rings` is its outline first, then its holes.
std::vector<std::array<Point, 3>> triangulate(const std::vector<Ring> &rings);

} // namespace mote::detail
