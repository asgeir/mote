// Coatings (design 0024): a thin layer on a cell, kept in its spare flags (D2), grown on
// random picks (D3) over open faces (D4), changed by coating reactions (D5), and drawn
// patchy over its cell's colour (D7).

#include "world/world_impl.h"

#include <algorithm>
#include <stdexcept>
#include <string>

namespace mote {

namespace {

/// A hash of a cell's place, the same each tick, for how a coating is drawn (D7).
std::uint64_t place_hash(std::uint64_t seed, int x, int y) noexcept
{
    constexpr std::uint64_t salt = 0x636f6174696e67; // "coating"
    return detail::mix(seed ^ salt
                       ^ (std::uint64_t{ static_cast<std::uint32_t>(x) } << 32
                          | static_cast<std::uint32_t>(y)));
}

} // namespace

/// A neighbour is air or a gas: the coating there faces the open (D4).
bool World::Impl::open_face(int x, int y) const noexcept
{
    return std::ranges::any_of(detail::neighbours, [&](const auto &n) {
        const int nx = x + n[0];
        const int ny = y + n[1];
        return inside(nx, ny) && compiled.def(at(nx, ny).material).state == State::gas;
    });
}

void World::Impl::coat(int x, int y, std::uint8_t coating, std::uint8_t amount) noexcept
{
    detail::set_coating(at(x, y), coating, amount);
    if (coating == 0 || amount == 0)
        return;
    chunk_of(x, y).coated = true;
    // A sleeping chunk's glowing cells are looked for only if it glowed last tick (design
    // 0020, D3): one that gains a glowing coating must be looked at.
    const auto k = static_cast<std::size_t>((y / chunk_size) * chunks_x + x / chunk_size);
    if (compiled.coating(coating).glows && k < lighting.chunk_glows.size())
        lighting.chunk_glows[k] = 1;
}

/// A picked cell (D3): with its coating's growth, it spreads to a neighbour it grows on,
/// uncoated and facing the open, or else thickens (D4). True if it grew.
bool World::Impl::grow_at(int x, int y)
{
    const detail::Cell &cell = at(x, y);
    const std::uint8_t c = detail::coating_of(cell);
    if (c == 0)
        return false;
    const detail::Coating &coating = compiled.coating(c);
    const std::uint64_t r = draw(x, y, detail::Purpose::coating_growth);
    if (detail::unit(r) >= coating.growth)
        return false;
    const auto &n = detail::neighbours[(r >> 32) & 3U];
    const int nx = x + n[0];
    const int ny = y + n[1];
    if (inside(nx, ny)) {
        const detail::Cell &next = at(nx, ny);
        if (coating.grows_on[next.material] != 0 && detail::coating_of(next) == 0
            && (next.flags & detail::body_flag) == 0 && open_face(nx, ny)) {
            coat(nx, ny, c, 1);
            return true;
        }
        // Onto the back wall behind an open neighbour (design 0042, D2).
        if (!back.empty() && compiled.def(next.material).state == State::gas) {
            const detail::BackCell &behind = back[static_cast<std::size_t>(index(nx, ny))];
            if (coating.grows_on[behind.material] != 0 && detail::coating_of(behind) == 0) {
                coat_back(nx, ny, c, 1);
                return true;
            }
        }
    }
    const std::uint8_t amount = detail::amount_of(cell);
    if (amount >= coating.most)
        return false;
    coat(x, y, c, static_cast<std::uint8_t>(amount + 1));
    return true;
}

/// After the grid's update: a few cells picked from each chunk that may hold a coating,
/// and one chunk a tick scanned to find whether it still does (D3). Nothing here wakes a
/// chunk; the view is drawn whole each frame, so a grown cell shows anyway.
void World::Impl::grow_coatings()
{
    coatings_picked = 0;
    coatings_grown = 0;
    if (compiled.coatings() == 0 || chunks.empty())
        return;
    {
        detail::Chunk &chunk = chunks[coating_scan];
        const int cx = static_cast<int>(coating_scan) % chunks_x * chunk_size;
        const int cy = static_cast<int>(coating_scan) / chunks_x * chunk_size;
        bool any = false;
        for (int y = cy; y < std::min(height, cy + chunk_size) && !any; ++y) {
            for (int x = cx; x < std::min(width, cx + chunk_size); ++x) {
                if (detail::coating_of(at(x, y)) != 0
                    || (!back.empty()
                        && detail::coating_of(back[static_cast<std::size_t>(index(x, y))]) != 0)) {
                    any = true;
                    break;
                }
            }
        }
        chunk.coated = any;
        coating_scan = (coating_scan + 1) % chunks.size();
    }
    for (std::size_t k = 0; k < chunks.size(); ++k) {
        if (!chunks[k].coated)
            continue;
        const int cx = static_cast<int>(k) % chunks_x * chunk_size;
        const int cy = static_cast<int>(k) / chunks_x * chunk_size;
        for (int pick = 0; pick < coating_picks; ++pick) {
            const std::uint64_t r = draw(cx + pick, cy, detail::Purpose::coating_pick);
            const int x = cx + static_cast<int>(r % chunk_size);
            const int y = cy + static_cast<int>((r >> 16) % chunk_size);
            if (!inside(x, y))
                continue;
            ++coatings_picked;
            // The back cell behind is picked with it (design 0042, D2).
            const bool grew = grow_at(x, y);
            const bool back_grew = !back.empty() && grow_back_at(x, y);
            if (grew || back_grew)
                ++coatings_grown;
        }
    }
}

/// The first of the coating's reactions that fires with one of the cell's four
/// neighbours (D5), as react() does for materials. True if the cell became another
/// material.
bool World::Impl::react_coating(int x, int y, detail::Chunk &chunk)
{
    const std::uint8_t c = detail::coating_of(at(x, y));
    if (c == 0)
        return false;
    const auto &rules = compiled.coating(c).rules;
    if (rules.empty())
        return false;
    const std::uint64_t base = draw(x, y, detail::Purpose::reaction) ^ 0x636f6174ULL;
    bool possible = false;
    for (std::size_t i = 0; i < detail::neighbours.size(); ++i) {
        const int nx = x + detail::neighbours[i][0];
        const int ny = y + detail::neighbours[i][1];
        if (!inside(nx, ny))
            continue;
        const MaterialId neighbour = at(nx, ny).material;
        for (std::size_t r = 0; r < rules.size(); ++r) {
            const detail::Coating::Rule &rule = rules[r];
            if (rule.neighbour != neighbour)
                continue;
            possible = true;
            // A draw for each rule and neighbour, so each rule has the chance it says, as
            // react() does (design 0037, implementation notes); the first keeps its draw.
            const std::uint64_t which = i + detail::neighbours.size() * r;
            if (detail::unit(detail::mix(base + which)) >= rule.probability)
                continue;
            if (rule.neighbour_becomes != detail::CompiledMaterials::unchanged) {
                make(nx, ny, rule.neighbour_becomes);
                mark_moved(nx, ny, chunk);
                changed(nx, ny);
            }
            if (rule.coating_becomes != detail::Coating::kept) {
                const std::uint8_t amount = detail::amount_of(at(x, y));
                coat(x, y, rule.coating_becomes,
                     rule.coating_becomes == 0
                             ? std::uint8_t{ 0 }
                             : std::min(amount, compiled.coating(rule.coating_becomes).most));
                changed(x, y);
            }
            return false;
        }
    }
    if (possible)
        wake(x, y);
    return false;
}

/// The coating's colour where a hash of the place is below its amount, out of 7, and the
/// cell's own elsewhere (D7).
std::uint32_t World::Impl::coated(int x, int y, std::uint32_t rgba) const noexcept
{
    const detail::Cell &cell = at(x, y);
    const std::uint8_t c = detail::coating_of(cell);
    if (c == 0)
        return rgba;
    return coat_colour(c, detail::amount_of(cell), x, y, rgba);
}

std::uint32_t World::Impl::coat_colour(std::uint8_t coating, std::uint8_t amount, int x, int y,
                                       std::uint32_t rgba) const noexcept
{
    const std::uint64_t h = place_hash(seed, x, y);
    if (static_cast<std::uint8_t>(h % 7) >= amount)
        return rgba;
    const auto &colours = compiled.coating(coating).colours;
    return colours[(h / 7) % colours.size()];
}

// ---- The World's API (D8) ----

namespace {

std::uint8_t checked(const detail::CompiledMaterials &compiled, CoatingId coating, int amount)
{
    if (coating == 0 || coating > compiled.coatings())
        throw std::out_of_range("mote::World: no coating " + std::to_string(coating));
    return static_cast<std::uint8_t>(std::clamp(amount, 0, int{ compiled.coating(coating).most }));
}

} // namespace

bool World::coat(int x, int y, CoatingId coating, int amount)
{
    const std::uint8_t a = checked(d->compiled, coating, amount);
    if (!d->inside(x, y) || d->at(x, y).material == 0)
        return false;
    d->coat(x, y, coating, a);
    d->wake(x, y); // so its reactions are tried, as a cell made by fill_rect is
    return true;
}

std::size_t World::coat_rect(int x0, int y0, int x1, int y1, CoatingId coating, int amount)
{
    const std::uint8_t a = checked(d->compiled, coating, amount);
    const detail::Coating &c = d->compiled.coating(coating);
    std::size_t n = 0;
    for (int y = std::max(0, std::min(y0, y1)); y <= std::min(d->height - 1, std::max(y0, y1));
         ++y) {
        for (int x = std::max(0, std::min(x0, x1)); x <= std::min(d->width - 1, std::max(x0, x1));
             ++x) {
            if (c.grows_on[d->at(x, y).material] == 0)
                continue;
            d->coat(x, y, coating, a);
            d->wake(x, y);
            ++n;
        }
    }
    return n;
}

World::CoatingAt World::coating_at(int x, int y) const noexcept
{
    if (!d->inside(x, y))
        return { };
    const detail::Cell &cell = d->at(x, y);
    return { detail::coating_of(cell), detail::amount_of(cell) };
}

void World::set_coating_picks(int picks)
{
    if (picks < 0 || picks > chunk_size * chunk_size)
        throw std::out_of_range("mote::World: coating picks must be from 0 to 4096");
    d->coating_picks = picks;
}

int World::coating_picks() const noexcept
{
    return d->coating_picks;
}

std::size_t World::coatings_picked() const noexcept
{
    return d->coatings_picked;
}

std::size_t World::coatings_grown() const noexcept
{
    return d->coatings_grown;
}

} // namespace mote
