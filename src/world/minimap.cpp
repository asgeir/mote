// The minimap's picture (design 0078, D3, D4), made from the sight's memory and kept up
// where the sight saw.

#include "light/light.h"
#include "world/world_impl.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace mote {

namespace {

/// A block's pixel's alpha (D3): seen in the last tick, remembered, never seen.
constexpr std::uint32_t seen_alpha = 255;
constexpr std::uint32_t remembered_alpha = 129;
// Clear in the alpha for an open block (design 0079, D2). Not `open_bit`: World::Impl has
// one of its own, which its member functions would find first.
constexpr std::uint32_t open_alpha_bit = 1;

/// Whether a block of the picture was seen in the last tick, open or solid.
constexpr bool seen_now(std::uint32_t c) noexcept
{
    return (c >> 24U) >= (seen_alpha & ~open_alpha_bit);
}

/// Colours added up, to be averaged.
struct Sum
{
    std::array<std::uint32_t, 3> rgb{ };
    std::uint32_t count = 0;

    void add(std::uint32_t colour) noexcept
    {
        rgb[0] += colour & 0xffU;
        rgb[1] += (colour >> 8U) & 0xffU;
        rgb[2] += (colour >> 16U) & 0xffU;
        ++count;
    }

    std::uint32_t average() const noexcept
    {
        if (count == 0)
            return 0;
        return (rgb[0] / count) | (rgb[1] / count) << 8U | (rgb[2] / count) << 16U;
    }
};

} // namespace

Minimap &World::minimap() noexcept
{
    return d->minimap;
}

const Minimap &World::minimap() const noexcept
{
    return d->minimap;
}

const MinimapPicture &World::minimap_picture() const noexcept
{
    return d->minimap_picture;
}

/// The sight saw cell `i` this tick, its mark `mark`: its block is drawn again.
void World::Impl::minimap_saw(int i, std::uint32_t mark)
{
    const int cells_a_block = minimap_picture.cells;
    const int block =
            (i / width / cells_a_block) * minimap_picture.width + (i % width) / cells_a_block;
    auto &seen = minimap_state.seen[static_cast<std::size_t>(block)];
    if (seen == mark)
        return;
    seen = mark;
    minimap_touch(block);
}

void World::Impl::minimap_touch(int block)
{
    auto &dirty = minimap_state.dirty[static_cast<std::size_t>(block)];
    if (dirty != 0)
        return;
    dirty = 1;
    minimap_state.touched.push_back(block);
}

/// A block's pixel (D3): the average of its remembered solid cells if most of those it
/// remembers are solid, else of the others, so a passage stays open and a wall closed;
/// alpha 0 where it remembers none.
std::uint32_t World::Impl::minimap_colour(int bx, int by) const
{
    const auto &memory = SightAccess::memory(sight);
    const int n = minimap_picture.cells;
    Sum solid;
    Sum open;
    for (int y = by * n; y < std::min(height, (by + 1) * n); ++y) {
        for (int x = bx * n; x < std::min(width, (bx + 1) * n); ++x) {
            const std::uint32_t m = memory[static_cast<std::size_t>(index(x, y))];
            if ((m & detail::remembered_bit) == 0)
                continue;
            const auto material = static_cast<MaterialId>(m & 0xffffU);
            const State state = compiled.def(material).state;
            const bool fills = material != 0 && !compiled.drawn_as_air(material)
                    && (state == State::solid || state == State::powder);
            (fills ? solid : open).add(remembered_colour(m, x, y));
        }
    }
    if (solid.count + open.count == 0)
        return 0;
    const bool fills = solid.count > open.count;
    const std::uint32_t rgb = fills ? solid.average() : open.average();
    // Seen in the last tick; before the first, the mark is 0, as a block never seen is.
    const std::uint32_t mark = SightAccess::mark(sight);
    const bool lit = mark != 0
            && minimap_state.seen[static_cast<std::size_t>(by * minimap_picture.width + bx)]
                    == mark;
    const std::uint32_t alpha =
            (lit ? seen_alpha : remembered_alpha) & (fills ? ~0U : ~open_alpha_bit);
    return rgb | alpha << 24U;
}

/// The whole picture made again, for the world's size and the minimap's `cells`.
void World::Impl::minimap_remake()
{
    MinimapPicture &p = minimap_picture;
    MinimapState &s = minimap_state;
    p.cells = std::clamp(minimap.cells, 1, 16);
    p.width = (width + p.cells - 1) / p.cells;
    p.height = (height + p.cells - 1) / p.cells;
    const auto blocks = static_cast<std::size_t>(p.width) * static_cast<std::size_t>(p.height);
    p.rgba.assign(blocks, 0);
    p.blocks_seen = 0;
    s.seen.assign(blocks, 0);
    s.dirty.assign(blocks, 0);
    s.touched.clear();
    s.lit.clear();
    s.world_width = width;
    s.world_height = height;
    s.generation = SightAccess::generation(sight);
    if (SightAccess::memory(sight).size() == cells.size()) {
        // The blocks the sight saw in the last tick are lit, as they will be kept.
        const auto &now = SightAccess::now(sight);
        const std::uint32_t mark = SightAccess::mark(sight);
        for (std::size_t i = 0; mark != 0 && i < now.size(); ++i) {
            if (now[i] == mark)
                minimap_saw(static_cast<int>(i), mark);
        }
        std::fill(s.dirty.begin(), s.dirty.end(), std::uint8_t{ 0 });
        s.touched.clear();
        for (int by = 0; by < p.height; ++by) {
            for (int bx = 0; bx < p.width; ++bx) {
                const std::uint32_t c = minimap_colour(bx, by);
                p.rgba[static_cast<std::size_t>(by * p.width + bx)] = c;
                p.blocks_seen += c != 0 ? 1 : 0;
                if (seen_now(c))
                    s.lit.push_back(by * p.width + bx);
            }
        }
    }
    p.first_row = 0;
    p.rows = p.height;
}

const MinimapPicture &World::update_minimap()
{
    Impl &w = *d;
    MinimapPicture &p = w.minimap_picture;
    Impl::MinimapState &s = w.minimap_state;
    if (w.minimap.shown == MinimapShown::hidden) {
        s.active = false;
        p.rows = 0;
        return p;
    }
    if (!s.active || s.world_width != w.width || s.world_height != w.height
        || s.generation != SightAccess::generation(w.sight)
        || p.cells != std::clamp(w.minimap.cells, 1, 16)) {
        w.minimap_remake();
        s.active = true;
    } else {
        // Those drawn lit, which may not be now; and those the sight saw.
        for (const int block : s.lit)
            w.minimap_touch(block);
        s.lit.clear();
        int first = p.height;
        int last = -1;
        for (const int block : s.touched) {
            const int bx = block % p.width;
            const int by = block / p.width;
            const std::uint32_t c = w.minimap_colour(bx, by);
            std::uint32_t &was = p.rgba[static_cast<std::size_t>(block)];
            p.blocks_seen += (c != 0 ? 1 : 0) - (was != 0 ? 1 : 0);
            was = c;
            if (seen_now(c))
                s.lit.push_back(block);
            s.dirty[static_cast<std::size_t>(block)] = 0;
            first = std::min(first, by);
            last = std::max(last, by);
        }
        s.touched.clear();
        p.first_row = last < 0 ? 0 : first;
        p.rows = last < 0 ? 0 : last - first + 1;
    }
    return p;
}

} // namespace mote
