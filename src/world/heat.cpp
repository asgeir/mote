// Heat (design 0080): each cell's temperature, conducted between neighbours where it is
// still moving, the open air cooling towards the ambient, and the changes of state it
// brings.

#include <mote/world.h>

#include "world/world_impl.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <string>

namespace mote {

namespace {

/// A pair of cells exchanges this share of their difference, times the lesser of their
/// conductions (D2). At most ¼, with four neighbours, or a cell could overshoot them.
constexpr float exchange_rate = 0.25f;
/// A gas goes this share of the way to the ambient a tick, times its conduction (D2).
constexpr float relax_rate = 0.5f;
/// Any other cell that isn't held goes this share of the way a tick, while heat moves
/// round it: about half in two minutes. Rock is never quite still in a world with a fire
/// in it, and this is the rest of the world it would lose heat to; without it, a steady
/// fire warms its rock farther and farther for ever (implementation notes).
constexpr float cooling = 0.0001f;
/// A glowing cell open to a gas goes this share of the way to the ambient a tick, times
/// its hotness (D4): about a degree a tick at 1100 °C.
constexpr float radiation = 0.0015f;
/// Degrees: two cells closer than this pass no heat, so the fringe of a warm place goes
/// to sleep rather than creep outwards a fraction of a degree a tick.
constexpr float still = 2.0f;
/// Degrees: a gas this close to the ambient takes it.
constexpr float moving = 0.5f;
/// Degrees past a threshold at which a cell is sure to change in a tick; just past it, a
/// small chance, so a change takes time, as the heat it takes would (D3).
constexpr float change_pace = 25.0f;
constexpr float least_change = 0.02f;

/// Whether a cell can be at `t`: from absolute zero to the hottest. NaN can't.
bool possible(float t) noexcept
{
    return t >= absolute_zero && t <= hottest;
}

/// `r` grown by the given cells on each side, within `bounds`; empty if it is.
detail::Rect grown(const detail::Rect &r, int left, int up, int right, int down,
                   const detail::Rect &bounds) noexcept
{
    if (r.empty())
        return r;
    detail::Rect g{ std::max(bounds.x0, r.x0 - left), std::max(bounds.y0, r.y0 - up),
                    std::min(bounds.x1, r.x1 + right), std::min(bounds.y1, r.y1 + down) };
    if (g.x0 > g.x1 || g.y0 > g.y1)
        return detail::Rect{ };
    return g;
}

/// The smallest rectangle holding both.
detail::Rect joined(const detail::Rect &a, const detail::Rect &b) noexcept
{
    if (a.empty())
        return b;
    if (b.empty())
        return a;
    return { std::min(a.x0, b.x0), std::min(a.y0, b.y0), std::max(a.x1, b.x1),
             std::max(a.y1, b.y1) };
}

} // namespace

/// The cells of chunk (cx, cy) the heat pass visits. For the exchanges, the cells in its
/// own and its right, lower and lower-right neighbours' rectangles, or just left of or
/// above them: each cell exchanges with the one to its right and the one below, so each
/// pair once. For settling, any cell an exchange may have touched. Either way, only the
/// chunk's own cells, so none is visited twice.
detail::Rect World::Impl::heat_visit(int cx, int cy, bool settling) const noexcept
{
    const detail::Rect bounds{ cx * World::chunk_size, cy * World::chunk_size,
                               (cx + 1) * World::chunk_size - 1, (cy + 1) * World::chunk_size - 1 };
    const int least = settling ? -1 : 0;
    const int grow = settling ? 1 : 0;
    detail::Rect visit;
    for (int dy = least; dy <= 1; ++dy) {
        for (int dx = least; dx <= 1; ++dx) {
            const int nx = cx + dx;
            const int ny = cy + dy;
            if (nx < 0 || ny < 0 || nx >= chunks_x || ny >= chunks_y)
                continue;
            const detail::Rect &r =
                    chunks[static_cast<std::size_t>(ny * chunks_x + nx)].heat_current;
            visit = joined(visit, grown(r, 1, 1, grow, grow, bounds));
        }
    }
    return visit;
}

void World::Impl::step_heat()
{
    bool any = false;
    for (detail::Chunk &chunk : chunks) {
        chunk.heat_current = chunk.heat_next;
        chunk.heat_next = detail::Rect{ };
        any = any || !chunk.heat_current.empty();
    }
    warm = 0;
    if (!any)
        return;
    for (int cy = 0; cy < chunks_y; ++cy) {
        for (int cx = 0; cx < chunks_x; ++cx) {
            const detail::Rect visit = heat_visit(cx, cy, false);
            for (int y = visit.y0; !visit.empty() && y <= visit.y1; ++y) {
                for (int x = visit.x0; x <= visit.x1; ++x) {
                    exchange_heat(x, y, x + 1, y);
                    exchange_heat(x, y, x, y + 1);
                    ++warm;
                }
            }
        }
    }
    for (int cy = 0; cy < chunks_y; ++cy) {
        for (int cx = 0; cx < chunks_x; ++cx) {
            const detail::Rect visit = heat_visit(cx, cy, true);
            for (int y = visit.y0; !visit.empty() && y <= visit.y1; ++y) {
                for (int x = visit.x0; x <= visit.x1; ++x)
                    settle_heat(x, y);
            }
        }
    }
}

/// Cells (x, y) and (tx, ty) exchange heat by the lesser of their conductions (D2). A
/// body's cells take no part. Both stay in the heat pass while they differ by much.
void World::Impl::exchange_heat(int x, int y, int tx, int ty) noexcept
{
    if (!inside(tx, ty))
        return;
    const detail::Cell &a = at(x, y);
    const detail::Cell &b = at(tx, ty);
    if ((a.flags & detail::body_flag) != 0 || (b.flags & detail::body_flag) != 0)
        return;
    const float k = exchange_rate
            * std::min(compiled.thermal(a.material).conduction,
                       compiled.thermal(b.material).conduction);
    if (k <= 0)
        return;
    float &ta = temperature[static_cast<std::size_t>(index(x, y))];
    float &tb = temperature[static_cast<std::size_t>(index(tx, ty))];
    const float difference = tb - ta;
    if (std::abs(difference) <= still)
        return;
    ta += k * difference;
    tb -= k * difference;
    warm_up(x, y);
    warm_up(tx, ty);
}

/// Whether a cell at (x, y) has a gas beside it, above or below, as a glowing cell's
/// surface does.
bool World::Impl::open_to_gas(int x, int y) const noexcept
{
    return std::ranges::any_of(detail::neighbours, [&](const auto &n) {
        const int nx = x + n[0];
        const int ny = y + n[1];
        return inside(nx, ny) && compiled.thermal(at(nx, ny).material).gas;
    });
}

/// Whether a cell at (x, y) may set into `becomes`: a loose cell sets into a solid only
/// where it rests on a solid or a powder, so a crust riding a flow doesn't roof it over
/// (design 0080, D6).
bool World::Impl::at_rest(int x, int y, MaterialId becomes) const noexcept
{
    const State now = compiled.def(at(x, y).material).state;
    if (now == State::solid || compiled.def(becomes).state != State::solid)
        return true;
    if (!inside(x, y + 1))
        return true;
    const State below = compiled.def(at(x, y + 1).material).state;
    return below == State::solid || below == State::powder;
}

/// After the exchanges: a held cell takes its temperature again; a gas cools towards the
/// ambient; a cell past a threshold may change (D3, D8).
void World::Impl::settle_heat(int x, int y) noexcept
{
    const detail::Cell &cell = at(x, y);
    if ((cell.flags & detail::body_flag) != 0)
        return;
    const detail::Thermal &th = compiled.thermal(cell.material);
    float &t = temperature[static_cast<std::size_t>(index(x, y))];
    if (th.hold) {
        t = th.temperature;
        return;
    }
    if (th.gas) {
        t += (ambient_temperature - t) * relax_rate * th.conduction;
        if (std::abs(t - ambient_temperature) <= moving) {
            t = ambient_temperature;
        } else {
            warm_up(x, y);
        }
    } else {
        if (!th.insulated)
            t += (ambient_temperature - t) * cooling;
        if (t > detail::red_hot && th.glows_when_hot && open_to_gas(x, y)) {
            // A glowing cell open to the air gives its heat off as light, the brighter the
            // faster, so the surface of a flow sets into crust over a core that stays
            // molten (implementation notes).
            t += (ambient_temperature - t) * radiation * detail::hotness(t);
            warm_up(x, y);
        }
    }
    if (!th.changes)
        return;
    float past = 0;
    MaterialId becomes = detail::CompiledMaterials::unchanged;
    if (t > th.ignites_at) {
        past = t - th.ignites_at;
        becomes = th.ignites_to;
    } else if (t > th.melts_at) {
        past = t - th.melts_at;
        becomes = th.melts_to;
    } else if (t < th.freezes_at && at_rest(x, y, th.freezes_to)) {
        past = th.freezes_at - t;
        becomes = th.freezes_to;
    }
    if (becomes == detail::CompiledMaterials::unchanged)
        return;
    const float chance = std::min(1.0f, least_change + past / change_pace);
    if (detail::unit(draw(x, y, detail::Purpose::heat_change)) < chance) {
        change_keeping_heat(x, y, becomes);
        changed(x, y);
    } else {
        warm_up(x, y); // still past it: looked at again next tick
    }
}

// ---- The public API (D9) ----

float World::temperature_at(int x, int y) const noexcept
{
    return d->inside(x, y) ? d->temperature[static_cast<std::size_t>(d->index(x, y))]
                           : d->ambient_temperature;
}

void World::set_temperature(int x, int y, float degrees)
{
    if (!possible(degrees))
        throw std::invalid_argument("mote::World: a temperature must be from -273.15 to 100000");
    if (!d->inside(x, y))
        return;
    d->temperature[static_cast<std::size_t>(d->index(x, y))] = degrees;
    d->warm_up(x, y);
}

void World::heat(int x, int y, int radius, float degrees)
{
    if (!std::isfinite(degrees))
        throw std::invalid_argument("mote::World: heat's degrees must be finite");
    d->for_each_in_circle(x, y, radius, [&](int cx, int cy) {
        float &t = d->temperature[static_cast<std::size_t>(d->index(cx, cy))];
        t = std::clamp(t + degrees, absolute_zero, hottest);
        d->warm_up(cx, cy);
    });
}

float World::ambient_temperature() const noexcept
{
    return d->ambient_temperature;
}

void World::set_ambient_temperature(float degrees)
{
    if (!possible(degrees)) {
        throw std::invalid_argument(
                "mote::World: the ambient temperature must be from -273.15 to 100000");
    }
    // Cells still at the old ambient are at the new one, so a world at rest stays at rest;
    // the rest find it through the air.
    const float was = d->ambient_temperature;
    d->ambient_temperature = degrees;
    for (std::size_t i = 0; i < d->temperature.size(); ++i) {
        float &t = d->temperature[i];
        if (t == was) {
            t = degrees;
            const int x = static_cast<int>(i) % d->width;
            const int y = static_cast<int>(i) / d->width;
            if (d->heat_matters(d->cells[i].material, t))
                d->warm_up(x, y);
        }
    }
}

std::size_t World::warm_cells() const noexcept
{
    return d->warm;
}

} // namespace mote
