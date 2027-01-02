#include <mote/world.h>

#include "world/world_access.h"
#include "world/world_impl.h"
#include "base/noise.h"
#include "light/light.h"

#include <mote/marks.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <stdexcept>
#include <vector>

namespace mote {

using detail::Cell;
using detail::Purpose;

namespace {

/// The most cells a powder or liquid falls in a tick; it gathers speed up to this.
constexpr int max_fall = 8;
static_assert(max_fall <= detail::max_move);

} // namespace

World::Impl::Impl(const Materials &m, int cx, int cy, std::uint64_t s)
    : materials(m),
      compiled(m),
      chunks_x(cx),
      chunks_y(cy),
      width(cx * chunk_size),
      height(cy * chunk_size),
      seed(s),
      cells(static_cast<std::size_t>(width) * static_cast<std::size_t>(height)),
      chunks(static_cast<std::size_t>(cx) * static_cast<std::size_t>(cy)),
      bodies(1),
      terrain(chunks.size())
{
    for (std::size_t i = 0; i < compiled.count(); ++i) {
        const State state = compiled.def(static_cast<MaterialId>(i)).state;
        terrain_material.push_back(i != 0 && (state == State::solid || state == State::powder));
    }
    // Box2D's tolerances, for its length unit: a global, set before any Box2D world.
    static const bool units = [] {
        b2SetLengthUnitsPerMeter(detail::cells_per_metre);
        return true;
    }();
    (void)units;
    b2WorldDef def = b2DefaultWorldDef();
    def.gravity = { 0.0f, detail::gravity };
    def.workerCount = 1; // one thread (design 0005, D9)
    // Box2D reports a hit only at 1 m/s or faster by default, 10 cells a second here, and
    // watch_hits promises any speed above 0. Only watched bodies report hits, and
    // collect_hits keeps those at each body's own speed.
    def.hitEventThreshold = 0;
    physics = b2CreateWorld(&def);

    temperature.assign(cells.size(), ambient_temperature); // design 0080, D1
    make_walls();
}

void World::Impl::make_walls()
{
    if (B2_IS_NON_NULL(walls))
        b2DestroyBody(walls);
    // The world's edges hold bodies in, as they hold cells: a loop facing inwards.
    const b2BodyDef edge = b2DefaultBodyDef();
    walls = b2CreateBody(physics, &edge);
    const auto w = static_cast<float>(width);
    const auto h = static_cast<float>(height);
    const std::array<b2Vec2, 4> corners = { { { 0, 0 }, { 0, h }, { w, h }, { w, 0 } } };
    b2SurfaceMaterial material = b2DefaultSurfaceMaterial();
    material.friction = 0.6f;
    b2ChainDef chain = b2DefaultChainDef();
    chain.points = corners.data();
    chain.pointCount = 4;
    chain.isLoop = true;
    chain.materials = &material;
    chain.materialCount = 1;
    b2CreateChain(walls, &chain);
}

void World::Impl::resize(int cx, int cy)
{
    chunks_x = cx;
    chunks_y = cy;
    width = cx * chunk_size;
    height = cy * chunk_size;
    const std::size_t n = static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
    cells.assign(n, Cell{ });
    cells.shrink_to_fit();
    temperature.assign(n, ambient_temperature); // design 0080, D1
    temperature.shrink_to_fit();
    warm = 0;
    chunks =
            std::vector<detail::Chunk>(static_cast<std::size_t>(cx) * static_cast<std::size_t>(cy));
    terrain = std::vector<detail::Terrain>(chunks.size());
    awake = 0;
    updated = 0;
    coating_scan = 0;
    back.clear();
    back.shrink_to_fit();
    // The wind's squares are placed again from the view, and read again (design 0025).
    wind_x = wind_y = wind_w = wind_h = 0;
    wind_vx.clear();
    wind_vy.clear();
    wind_still.clear();
    wind_heat.clear();
    wind_breeze.clear();
    wind_next_x.clear();
    wind_next_y.clear();
    wind_lift.clear();
    wind_bodied.clear();
    wind_rescan = true;
    gusts.clear();
    // The light's and the sight's buffers are made again at the next tick, by their size;
    // emptied here, as a world of another shape may have as many cells (design 0020).
    lighting.stamp.clear();
    lighting.chunk_glows.clear();
    lighting.crowd.clear();
    lighting.look_everywhere = true;
    SightAccess::memory(sight).clear();
    SightAccess::now(sight).clear();
    SightAccess::clear(sight).clear();
    SightAccess::reached(sight).clear();
    SightAccess::width(sight) = width;
    SightAccess::seen_count(sight) = 0;
    ++SightAccess::generation(sight);
    minimap_state.active = false; // its blocks were for the old size (design 0078)
    make_walls();
}

World::Impl::~Impl()
{
    b2DestroyWorld(physics);
}

/// The cells around (x, y), in whichever chunks they are, are visited next tick.
void World::Impl::wake(int x, int y) noexcept
{
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            if (inside(x + dx, y + dy))
                chunk_of(x + dx, y + dy).next.add(x + dx, y + dy);
        }
    }
}

void World::Impl::changed(int x, int y) noexcept
{
    ++updated;
    wake(x, y);
}

/// The flag travels with the cell when it is swapped, so the position is listed every
/// time, even when the cell there was already flagged elsewhere; listing a position twice
/// is harmless.
void World::Impl::mark_moved(int x, int y, detail::Chunk &visiting)
{
    at(x, y).flags |= detail::moved_flag;
    visiting.moved.push_back(index(x, y));
}

Cell World::Impl::new_cell(int x, int y, MaterialId material) const noexcept
{
    const MaterialDef &def = compiled.def(material);
    Cell cell;
    cell.material = material;
    // A pattern is anchored to the world where the cell is made (design 0023, D2).
    const detail::Surface &surface = compiled.surface(material);
    if (surface.width > 0) {
        const int px = ((x % surface.width) + surface.width) % surface.width;
        const int py = ((y % surface.height) + surface.height) % surface.height;
        cell.variant = surface.pattern[static_cast<std::size_t>(py * surface.width + px)];
    } else {
        cell.variant = static_cast<std::uint8_t>(draw(x, y, Purpose::variant) % def.colours.size());
    }
    if (compiled.clouds(material)) {
        // Its churn: smooth noise in patches of 6 cells, changing every few seconds, so a
        // puff made at once churns in patches, and a stream made over time in bands
        // (design 0037, D6).
        constexpr std::uint64_t salt = 0x636875726eULL;
        const float n = detail::noise(seed ^ salt, tick, static_cast<float>(x),
                                      static_cast<float>(y), 6, 0.2f);
        cell.vx = static_cast<std::int8_t>(1 + std::lround(n * (detail::churn_most - 1)));
    }
    if (def.lifetime > 0) {
        const auto extra = draw(x, y, Purpose::lifetime) % (def.lifetime_variation + 1U);
        cell.life = static_cast<std::uint8_t>(
                std::min<unsigned>(255U, def.lifetime + static_cast<unsigned>(extra)));
    }
    return cell;
}

/// Makes (x, y) a new cell of `material`: its colour variant and lifetime from the draw.
/// A body's cell that becomes another solid stays the body's (burning wood becomes
/// embers); one that becomes anything else is a cell the body lost (design 0005, D8).
void World::Impl::make(int x, int y, MaterialId material) noexcept
{
    Cell &cell = at(x, y);
    const bool was_terrain = is_terrain(cell);
    const std::uint32_t slot = detail::slot_of(cell);
    const std::uint8_t moved = cell.flags & detail::moved_flag;
    cell = new_cell(x, y, material);
    cell.flags = moved;
    if (slot != 0) {
        if (compiled.def(material).state == State::solid)
            detail::set_slot(cell, slot);
        touched.push_back(slot);
    }
    if (was_terrain != is_terrain(cell))
        chunk_of(x, y).terrain_changed = true;
    // It is made at its material's temperature, or the ambient (design 0080, D8).
    const float t = made_temperature(material);
    temperature[static_cast<std::size_t>(index(x, y))] = t;
    if (heat_matters(material, t))
        warm_up(x, y);
}

void World::Impl::change_keeping_heat(int x, int y, MaterialId material) noexcept
{
    const float t = temperature[static_cast<std::size_t>(index(x, y))];
    make(x, y, material);
    temperature[static_cast<std::size_t>(index(x, y))] = t;
    warm_up(x, y);
}

/// The cell at (x, y) moves to (tx, ty), and what was there to (x, y). Both are marked as
/// moved, so neither moves again this tick, except a gas that a liquid or powder moved
/// aside: gases move in a sweep of their own after what falls, so it still takes its own
/// turn, and its reactions run where it was put (design 0035, D1). Fire that water falls
/// or flows into goes out there, rather than being carried up through the pool.
///
/// A cell already marked, such as a gas a reaction has just made, is marked again where it
/// goes: the marks are cleared by where they were made, and one left where its cell has
/// gone would never be cleared, so the cell would never move again.
void World::Impl::swap(int x, int y, int tx, int ty, detail::Chunk &visiting)
{
    if (is_terrain(at(x, y)) != is_terrain(at(tx, ty))) {
        chunk_of(x, y).terrain_changed = true;
        chunk_of(tx, ty).terrain_changed = true;
    }
    std::swap(at(x, y), at(tx, ty));
    // Its heat goes with it (design 0080, D1); where it differs, the heat pass looks.
    float &here = temperature[static_cast<std::size_t>(index(x, y))];
    float &there = temperature[static_cast<std::size_t>(index(tx, ty))];
    std::swap(here, there);
    if (here != there) {
        warm_up(x, y);
        warm_up(tx, ty);
    }
    const bool gas_aside = compiled.def(at(x, y).material).state == State::gas
            && compiled.def(at(tx, ty).material).state != State::gas;
    if (!gas_aside || (at(x, y).flags & detail::moved_flag) != 0)
        mark_moved(x, y, visiting);
    mark_moved(tx, ty, visiting);
    changed(x, y);
    changed(tx, ty);
}

void World::Impl::step_grid()
{
    ++tick;
    updated = 0;
    awake = 0;
    for (detail::Chunk &chunk : chunks) {
        chunk.current = chunk.next;
        chunk.next = detail::Rect{ };
    }
    // Design 0033: what falls moves first, for the whole world, then what rises (D2).
    for (const detail::Chunk &chunk : chunks)
        awake += chunk.current.empty() ? 0 : 1;
    sweep(false);
    sweep(true);
    for (detail::Chunk &chunk : chunks) {
        for (const int i : chunk.moved) {
            cells[static_cast<std::size_t>(i)].flags &=
                    static_cast<std::uint8_t>(~detail::moved_flag);
        }
        chunk.moved.clear();
    }
    MOTE_MARK("tick.sweeps_done", tick);
    step_heat(); // design 0080, D2: after the sweeps
}

/// One of the tick's two sweeps (design 0033, D2): what falls from the bottom chunk row
/// up, or the gases from the top chunk row down. Within a chunk row, each row of cells
/// across the whole world, bottom row first for what falls (it moves into space already
/// settled) and top row first for gases (a gas finds the cell above it already gone,
/// design 0022, D3), so the world is swept as one chunk would be (design 0034, D1). A
/// cell is visited if it is in its chunk's dirty rectangle.
void World::Impl::sweep(bool gases)
{
    for (int i = 0; i < chunks_y; ++i) {
        const int cy = gases ? i : chunks_y - 1 - i;
        for (int k = 0; k < World::chunk_size; ++k) {
            const int y = cy * World::chunk_size + (gases ? k : World::chunk_size - 1 - k);
            sweep_row(y, cy, gases);
        }
    }
}

/// One row of cells across the world, in the direction that alternates by row and tick
/// (design 0003, D3), visiting the part of it in each chunk's dirty rectangle.
void World::Impl::sweep_row(int y, int cy, bool gases)
{
    const bool rightwards = ((static_cast<std::uint64_t>(y) + tick) & 1U) == 0;
    for (int j = 0; j < chunks_x; ++j) {
        const int cx = rightwards ? j : chunks_x - 1 - j;
        detail::Chunk &chunk = chunks[static_cast<std::size_t>(cy * chunks_x + cx)];
        const detail::Rect r = chunk.current;
        if (r.empty() || y < r.y0 || y > r.y1)
            continue;
        if (rightwards) {
            for (int x = r.x0; x <= r.x1; ++x)
                update(x, y, chunk, gases);
        } else {
            for (int x = r.x1; x >= r.x0; --x)
                update(x, y, chunk, gases);
        }
    }
}

void World::Impl::update(int x, int y, detail::Chunk &chunk, bool gases)
{
    // The back's coating reacts with the cell in front, once a tick, whatever that is,
    // air included (design 0042, D2).
    if (!gases && !back.empty())
        react_back(x, y, chunk);
    detail::Cell &cell = at(x, y);
    if (cell.material == 0 || (cell.flags & detail::moved_flag) != 0)
        return;
    const MaterialId material = cell.material;
    const MaterialDef &def = compiled.def(material);
    if ((def.state == State::gas) != gases)
        return;

    if (def.lifetime > 0) {
        if (cell.life <= 1) {
            make(x, y, compiled.becomes(material));
            mark_moved(x, y, chunk);
            changed(x, y);
            return;
        }
        // By chance, for a material that lives longer than its byte can count (design
        // 0037, D2).
        if (def.ageing >= 1 || detail::unit(draw(x, y, Purpose::ageing)) < def.ageing)
            --cell.life;
        changed(x, y); // keeps the chunk awake while the cell lives
    }
    if (react_coating(x, y, chunk) || react(x, y, chunk))
        return;
    switch (def.state) {
    case State::solid:
        return;
    case State::powder:
        fall(x, y, chunk) || slide(x, y, chunk);
        return;
    case State::liquid:
        if (compiled.ooze(material).thick) {
            step_thick(x, y, chunk); // design 0080, D5
            return;
        }
        // It runs sideways before it slides, so on a slope it runs rather than stepping
        // down as a powder does (design 0034, D3).
        fall(x, y, chunk) || flow(x, y, def.spread, chunk) || slide(x, y, chunk);
        return;
    case State::gas:
        // It spreads only when it has no room above, as a liquid flows only when it can't
        // fall: one that only waits its turn to rise stays put, so a puff keeps together,
        // and one under a ceiling spreads along it (design 0037, D1).
        if (rise(x, y, chunk) == Rise::blocked)
            spread(x, y, def.spread, chunk);
        return;
    }
}

/// The first of the cell's reactions that fires with one of its four neighbours.
bool World::Impl::react(int x, int y, detail::Chunk &chunk)
{
    const MaterialId material = at(x, y).material;
    const auto &rules = compiled.rules(material);
    if (rules.empty())
        return false;
    const std::uint64_t base = draw(x, y, Purpose::reaction);
    bool possible = false;
    for (std::size_t i = 0; i < detail::neighbours.size(); ++i) {
        const int nx = x + detail::neighbours[i][0];
        const int ny = y + detail::neighbours[i][1];
        if (!inside(nx, ny))
            continue;
        const MaterialId neighbour = at(nx, ny).material;
        for (std::size_t r = 0; r < rules.size(); ++r) {
            const detail::CompiledMaterials::Rule &rule = rules[r];
            if (rule.neighbour != neighbour)
                continue;
            possible = true;
            // A draw for each rule and neighbour, so two rules with one neighbour each
            // have their own chance (design 0037, implementation notes).
            const std::uint64_t which = i + detail::neighbours.size() * r;
            if (detail::unit(detail::mix(base + which)) >= rule.probability)
                continue;
            if (rule.neighbour_becomes != detail::CompiledMaterials::unchanged) {
                make(nx, ny, rule.neighbour_becomes);
                mark_moved(nx, ny, chunk);
                changed(nx, ny);
            }
            if (rule.material_becomes != detail::CompiledMaterials::unchanged) {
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

/// Straight down, gathering speed, through what is lighter. Past a speed of 2 it falls up
/// to 2 cells short of it, by a draw, so cells that start together drift apart rather
/// than falling in layers (design 0034, D2).
bool World::Impl::fall(int x, int y, detail::Chunk &chunk)
{
    detail::Cell &cell = at(x, y);
    const MaterialId material = cell.material;
    int reach = std::min(max_fall, 1 + std::max(0, static_cast<int>(cell.vy)));
    if (reach > 2)
        reach -= static_cast<int>(draw(x, y, Purpose::fall_short) % 3U);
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
    restless(x, y + last, 0);
    left_by_liquid(x, y, material);
    return true;
}

/// Down and to one side, the side from the draw. A powder may hold instead, by its
/// `friction`, and stays awake to slide later; and where it has room, it may go two cells
/// sideways at even odds, which loosens a heap's face (design 0034, D4).
bool World::Impl::slide(int x, int y, detail::Chunk &chunk)
{
    const MaterialId material = at(x, y).material;
    const MaterialDef &def = compiled.def(material);
    const auto open = [&](int tx, int ty) {
        return inside(tx, ty) && compiled.sinks_into(material, at(tx, ty).material);
    };
    const int first = (draw(x, y, Purpose::side) & 1U) != 0 ? 1 : -1;
    int side = first;
    if (!open(x + side, y + 1)) {
        side = -first;
        if (!open(x + side, y + 1))
            return false;
    }
    int across = 1;
    if (def.state == State::powder) {
        if (def.friction > 0 && detail::unit(draw(x, y, Purpose::friction)) < def.friction) {
            wake(x, y);
            return false;
        }
        if ((draw(x, y, Purpose::long_slide) & 1U) != 0 && open(x + side, y)
            && open(x + 2 * side, y + 1))
            across = 2;
    }
    swap(x, y, x + across * side, y + 1, chunk);
    restless(x + across * side, y + 1, side);
    left_by_liquid(x, y, material);
    return true;
}

/// Up, then up and to one side, through what is heavier.
/// A gas rises with a chance a tick, its material's `rise` (design 0022, D1), and the
/// breeze sways it to one side, as much as its `drift` (D2): straight up, or a diagonal,
/// into what it may displace. Whether it rose, waited its turn, or had no room above
/// (design 0037, D1).
World::Impl::Rise World::Impl::rise(int x, int y, detail::Chunk &chunk)
{
    const MaterialId material = at(x, y).material;
    const auto open = [&](int dx) {
        return inside(x + dx, y - 1) && compiled.rises_into(material, at(x + dx, y - 1).material);
    };
    const auto into = [&](int dx) {
        if (!open(dx))
            return false;
        swap(x, y, x + dx, y - 1, chunk);
        return true;
    };
    const float chance = compiled.rise(material);
    if (chance < 1 && detail::unit(draw(x, y, Purpose::rise)) >= chance) {
        // It waits this tick; while it has room to rise, its chunk mustn't sleep.
        if (open(0) || open(-1) || open(1)) {
            wake(x, y);
            return Rise::waited;
        }
        return Rise::blocked;
    }
    const float lean = breeze(x, y);
    const float sway = compiled.drift(material) * std::fabs(lean);
    if (sway > 0 && detail::unit(draw(x, y, Purpose::drift)) < sway) {
        const int side = lean < 0 ? -1 : 1;
        return into(side) || into(0) || into(-side) ? Rise::rose : Rise::blocked;
    }
    const int first = (draw(x, y, Purpose::side) & 1U) != 0 ? 1 : -1;
    return into(0) || into(first) || into(-first) ? Rise::rose : Rise::blocked;
}

/// The breeze at (x, y) this tick, from −1 (to the left) to 1 (design 0022, D2): smooth
/// noise in patches of 16 cells, changing about once a second.
float World::Impl::breeze(int x, int y) const noexcept
{
    constexpr std::uint64_t salt = 0x627265657a65ULL;
    constexpr float patch = 16;
    constexpr float rate = 1;
    return 2
            * detail::noise(seed ^ salt, tick, static_cast<float>(x), static_cast<float>(y), patch,
                            rate)
            - 1;
}

/// A liquid that has fallen or slid is restless again (design 0028, D1): its moves are
/// filled, heading `side`, or the way it went last for 0, or a side from its hash if it
/// has none.
void World::Impl::restless(int x, int y, int side) noexcept
{
    detail::Cell &cell = at(x, y);
    if (compiled.def(cell.material).state != State::liquid)
        return;
    // Only on landing on a liquid, so a drop that lands on a floor rests at once, and a
    // stream poured on one spreads over its own first cells (design 0028, implementation
    // notes).
    if (!inside(x, y + 1) || compiled.def(at(x, y + 1).material).state != State::liquid)
        return;
    if (side == 0) {
        side = heading(x, y);
    }
    // A liquid with a yield keeps going only a few cells (design 0080, D5).
    const int moves = compiled.ooze(cell.material).thick ? detail::thick_restless_moves
                                                         : detail::restless_moves;
    cell.vx = static_cast<std::int8_t>(side * moves);
}

/// The side a liquid at (x, y) goes first: the way it last went, or one from its hash.
int World::Impl::heading(int x, int y) const noexcept
{
    const std::int8_t vx = at(x, y).vx;
    if (vx != 0)
        return vx > 0 ? 1 : -1;
    return (draw(x, y, Purpose::spread_side) & 1U) != 0 ? 1 : -1;
}

/// Looking one way from (x, y), through gases it may displace: how far a liquid can go
/// this tick, and the nearest place it can then fall, up to `liquid_search` cells off,
/// past `distance` only along a surface of its own liquid (design 0028, D4 and
/// implementation notes). Where that place is within `distance`, it goes on over it while
/// it could still fall, as down a slope, up to `distance`, and falls from the last such
/// place (design 0034, D3). Not over a dip, or it would cross it and come back for ever.
World::Impl::Reach World::Impl::reach(int x, int y, int side, int distance) const noexcept
{
    const MaterialId material = at(x, y).material;
    Reach r;
    for (int k = 1; k <= detail::liquid_search; ++k) {
        const int tx = x + side * k;
        if (!inside(tx, y) || !compiled.spreads_into(material, at(tx, y).material))
            break;
        if (k <= distance)
            r.last = k;
        const bool falls =
                inside(tx, y + 1) && compiled.sinks_into(material, at(tx, y + 1).material);
        if (r.drop > 0 && !falls)
            break; // past the place it can fall: it goes no further than that runs
        if (falls)
            r.drop = std::min(k, distance);
        if (r.drop > 0 && k >= distance)
            break;
        if (k > distance && (!inside(tx, y + 1) || at(tx, y + 1).material != material))
            break;
    }
    return r;
}

/// `left` left (x, y), which a resting liquid in the row above, as far off as a liquid
/// looks, may now reach to fall through (design 0028, D4 and implementation notes): those
/// cells are visited next tick. The 3 × 3 round it are already. Not if what took its
/// place is a liquid, unless a liquid left and could sink into it, as when oil fills the
/// place water left under it.
void World::Impl::left_by_liquid(int x, int y, MaterialId left) noexcept
{
    if (y < 1)
        return;
    const MaterialId now = at(x, y).material;
    if (compiled.def(now).state == State::liquid
        && (compiled.def(left).state != State::liquid || !compiled.sinks_into(left, now)))
        return;
    for (int k = 2; k <= detail::liquid_search; ++k) {
        for (const int side : { -1, 1 }) {
            if (inside(x + side * k, y - 1))
                chunk_of(x + side * k, y - 1).next.add(x + side * k, y - 1);
        }
    }
}

/// A liquid's sideways move (design 0028): up to `distance` cells, into gases it may
/// displace. Towards the nearest place on either side where it can then fall, and on
/// over it as far as it can (reach(); design 0034, D3), the side it last went looked at
/// first (D4); else, while it is restless, as far as it
/// can the way it last went, turning only where that side is blocked, which spends one of
/// its moves (D1, D2); else not at all, so it rests.
bool World::Impl::flow(int x, int y, int distance, detail::Chunk &chunk)
{
    distance = std::min(distance, detail::max_move);
    if (distance <= 0)
        return false;
    detail::Cell &cell = at(x, y);
    const int moves = std::abs(static_cast<int>(cell.vx));
    const int first = heading(x, y);
    const std::array<int, 2> sides = { first, -first };
    const std::array<Reach, 2> found = { reach(x, y, first, distance),
                                         reach(x, y, -first, distance) };
    for (std::size_t i = 0; i < 2; ++i) {
        if (found.at(i).drop > 0) {
            const int side = sides.at(i);
            cell.vx = static_cast<std::int8_t>(side * moves);
            swap(x, y, x + side * found.at(i).drop, y, chunk);
            left_by_liquid(x, y, at(x + side * found.at(i).drop, y).material);
            return true;
        }
    }
    if (moves == 0)
        return false;
    for (std::size_t i = 0; i < 2; ++i) {
        if (found.at(i).last > 0) {
            const int side = sides.at(i);
            cell.vx = static_cast<std::int8_t>(side * (moves - 1));
            swap(x, y, x + side * found.at(i).last, y, chunk);
            left_by_liquid(x, y, at(x + side * found.at(i).last, y).material);
            return true;
        }
    }
    return false;
}

/// A gas's sideways move: up to `distance` cells, into gases it may displace.
bool World::Impl::spread(int x, int y, int distance, detail::Chunk &chunk)
{
    distance = std::min(distance, detail::max_move);
    if (distance <= 0)
        return false;
    const MaterialId material = at(x, y).material;
    const int first = (draw(x, y, Purpose::spread_side) & 1U) != 0 ? 1 : -1;
    for (const int side : { first, -first }) {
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

namespace {

/// Throws std::invalid_argument for a size a world can't have.
void check_size(int chunks_x, int chunks_y)
{
    if (chunks_x < 1 || chunks_y < 1)
        throw std::invalid_argument("mote::World: a world needs at least one chunk each way");
    // A cell's index is an int.
    if (std::int64_t{ chunks_x } * chunks_y * World::chunk_size * World::chunk_size
        > std::numeric_limits<int>::max()) {
        throw std::invalid_argument("mote::World: a world has at most 2^31 - 1 cells");
    }
}

} // namespace

World::World(const Materials &materials, int chunks_x, int chunks_y, std::uint64_t seed)
{
    check_size(chunks_x, chunks_y);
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

float World::gravity() noexcept
{
    return detail::gravity;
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
    d->destroy_all_bodies();
    std::fill(d->cells.begin(), d->cells.end(), Cell{ });
    std::fill(d->temperature.begin(), d->temperature.end(), d->ambient_temperature);
    for (detail::Chunk &chunk : d->chunks)
        chunk.heat_current = chunk.heat_next = detail::Rect{ };
    d->lighting.lights.clear();
    d->lighting.look_everywhere = true;
    d->sight.forget();
    d->specks.clear();
    d->back.clear(); // design 0042, D9: the backdrops stay
    d->triggers.clear(); // design 0039, D6
    d->trigger_events.clear();
    d->effects.clear(); // design 0040, D7: the definitions stay
    d->projectiles.clear();
    d->fired.clear();
    d->plays.clear();
    d->effect_events.clear();
    d->animation_events.clear(); // design 0043: the figures stay
    for (detail::Chunk &chunk : d->chunks) {
        chunk.next = detail::Rect{ };
        chunk.terrain_changed = true;
    }
    // Its squares are read again only where a chunk is awake, and the cleared ones aren't:
    // the old walls would still stop the wind.
    d->wind_rescan = true;
    d->gusts.clear();
}

void World::clear(int chunks_x, int chunks_y)
{
    check_size(chunks_x, chunks_y);
    if (chunks_x != d->chunks_x || chunks_y != d->chunks_y) {
        d->destroy_all_bodies();
        d->resize(chunks_x, chunks_y);
    }
    clear();
    d->backdrops.clear(); // a new place starts bare (design 0062, D2)
}

int World::chunks_x() const noexcept
{
    return d->chunks_x;
}

int World::chunks_y() const noexcept
{
    return d->chunks_y;
}

namespace {

/// Whether a count takes the cell in: a body's is marked in the grid (design 0005, D1).
bool counted(const Cell &cell, MaterialId material, World::Count which) noexcept
{
    return cell.material == material
            && (which == World::Count::all || (cell.flags & detail::body_flag) == 0);
}

} // namespace

std::size_t World::count(int x, int y, int radius, MaterialId material, Count which) const noexcept
{
    std::size_t n = 0;
    d->for_each_in_circle(x, y, radius,
                          [&](int cx, int cy) { n += counted(d->at(cx, cy), material, which); });
    return n;
}

std::size_t World::count(MaterialId material, Count which) const noexcept
{
    return static_cast<std::size_t>(
            std::count_if(d->cells.begin(), d->cells.end(), [material, which](const Cell &cell) {
                return counted(cell, material, which);
            }));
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
    d->colour_back(rgba); // the back layer where the front is air (design 0042, D3)
    if (d->compiled.coatings() > 0) { // coatings over their cells (design 0024, D7)
        for (int y = 0; y < d->height; ++y) {
            for (int x = 0; x < d->width; ++x) {
                auto &px = rgba[static_cast<std::size_t>(d->index(x, y))];
                px = d->coated(x, y, px);
            }
        }
    }
    if (d->compiled.surfaced()) { // rims along exposed faces (design 0023, D3)
        for (int y = 0; y < d->height; ++y) {
            for (int x = 0; x < d->width; ++x) {
                auto &px = rgba[static_cast<std::size_t>(d->index(x, y))];
                px = d->rimmed(x, y, px);
            }
        }
    }
    for (std::size_t i = 0; i < d->cells.size(); ++i) { // hot cells glow (design 0080, D4)
        if (d->glows_hot(i))
            rgba[i] = Impl::hot_colour(rgba[i], d->temperature[i]);
    }
    // Particles in flight are drawn over the grid, and visual particles over them.
    for (const detail::Particle &p : d->particles) {
        const int x = static_cast<int>(std::floor(p.x));
        const int y = static_cast<int>(std::floor(p.y));
        if (d->inside(x, y)) {
            rgba[static_cast<std::size_t>(d->index(x, y))] = d->flying_colour(p);
        }
    }
    d->draw_specks(0, 0, d->width, d->height, rgba);
}

void World::colour(int x, int y, int width, int height, std::span<std::uint32_t> rgba) const
{
    if (width < 0 || height < 0 || x < 0 || y < 0 || x + width > d->width
        || y + height > d->height) {
        throw std::out_of_range("mote::World::colour: the rectangle isn't inside the world");
    }
    const std::size_t n = static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
    if (rgba.size() < n) {
        throw std::invalid_argument(
                "mote::World::colour: the buffer is smaller than the rectangle");
    }
    d->colour_cells(x, y, width, height, rgba);
    d->draw_specks(x, y, width, height, rgba);
}

/// The cells of a rectangle, with their coatings and rims, and the particles in flight over
/// them; not the visual particles, which World::shown draws by the sight (design 0025, D7).
/// A cell's colour `c` drawn towards the hue of its heat, wholly from a little past orange
/// (design 0080, D4), so lava is bright while hot and its rock's own colour once cold.
std::uint32_t World::Impl::hot_colour(std::uint32_t c, float t) noexcept
{
    const float hot = detail::hotness(t);
    const float k = std::min(1.0f, hot * 1.5f);
    const Colour h = detail::hot_hue(hot);
    const auto channel = [&](unsigned shift, float target) {
        const auto was = static_cast<float>((c >> shift) & 0xffU);
        const float v = was + (target * 255.0f - was) * k;
        return static_cast<std::uint32_t>(std::lround(std::clamp(v, 0.0f, 255.0f))) << shift;
    };
    return channel(0U, h.r) | channel(8U, h.g) | channel(16U, h.b) | (c & 0xff000000U);
}

/// A cell in flight's colour: its own, glowing by its heat (design 0080, D4, D7).
std::uint32_t World::Impl::flying_colour(const detail::Particle &p) const noexcept
{
    const auto &colours = compiled.def(p.cell.material).colours;
    const std::uint32_t c = colours[p.cell.variant % colours.size()];
    if (p.temperature > detail::red_hot && compiled.thermal(p.cell.material).glows_when_hot)
        return hot_colour(c, p.temperature);
    return c;
}

void World::Impl::colour_cells(int x0, int y0, int w, int h, std::span<std::uint32_t> rgba) const
{
    for (int j = 0; j < h; ++j) {
        for (int i = 0; i < w; ++i) {
            const Cell &cell = cells[static_cast<std::size_t>(index(x0 + i, y0 + j))];
            if (cell.material == 0 && drawing_back()
                && back[static_cast<std::size_t>(index(x0 + i, y0 + j))].material != 0) {
                // The back layer, where the front is air (design 0042, D3).
                rgba[static_cast<std::size_t>(j * w + i)] = back_colour(x0 + i, y0 + j);
                continue;
            }
            const auto &colours = compiled.def(cell.material).colours;
            std::uint32_t c = colours[cell.variant % colours.size()];
            if (compiled.coatings() > 0)
                c = coated(x0 + i, y0 + j, c);
            c = compiled.surfaced() ? rimmed(x0 + i, y0 + j, c) : c;
            const auto at = static_cast<std::size_t>(index(x0 + i, y0 + j));
            if (glows_hot(at))
                c = hot_colour(c, temperature[at]);
            rgba[static_cast<std::size_t>(j * w + i)] = c;
        }
    }
    for (const detail::Particle &p : particles) {
        const int px = static_cast<int>(std::floor(p.x)) - x0;
        const int py = static_cast<int>(std::floor(p.y)) - y0;
        if (px >= 0 && py >= 0 && px < w && py < h) {
            rgba[static_cast<std::size_t>(py * w + px)] = flying_colour(p);
        }
    }
}

void WorldAccess::for_each_dirty_rect(const World &world,
                                      const std::function<void(int, int, int, int)> &f)
{
    for (const detail::Chunk &chunk : world.d->chunks) {
        if (!chunk.current.empty())
            f(chunk.current.x0, chunk.current.y0, chunk.current.x1, chunk.current.y1);
    }
}

} // namespace mote
