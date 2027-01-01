// The back layer and the backdrops (design 0042): a material for each cell behind the
// grid, painted by the game and not simulated (D1, D2), but for the coatings that grow on
// it and react with the cell in front; drawn darker where the cell in front is air (D3).
// The backdrops are only kept here: the renderer loads and draws them (D9).

#include "world/world_impl.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace mote {

using detail::BackCell;

bool World::Impl::back_shows(int x, int y) const noexcept
{
    if (!drawing_back())
        return false;
    const auto i = static_cast<std::size_t>(index(x, y));
    const MaterialId front = cells[i].material;
    return back[i].material != 0 && (front == 0 || compiled.drawn_as_air(front));
}

std::uint32_t World::Impl::back_colour(int x, int y) const noexcept
{
    const BackCell &b = back[static_cast<std::size_t>(index(x, y))];
    const auto &colours = compiled.def(b.material).colours;
    std::uint32_t c = colours[b.variant % colours.size()];
    if (const std::uint8_t coating = detail::coating_of(b); coating != 0)
        c = coat_colour(coating, detail::amount_of(b), x, y, c);
    const auto channel = [&](unsigned shift) {
        const auto v = static_cast<float>((c >> shift) & 0xffU) * back_shade;
        return static_cast<std::uint32_t>(std::lround(v)) << shift;
    };
    return (c & 0xff000000U) | channel(0) | channel(8) | channel(16);
}

void World::Impl::colour_back(std::span<std::uint32_t> rgba) const
{
    if (!drawing_back())
        return;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const auto i = static_cast<std::size_t>(index(x, y));
            if (cells[i].material == 0 && back[i].material != 0)
                rgba[i] = back_colour(x, y);
        }
    }
}

std::uint32_t World::Impl::remembered_colour(std::uint32_t memory, int x, int y) const
{
    const auto material = static_cast<MaterialId>(memory & 0xffff);
    const auto variant = static_cast<std::uint8_t>(memory >> 16);
    // Remembered air shows the back behind it as it is now (D8): the back changes only by
    // the game's hand and its coatings.
    if ((material == 0 || compiled.drawn_as_air(material)) && drawing_back()
        && back[static_cast<std::size_t>(index(x, y))].material != 0)
        return back_colour(x, y);
    const auto &colours = compiled.def(material).colours;
    return colours[variant % colours.size()];
}

void World::Impl::paint_back_cell(int x, int y, MaterialId material) noexcept
{
    if (back.empty()) {
        if (material == 0)
            return;
        back.assign(cells.size(), BackCell{ });
    }
    // Its variant is picked now, as a front cell's is when it is made, so a pattern lines
    // up with the front's (design 0023, D2) and a speckle stays put.
    back[static_cast<std::size_t>(index(x, y))] = { .material = material,
                                                    .variant = new_cell(x, y, material).variant,
                                                    .flags = 0 };
}

void World::Impl::coat_back(int x, int y, std::uint8_t coating, std::uint8_t amount) noexcept
{
    detail::set_coating(back[static_cast<std::size_t>(index(x, y))], coating, amount);
    if (coating == 0 || amount == 0)
        return;
    chunk_of(x, y).coated = true;
    const auto k = static_cast<std::size_t>((y / chunk_size) * chunks_x + x / chunk_size);
    if (compiled.coating(coating).glows && k < lighting.chunk_glows.size())
        lighting.chunk_glows[k] = 1;
}

/// A picked back cell (D2): with its coating's growth, it spreads to a back neighbour it
/// grows on whose front is open, or to a front neighbour beside the open cell in front of
/// it, or else thickens.
bool World::Impl::grow_back_at(int x, int y)
{
    const BackCell &cell = back[static_cast<std::size_t>(index(x, y))];
    const std::uint8_t c = detail::coating_of(cell);
    if (c == 0)
        return false;
    const detail::Coating &coating = compiled.coating(c);
    const std::uint64_t r = draw(x, y, detail::Purpose::back_growth);
    if (detail::unit(r) >= coating.growth)
        return false;
    const auto &n = detail::neighbours[(r >> 32) & 3U];
    const int nx = x + n[0];
    const int ny = y + n[1];
    if (inside(nx, ny)) {
        const BackCell &next = back[static_cast<std::size_t>(index(nx, ny))];
        const detail::Cell &front = at(nx, ny);
        const bool open = compiled.def(front.material).state == State::gas;
        if (open && coating.grows_on[next.material] != 0 && detail::coating_of(next) == 0) {
            coat_back(nx, ny, c, 1);
            return true;
        }
        // Onto a wall's face beside the open cell in front of this one.
        if (!open && compiled.def(at(x, y).material).state == State::gas
            && coating.grows_on[front.material] != 0 && detail::coating_of(front) == 0
            && (front.flags & detail::body_flag) == 0) {
            coat(nx, ny, c, 1);
            return true;
        }
    }
    const std::uint8_t amount = detail::amount_of(cell);
    if (amount >= coating.most)
        return false;
    coat_back(x, y, c, static_cast<std::uint8_t>(amount + 1));
    return true;
}

/// The back cell's coating's reactions (D2), as react_coating() tries a front cell's, with
/// one neighbour: the cell in front. One draw for all its rules with that neighbour.
void World::Impl::react_back(int x, int y, detail::Chunk &chunk)
{
    BackCell &b = back[static_cast<std::size_t>(index(x, y))];
    const std::uint8_t c = detail::coating_of(b);
    if (c == 0)
        return;
    const auto &rules = compiled.coating(c).rules;
    if (rules.empty())
        return;
    const MaterialId front = at(x, y).material;
    const float u = detail::unit(draw(x, y, detail::Purpose::back_reaction));
    bool possible = false;
    for (const detail::Coating::Rule &rule : rules) {
        if (rule.neighbour != front)
            continue;
        possible = true;
        if (u >= rule.probability)
            continue;
        if (rule.neighbour_becomes != detail::CompiledMaterials::unchanged) {
            make(x, y, rule.neighbour_becomes);
            mark_moved(x, y, chunk);
            changed(x, y);
        }
        if (rule.coating_becomes != detail::Coating::kept) {
            const std::uint8_t amount = detail::amount_of(b);
            coat_back(x, y, rule.coating_becomes,
                      rule.coating_becomes == 0
                              ? std::uint8_t{ 0 }
                              : std::min(amount, compiled.coating(rule.coating_becomes).most));
            changed(x, y);
        }
        return;
    }
    if (possible)
        wake(x, y);
}

// ---- The World's API ----

namespace {

void check_material(const detail::CompiledMaterials &compiled, MaterialId material)
{
    if (material >= compiled.count())
        throw std::out_of_range("mote::World: no material " + std::to_string(material));
}

} // namespace

void World::paint_back(int x0, int y0, int x1, int y1, MaterialId material)
{
    check_material(d->compiled, material);
    for (int y = std::max(0, std::min(y0, y1)); y <= std::min(d->height - 1, std::max(y0, y1));
         ++y) {
        for (int x = std::max(0, std::min(x0, x1)); x <= std::min(d->width - 1, std::max(x0, x1));
             ++x) {
            d->paint_back_cell(x, y, material);
        }
    }
}

void World::paint_back_circle(int x, int y, int radius, MaterialId material)
{
    check_material(d->compiled, material);
    d->for_each_in_circle(x, y, radius,
                          [&](int cx, int cy) { d->paint_back_cell(cx, cy, material); });
}

MaterialId World::back_at(int x, int y) const noexcept
{
    if (d->back.empty() || !d->inside(x, y))
        return 0;
    return d->back[static_cast<std::size_t>(d->index(x, y))].material;
}

World::CoatingAt World::back_coating_at(int x, int y) const noexcept
{
    if (d->back.empty() || !d->inside(x, y))
        return { };
    const BackCell &b = d->back[static_cast<std::size_t>(d->index(x, y))];
    return { detail::coating_of(b), detail::amount_of(b) };
}

bool World::coat_back(int x, int y, CoatingId coating, int amount)
{
    if (coating == 0 || coating > d->compiled.coatings())
        throw std::out_of_range("mote::World: no coating " + std::to_string(coating));
    const auto a = static_cast<std::uint8_t>(
            std::clamp(amount, 0, int{ d->compiled.coating(coating).most }));
    if (back_at(x, y) == 0)
        return false;
    d->coat_back(x, y, coating, a);
    d->wake(x, y); // so its reactions are tried
    return true;
}

void World::set_back_shade(float shade)
{
    if (std::isnan(shade) || shade < 0 || shade > 1)
        throw std::out_of_range("mote::World::set_back_shade: the shade is from 0 to 1");
    d->back_shade = shade;
}

float World::back_shade() const noexcept
{
    return d->back_shade;
}

bool World::has_back() const noexcept
{
    return !d->back.empty();
}

void World::set_back_drawn(bool drawn) noexcept
{
    d->back_drawn = drawn;
}

bool World::back_drawn() const noexcept
{
    return d->back_drawn;
}

void detail::check_backdrops(const std::vector<Backdrop> &backdrops)
{
    const auto refuse = [](const std::string &what) {
        throw std::invalid_argument("mote::World::set_backdrops: " + what);
    };
    if (backdrops.size() > max_backdrops)
        refuse("at most " + std::to_string(max_backdrops) + " backdrops");
    const auto unit = [](float v) { return v >= 0 && v <= 1; };
    for (const Backdrop &b : backdrops) {
        if (b.image.empty())
            refuse("a backdrop needs an image");
        if (!(b.texel > 0))
            refuse("a backdrop's texel is above 0");
        if (!unit(b.scroll_x) || !unit(b.scroll_y))
            refuse("a backdrop's scroll is from 0 to 1");
    }
}

void World::set_backdrops(std::vector<Backdrop> backdrops)
{
    detail::check_backdrops(backdrops);
    d->backdrops = std::move(backdrops);
}

const std::vector<Backdrop> &World::backdrops() const noexcept
{
    return d->backdrops;
}

} // namespace mote
