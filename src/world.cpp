#include <mote/world.h>

#include "cell.h"
#include "compiled_materials.h"
#include "hash.h"
#include "world_access.h"

#include <algorithm>
#include <array>
#include <stdexcept>
#include <vector>

namespace mote {

using detail::Cell;
using detail::CompiledMaterials;
using detail::Purpose;

namespace {

/// The most cells a powder or liquid falls in a tick; it gathers speed up to this.
constexpr int max_fall = 8;
static_assert(max_fall <= detail::max_move);

/// Cells, corners included; empty when x0 > x1.
struct Rect
{
    int x0 = 1, y0 = 1, x1 = 0, y1 = 0;

    bool empty() const noexcept { return x0 > x1; }
    void add(int x, int y) noexcept
    {
        if (empty()) {
            x0 = x1 = x;
            y0 = y1 = y;
            return;
        }
        x0 = std::min(x0, x);
        x1 = std::max(x1, x);
        y0 = std::min(y0, y);
        y1 = std::max(y1, y);
    }
};

/// A 64×64 part of the world (design 0003, D4). Its rectangles are double-buffered: a tick
/// visits `current`, and changes grow `next`.
struct Chunk
{
    Rect current;
    Rect next;
    /// Cells whose moved flag the tick set while visiting this chunk, to clear at its end.
    std::vector<int> moved;
};

constexpr std::array<std::array<int, 2>, 4> neighbours = {
    { { 0, -1 }, { 1, 0 }, { 0, 1 }, { -1, 0 } }
};

} // namespace

struct World::Impl
{
    Impl(const Materials &m, int cx, int cy, std::uint64_t s)
        : materials(m),
          compiled(m),
          chunks_x(cx),
          chunks_y(cy),
          width(cx * chunk_size),
          height(cy * chunk_size),
          seed(s),
          cells(static_cast<std::size_t>(width) * static_cast<std::size_t>(height)),
          chunks(static_cast<std::size_t>(cx) * static_cast<std::size_t>(cy))
    {
    }

    Materials materials;
    CompiledMaterials compiled;
    int chunks_x;
    int chunks_y;
    int width;
    int height;
    std::uint64_t seed;
    std::uint64_t tick = 0;
    std::vector<Cell> cells;
    std::vector<Chunk> chunks;
    std::size_t awake = 0;
    std::size_t updated = 0;

    bool inside(int x, int y) const noexcept { return x >= 0 && y >= 0 && x < width && y < height; }
    int index(int x, int y) const noexcept { return y * width + x; }
    Cell &at(int x, int y) noexcept { return cells[static_cast<std::size_t>(index(x, y))]; }
    const Cell &at(int x, int y) const noexcept
    {
        return cells[static_cast<std::size_t>(index(x, y))];
    }
    Chunk &chunk_of(int x, int y) noexcept
    {
        return chunks[static_cast<std::size_t>((y / chunk_size) * chunks_x + x / chunk_size)];
    }

    /// Calls f(x, y) for each cell of the world within `radius` of (x, y). Only the cells
    /// inside the world are visited, so a huge radius costs no more than the world.
    template <typename F>
    void for_each_in_circle(int x, int y, int radius, F &&f) const
    {
        if (radius < 0)
            return;
        const std::int64_t r = radius;
        const auto clamp = [](std::int64_t v, int hi) {
            return static_cast<int>(std::clamp<std::int64_t>(v, 0, hi));
        };
        const int y0 = clamp(std::int64_t{ y } - r, height - 1);
        const int y1 = clamp(std::int64_t{ y } + r, height - 1);
        const int x0 = clamp(std::int64_t{ x } - r, width - 1);
        const int x1 = clamp(std::int64_t{ x } + r, width - 1);
        for (int cy = y0; cy <= y1; ++cy) {
            for (int cx = x0; cx <= x1; ++cx) {
                const std::int64_t dx = cx - std::int64_t{ x };
                const std::int64_t dy = cy - std::int64_t{ y };
                if (dx * dx + dy * dy <= r * r)
                    f(cx, cy);
            }
        }
    }

    std::uint64_t draw(int x, int y, Purpose purpose) const noexcept
    {
        return detail::draw(seed, tick, x, y, purpose);
    }

    /// The cells around (x, y), in whichever chunks they are, are visited next tick.
    void wake(int x, int y) noexcept
    {
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx)
                if (inside(x + dx, y + dy))
                    chunk_of(x + dx, y + dy).next.add(x + dx, y + dy);
    }

    void changed(int x, int y) noexcept
    {
        ++updated;
        wake(x, y);
    }

    /// The flag travels with the cell when it is swapped, so the position is listed every
    /// time, even when the cell there was already flagged elsewhere; listing a position
    /// twice is harmless.
    void mark_moved(int x, int y, Chunk &visiting)
    {
        at(x, y).flags |= detail::moved_flag;
        visiting.moved.push_back(index(x, y));
    }

    /// Makes (x, y) a new cell of `material`: its colour variant and lifetime from the draw.
    void make(int x, int y, MaterialId material) noexcept
    {
        const MaterialDef &def = compiled.def(material);
        Cell &cell = at(x, y);
        const std::uint8_t moved = cell.flags & detail::moved_flag;
        cell = Cell{ };
        cell.material = material;
        cell.flags = moved;
        cell.variant = static_cast<std::uint8_t>(draw(x, y, Purpose::variant) % def.colours.size());
        if (def.lifetime > 0) {
            const auto extra = draw(x, y, Purpose::lifetime) % (def.lifetime_variation + 1U);
            cell.life = static_cast<std::uint8_t>(
                    std::min<unsigned>(255U, def.lifetime + static_cast<unsigned>(extra)));
        }
    }

    void swap(int x, int y, int tx, int ty, Chunk &visiting)
    {
        std::swap(at(x, y), at(tx, ty));
        mark_moved(x, y, visiting);
        mark_moved(tx, ty, visiting);
        changed(x, y);
        changed(tx, ty);
    }

    // ---- The tick (design 0003, "The tick") ----

    void step()
    {
        ++tick;
        updated = 0;
        awake = 0;
        for (Chunk &chunk : chunks) {
            chunk.current = chunk.next;
            chunk.next = Rect{ };
        }
        // The checkerboard's four passes (D5), on one thread for now.
        for (int pass = 0; pass < 4; ++pass) {
            for (int cy = pass / 2; cy < chunks_y; cy += 2) {
                for (int cx = pass % 2; cx < chunks_x; cx += 2) {
                    Chunk &chunk = chunks[static_cast<std::size_t>(cy * chunks_x + cx)];
                    if (chunk.current.empty())
                        continue;
                    ++awake;
                    visit(chunk);
                }
            }
        }
        for (Chunk &chunk : chunks) {
            for (int i : chunk.moved)
                cells[static_cast<std::size_t>(i)].flags &=
                        static_cast<std::uint8_t>(~detail::moved_flag);
            chunk.moved.clear();
        }
    }

    void visit(Chunk &chunk)
    {
        const Rect r = chunk.current;
        // Bottom row first (D3); the direction along a row alternates by row and tick.
        for (int y = r.y1; y >= r.y0; --y) {
            if (((static_cast<std::uint64_t>(y) + tick) & 1U) == 0) {
                for (int x = r.x0; x <= r.x1; ++x)
                    update(x, y, chunk);
            } else {
                for (int x = r.x1; x >= r.x0; --x)
                    update(x, y, chunk);
            }
        }
    }

    void update(int x, int y, Chunk &chunk)
    {
        Cell &cell = at(x, y);
        if (cell.material == 0 || (cell.flags & detail::moved_flag) != 0)
            return;
        const MaterialId material = cell.material;
        const MaterialDef &def = compiled.def(material);

        if (def.lifetime > 0) {
            if (cell.life <= 1) {
                make(x, y, compiled.becomes(material));
                mark_moved(x, y, chunk);
                changed(x, y);
                return;
            }
            --cell.life;
            changed(x, y); // keeps the chunk awake while the cell lives
        }
        if (react(x, y, chunk))
            return;
        switch (def.state) {
        case State::solid:
            return;
        case State::powder:
            fall(x, y, chunk) || slide(x, y, chunk);
            return;
        case State::liquid:
            fall(x, y, chunk) || slide(x, y, chunk) || spread(x, y, def.spread, chunk);
            return;
        case State::gas:
            rise(x, y, chunk) || spread(x, y, def.spread, chunk);
            return;
        }
    }

    /// The first of the cell's reactions that fires with one of its four neighbours.
    bool react(int x, int y, Chunk &chunk)
    {
        const MaterialId material = at(x, y).material;
        const auto &rules = compiled.rules(material);
        if (rules.empty())
            return false;
        const std::uint64_t base = draw(x, y, Purpose::reaction);
        bool possible = false;
        for (std::size_t i = 0; i < neighbours.size(); ++i) {
            const int nx = x + neighbours[i][0];
            const int ny = y + neighbours[i][1];
            if (!inside(nx, ny))
                continue;
            const MaterialId neighbour = at(nx, ny).material;
            for (const CompiledMaterials::Rule &rule : rules) {
                if (rule.neighbour != neighbour)
                    continue;
                possible = true;
                if (detail::unit(detail::mix(base + i)) >= rule.probability)
                    continue;
                if (rule.neighbour_becomes != CompiledMaterials::unchanged) {
                    make(nx, ny, rule.neighbour_becomes);
                    mark_moved(nx, ny, chunk);
                    changed(nx, ny);
                }
                if (rule.material_becomes != CompiledMaterials::unchanged) {
                    make(x, y, rule.material_becomes);
                    mark_moved(x, y, chunk);
                    changed(x, y);
                    return true;
                }
                return false;
            }
        }
        // A reaction that could still happen keeps the cell awake, or acid resting on
        // stone would sleep before eating it.
        if (possible)
            wake(x, y);
        return false;
    }

    /// Straight down, gathering speed, through what is lighter.
    bool fall(int x, int y, Chunk &chunk)
    {
        Cell &cell = at(x, y);
        const MaterialId material = cell.material;
        const int reach = std::min(max_fall, 1 + std::max(0, static_cast<int>(cell.vy)));
        int last = 0;
        for (int k = 1; k <= reach; ++k) {
            if (!inside(x, y + k) || !compiled.sinks_into(material, at(x, y + k).material))
                break;
            last = k;
        }
        if (last == 0) {
            cell.vy = 0;
            return false;
        }
        const auto speed = static_cast<std::int8_t>(std::min(max_fall, cell.vy + 1));
        swap(x, y, x, y + last, chunk);
        at(x, y + last).vy = speed;
        return true;
    }

    /// Down and to one side, the side from the draw.
    bool slide(int x, int y, Chunk &chunk)
    {
        const MaterialId material = at(x, y).material;
        const int first = (draw(x, y, Purpose::side) & 1U) != 0 ? 1 : -1;
        for (int side : { first, -first }) {
            if (inside(x + side, y + 1)
                && compiled.sinks_into(material, at(x + side, y + 1).material)) {
                swap(x, y, x + side, y + 1, chunk);
                return true;
            }
        }
        return false;
    }

    /// Up, then up and to one side, through what is heavier.
    bool rise(int x, int y, Chunk &chunk)
    {
        const MaterialId material = at(x, y).material;
        if (inside(x, y - 1) && compiled.rises_into(material, at(x, y - 1).material)) {
            swap(x, y, x, y - 1, chunk);
            return true;
        }
        const int first = (draw(x, y, Purpose::side) & 1U) != 0 ? 1 : -1;
        for (int side : { first, -first }) {
            if (inside(x + side, y - 1)
                && compiled.rises_into(material, at(x + side, y - 1).material)) {
                swap(x, y, x + side, y - 1, chunk);
                return true;
            }
        }
        return false;
    }

    /// Sideways, up to `distance` cells, into gases it may displace.
    bool spread(int x, int y, int distance, Chunk &chunk)
    {
        distance = std::min(distance, detail::max_move);
        if (distance <= 0)
            return false;
        const MaterialId material = at(x, y).material;
        const int first = (draw(x, y, Purpose::spread_side) & 1U) != 0 ? 1 : -1;
        for (int side : { first, -first }) {
            int last = 0;
            for (int k = 1; k <= distance; ++k) {
                const int tx = x + side * k;
                if (!inside(tx, y) || !compiled.spreads_into(material, at(tx, y).material))
                    break;
                last = k;
            }
            if (last > 0) {
                swap(x, y, x + side * last, y, chunk);
                return true;
            }
        }
        return false;
    }
};

World::World(const Materials &materials, int chunks_x, int chunks_y, std::uint64_t seed)
{
    if (chunks_x < 1 || chunks_y < 1)
        throw std::invalid_argument("mote::World: a world needs at least one chunk each way");
    d = std::make_unique<Impl>(materials, chunks_x, chunks_y, seed);
}

World::~World() = default;
World::World(World &&) noexcept = default;
World &World::operator=(World &&) noexcept = default;

void World::step()
{
    d->step();
}

std::uint64_t World::tick() const noexcept
{
    return d->tick;
}

std::uint64_t World::seed() const noexcept
{
    return d->seed;
}

int World::width() const noexcept
{
    return d->width;
}

int World::height() const noexcept
{
    return d->height;
}

const Materials &World::materials() const noexcept
{
    return d->materials;
}

MaterialId World::material_at(int x, int y) const noexcept
{
    return d->inside(x, y) ? d->at(x, y).material : MaterialId{ 0 };
}

void World::spawn_circle(int x, int y, int radius, MaterialId material)
{
    if (material >= d->compiled.count())
        throw std::out_of_range("mote::World: no material " + std::to_string(material));
    d->for_each_in_circle(x, y, radius, [&](int cx, int cy) {
        d->make(cx, cy, material);
        d->wake(cx, cy);
    });
}

void World::carve_circle(int x, int y, int radius)
{
    spawn_circle(x, y, radius, 0);
}

void World::fill_rect(int x0, int y0, int x1, int y1, MaterialId material)
{
    if (material >= d->compiled.count())
        throw std::out_of_range("mote::World: no material " + std::to_string(material));
    for (int y = std::max(0, std::min(y0, y1)); y <= std::min(d->height - 1, std::max(y0, y1));
         ++y) {
        for (int x = std::max(0, std::min(x0, x1)); x <= std::min(d->width - 1, std::max(x0, x1));
             ++x) {
            d->make(x, y, material);
            d->wake(x, y);
        }
    }
}

void World::clear()
{
    std::fill(d->cells.begin(), d->cells.end(), Cell{ });
    for (Chunk &chunk : d->chunks)
        chunk.next = Rect{ };
}

std::size_t World::count(int x, int y, int radius, MaterialId material) const noexcept
{
    std::size_t n = 0;
    d->for_each_in_circle(x, y, radius,
                          [&](int cx, int cy) { n += d->at(cx, cy).material == material; });
    return n;
}

std::size_t World::count(MaterialId material) const noexcept
{
    return static_cast<std::size_t>(
            std::count_if(d->cells.begin(), d->cells.end(),
                          [material](const Cell &cell) { return cell.material == material; }));
}

std::size_t World::awake_chunks() const noexcept
{
    return d->awake;
}

std::size_t World::updated_cells() const noexcept
{
    return d->updated;
}

void World::colour(std::span<std::uint32_t> rgba) const
{
    if (rgba.size() < d->cells.size())
        throw std::invalid_argument("mote::World::colour: the buffer is smaller than the world");
    for (std::size_t i = 0; i < d->cells.size(); ++i) {
        const Cell &cell = d->cells[i];
        const auto &colours = d->compiled.def(cell.material).colours;
        rgba[i] = colours[cell.variant % colours.size()];
    }
}

void WorldAccess::for_each_dirty_rect(const World &world,
                                      const std::function<void(int, int, int, int)> &f)
{
    for (const Chunk &chunk : world.d->chunks)
        if (!chunk.current.empty())
            f(chunk.current.x0, chunk.current.y0, chunk.current.x1, chunk.current.y1);
}

} // namespace mote
