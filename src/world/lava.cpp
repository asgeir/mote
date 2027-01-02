// A liquid with a yield strength, such as lava (design 0080, D5 to D7): it holds a mound
// and a slope, moves when the drop beside it or the weight on it is enough, clings to
// what it touches, and, while hot, throws blobs of itself into the air.

#include <mote/world.h>

#include "world/world_impl.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace mote {

namespace {

/// Cells a second: how fast a blob leaves the surface, upwards, at least and at most; and
/// sideways, at most either way (D7).
constexpr float burst_least = 18;
constexpr float burst_most = 42;
constexpr float burst_across = 14;
/// Degrees: how much hotter a cell must be than its neighbour to push past it (advance()).
constexpr float hotter_core = 30;
/// The chance a tick that flowing lava melts the crust or basalt under it (wear()).
constexpr float wear_chance = 0.05f;
/// Cells a moving cell may go on down the open surface in one tick (ooze()).
constexpr int run_on = 3;
/// The share of its stickiness a falling cell with its own flow on it clings to a wall by
/// (step_thick()).
constexpr float fall_hold = 0.3f;
/// A cell that lands at this speed or more, cells a tick, may leap, by this chance
/// (leap()).
constexpr int leap_speed = 4;
constexpr float leap_chance = 0.25f;
/// Speeds from `leap_speed` to the fastest fall, 8 cells a tick, over which a leap goes
/// from its least to its highest.
constexpr float leap_range = 5;
/// A blob's cells, at most.
constexpr std::uint64_t blob_most = 4;

/// A draw's low 16 bits as a number from 0 to 1.
float fraction(std::uint64_t bits) noexcept
{
    return static_cast<float>(bits & 0xffffU) / 65535.0f;
}

} // namespace

/// Whether a cell at (x, y) touches a solid to a side or above, or, with `below`,
/// underneath too: what it may cling to (D5). Not a powder, such as its own crust, which
/// rides on it.
bool World::Impl::touches_ground(int x, int y, bool below) const noexcept
{
    const auto ground = [&](int tx, int ty) {
        // The world's edge holds as a wall does.
        return !inside(tx, ty) || compiled.def(at(tx, ty).material).state == State::solid;
    };
    return ground(x - 1, y) || ground(x + 1, y) || ground(x, y - 1) || (below && ground(x, y + 1));
}

/// How far the cell at (x, y) would go down if it stepped to `side`: the cell beside it,
/// if it may go there, and those it could then fall through, up to `most` in all (D5). It
/// may push a lighter powder aside, as lava does its crust (D6).
int World::Impl::drop_beside(int x, int y, int side, int most) const noexcept
{
    const MaterialId material = at(x, y).material;
    const int tx = x + side;
    if (!inside(tx, y))
        return 0;
    const MaterialId beside = at(tx, y).material;
    const bool loose = compiled.def(beside).state == State::powder
            && compiled.sinks_into(material, beside) && (at(tx, y).flags & detail::body_flag) == 0;
    if (!compiled.spreads_into(material, beside) && !loose)
        return 0;
    int drop = 1;
    while (drop < most && inside(tx, y + drop)
           && compiled.sinks_into(material, at(tx, y + drop).material))
        ++drop;
    return drop;
}

/// How deep the flow is at (x, y): the cell, and the liquids and powders over and under it,
/// up to `most`. The cells over it count too, so the foot of a deep flow, with its weight
/// on it, moves first and squeezes out under the crust, and its cooler top rides on it
/// (implementation notes).
int World::Impl::flow_depth(int x, int y, int most) const noexcept
{
    const auto loose = [&](int ty) {
        if (!inside(x, ty))
            return false;
        const State state = compiled.def(at(x, ty).material).state;
        return state == State::liquid || state == State::powder;
    };
    int depth = 1;
    for (int k = 1; depth < most && loose(y + k); ++k)
        ++depth;
    for (int k = 1; depth < most && loose(y - k); ++k)
        ++depth;
    return depth;
}

/// A liquid with a yield's turn (D5): it may burst (D7); then it falls, unless it clings to
/// a wall by its stickiness, or a share of it with its own flow bearing down on it, so a
/// film holds to a wall and a stream runs quickly down a steep slope; then it oozes
/// (implementation notes).
void World::Impl::step_thick(int x, int y, detail::Chunk &chunk)
{
    if (burst(x, y, chunk))
        return;
    const MaterialId material = at(x, y).material;
    const detail::Ooze &o = compiled.ooze(material);
    const float t = temperature[static_cast<std::size_t>(index(x, y))];
    const float stickiness = o.stickiness(t);
    const float draw_stick = detail::unit(draw(x, y, detail::Purpose::stick));
    if (inside(x, y + 1) && compiled.sinks_into(material, at(x, y + 1).material)) {
        // A film with nothing of its own bearing down on it clings by all its
        // stickiness, so a slope keeps a coat of it when the flow peters out.
        const bool borne = inside(x, y - 1) && at(x, y - 1).material == material;
        const float hold = borne ? stickiness * fall_hold : stickiness;
        if (draw_stick < hold && touches_ground(x, y, false)) {
            wake(x, y); // it hangs there this tick, and tries again
            return;
        }
        fall(x, y, chunk);
        return;
    }
    if (leap(x, y, chunk))
        return;
    ooze(x, y, touches_ground(x, y, true) ? draw_stick / stickiness : 1.0f, chunk);
}

/// A hot cell that has just landed fast may leap: it splashes up out of the flow and on,
/// as a cell in flight as fast as a burst throws one, the harder it landed the higher, on
/// the way it was going, keeping its heat, as lava does where it
/// catches in a gully ("lava salmon"; implementation notes).
bool World::Impl::leap(int x, int y, detail::Chunk &chunk)
{
    detail::Cell &cell = at(x, y);
    const int speed = std::max(0, static_cast<int>(cell.vy));
    cell.vy = 0;
    const MaterialId material = cell.material;
    const detail::Ooze &o = compiled.ooze(material);
    const float t = temperature[static_cast<std::size_t>(index(x, y))];
    if (speed < leap_speed || !(t > o.cold_at) || !inside(x, y - 1) || at(x, y - 1).material != 0
        || particles.size() >= detail::max_particles)
        return false;
    const std::uint64_t r = draw(x, y, detail::Purpose::burst);
    if (fraction(r >> 48U) >= leap_chance)
        return false;
    // Faster landings leap higher, up to a burst's speed.
    const float hard = std::min(1.0f, static_cast<float>(speed - leap_speed + 1) / leap_range);
    const float up = burst_least + (burst_most - burst_least) * hard * fraction(r >> 8U);
    const float across =
            static_cast<float>(heading(x, y)) * burst_across * (0.5f + fraction(r >> 24U));
    detail::Cell flying = cell;
    flying.flags &= detail::coating_bits;
    flying.vx = 0;
    particles.push_back(
            { flying, static_cast<float>(x) + 0.5f, static_cast<float>(y) - 0.5f, across, -up, t });
    make(x, y, 0);
    mark_moved(x, y, chunk);
    changed(x, y);
    return true;
}

/// A liquid with a yield's sideways move (D5): to a side where how deep the flow is there
/// times the drop beside it is at least its yield squared, as the stress at the foot of a
/// Bingham fluid grows with its depth and its slope (implementation notes). So a flow stops
/// when its edge is thinner than its yield, and a thick one runs down a slope a thin one
/// holds. While it is restless, half that will do. Over a drop of two or more it goes down
/// and across at once, and on down the open surface, as far as its `spread` across.
///
/// A cell touching a solid clings and holds this tick, staying awake, when `grip` (its
/// draw over its stickiness, or 1 or more for none) is below 1, or, with its own flow
/// bearing down on it, below one over the drop: so a stream barely clings down a steep
/// slope, and the film it leaves holds there. One with nowhere to go rests.
bool World::Impl::ooze(int x, int y, float grip, detail::Chunk &chunk)
{
    const MaterialId material = at(x, y).material;
    const detail::Ooze &o = compiled.ooze(material);
    const float t = temperature[static_cast<std::size_t>(index(x, y))];
    // A fractional need rounds up by a chance, so the flow thickens smoothly as it cools.
    const float yield = o.yield(t);
    const float square = yield * yield;
    int need = static_cast<int>(square);
    if (detail::unit(draw(x, y, detail::Purpose::yield)) < square - static_cast<float>(need))
        ++need;
    detail::Cell &cell = at(x, y);
    const int moves = std::abs(static_cast<int>(cell.vx));
    if (moves > 0)
        need = (need + 1) / 2;
    need = std::max(need, 1);
    const int first = heading(x, y);
    int side = 0;
    int drop = 0;
    for (const int s : { first, -first }) {
        const int beside = drop_beside(x, y, s, std::max(need, 2));
        // D5's rule, a drop of at least its yield, lets a thin film run down a steep
        // slope; depth times drop lets a thick flow spread and run down a gentle one.
        const bool steep = static_cast<float>(beside) >= yield;
        if (side == 0 && beside > 0
            && (steep || beside * flow_depth(x, y, (need + beside - 1) / beside) >= need)) {
            side = s;
            drop = beside;
        }
    }
    if (side == 0)
        return advance(x, y, need, grip < 1, chunk);
    const bool borne = inside(x, y - 1) && at(x, y - 1).material == material;
    if (grip * static_cast<float>(borne ? drop : 1) < 1) {
        wake(x, y);
        return false;
    }
    cell.vx = static_cast<std::int8_t>(side * (side == first && moves > 0 ? moves - 1 : moves));
    // Then on down the open surface, as far as its `spread` across and `run_on` down: along
    // the flat only to where it can go down again, so a thick flow's smooth top carries it
    // from one step to the next and it spreads, and a steep run carries it several cells a
    // tick.
    int tx = x + side;
    int ty = y + (drop >= 2 ? 1 : 0);
    const auto open = [&](int ox, int oy) {
        return inside(ox, oy) && compiled.sinks_into(material, at(ox, oy).material);
    };
    int across = std::max(1, static_cast<int>(compiled.def(material).spread)) - 1;
    int down = run_on;
    while (down > 0) {
        if (open(tx, ty + 1)) {
            ++ty;
            --down;
            continue;
        }
        int k = 1;
        while (k <= across && open(tx + side * k, ty) && !open(tx + side * k, ty + 1))
            ++k;
        if (k > across || !open(tx + side * k, ty) || !open(tx + side * k, ty + 1))
            break;
        tx += side * k;
        across -= k;
    }
    swap(x, y, tx, ty, chunk);
    left_by_liquid(x, y, at(tx, ty).material);
    wear(tx, ty, t, chunk);
    return true;
}

/// Lava flowing at (x, y), at `t` degrees, may melt what it runs over back into itself: a
/// cell of what it sets into, or what that sets into, its crust or basalt, by `wear_chance`
/// a tick, at its heat, so a flow cuts back through its old floor rather than building on it
/// (implementation notes).
void World::Impl::wear(int x, int y, float t, detail::Chunk &chunk)
{
    const MaterialId material = at(x, y).material;
    if (!inside(x, y + 1) || !(t > compiled.ooze(material).cold_at))
        return;
    // Only what it sets into, and what that sets into: its crust and basalt, not stone.
    const detail::Cell &below = at(x, y + 1);
    const MaterialId crust = compiled.thermal(material).freezes_to;
    const bool set = below.material == crust
            || (crust != detail::CompiledMaterials::unchanged
                && below.material == compiled.thermal(crust).freezes_to);
    if ((below.flags & detail::body_flag) != 0 || !set)
        return;
    if (fraction(draw(x, y + 1, detail::Purpose::burst) >> 32U) >= wear_chance)
        return;
    make(x, y + 1, material);
    temperature[static_cast<std::size_t>(index(x, y + 1))] = t;
    warm_up(x, y + 1);
    mark_moved(x, y + 1, chunk);
    changed(x, y + 1);
}

/// A cell with no room to move may trade places with a cooler cell of its own beside it,
/// towards where the flow is shallower, when the weight on it is enough: so the hot core
/// is carried out to the front under the cooler edge, and the front moves on, as a lobe
/// does (implementation notes).
bool World::Impl::advance(int x, int y, int need, bool clings, detail::Chunk &chunk)
{
    const MaterialId material = at(x, y).material;
    const float t = temperature[static_cast<std::size_t>(index(x, y))];
    const int depth = flow_depth(x, y, detail::liquid_search);
    if (depth < need)
        return false;
    const int first = heading(x, y);
    for (const int s : { first, -first }) {
        const int tx = x + s;
        if (!inside(tx, y) || at(tx, y).material != material
            || (at(tx, y).flags & detail::moved_flag) != 0
            || !(temperature[static_cast<std::size_t>(index(tx, y))] < t - hotter_core)
            || flow_depth(tx, y, depth) >= depth)
            continue;
        if (clings) {
            wake(x, y);
            return false;
        }
        swap(x, y, tx, y, chunk);
        return true;
    }
    return false;
}

/// Hot lava at the open surface, by its `bursts` chance, throws a blob of itself into the
/// air: up to four of its cells, from it down, leave as cells in flight from the air above
/// it, keeping their heat, and a puff of its `bursts_gas` is left where they were (D7).
bool World::Impl::burst(int x, int y, detail::Chunk &chunk)
{
    const MaterialId material = at(x, y).material;
    const detail::Ooze &o = compiled.ooze(material);
    if (o.bursts <= 0 || !inside(x, y - 1) || at(x, y - 1).material != 0)
        return false;
    const auto here = static_cast<std::size_t>(index(x, y));
    if (!(temperature[here] > o.hot_at) || particles.size() >= detail::max_particles)
        return false;
    const std::uint64_t r = draw(x, y, detail::Purpose::burst);
    if (fraction(r) >= o.bursts)
        return false;
    const auto size = static_cast<int>(1 + (r >> 16U) % blob_most);
    const float vy = -(burst_least + (burst_most - burst_least) * fraction(r >> 24U));
    const float vx = burst_across * (2 * fraction(r >> 40U) - 1);
    int taken = 0;
    for (int k = 0; k < size; ++k) {
        const int from = y + k;
        const int into = y - 1 - k;
        if (!inside(x, from) || at(x, from).material != material || !inside(x, into)
            || at(x, into).material != 0)
            break;
        detail::Cell flying = at(x, from);
        flying.flags &= detail::coating_bits;
        flying.vx = 0;
        flying.vy = 0;
        const float t = temperature[static_cast<std::size_t>(index(x, from))];
        // The lower cells a little slower, so the blob stretches as it flies.
        const float lag = 1 - 0.06f * static_cast<float>(k);
        particles.push_back({ flying, static_cast<float>(x) + 0.5f, static_cast<float>(into) + 0.5f,
                              vx * lag, vy * lag, t });
        ++taken;
    }
    for (int k = 0; k < taken; ++k) {
        make(x, y + k, o.bursts_gas);
        mark_moved(x, y + k, chunk);
        changed(x, y + k);
    }
    return taken > 0;
}

} // namespace mote
