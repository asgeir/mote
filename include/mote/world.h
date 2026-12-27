#pragma once

#include <mote/materials.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

namespace mote {

/// The simulated world (design 0003): a grid of cells in 64×64 chunks, stepped a tick at a
/// time. y grows downwards; (0, 0) is the top left cell. A tick is deterministic: the same
/// world, seed and calls give the same next world.
class World
{
public:
    static constexpr int chunk_size = 64;

    /// A world of chunks_x × chunks_y chunks, all air. Throws std::invalid_argument for a
    /// size below one chunk, and std::out_of_range for a reaction naming an unknown
    /// material.
    World(const Materials &materials, int chunks_x, int chunks_y, std::uint64_t seed);
    ~World();
    World(World &&) noexcept;
    World &operator=(World &&) noexcept;

    /// Runs one tick.
    void step();

    /// Ticks run so far.
    std::uint64_t tick() const noexcept;
    std::uint64_t seed() const noexcept;
    int width() const noexcept; ///< In cells.
    int height() const noexcept; ///< In cells.
    const Materials &materials() const noexcept;

    /// Air outside the world.
    MaterialId material_at(int x, int y) const noexcept;

    /// Fills the cells within `radius` of (x, y) with `material`; carve_circle() fills them
    /// with air. Cells outside the world are left out. Throws std::out_of_range for an id
    /// that isn't a material.
    void spawn_circle(int x, int y, int radius, MaterialId material);
    void carve_circle(int x, int y, int radius);
    /// Fills a rectangle, corners included.
    void fill_rect(int x0, int y0, int x1, int y1, MaterialId material);
    /// Air everywhere.
    void clear();

    /// Cells of `material` within `radius` of (x, y), or in the whole world.
    std::size_t count(int x, int y, int radius, MaterialId material) const noexcept;
    std::size_t count(MaterialId material) const noexcept;

    /// Chunks the last tick visited, and cells it changed.
    std::size_t awake_chunks() const noexcept;
    std::size_t updated_cells() const noexcept;

    /// Writes each cell's colour, row by row from the top: width() × height() of them.
    void colour(std::span<std::uint32_t> rgba) const;

private:
    friend struct WorldAccess;
    struct Impl;
    std::unique_ptr<Impl> d;
};

} // namespace mote
