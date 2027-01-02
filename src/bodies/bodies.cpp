// Rigid bodies made of cells, and cells in flight (design 0005).

#include "world/world_access.h"
#include "base/maths.h"
#include "world/world_impl.h"

#include <mote/marks.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numbers>
#include <optional>
#include <stdexcept>
#include <string>
#include <tuple>

namespace mote {

using detail::Body;
using detail::Cell;
using detail::Particle;
using detail::Point;
using detail::Ring;
using detail::Stamp;

namespace {

/// An island smaller than this is too small to be a body: its cells fly off (D8).
constexpr std::size_t min_body_cells = 4;
/// RDP's tolerance, in cells (D4).
constexpr float simplify_tolerance = 1.0f;
/// A displaced cell slower than this, in cells a second, is put back at once, not thrown.
constexpr float min_throw_speed = 4.0f;
/// How far up a displaced cell looks for a free cell, before looking round about.
constexpr int max_rise = 128;
/// Drag, as the fraction of a body's speed each displaced cell leaves it (D6).
constexpr float liquid_drag = 0.998f;
constexpr float powder_drag = 0.99f;
/// Box2D damping, a second, for a body all under liquid; less for one partly under.
constexpr float submerged_damping = 2.0f;
/// How fast a shattered body's cells scatter, each way, in cells a second (design 0009,
/// D4), and how much faster upwards.
constexpr float scatter_speed = 20.0f;
constexpr float scatter_lift = 10.0f;

constexpr Cell air{ };

b2Vec2 vec(float x, float y)
{
    return b2Vec2{ x, y };
}

/// The islands of a grid's cells, joined side to side (4-way), in the order of their first
/// cell, row by row; each as the indices of its cells.
std::vector<std::vector<int>> islands(const std::vector<Cell> &cells, int width, int height)
{
    std::vector<std::vector<int>> found;
    std::vector<std::uint8_t> seen(cells.size());
    std::vector<int> stack;
    for (int start = 0; start < width * height; ++start) {
        if (cells[static_cast<std::size_t>(start)].material == 0
            || seen[static_cast<std::size_t>(start)] != 0)
            continue;
        auto &island = found.emplace_back();
        stack.push_back(start);
        seen[static_cast<std::size_t>(start)] = 1;
        while (!stack.empty()) {
            const int i = stack.back();
            stack.pop_back();
            island.push_back(i);
            const int x = i % width;
            const int y = i / width;
            for (const auto &n : detail::neighbours) {
                const int nx = x + n[0];
                const int ny = y + n[1];
                if (nx < 0 || ny < 0 || nx >= width || ny >= height)
                    continue;
                const int j = ny * width + nx;
                if (cells[static_cast<std::size_t>(j)].material == 0
                    || seen[static_cast<std::size_t>(j)] != 0)
                    continue;
                seen[static_cast<std::size_t>(j)] = 1;
                stack.push_back(j);
            }
        }
    }
    return found;
}

/// The index of the biggest island, the first of them on a tie.
std::size_t biggest(const std::vector<std::vector<int>> &found)
{
    std::size_t best = 0;
    for (std::size_t i = 1; i < found.size(); ++i) {
        if (found[i].size() > found[best].size())
            best = i;
    }
    return best;
}

/// An island's cells, cut out of its grid: the new grid and its top left cell in the old.
struct Piece
{
    int x0 = 0;
    int y0 = 0;
    int width = 0;
    int height = 0;
    std::vector<Cell> cells;
};

Piece cut(const std::vector<Cell> &cells, int width, const std::vector<int> &island)
{
    int x0 = width;
    int y0 = static_cast<int>(cells.size()) / width;
    int x1 = -1;
    int y1 = -1;
    for (const int i : island) {
        x0 = std::min(x0, i % width);
        x1 = std::max(x1, i % width);
        y0 = std::min(y0, i / width);
        y1 = std::max(y1, i / width);
    }
    Piece piece{ x0, y0, x1 - x0 + 1, y1 - y0 + 1, { } };
    piece.cells.resize(static_cast<std::size_t>(piece.width)
                       * static_cast<std::size_t>(piece.height));
    for (const int i : island) {
        piece.cells[static_cast<std::size_t>((i / width - y0) * piece.width + (i % width - x0))] =
                cells[static_cast<std::size_t>(i)];
    }
    return piece;
}

bool overlaps(const b2AABB &a, const b2AABB &b)
{
    return a.lowerBound.x <= b.upperBound.x && b.lowerBound.x <= a.upperBound.x
            && a.lowerBound.y <= b.upperBound.y && b.lowerBound.y <= a.upperBound.y;
}

/// A character's frames hold other cells than its capsule, whose mass it keeps: scaled by
/// this, their buoyancy is the capsule's, so a figure doesn't change how it floats (design
/// 0043). 1 for any other body.
float buoyancy_scale(const detail::Body &body)
{
    if (body.character == nullptr || !body.character->animated || body.count == 0)
        return 1.0f;
    return static_cast<float>(body.character->capsule_cells) / static_cast<float>(body.count);
}

} // namespace

// ---- The tick (design 0005, D2) ----

void World::Impl::step()
{
    gone_now = std::move(gone_waiting); // design 0076, D3: those taken since the last step
    gone_waiting.clear();
    step_grid();
    grow_coatings();
    MOTE_MARK("tick.grid_done", tick);
    lift_bodies();
    MOTE_MARK("tick.lift_done", tick);
    update_terrain();
    steer_characters();
    b2World_Step(physics, detail::tick_seconds, detail::substeps);
    collect_hits();
    MOTE_MARK("tick.box2d_done", tick);
    step_particles();
    animate_characters(); // their frames, in their cells before the stamp (design 0043)
    stamp_bodies();
    MOTE_MARK("tick.stamp_done", tick);
    step_effects(); // design 0040: on the stamped world, before the triggers look
    check_triggers(); // once the cells are where they will be drawn (design 0039)
    light_step();
    MOTE_MARK("tick.light_done", tick);
    step_specks(); // only looked at, after all that is simulated (design 0025, D1)
    MOTE_MARK("tick.specks_done", tick);
}

void World::Impl::lift_bodies()
{
    std::vector<std::uint8_t> lift_now(bodies.size());
    for (std::uint32_t slot : touched) {
        if (slot < bodies.size())
            lift_now[slot] = 1;
    }
    touched.clear();
    const auto n = static_cast<std::uint32_t>(bodies.size());
    for (std::uint32_t slot = 1; slot < n; ++slot) {
        Body &body = bodies[slot];
        if (body.id == 0 || !body.in_world)
            continue;
        if (lift_now[slot] != 0 || b2Body_IsAwake(body.b2))
            lift(slot, true);
    }
    for (std::uint32_t slot = 1; slot < n; ++slot) {
        if (bodies[slot].id != 0 && bodies[slot].damaged)
            rebuild(slot);
    }
}

/// Clears a body's cells from the world. With `read_back`, each of them that is still
/// the body's gives the body its material, colour and life; each that isn't is a cell the
/// body lost (D8). A character's cells never change (design 0008, D2).
void World::Impl::lift(std::uint32_t slot, bool read_back)
{
    Body &body = bodies[slot];
    if (!body.in_world)
        return;
    if (body.character != nullptr)
        read_back = false;
    for (const Stamp &stamp : body.stamped) {
        const Cell &cell = cells[static_cast<std::size_t>(stamp.world)];
        Cell &mine = body.cells[static_cast<std::size_t>(stamp.local)];
        if (!read_back || mine.material == 0)
            continue;
        if (detail::slot_of(cell) == slot) {
            mine.material = cell.material;
            mine.variant = cell.variant;
            mine.life = cell.life;
            detail::set_coating(mine, detail::coating_of(cell), detail::amount_of(cell));
        } else {
            mine = air;
            --body.count;
            body.damaged = true;
        }
    }
    body.was.clear();
    for (const Stamp &stamp : body.stamped) {
        Cell &cell = cells[static_cast<std::size_t>(stamp.world)];
        if (detail::slot_of(cell) != slot)
            continue;
        cell = air;
        // A body's cells take no part in heat (design 0080): the air it leaves is the
        // ambient's.
        temperature[static_cast<std::size_t>(stamp.world)] = ambient_temperature;
        body.was.push_back(stamp.world);
        wake(stamp.world % width, stamp.world / width);
    }
    body.stamped.clear();
    body.in_world = false;
}

/// A body that lost cells: its biggest island keeps the body's id, each other island of
/// at least min_body_cells becomes a new body, and the cells of smaller ones fly off.
void World::Impl::rebuild(std::uint32_t slot)
{
    Body &old = bodies[slot];
    const std::uint32_t id = old.id;
    const int width_ = old.width;
    const std::vector<Cell> local = old.cells;
    const b2WorldTransform where = b2Body_GetTransform(old.b2);
    const float spin = b2Body_GetAngularVelocity(old.b2);
    const b2BodyId old_b2 = old.b2;
    const b2Vec2 last = b2Body_GetWorldCenter(old.b2);
    const float watched = old.watch;
    const std::uint32_t category = old.category;
    const auto found = islands(local, old.width, old.height);

    struct Plan
    {
        Piece piece;
        b2Vec2 velocity;
        std::vector<int> island;
    };
    std::vector<Plan> plans;
    const std::size_t keep = found.empty() ? 0 : biggest(found);
    // The biggest first, so it keeps the id; then the others, in order.
    std::vector<std::size_t> order;
    if (!found.empty())
        order.push_back(keep);
    for (std::size_t i = 0; i < found.size(); ++i) {
        if (i != keep)
            order.push_back(i);
    }
    // Each piece moves as its cells were moving: at the old body's velocity at the piece's
    // own centre of mass, each cell a unit square of its material's density (D4; design
    // 0038, D1).
    const auto centre_of_mass = [&](const std::vector<int> &island) {
        float mass = 0;
        float cx = 0;
        float cy = 0;
        for (const int i : island) {
            const float m = compiled.def(local[static_cast<std::size_t>(i)].material).density;
            mass += m;
            const int row = i / width_;
            cx += m * (static_cast<float>(i - row * width_) + 0.5f);
            cy += m * (static_cast<float>(row) + 0.5f);
        }
        return b2TransformPoint(where, vec(cx / mass, cy / mass));
    };
    for (const std::size_t i : order) {
        Plan plan{ cut(local, width_, found[i]), { }, found[i] };
        plan.velocity = b2Body_GetWorldPointVelocity(old_b2, centre_of_mass(found[i]));
        plans.push_back(std::move(plan));
    }
    destroy_body(slot);

    bool kept = false;
    for (Plan &plan : plans) {
        if (plan.island.size() < min_body_cells) {
            for (const int i : plan.island) {
                const int column = i % width_;
                const int row = i / width_;
                const b2Vec2 p = b2TransformPoint(
                        where,
                        vec(static_cast<float>(column) + 0.5f, static_cast<float>(row) + 0.5f));
                const int x = static_cast<int>(std::floor(p.x));
                const int y = static_cast<int>(std::floor(p.y));
                if (inside(x, y)) {
                    displace(x, y, local[static_cast<std::size_t>(i)], plan.velocity.x,
                             plan.velocity.y);
                }
            }
            continue;
        }
        const b2Vec2 origin = b2TransformPoint(
                where, vec(static_cast<float>(plan.piece.x0), static_cast<float>(plan.piece.y0)));
        const bool keeps_id = !kept;
        const std::uint32_t piece_id = kept ? next_id++ : id;
        kept = true;
        const std::uint32_t piece = create_body(
                piece_id, plan.piece.width, plan.piece.height, std::move(plan.piece.cells),
                b2WorldTransform{ origin, where.q }, plan.velocity, spin);
        bodies[piece].category = category;
        if (keeps_id)
            watch(piece, watched);
        // Stamped at once, as a spawned body is, so its buoyancy and drag (D6) act on this
        // step, as they would have on the body it came from (design 0038, D2).
        stamp(piece);
    }
    // No piece big enough to keep the id: the body is gone (design 0076, D4).
    if (!kept)
        gone_now.push_back({ BodyId{ id }, BodyGone::Why::lost, last.x, last.y });
}

// ---- Terrain (D5) ----

// One piece, so it reads in the order of the design: one pass over the chunks near bodies, in the steps of design 0005, D5.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void World::Impl::update_terrain()
{
    // The chunks within a chunk of a body's box: those it can reach this tick.
    std::vector<std::uint8_t> need(chunks.size());
    for (const Body &body : bodies) {
        if (body.id == 0)
            continue;
        const b2AABB box = bounds(body);
        const auto chunk_index = [](float v) {
            return static_cast<int>(std::floor(v / static_cast<float>(chunk_size)));
        };
        const int cx0 = std::max(0, chunk_index(box.lowerBound.x) - 1);
        const int cy0 = std::max(0, chunk_index(box.lowerBound.y) - 1);
        const int cx1 = std::min(chunks_x - 1, chunk_index(box.upperBound.x) + 1);
        const int cy1 = std::min(chunks_y - 1, chunk_index(box.upperBound.y) + 1);
        for (int cy = cy0; cy <= cy1; ++cy) {
            for (int cx = cx0; cx <= cx1; ++cx)
                need[static_cast<std::size_t>(cy * chunks_x + cx)] = 1;
        }
    }

    std::vector<std::uint8_t> mask(static_cast<std::size_t>(chunk_size * chunk_size));
    for (std::size_t i = 0; i < chunks.size(); ++i) {
        detail::Terrain &t = terrain[i];
        detail::Chunk &chunk = chunks[i];
        const bool built = B2_IS_NON_NULL(t.b2);
        if (need[i] == 0) {
            if (built)
                b2DestroyBody(t.b2);
            t = detail::Terrain{ };
            continue;
        }
        if (built && !chunk.terrain_changed)
            continue;
        chunk.terrain_changed = false;

        const int ox = static_cast<int>(i) % chunks_x * chunk_size;
        const int oy = static_cast<int>(i) / chunks_x * chunk_size;
        for (int y = 0; y < chunk_size; ++y) {
            for (int x = 0; x < chunk_size; ++x)
                mask[static_cast<std::size_t>(y * chunk_size + x)] = is_terrain(at(ox + x, oy + y));
        }
        // Points on the chunk's edge stay, so the outlines of neighbouring chunks meet.
        const auto on_edge = [](const Point &p) {
            constexpr auto edge = static_cast<float>(chunk_size);
            return p.x == 0.0f || p.y == 0.0f || p.x == edge || p.y == edge;
        };
        std::vector<Ring> loops;
        for (const Ring &ring : detail::outline(mask, chunk_size, chunk_size)) {
            Ring loop = detail::simplify(ring, simplify_tolerance, on_edge);
            for (Point &p : loop) {
                p.x += static_cast<float>(ox);
                p.y += static_cast<float>(oy);
            }
            loops.push_back(std::move(loop));
        }
        if (built && loops == t.loops)
            continue;

        if (built)
            b2DestroyBody(t.b2);
        const b2BodyDef def = b2DefaultBodyDef();
        t.b2 = b2CreateBody(physics, &def);
        b2SurfaceMaterial material = b2DefaultSurfaceMaterial();
        material.friction = 0.6f;
        std::vector<b2Vec2> points;
        for (const Ring &loop : loops) {
            points.clear();
            for (const Point &p : loop)
                points.push_back(vec(p.x, p.y));
            b2ChainDef chain = b2DefaultChainDef();
            chain.points = points.data();
            chain.pointCount = static_cast<int>(points.size());
            chain.isLoop = true;
            chain.materials = &material;
            chain.materialCount = 1;
            b2CreateChain(t.b2, &chain);
        }
        t.loops = std::move(loops);
        // Box2D doesn't wake a body when what it rests on goes (Box2D v3.2.0,
        // b2DestroyBody): a body on a floor carved away would hang in the air.
        if (built) {
            const b2AABB area{ vec(static_cast<float>(ox - 1), static_cast<float>(oy - 1)),
                               vec(static_cast<float>(ox + chunk_size + 1),
                                   static_cast<float>(oy + chunk_size + 1)) };
            for (const Body &body : bodies) {
                if (body.id != 0 && overlaps(bounds(body), area))
                    b2Body_SetAwake(body.b2, true);
            }
        }
    }
}

// ---- Particles (D7) ----

void World::Impl::step_particles()
{
    constexpr float max_speed = static_cast<float>(detail::max_move) / detail::tick_seconds;
    std::size_t kept = 0;
    for (Particle p : particles) {
        p.vy += detail::gravity * detail::tick_seconds;
        const float speed2 = p.vx * p.vx + p.vy * p.vy;
        if (speed2 > max_speed * max_speed) {
            const float scale = max_speed / std::sqrt(speed2);
            p.vx *= scale;
            p.vy *= scale;
        }
        const float dx = p.vx * detail::tick_seconds;
        const float dy = p.vy * detail::tick_seconds;
        const int steps =
                std::max(1, static_cast<int>(std::ceil(std::fmax(std::fabs(dx), std::fabs(dy)))));
        int cx = static_cast<int>(std::floor(p.x));
        int cy = static_cast<int>(std::floor(p.y));
        bool landed = false;
        bool gone = false;
        for (int s = 1; s <= steps; ++s) {
            const float f = static_cast<float>(s) / static_cast<float>(steps);
            const int nx = static_cast<int>(std::floor(p.x + dx * f));
            const int ny = static_cast<int>(std::floor(p.y + dy * f));
            if (nx == cx && ny == cy)
                continue;
            if (!inside(nx, ny)) {
                gone = true;
                break;
            }
            if (at(nx, ny).material != 0) {
                landed = true;
                break;
            }
            cx = nx;
            cy = ny;
        }
        if (gone)
            continue;
        if (landed) {
            place(cx, cy, p.cell, 0, p.temperature);
            continue;
        }
        p.x += dx;
        p.y += dy;
        // It cools into the air it flies through, as a cell in the grid would into one
        // neighbour of air at the ambient (design 0080, D7).
        const detail::Thermal &th = compiled.thermal(p.cell.material);
        if (!th.hold) {
            p.temperature += (ambient_temperature - p.temperature) * detail::in_flight_cooling
                    * std::min(th.conduction, compiled.thermal(0).conduction);
        }
        particles[kept++] = p;
    }
    particles.resize(kept);
}

void World::Impl::displace(int x, int y, const Cell &cell, float vx, float vy, std::uint32_t from)
{
    const State state = compiled.def(cell.material).state;
    // A slow liquid or powder is put back at once, and falls in the grid; a solid would
    // stay where it was put, in the air, so it flies however slow (design 0009,
    // implementation notes).
    const bool slow = vx * vx + vy * vy < min_throw_speed * min_throw_speed;
    if (state == State::gas || (slow && state != State::solid)
        || particles.size() >= detail::max_particles) {
        place(x, y, cell, from);
        return;
    }
    // In flight from the first free cell above, through what the body pushes into.
    const std::optional<std::pair<int, int>> spot = free_spot(x, y, from, vx, vy);
    if (!spot)
        return;
    Cell flying = cell;
    flying.flags &= detail::coating_bits; // the coating flies with it (design 0024, D6)
    particles.push_back({ flying, static_cast<float>(spot->first) + 0.5f,
                          static_cast<float>(spot->second) + 0.5f, vx, vy,
                          made_temperature(cell.material) });
}

/// Into the first free cell from (x, y), as free_spot() finds it; failing that, the first
/// air above it through powders and liquids, so a cell buried in a heap that has fallen
/// over it comes out on top; failing that, the nearest air within 64 cells (design 0040,
/// implementation notes). Lost only when there is none.
void World::Impl::place(int x, int y, const Cell &cell, std::uint32_t from, std::optional<float> t)
{
    std::optional<std::pair<int, int>> spot = free_spot(x, y, from);
    for (int k = 0; !spot && inside(x, y - k); ++k) {
        const Cell &above = at(x, y - k);
        if (above.material == 0) {
            spot = std::pair{ x, y - k };
        } else if (detail::slot_of(above) != 0
                   || compiled.def(above.material).state == State::solid) {
            break;
        }
    }
    for (int r = 9; !spot && r <= 64; ++r) {
        for (int dy = -r; dy <= r && !spot; ++dy) {
            for (int dx = -r; dx <= r; ++dx) {
                if (std::max(std::abs(dx), std::abs(dy)) == r && inside(x + dx, y + dy)
                    && at(x + dx, y + dy).material == 0) {
                    spot = std::pair{ x + dx, y + dy };
                    break;
                }
            }
        }
    }
    if (spot)
        put(spot->first, spot->second, cell, t);
}

/// The first free cell up from (x, y), through liquids, gases and bodies; failing that, the
/// nearest free cell within 8. A cell displaced by the body in slot `from` doesn't go up
/// through that body unless nothing nearer is free: the bow wave a swimmer pushes starts
/// in front of them, not over their head, and a splash comes out from under a falling
/// body's sides (design 0015, implementation notes). Round about, it takes the free cell
/// most in the way (vx, vy), if one is given: a cell thrown forward starts in front of the
/// body, not in the trough behind it.
// One piece, so it reads in the order of the design: up, round about, then up through the body.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
std::optional<std::pair<int, int>> World::Impl::free_spot(int x, int y, std::uint32_t from,
                                                          float vx, float vy) const
{
    const auto up = [&](bool through) -> std::optional<std::pair<int, int>> {
        for (int k = 0; k <= max_rise; ++k) {
            if (!inside(x, y - k) || is_terrain(at(x, y - k)))
                break;
            const Cell &cell = at(x, y - k);
            if (!through && from != 0 && detail::slot_of(cell) == from)
                break;
            if (cell.material == 0)
                return std::pair{ x, y - k };
        }
        return std::nullopt;
    };
    if (auto spot = up(false))
        return spot;
    const bool aimed = vx != 0 || vy != 0;
    for (int r = 1; r <= 8; ++r) {
        std::optional<std::pair<int, int>> best;
        float most = -std::numeric_limits<float>::infinity();
        for (int dy = -r; dy <= r; ++dy) {
            for (int dx = -r; dx <= r; ++dx) {
                if (std::max(std::abs(dx), std::abs(dy)) != r)
                    continue;
                if (!inside(x + dx, y + dy) || at(x + dx, y + dy).material != 0)
                    continue;
                if (!aimed)
                    return std::pair{ x + dx, y + dy };
                const float along = static_cast<float>(dx) * vx + static_cast<float>(dy) * vy;
                if (along > most) {
                    most = along;
                    best = std::pair{ x + dx, y + dy };
                }
            }
        }
        if (best)
            return best;
    }
    return from != 0 ? up(true) : std::nullopt;
}

/// Into (x, y), still.
void World::Impl::put(int x, int y, const Cell &cell, std::optional<float> t)
{
    Cell &target = at(x, y);
    target = cell;
    // At the heat it carries, or its material's temperature: a cell pushed aside doesn't
    // carry its heat (design 0080, implementation notes).
    const float degrees = t.value_or(made_temperature(cell.material));
    temperature[static_cast<std::size_t>(index(x, y))] = degrees;
    if (heat_matters(cell.material, degrees))
        warm_up(x, y);
    target.flags &= detail::coating_bits;
    target.vx = 0;
    target.vy = 0;
    target.body = 0;
    wake(x, y);
    if (is_terrain(target))
        chunk_of(x, y).terrain_changed = true;
}

/// Whether the cell is a liquid or a gas: what flows round bodies (design 0015, D2).
bool World::Impl::fluid(const Cell &cell) const
{
    const State state = compiled.def(cell.material).state;
    return cell.material != 0 && (state == State::liquid || state == State::gas);
}

/// Where the body has been (design 0015, D1): what it covered and no longer does, still
/// air, with fluid behind it, against its motion `u`, past the other cells it left. Water
/// flows in behind a body only where there is water behind it, not into what was air.
std::vector<std::pair<int, int>> World::Impl::left_behind(const Body &body, b2Vec2 u) const
{
    const std::uint32_t self = slot_of_id.at(body.id);
    const int bx = -static_cast<int>(std::lround(u.x));
    const int by = -static_cast<int>(std::lround(u.y));
    std::vector<int> vacated;
    for (const int i : body.was) {
        if (cells[static_cast<std::size_t>(i)].material == 0)
            vacated.push_back(i);
    }
    std::sort(vacated.begin(), vacated.end());
    std::vector<std::pair<int, int>> left;
    for (const int i : vacated) {
        int x = i % width + bx;
        int y = i / width + by;
        while (inside(x, y) && std::binary_search(vacated.begin(), vacated.end(), index(x, y))) {
            x += bx;
            y += by;
        }
        if (inside(x, y) && detail::slot_of(at(x, y)) != self && fluid(at(x, y)))
            left.emplace_back(i % width, i / width);
    }
    return left;
}

/// Puts each of the `flowing` displaced cells into a `left` cell (design 0015, D1): on the
/// same line across the motion `u` first, then to the nearest line. Marks those it put
/// in `gone`.
void World::Impl::pair_round(std::vector<std::pair<int, int>> &left,
                             std::vector<std::size_t> &flowing,
                             const std::vector<detail::Displaced> &displaced, b2Vec2 u,
                             std::vector<std::uint8_t> &gone)
{
    const auto line = [u](int x, int y) {
        return static_cast<int>(
                std::lround(-static_cast<float>(x) * u.y + static_cast<float>(y) * u.x));
    };
    const auto along = [u](int x, int y) {
        return static_cast<float>(x) * u.x + static_cast<float>(y) * u.y;
    };
    // Each order is total, the cell or its index last: std::sort isn't stable, and libc++
    // and libstdc++ put equal elements in different orders (design 0070).
    const auto left_key = [&](const std::pair<int, int> &c) {
        return std::tuple(line(c.first, c.second), along(c.first, c.second), c);
    };
    std::sort(left.begin(), left.end(),
              [&](const auto &a, const auto &b) { return left_key(a) < left_key(b); });
    const auto flowing_key = [&](std::size_t k) { // farthest along first
        return std::tuple(line(displaced[k].x, displaced[k].y),
                          -along(displaced[k].x, displaced[k].y), k);
    };
    std::sort(flowing.begin(), flowing.end(),
              [&](std::size_t a, std::size_t b) { return flowing_key(a) < flowing_key(b); });
    std::vector<std::uint8_t> taken(left.size());
    const auto give = [&](std::size_t k, std::size_t n) {
        put(left[n].first, left[n].second, displaced[k].cell);
        gone[k] = 1;
        taken[n] = 1;
    };
    std::size_t i = 0;
    std::size_t j = 0;
    while (i < flowing.size() && j < left.size()) {
        const int a = line(displaced[flowing[i]].x, displaced[flowing[i]].y);
        const int b = line(left[j].first, left[j].second);
        if (a == b)
            give(flowing[i], j);
        i += a <= b ? 1 : 0;
        j += b <= a ? 1 : 0;
    }
    for (const std::size_t k : flowing) {
        if (gone[k] != 0)
            continue;
        const int a = line(displaced[k].x, displaced[k].y);
        std::size_t best = left.size();
        int nearest = std::numeric_limits<int>::max();
        for (std::size_t n = 0; n < left.size(); ++n) {
            const int off = std::abs(line(left[n].first, left[n].second) - a);
            if (taken[n] == 0 && off < nearest) {
                nearest = off;
                best = n;
            }
        }
        if (best < left.size())
            give(k, best);
    }
}

/// The cells a body displaced that flow round it (design 0015): each liquid or gas cell
/// not at a liquid's surface goes into a cell the body left, on the same line across its
/// motion (D1, D2). Those at the surface, the bow wave (D3), and those with no cell to go
/// to, stay in `displaced`, to be thrown.
void World::Impl::flow_round(Body &body, b2Vec2 v, std::vector<detail::Displaced> &displaced)
{
    const float speed = std::sqrt(v.x * v.x + v.y * v.y);
    if (body.was.empty() || displaced.empty() || speed < 1e-3f)
        return;
    const b2Vec2 u = vec(v.x / speed, v.y / speed);
    std::vector<std::pair<int, int>> left = left_behind(body, u);
    if (left.empty())
        return;
    const std::uint32_t self = slot_of_id[body.id];
    std::vector<int> moved;
    moved.reserve(displaced.size());
    for (const detail::Displaced &cell : displaced)
        moved.push_back(index(cell.x, cell.y));
    std::sort(moved.begin(), moved.end());
    // At the surface: air within 2 cells above, looking past the body but counting what
    // it displaced as liquid, which was there before it came (D3).
    const auto surface = [&](int x, int y) {
        int seen = 0;
        for (int k = y - 1; k >= 0 && seen < 2; --k) {
            if (std::binary_search(moved.begin(), moved.end(), index(x, k))) {
                ++seen;
            } else if (detail::slot_of(at(x, k)) != self) {
                if (at(x, k).material == 0)
                    return true;
                ++seen;
            }
        }
        return false;
    };
    std::vector<std::size_t> flowing;
    for (std::size_t k = 0; k < displaced.size(); ++k) {
        const detail::Displaced &cell = displaced[k];
        const State state = compiled.def(cell.cell.material).state;
        if (state == State::gas || (state == State::liquid && !surface(cell.x, cell.y)))
            flowing.push_back(k);
    }
    std::vector<std::uint8_t> gone(displaced.size());
    pair_round(left, flowing, displaced, u, gone);
    std::size_t kept = 0;
    for (std::size_t k = 0; k < displaced.size(); ++k) {
        if (gone[k] == 0)
            displaced[kept++] = displaced[k];
    }
    displaced.resize(kept);
}

// ---- Stamping (D2, D6) ----

void World::Impl::stamp_bodies()
{
    awake_bodies = 0;
    shape_count = 0;
    const auto n = static_cast<std::uint32_t>(bodies.size());
    for (std::uint32_t slot = 1; slot < n; ++slot) {
        Body &body = bodies[slot];
        if (body.id == 0)
            continue;
        // A body wholly out of the world is gone, cells and all: it would fall for ever.
        const b2AABB box = bounds(body);
        if (box.upperBound.x < 0 || box.upperBound.y < 0
            || box.lowerBound.x > static_cast<float>(width)
            || box.lowerBound.y > static_cast<float>(height)) {
            note_gone(slot, BodyGone::Why::left, false);
            destroy_body(slot);
            continue;
        }
        const bool is_awake = b2Body_IsAwake(body.b2);
        awake_bodies += is_awake ? 1 : 0;
        // A body Box2D woke during its step wasn't lifted, and may have moved.
        if (body.in_world && is_awake)
            lift(slot, true);
        if (!body.in_world)
            stamp(slot);
        shape_count += static_cast<std::size_t>(body.shapes);
    }
    for (const detail::Terrain &t : terrain) {
        for (const Ring &loop : t.loops)
            shape_count += loop.size();
    }
}

/// Writes a body's cells where Box2D put it: each world cell in its box is mapped back
/// into the body's grid, so a turning body has no holes. What was there is displaced,
/// except solids and other bodies, which the body doesn't overwrite.
// One piece, so it reads in the order of the design: the stamp of design 0005, D2 and D6, read as one loop.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void World::Impl::stamp(std::uint32_t slot)
{
    Body &body = bodies[slot];
    const b2WorldTransform where = b2Body_GetTransform(body.b2);
    const b2Vec2 centre = b2Body_GetWorldCenter(body.b2);
    const b2AABB box = bounds(body);
    const int x0 = std::max(0, static_cast<int>(std::floor(box.lowerBound.x)));
    const int y0 = std::max(0, static_cast<int>(std::floor(box.lowerBound.y)));
    const int x1 = std::min(width - 1, static_cast<int>(std::ceil(box.upperBound.x)));
    const int y1 = std::min(height - 1, static_cast<int>(std::ceil(box.upperBound.y)));

    std::vector<detail::Displaced> displaced;
    int liquid = 0;
    int powder = 0;
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            const b2Vec2 p = vec(static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f);
            const b2Vec2 l = b2InvTransformPoint(where, p);
            const int i = static_cast<int>(std::floor(l.x));
            const int j = static_cast<int>(std::floor(l.y));
            if (i < 0 || j < 0 || i >= body.width || j >= body.height)
                continue;
            const int local = j * body.width + i;
            const Cell &mine = body.cells[static_cast<std::size_t>(local)];
            if (mine.material == 0)
                continue;
            Cell &cell = at(x, y);
            if ((cell.flags & detail::body_flag) != 0)
                continue;
            if (cell.material != 0) {
                const State state = compiled.def(cell.material).state;
                if (state == State::solid)
                    continue;
                // A character's legs, which have no shape, go through powder without
                // moving it: what they displaced would land in front of the character,
                // and pile up into a wall (design 0008, implementation notes).
                if (state == State::powder && body.character != nullptr
                    && j >= body.height - body.character->def.step)
                    continue;
                // Thrown up and out, faster the faster the body hits.
                const b2Vec2 v = b2Body_GetWorldPointVelocity(body.b2, p);
                const float speed = std::sqrt(v.x * v.x + v.y * v.y);
                float ox = p.x - centre.x;
                float oy = p.y - centre.y;
                const float length = std::sqrt(ox * ox + oy * oy);
                if (length > 0) {
                    ox /= length;
                    oy /= length;
                }
                displaced.push_back(
                        { x, y, cell, ox * speed * 0.6f, -speed * 0.4f + oy * speed * 0.2f });
                liquid += state == State::liquid ? 1 : 0;
                powder += state == State::powder ? 1 : 0;
                if (is_terrain(cell))
                    chunk_of(x, y).terrain_changed = true;
            }
            cell = mine;
            cell.flags &= detail::coating_bits;
            detail::set_slot(cell, slot);
            body.stamped.push_back({ index(x, y), local });
            wake(x, y);
        }
    }
    body.in_world = true;
    flow_round(body, b2Body_GetLinearVelocity(body.b2), displaced);
    for (const detail::Displaced &cell : displaced)
        displace(cell.x, cell.y, cell.cell, cell.vx, cell.vy, slot);
    if (body.character != nullptr)
        touch(slot);

    buoy(slot, x0, y0, x1, y1);
    // Drag (D6), by multiplying rather than std::pow, which may differ between platforms.
    if (liquid + powder > 0) {
        float factor = 1.0f;
        for (int k = 0; k < liquid; ++k)
            factor *= liquid_drag;
        for (int k = 0; k < powder; ++k)
            factor *= powder_drag;
        const b2Vec2 v = b2Body_GetLinearVelocity(body.b2);
        b2Body_SetLinearVelocity(body.b2, vec(v.x * factor, v.y * factor));
        b2Body_SetAngularVelocity(body.b2, b2Body_GetAngularVelocity(body.b2) * factor);
    }
}

/// Buoyancy (D6): each row of a stamped body's cells, within (x0, y0) to (x1, y1), with
/// liquid beside it is pushed up by the weight of the liquid it takes the place of. The
/// body is damped by the fraction of its cells that are.
void World::Impl::buoy(std::uint32_t slot, int x0, int y0, int x1, int y1)
{
    Body &body = bodies[slot];
    std::size_t submerged = 0;
    float densest = 0;
    const float scale = buoyancy_scale(body);
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1;) {
            if (detail::slot_of(at(x, y)) != slot) {
                ++x;
                continue;
            }
            const int start = x;
            while (x <= x1 && detail::slot_of(at(x, y)) == slot)
                ++x;
            const int end = x - 1;
            float density = 0;
            for (const int side : { start - 1, end + 1 }) {
                if (!inside(side, y))
                    continue;
                const MaterialDef &def = compiled.def(at(side, y).material);
                if (def.state == State::liquid)
                    density = std::fmax(density, def.density);
            }
            if (density <= 0)
                continue;
            densest = std::fmax(densest, density);
            const int run = end - start + 1;
            submerged += static_cast<std::size_t>(run);
            const float force = density * detail::gravity * static_cast<float>(run) * scale;
            b2Body_ApplyForce(
                    body.b2, vec(0.0f, -force),
                    vec(0.5f * static_cast<float>(start + end + 1), static_cast<float>(y) + 0.5f),
                    false);
        }
    }
    const float under =
            body.count > 0 ? static_cast<float>(submerged) / static_cast<float>(body.count) : 0.0f;
    body.submerged = std::fmin(1.0f, under);
    body.liquid_density = densest;
    b2Body_SetLinearDamping(body.b2, submerged_damping * std::fmin(1.0f, under));
    b2Body_SetAngularDamping(body.b2, submerged_damping * std::fmin(1.0f, under));
}

/// What a stamped character touches (design 0009, D2): the cells beside its cells, each
/// counted once, by material; air and its own cells left out.
void World::Impl::touch(std::uint32_t slot)
{
    Body &body = bodies[slot];
    std::vector<int> beside;
    beside.reserve(body.stamped.size() * 2);
    for (const Stamp &stamp : body.stamped) {
        const int x = stamp.world % width;
        const int y = stamp.world / width;
        for (const auto &n : detail::neighbours) {
            const int nx = x + n[0];
            const int ny = y + n[1];
            if (!inside(nx, ny))
                continue;
            const Cell &cell = at(nx, ny);
            if (cell.material != 0 && detail::slot_of(cell) != slot)
                beside.push_back(index(nx, ny));
        }
    }
    std::sort(beside.begin(), beside.end());
    beside.erase(std::unique(beside.begin(), beside.end()), beside.end());
    std::vector<std::uint32_t> counts(compiled.count());
    for (const int i : beside)
        ++counts[cells[static_cast<std::size_t>(i)].material];
    auto &touching = body.character->touching;
    touching.clear();
    for (std::size_t m = 0; m < counts.size(); ++m) {
        if (counts[m] != 0)
            touching.emplace_back(static_cast<MaterialId>(m), counts[m]);
    }
}

/// The watched bodies' impacts in Box2D's last step (design 0009, D3): a Hit for each
/// watched body in each hit event, at its speed or faster. Box2D reports a hit for each
/// pair of shapes, and a body is many triangles, so one impact is one Hit for each pair of
/// bodies, at the fastest of their events, in the order of the first.
void World::Impl::collect_hits()
{
    hits.clear();
    const b2ContactEvents events = b2World_GetContactEvents(physics);
    const auto body_of = [this](b2ShapeId shape) -> const Body * {
        if (!b2Shape_IsValid(shape))
            return nullptr;
        const auto it = slot_of_b2.find(b2Shape_GetBody(shape).index1);
        return it == slot_of_b2.end() ? nullptr : &bodies[it->second];
    };
    for (int i = 0; i < events.hitCount; ++i) {
        const b2ContactHitEvent &event = events.hitEvents[i];
        const Body *a = body_of(event.shapeIdA);
        const Body *b = body_of(event.shapeIdB);
        for (const auto &[self, other] : { std::pair{ a, b }, std::pair{ b, a } }) {
            if (self == nullptr || self->watch <= 0 || event.approachSpeed < self->watch)
                continue;
            const Hit hit{ BodyId{ self->id },
                           other != nullptr ? BodyId{ other->id } : BodyId::none, event.point.x,
                           event.point.y, event.approachSpeed };
            const auto same = std::find_if(hits.begin(), hits.end(), [&hit](const Hit &h) {
                return h.body == hit.body && h.other == hit.other;
            });
            if (same == hits.end()) {
                hits.push_back(hit);
            } else if (hit.speed > same->speed) {
                *same = hit;
            }
        }
    }
}

void World::Impl::watch(std::uint32_t slot, float speed)
{
    Body &body = bodies[slot];
    body.watch = speed;
    b2Body_EnableHitEvents(body.b2, speed > 0);
    // Box2D sets a contact's hit flag only when it rebuilds the contact, and keeps a
    // contact whose bodies have barely moved ("recycling", Box2D v3.2.0): a body resting
    // on something when it is watched would miss a slow landing there. Setting the mass
    // again, unchanged, is what makes Box2D rebuild all of the body's contacts.
    b2Body_SetMassData(body.b2, b2Body_GetMassData(body.b2));
}

b2AABB World::Impl::bounds(const Body &body) const
{
    const b2WorldTransform where = b2Body_GetTransform(body.b2);
    const auto w = static_cast<float>(body.width);
    const auto h = static_cast<float>(body.height);
    b2AABB box{ vec(1e30f, 1e30f), vec(-1e30f, -1e30f) };
    for (const b2Vec2 corner : { vec(0, 0), vec(w, 0), vec(0, h), vec(w, h) }) {
        const b2Vec2 p = b2TransformPoint(where, corner);
        box.lowerBound = b2Min(box.lowerBound, p);
        box.upperBound = b2Max(box.upperBound, p);
    }
    return box;
}

// ---- Making and destroying bodies ----

std::uint32_t World::Impl::take_slot(std::uint32_t wanted)
{
    if (wanted != 0) {
        // A load puts a body back in its own slot, which its cells in the grid name
        // (design 0016, D2).
        if (wanted > detail::max_slots)
            throw std::length_error("mote::World: too many bodies");
        if (bodies.size() <= wanted) {
            for (auto s = static_cast<std::uint32_t>(bodies.size()); s < wanted; ++s)
                free_slots.push_back(s);
            bodies.resize(wanted + 1);
        }
        std::erase(free_slots, wanted);
        return wanted;
    }
    if (!free_slots.empty()) {
        // The lowest free slot, so slots depend only on the world (D9).
        const auto it = std::min_element(free_slots.begin(), free_slots.end());
        const std::uint32_t slot = *it;
        free_slots.erase(it);
        return slot;
    }
    if (bodies.size() > detail::max_slots)
        throw std::length_error("mote::World: too many bodies");
    bodies.emplace_back();
    return static_cast<std::uint32_t>(bodies.size() - 1);
}

// One piece, so it reads in the order of the design: the shapes of design 0005, D4, with their fallback, read as one recipe.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
std::uint32_t World::Impl::create_body(std::uint32_t id, int piece_width, int piece_height,
                                       std::vector<Cell> local, b2WorldTransform where,
                                       b2Vec2 velocity, float spin, std::uint32_t wanted)
{
    const std::uint32_t slot = take_slot(wanted);
    Body &body = bodies[slot];
    body.id = id;
    body.category = category::body;
    body.width = piece_width;
    body.height = piece_height;
    body.cells = std::move(local);
    slot_of_id[id] = slot;
    ++live_bodies;

    // Mass from the cells (D4), each a unit square of its material's density.
    float mass = 0;
    float cx = 0;
    float cy = 0;
    float inertia = 0; // about the origin
    std::vector<std::uint8_t> mask(body.cells.size());
    body.count = 0;
    for (int j = 0; j < piece_height; ++j) {
        for (int i = 0; i < piece_width; ++i) {
            const Cell &cell = body.cells[static_cast<std::size_t>(j * piece_width + i)];
            if (cell.material == 0)
                continue;
            mask[static_cast<std::size_t>(j * piece_width + i)] = 1;
            ++body.count;
            const float m = compiled.def(cell.material).density;
            const float px = static_cast<float>(i) + 0.5f;
            const float py = static_cast<float>(j) + 0.5f;
            mass += m;
            cx += m * px;
            cy += m * py;
            inertia += m * (px * px + py * py + 1.0f / 6.0f);
        }
    }
    cx /= mass;
    cy /= mass;

    b2BodyDef def = b2DefaultBodyDef();
    def.type = b2_dynamicBody;
    def.position = where.p;
    def.rotation = where.q;
    def.angularVelocity = spin;
    body.b2 = b2CreateBody(physics, &def);
    slot_of_b2[body.b2.index1] = slot;

    // Shapes from the outline (D4): marching squares, RDP, earcut, a polygon a triangle.
    b2ShapeDef shape = b2DefaultShapeDef();
    shape.density = mass / static_cast<float>(body.count);
    shape.updateBodyMass = false;
    shape.material.friction = 0.6f;
    body.shapes = 0;
    std::vector<Ring> outer;
    std::vector<Ring> holes;
    for (const Ring &ring : detail::outline(mask, piece_width, piece_height)) {
        Ring simple = detail::simplify(ring, simplify_tolerance);
        (detail::signed_area2(simple) > 0 ? outer : holes).push_back(std::move(simple));
    }
    for (std::size_t k = 0; k < outer.size(); ++k) {
        std::vector<Ring> rings{ outer[k] };
        if (outer.size() == 1)
            rings.insert(rings.end(), holes.begin(), holes.end());
        for (const auto &triangle : detail::triangulate(rings)) {
            const std::array<b2Vec2, 3> points = { vec(triangle[0].x, triangle[0].y),
                                                   vec(triangle[1].x, triangle[1].y),
                                                   vec(triangle[2].x, triangle[2].y) };
            const b2Hull hull = b2ComputeHull(points.data(), 3);
            if (hull.count != 3)
                continue; // too thin for Box2D
            const b2Polygon polygon = b2MakePolygon(&hull, 0.0f);
            if (B2_IS_NON_NULL(b2CreatePolygonShape(body.b2, &shape, &polygon)))
                ++body.shapes;
        }
    }
    if (body.shapes == 0) {
        // Too small or thin to triangulate: a box per run of cells in each row.
        for (int j = 0; j < piece_height; ++j) {
            for (int i = 0; i < piece_width;) {
                if (mask[static_cast<std::size_t>(j * piece_width + i)] == 0) {
                    ++i;
                    continue;
                }
                const int start = i;
                while (i < piece_width && mask[static_cast<std::size_t>(j * piece_width + i)] != 0)
                    ++i;
                const float half = 0.5f * static_cast<float>(i - start);
                const b2Polygon box = b2MakeOffsetBox(
                        half, 0.5f,
                        vec(static_cast<float>(start) + half, static_cast<float>(j) + 0.5f),
                        b2Rot_identity);
                if (B2_IS_NON_NULL(b2CreatePolygonShape(body.b2, &shape, &box)))
                    ++body.shapes;
            }
        }
    }
    b2MassData data;
    data.mass = mass;
    data.center = vec(cx, cy);
    data.rotationalInertia = inertia - mass * (cx * cx + cy * cy);
    b2Body_SetMassData(body.b2, data);
    // Box2D took the body definition's velocity as its origin's, and moving the centre of
    // mass added the spin times how far it moved: the velocity is its centre's (design
    // 0038, D1).
    b2Body_SetLinearVelocity(body.b2, velocity);
    return slot;
}

void World::Impl::destroy_body(std::uint32_t slot)
{
    Body &body = bodies[slot];
    lift(slot, false);
    slot_of_b2.erase(body.b2.index1);
    b2DestroyBody(body.b2);
    slot_of_id.erase(body.id);
    body = Body{ };
    free_slots.push_back(slot);
    --live_bodies;
}

void World::Impl::note_gone(std::uint32_t slot, BodyGone::Why why, bool between_steps)
{
    const Body &body = bodies[slot];
    const b2Vec2 centre = b2Body_GetWorldCenter(body.b2);
    (between_steps ? gone_waiting : gone_now)
            .push_back({ BodyId{ body.id }, why, centre.x, centre.y });
}

void World::Impl::destroy_all_bodies()
{
    // Design 0076, D2: a clear or a load takes them all at the scripts' asking, unreported,
    // and with them any that were waiting to be.
    gone_now.clear();
    gone_waiting.clear();
    for (std::uint32_t slot = 1; slot < bodies.size(); ++slot) {
        if (bodies[slot].id != 0)
            destroy_body(slot);
    }
    for (detail::Terrain &t : terrain) {
        if (B2_IS_NON_NULL(t.b2))
            b2DestroyBody(t.b2);
        t = detail::Terrain{ };
    }
    particles.clear();
    touched.clear();
    hits.clear();
}

namespace {

/// How far a spawn looks for room (design 0056, D3).
constexpr int spawn_reach = 32;

/// The offsets within `spawn_reach`, nearest first; among those exactly as near, those up,
/// then left, right, then those down; then in scan order.
const std::vector<std::pair<int, int>> &spawn_offsets()
{
    static const std::vector<std::pair<int, int>> offsets = [] {
        struct Offset
        {
            int squared, direction, dy, dx;
            auto operator<=>(const Offset &) const = default;
        };
        std::vector<Offset> all;
        for (int dy = -spawn_reach; dy <= spawn_reach; ++dy) {
            for (int dx = -spawn_reach; dx <= spawn_reach; ++dx) {
                const int squared = dx * dx + dy * dy;
                if (squared > spawn_reach * spawn_reach)
                    continue;
                // Any way up, then straight left, straight right, and any way down.
                int direction = 3;
                if (dy < 0) {
                    direction = 0;
                } else if (dy == 0) {
                    direction = dx < 0 ? 1 : 2;
                }
                all.push_back({ squared, direction, dy, dx });
            }
        }
        std::ranges::sort(all);
        std::vector<std::pair<int, int>> sorted;
        sorted.reserve(all.size());
        for (const Offset &o : all)
            sorted.emplace_back(o.dx, o.dy);
        return sorted;
    }();
    return offsets;
}

} // namespace

std::optional<std::pair<int, int>>
World::Impl::clear_of_terrain(std::span<const std::uint8_t> occupied, int columns, int x,
                              int y) const
{
    std::vector<std::pair<int, int>> mine;
    for (std::size_t k = 0; k < occupied.size(); ++k) {
        if (occupied[k] != 0)
            mine.emplace_back(static_cast<int>(k) % columns, static_cast<int>(k) / columns);
    }
    const auto clear = [&](int dx, int dy) {
        return std::ranges::none_of(mine, [&](const std::pair<int, int> &c) {
            const int cx = x + dx + c.first;
            const int cy = y + dy + c.second;
            return !inside(cx, cy) || is_terrain(at(cx, cy));
        });
    };
    for (const auto &[dx, dy] : spawn_offsets()) {
        if (clear(dx, dy))
            return std::pair{ dx, dy };
    }
    return std::nullopt;
}

BodyId World::Impl::spawn(int x, int y, int piece_width, int piece_height,
                          std::span<const MaterialId> materials_)
{
    if (piece_width < 1 || piece_height < 1 || piece_width > detail::max_body_size
        || piece_height > detail::max_body_size) {
        throw std::invalid_argument("mote::World: a body is 1 to "
                                    + std::to_string(detail::max_body_size) + " cells each way");
    }
    if (materials_.size()
        != static_cast<std::size_t>(piece_width) * static_cast<std::size_t>(piece_height)) {
        throw std::invalid_argument("mote::World: a body of " + std::to_string(piece_width) + " × "
                                    + std::to_string(piece_height) + " needs as many cells");
    }
    // Where it fits, clear of terrain (design 0056).
    std::vector<std::uint8_t> occupied(materials_.size());
    for (std::size_t k = 0; k < materials_.size(); ++k)
        occupied[k] = materials_[k] != 0 ? 1 : 0;
    const auto offset = clear_of_terrain(occupied, piece_width, x, y);
    if (!offset)
        return BodyId::none;
    x += offset->first;
    y += offset->second;
    std::vector<Cell> local(materials_.size());
    for (std::size_t k = 0; k < materials_.size(); ++k) {
        const MaterialId m = materials_[k];
        if (m == 0)
            continue;
        if (m >= compiled.count())
            throw std::out_of_range("mote::World: no material " + std::to_string(m));
        if (compiled.def(m).state != State::solid) {
            throw std::invalid_argument("mote::World: a body's cells must be solid, and "
                                        + compiled.def(m).name + " isn't");
        }
        const int i = static_cast<int>(k) % piece_width;
        const int j = static_cast<int>(k) / piece_width;
        local[k] = new_cell(x + i, y + j, m);
    }
    const auto found = islands(local, piece_width, piece_height);
    if (found.empty())
        return BodyId::none;
    const std::size_t keep = biggest(found);
    BodyId result = BodyId::none;
    for (std::size_t n = 0; n < found.size(); ++n) {
        // The biggest island first, then the rest in scan order.
        std::size_t i = n;
        if (n == 0) {
            i = keep;
        } else if (n <= keep) {
            i = n - 1;
        }
        Piece piece = cut(local, piece_width, found[i]);
        const std::uint32_t id = next_id++;
        if (n == 0)
            result = BodyId{ id };
        const std::uint32_t slot =
                create_body(id, piece.width, piece.height, std::move(piece.cells),
                            b2WorldTransform{ vec(static_cast<float>(x + piece.x0),
                                                  static_cast<float>(y + piece.y0)),
                                              b2Rot_identity },
                            vec(0, 0), 0.0f);
        stamp(slot);
    }
    return result;
}

/// Moves a body's centre of mass to (x, y) where it fits (design 0059, D4), stopped
/// (D5). False, and left where it was, if nothing near fits.
bool World::Impl::move(std::uint32_t slot, float x, float y)
{
    Body &body = bodies[slot];
    const b2WorldTransform from = b2Body_GetTransform(body.b2);
    const b2Vec2 centre = b2Body_GetWorldCenter(body.b2);
    b2WorldTransform to = from;
    to.p.x += x - centre.x;
    to.p.y += y - centre.y;
    // The world cells it would cover there, mapped back into its grid as stamp() does.
    const auto w = static_cast<float>(body.width);
    const auto h = static_cast<float>(body.height);
    b2AABB box{ vec(1e30f, 1e30f), vec(-1e30f, -1e30f) };
    for (const b2Vec2 corner : { vec(0, 0), vec(w, 0), vec(0, h), vec(w, h) }) {
        const b2Vec2 p = b2TransformPoint(to, corner);
        box.lowerBound = b2Min(box.lowerBound, p);
        box.upperBound = b2Max(box.upperBound, p);
    }
    const int x0 = static_cast<int>(std::floor(box.lowerBound.x));
    const int y0 = static_cast<int>(std::floor(box.lowerBound.y));
    const int columns = static_cast<int>(std::ceil(box.upperBound.x)) - x0 + 1;
    const int rows = static_cast<int>(std::ceil(box.upperBound.y)) - y0 + 1;
    std::vector<std::uint8_t> occupied(static_cast<std::size_t>(columns)
                                       * static_cast<std::size_t>(rows));
    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < columns; ++c) {
            const b2Vec2 l = b2InvTransformPoint(
                    to, vec(static_cast<float>(x0 + c) + 0.5f, static_cast<float>(y0 + r) + 0.5f));
            const int i = static_cast<int>(std::floor(l.x));
            const int j = static_cast<int>(std::floor(l.y));
            if (i < 0 || j < 0 || i >= body.width || j >= body.height)
                continue;
            if (body.cells[static_cast<std::size_t>(j * body.width + i)].material != 0)
                occupied[static_cast<std::size_t>(r * columns + c)] = 1;
        }
    }
    // Where it fits, as a body made there would (design 0056).
    const auto offset = clear_of_terrain(occupied, columns, x0, y0);
    if (!offset)
        return false;
    lift(slot, true);
    // What it displaces at its new place stays there, not where it was.
    body.was.clear();
    b2Body_SetTransform(body.b2,
                        { to.p.x + static_cast<float>(offset->first),
                          to.p.y + static_cast<float>(offset->second) },
                        to.q);
    b2Body_SetLinearVelocity(body.b2, vec(0, 0));
    b2Body_SetAngularVelocity(body.b2, 0);
    b2Body_SetAwake(body.b2, true);
    if (detail::Character *c = body.character.get()) {
        // Its pogo held it to the ground it left; the next tick casts afresh.
        if (B2_IS_NON_NULL(c->pogo) && b2Joint_IsValid(c->pogo))
            b2DestroyJoint(c->pogo);
        c->pogo = b2_nullJointId;
        c->pogo_impulse = 0;
        c->pogo_velocity = 0;
        c->on_ground = false;
        c->walkable = false;
        c->jumping = false;
        c->last_x = b2Body_GetWorldCenter(body.b2).x;
    }
    stamp(slot);
    return true;
}

// ---- The public API ----

BodyId World::spawn_body(int x, int y, int width, int height, std::span<const MaterialId> cells)
{
    return d->spawn(x, y, width, height, cells);
}

BodyId World::spawn_box(int x, int y, int width, int height, MaterialId material)
{
    if (width < 1 || height < 1 || width > detail::max_body_size
        || height > detail::max_body_size) {
        throw std::invalid_argument("mote::World: a body is 1 to "
                                    + std::to_string(detail::max_body_size) + " cells each way");
    }
    const std::vector<MaterialId> cells(
            static_cast<std::size_t>(width) * static_cast<std::size_t>(height), material);
    return d->spawn(x, y, width, height, cells);
}

BodyId World::spawn_ball(int x, int y, int radius, MaterialId material)
{
    if (radius < 0 || 2 * radius + 1 > detail::max_body_size) {
        throw std::invalid_argument("mote::World: a ball's radius is 0 to "
                                    + std::to_string((detail::max_body_size - 1) / 2));
    }
    const int size = 2 * radius + 1;
    std::vector<MaterialId> cells(static_cast<std::size_t>(size) * static_cast<std::size_t>(size));
    for (int j = 0; j < size; ++j) {
        for (int i = 0; i < size; ++i) {
            if ((i - radius) * (i - radius) + (j - radius) * (j - radius) <= radius * radius)
                cells[static_cast<std::size_t>(j * size + i)] = material;
        }
    }
    return d->spawn(x - radius, y - radius, size, size, cells);
}

namespace {

BodyState state_of(const Body &body)
{
    const b2Vec2 centre = b2Body_GetWorldCenter(body.b2);
    const b2Vec2 v = b2Body_GetLinearVelocity(body.b2);
    BodyState state;
    state.x = centre.x;
    state.y = centre.y;
    state.angle = b2Rot_GetAngle(b2Body_GetRotation(body.b2));
    state.vx = v.x;
    state.vy = v.y;
    state.spin = b2Body_GetAngularVelocity(body.b2);
    state.cells = body.count;
    state.mass = b2Body_GetMass(body.b2);
    state.awake = b2Body_IsAwake(body.b2);
    state.character = body.character != nullptr;
    state.category = body.category;
    return state;
}

} // namespace

BodyId World::body_at(int x, int y) const noexcept
{
    if (!d->inside(x, y))
        return BodyId::none;
    const std::uint32_t slot = detail::slot_of(d->at(x, y));
    return slot == 0 ? BodyId::none : BodyId{ d->bodies[slot].id };
}

std::optional<CastHit> World::cast(int x0, int y0, int x1, int y1, const CastFilter &filter) const
{
    const Materials &table = materials();
    const auto blocks = [&](int x, int y) {
        if (!d->inside(x, y))
            return true;
        const Cell &cell = d->at(x, y);
        if (table[cell.material].state != State::solid)
            return false;
        const std::uint32_t slot = detail::slot_of(cell);
        if (slot == 0)
            return (filter.mask & category::terrain) != 0;
        const Body &body = d->bodies[slot];
        return BodyId{ body.id } != filter.through && (filter.mask & body.category) != 0;
    };
    const auto hit = [&](int x, int y) {
        return CastHit{ x, y, material_at(x, y), body_at(x, y) };
    };
    const int dx = x1 - x0;
    const int dy = y1 - y0;
    const int n = std::max(std::abs(dx), std::abs(dy));
    int px = x0;
    int py = y0;
    for (int i = 1; i <= n; ++i) {
        const double t = static_cast<double>(i) / static_cast<double>(n);
        const int x = x0 + static_cast<int>(std::lround(t * dx));
        const int y = y0 + static_cast<int>(std::lround(t * dy));
        if (x != px && y != py && blocks(x, py) && blocks(px, y))
            return hit(x, py);
        if (blocks(x, y))
            return hit(x, y);
        px = x;
        py = y;
    }
    return std::nullopt;
}

bool World::set_category(BodyId id, std::uint32_t bits)
{
    const auto it = d->slot_of_id.find(static_cast<std::uint32_t>(id));
    if (it == d->slot_of_id.end())
        return false;
    d->bodies[it->second].category = bits;
    return true;
}

std::optional<BodyState> World::body(BodyId id) const
{
    const auto it = d->slot_of_id.find(static_cast<std::uint32_t>(id));
    if (it == d->slot_of_id.end())
        return std::nullopt;
    return state_of(d->bodies[it->second]);
}

bool World::push_body(BodyId id, float ix, float iy)
{
    const auto it = d->slot_of_id.find(static_cast<std::uint32_t>(id));
    if (it == d->slot_of_id.end())
        return false;
    b2Body_ApplyLinearImpulseToCenter(d->bodies[it->second].b2, vec(ix, iy), true);
    return true;
}

bool World::move_body(BodyId id, float x, float y)
{
    if (!std::isfinite(x) || !std::isfinite(y))
        throw std::invalid_argument("mote::World: a body's place must be a number");
    const auto it = d->slot_of_id.find(static_cast<std::uint32_t>(id));
    if (it == d->slot_of_id.end())
        return false;
    return d->move(it->second, x, y);
}

bool World::watch_hits(BodyId id, float speed)
{
    if (!std::isfinite(speed) || speed < 0)
        throw std::invalid_argument("mote::World: a hit's speed must be 0 or more");
    const auto it = d->slot_of_id.find(static_cast<std::uint32_t>(id));
    if (it == d->slot_of_id.end())
        return false;
    d->watch(it->second, speed);
    return true;
}

std::span<const BodyGone> World::bodies_gone() const noexcept
{
    return d->gone_now;
}

std::span<const Hit> World::hits() const noexcept
{
    return d->hits;
}

bool World::shatter_body(BodyId id)
{
    const auto it = d->slot_of_id.find(static_cast<std::uint32_t>(id));
    if (it == d->slot_of_id.end())
        return false;
    const std::uint32_t slot = it->second;
    const Body &body = d->bodies[slot];
    const b2WorldTransform where = b2Body_GetTransform(body.b2);
    std::vector<Particle> flying;
    for (int j = 0; j < body.height; ++j) {
        for (int i = 0; i < body.width; ++i) {
            const Cell &cell = body.cells[static_cast<std::size_t>(j * body.width + i)];
            if (cell.material == 0)
                continue;
            const b2Vec2 p = b2TransformPoint(
                    where, vec(static_cast<float>(i) + 0.5f, static_cast<float>(j) + 0.5f));
            const b2Vec2 v = b2Body_GetWorldPointVelocity(body.b2, p);
            // Scatter from the world's randomness, by the cell's place in the body.
            const std::uint64_t r = d->draw(static_cast<int>(id) + i, j, detail::Purpose::scatter);
            const auto unit = [](std::uint64_t bits) {
                return static_cast<float>(bits & 0xffffU) / 65535.0f * 2.0f - 1.0f;
            };
            Cell loose = cell;
            loose.flags &= detail::coating_bits;
            flying.push_back({ loose, p.x, p.y, v.x + unit(r) * scatter_speed,
                               v.y + unit(r >> 16) * scatter_speed - scatter_lift,
                               d->made_temperature(cell.material) });
        }
    }
    d->note_gone(slot, BodyGone::Why::shattered, true);
    d->destroy_body(slot);
    for (const Particle &p : flying) {
        const int x = static_cast<int>(std::floor(p.x));
        const int y = static_cast<int>(std::floor(p.y));
        if (!d->inside(x, y))
            continue;
        if (d->at(x, y).material == 0 && d->particles.size() < detail::max_particles) {
            d->particles.push_back(p);
        } else {
            d->place(x, y, p.cell);
        }
    }
    return true;
}

bool World::remove_body(BodyId id)
{
    const auto it = d->slot_of_id.find(static_cast<std::uint32_t>(id));
    if (it == d->slot_of_id.end())
        return false;
    d->note_gone(it->second, BodyGone::Why::removed, true);
    d->destroy_body(it->second);
    return true;
}

std::vector<BodyId> World::bodies_in(int x, int y, int radius) const
{
    std::vector<std::uint32_t> ids;
    d->for_each_in_circle(x, y, radius, [&](int cx, int cy) {
        const std::uint32_t slot = detail::slot_of(d->at(cx, cy));
        if (slot != 0)
            ids.push_back(d->bodies[slot].id);
    });
    std::sort(ids.begin(), ids.end());
    ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
    std::vector<BodyId> found;
    found.reserve(ids.size());
    for (const std::uint32_t i : ids)
        found.push_back(BodyId{ i });
    return found;
}

void World::cut_circle(int x, int y, int radius)
{
    d->for_each_in_circle(x, y, radius, [&](int cx, int cy) {
        const std::uint32_t slot = detail::slot_of(d->at(cx, cy));
        if (slot == 0 || d->bodies[slot].character != nullptr)
            return;
        d->make(cx, cy, 0);
        d->wake(cx, cy);
    });
}

void World::for_each_body(const std::function<void(BodyId, const BodyState &)> &f) const
{
    for (const Body &body : d->bodies) {
        if (body.id != 0)
            f(BodyId{ body.id }, state_of(body));
    }
}

std::size_t World::body_count() const noexcept
{
    return d->live_bodies;
}

std::size_t World::awake_bodies() const noexcept
{
    return d->awake_bodies;
}

std::size_t World::shape_count() const noexcept
{
    return d->shape_count;
}

std::size_t World::particle_count() const noexcept
{
    return d->particles.size();
}

namespace {

/// A character's capsule (design 0008), as an outline: a half circle at each end, the top
/// one (center1) first.
void capsule_outline(const b2Capsule &capsule, const b2WorldTransform &where,
                     std::vector<float> &xy)
{
    constexpr int arc = 8;
    constexpr float pi = std::numbers::pi_v<float>;
    for (const b2Vec2 c : { capsule.center1, capsule.center2 }) {
        const float turn = c.y == capsule.center1.y ? pi : 0.0f;
        for (int v = 0; v <= arc; ++v) {
            const float a = pi * static_cast<float>(v) / static_cast<float>(arc) + turn;
            const b2Vec2 p = b2TransformPoint(where,
                                              vec(c.x + capsule.radius * maths::cos(a),
                                                  c.y + capsule.radius * maths::sin(a)));
            xy.push_back(p.x);
            xy.push_back(p.y);
        }
    }
}

} // namespace

void WorldAccess::for_each_body_shape(const World &world,
                                      const std::function<void(std::span<const float>)> &f)
{
    std::vector<b2ShapeId> shapes;
    std::vector<float> xy;
    for (const Body &body : world.d->bodies) {
        if (body.id == 0)
            continue;
        shapes.resize(static_cast<std::size_t>(b2Body_GetShapeCount(body.b2)));
        const int n = b2Body_GetShapes(body.b2, shapes.data(), static_cast<int>(shapes.size()));
        const b2WorldTransform where = b2Body_GetTransform(body.b2);
        for (int k = 0; k < n; ++k) {
            const b2ShapeId shape = shapes[static_cast<std::size_t>(k)];
            xy.clear();
            if (b2Shape_GetType(shape) == b2_capsuleShape) {
                capsule_outline(b2Shape_GetCapsule(shape), where, xy);
            } else {
                const b2Polygon polygon = b2Shape_GetPolygon(shape);
                for (int v = 0; v < polygon.count; ++v) {
                    const b2Vec2 p = b2TransformPoint(where, polygon.vertices[v]);
                    xy.push_back(p.x);
                    xy.push_back(p.y);
                }
            }
            f(xy);
        }
    }
}

void WorldAccess::for_each_terrain_loop(const World &world,
                                        const std::function<void(std::span<const float>)> &f)
{
    std::vector<float> xy;
    for (const detail::Terrain &t : world.d->terrain) {
        for (const Ring &loop : t.loops) {
            xy.clear();
            for (const Point &p : loop) {
                xy.push_back(p.x);
                xy.push_back(p.y);
            }
            f(xy);
        }
    }
}

} // namespace mote
