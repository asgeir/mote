// Light, sight and memory (design 0020): computed at the end of each tick, from that
// tick's world.

#include "light.h"

#include "fov.h"
#include "world_impl.h"

#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <numbers>
#include <cstring>
#include <stdexcept>
#include <string>

namespace mote::detail {

namespace {

float smooth(float t) noexcept
{
    return t * t * (3 - 2 * t);
}

float lerp(float a, float b, float t) noexcept
{
    return a + (b - a) * t;
}

/// A value in [0, 1) at a lattice point of space and time.
float lattice(std::uint64_t seed, std::int64_t x, std::int64_t y, std::int64_t t) noexcept
{
    const std::uint64_t position = static_cast<std::uint64_t>(static_cast<std::uint32_t>(x))
            | static_cast<std::uint64_t>(static_cast<std::uint32_t>(y)) << 32;
    return unit(mix(mix(mix(seed ^ 0x6c69676874ULL) ^ static_cast<std::uint64_t>(t)) ^ position));
}

constexpr float glow_step = 1.0f / 12; ///< What a glow loses a cell (D3): fire reaches 19 cells.
constexpr int glow_buckets = 254;
constexpr float diagonal = std::numbers::sqrt2_v<float>;
constexpr std::array<std::array<int, 2>, 8> around = {
    { { -1, -1 }, { 0, -1 }, { 1, -1 }, { -1, 0 }, { 1, 0 }, { -1, 1 }, { 0, 1 }, { 1, 1 } }
};

} // namespace

float flicker_dip(std::uint64_t seed, std::uint64_t tick, float x, float y,
                  const Flicker &flicker) noexcept
{
    if (flicker.amount <= 0)
        return 0;
    const double t = static_cast<double>(tick) * static_cast<double>(flicker.rate) / 60.0;
    const auto t0 = static_cast<std::int64_t>(std::floor(t));
    const float ft = smooth(static_cast<float>(t - static_cast<double>(t0)));
    const float sx = x / flicker.size;
    const float sy = y / flicker.size;
    const auto x0 = static_cast<std::int64_t>(std::floor(sx));
    const auto y0 = static_cast<std::int64_t>(std::floor(sy));
    const float fx = smooth(sx - static_cast<float>(x0));
    const float fy = smooth(sy - static_cast<float>(y0));
    const auto at = [&](std::int64_t when) {
        const float top = lerp(lattice(seed, x0, y0, when), lattice(seed, x0 + 1, y0, when), fx);
        const float bottom =
                lerp(lattice(seed, x0, y0 + 1, when), lattice(seed, x0 + 1, y0 + 1, when), fx);
        return lerp(top, bottom, fy);
    };
    return lerp(at(t0), at(t0 + 1), ft);
}

Colour flickered(const Colour &colour, const Flicker &flicker, float dip) noexcept
{
    if (flicker.amount <= 0)
        return colour;
    const Colour target = flicker.colour.value_or(colour);
    const float scale = 1 - flicker.amount * dip;
    return { lerp(colour.r, target.r, dip) * scale, lerp(colour.g, target.g, dip) * scale,
             lerp(colour.b, target.b, dip) * scale };
}

std::uint16_t to_half(float value) noexcept
{
    if (!(value > 0)) // negatives, zero and NaN
        return 0;
    if (value >= 65504.0f)
        return 0x7bff;
    const auto bits = std::bit_cast<std::uint32_t>(value);
    const int exponent = static_cast<int>((bits >> 23) & 0xffU) - 127 + 15;
    if (exponent <= 0) // too small for a normal half: 0
        return 0;
    const std::uint32_t mantissa = bits & 0x7fffffU;
    auto half = (static_cast<std::uint32_t>(exponent) << 10U) | (mantissa >> 13U);
    if ((mantissa & 0x1fff) > 0x1000 || ((mantissa & 0x1fff) == 0x1000 && (half & 1) != 0))
        ++half; // round to nearest even; a carry rounds up the exponent, as it should
    return static_cast<std::uint16_t>(std::min<std::uint32_t>(half, 0x7bff));
}

float from_half(std::uint16_t bits) noexcept
{
    const std::uint32_t all = bits;
    const std::uint32_t exponent = (all >> 10U) & 0x1fU;
    const std::uint32_t mantissa = all & 0x3ffU;
    if (exponent == 0)
        return std::ldexp(static_cast<float>(mantissa), -24);
    if (exponent == 31)
        return 65504.0f;
    return std::bit_cast<float>((exponent - 15 + 127) << 23U | mantissa << 13U);
}

} // namespace mote::detail

namespace mote {

using detail::Cell;

/// The fraction of light (or sight) a cell passes on (D4): its material's clarity, but 1
/// for the cells of `through` and of bodies whose category isn't in `mask`, and 0 outside
/// the world.
float World::Impl::passes(int x, int y, std::uint32_t mask, std::uint32_t through) const noexcept
{
    if (!inside(x, y))
        return 0;
    const Cell &cell = at(x, y);
    const float clarity = compiled.clarity(cell.material);
    if (clarity > 0)
        return clarity;
    const std::uint32_t slot = detail::slot_of(cell);
    if (slot == 0)
        return (mask & category::terrain) != 0 ? 0.0f : 1.0f;
    const detail::Body &body = bodies[slot];
    if (body.id == through)
        return 1;
    return (mask & body.category) != 0 ? 0.0f : 1.0f;
}

std::uint32_t World::Impl::next_generation(std::uint32_t step) noexcept
{
    detail::Lighting &l = lighting;
    if (l.generation > 0xffffffffU - 2 * step) {
        std::fill(l.stamp.begin(), l.stamp.end(), 0);
        l.generation = 0;
    }
    l.generation += step;
    return l.generation;
}

bool World::Impl::light_position(const detail::LightSlot &slot, float &x, float &y) const
{
    x = slot.light.x;
    y = slot.light.y;
    if (slot.light.body == BodyId::none)
        return true;
    const auto it = slot_of_id.find(static_cast<std::uint32_t>(slot.light.body));
    if (it == slot_of_id.end())
        return false;
    const b2Vec2 centre = b2Body_GetWorldCenter(bodies[it->second].b2);
    x += centre.x;
    y += centre.y;
    return true;
}

/// Spreads, from (ox, oy), through the cells its field of view of `radius` reached, what
/// the path there lets through (D2, D5). Calls visit(index, x, y, passed) for each,
/// nearest first. Cells marked `visible` are those the field of view reached.
template <typename Visit>
void World::Impl::spread_light(int ox, int oy, std::uint32_t visible, std::uint32_t mask,
                               std::uint32_t through, const Visit &visit)
{
    detail::Lighting &l = lighting;
    if (!inside(ox, oy))
        return;
    const int origin = index(ox, oy);
    if (l.stamp[static_cast<std::size_t>(origin)] != visible)
        return;
    l.queue.clear();
    l.stamp[static_cast<std::size_t>(origin)] = visible + 1;
    l.trans[static_cast<std::size_t>(origin)] = 1;
    l.queue.push_back(origin);
    for (std::size_t head = 0; head < l.queue.size(); ++head) {
        const int i = l.queue[head];
        const int x = i % width;
        const int y = i / width;
        const float t = l.trans[static_cast<std::size_t>(i)];
        visit(i, x, y, t);
        const float through_here = i == origin ? 1.0f : passes(x, y, mask, through);
        const float pass = t * through_here;
        if (pass <= 1e-3f)
            continue;
        for (const auto &[dx, dy] : detail::around) {
            const int nx = x + dx;
            const int ny = y + dy;
            if (!inside(nx, ny))
                continue;
            const auto j = static_cast<std::size_t>(index(nx, ny));
            if (l.stamp[j] != visible)
                continue;
            l.stamp[j] = visible + 1;
            l.trans[j] = pass;
            l.queue.push_back(static_cast<int>(j));
        }
    }
}

namespace detail {
namespace {

/// The bucket a glow waits in: what is left of its brightest part, in steps of loss.
int glow_bucket(const float *v) noexcept
{
    const float most = std::max({ v[0], v[1], v[2] });
    return std::clamp(static_cast<int>(most / glow_step), 0, glow_buckets - 1);
}

/// Puts cell i in bucket k, unless it already waits in that bucket or a brighter one.
/// queued[i] is 1 + the bucket the cell waits in, or 0.
void wait_in(Lighting &l, std::size_t i, int k)
{
    if (l.queued[i] != 0 && l.queued[i] - 1 >= k)
        return;
    l.queued[i] = static_cast<std::uint8_t>(k + 1);
    l.buckets[static_cast<std::size_t>(k)].push_back(static_cast<int>(i));
}

} // namespace
} // namespace detail

bool World::Impl::seed_glow(std::size_t i, int &top)
{
    detail::Lighting &l = lighting;
    const MaterialId m = cells[i].material;
    if (!compiled.glows(m) || l.queued[i] != 0)
        return false;
    const MaterialDef &def = compiled.def(m);
    const int x = static_cast<int>(i) % width;
    const int y = static_cast<int>(i) / width;
    const float dip = detail::flicker_dip(seed, tick, static_cast<float>(x), static_cast<float>(y),
                                          def.flicker);
    const Colour c = detail::flickered(def.glow, def.flicker, dip);
    float *v = l.glow_at(i);
    v[0] = c.r;
    v[1] = c.g;
    v[2] = c.b;
    const int k = detail::glow_bucket(v);
    detail::wait_in(l, i, k);
    top = std::max(top, k);
    l.glowed.push_back(static_cast<int>(i));
    ++l.glowing;
    return true;
}

/// Glowing cells are looked for where the world changed this tick (an awake chunk), where
/// they were last tick, and in the bodies (D3): a chunk that sleeps doesn't change, so
/// its cells needn't be looked at again. Returns the brightest bucket.
int World::Impl::seed_glows()
{
    detail::Lighting &l = lighting;
    int top = 0;
    if (l.chunk_glows.size() != chunks.size())
        l.chunk_glows.assign(chunks.size(), 1);
    for (std::size_t k = 0; k < chunks.size(); ++k) {
        if (!l.look_everywhere && chunks[k].current.empty() && l.chunk_glows[k] == 0)
            continue;
        const int cx = static_cast<int>(k) % chunks_x * World::chunk_size;
        const int cy = static_cast<int>(k) / chunks_x * World::chunk_size;
        bool found = false;
        for (int y = cy; y < cy + World::chunk_size; ++y) {
            for (int x = cx; x < cx + World::chunk_size; ++x)
                found = seed_glow(static_cast<std::size_t>(index(x, y)), top) || found;
        }
        l.chunk_glows[k] = found ? 1 : 0;
    }
    l.look_everywhere = false;
    for (const detail::Body &body : bodies) {
        if (body.id == 0 || !body.in_world)
            continue;
        for (const detail::Stamp &stamp : body.stamped) {
            if (!seed_glow(static_cast<std::size_t>(stamp.world), top))
                continue;
            const detail::Chunk &chunk = chunk_of(stamp.world % width, stamp.world / width);
            l.chunk_glows[static_cast<std::size_t>(&chunk - chunks.data())] = 1;
        }
    }
    return top;
}

/// The cell i, in `bucket`, passes its glow on to its neighbours, less a step each,
/// keeping the brightest of what reaches each, channel by channel (D3).
void World::Impl::spread_glow(int i, int bucket)
{
    detail::Lighting &l = lighting;
    const auto ui = static_cast<std::size_t>(i);
    const int x = i % width;
    const int y = i / width;
    // A glowing cell gives off its glow, whatever it is; others pass on what they let
    // through.
    const std::uint32_t blockers = category::terrain | category::body;
    const float out = compiled.glows(cells[ui].material) ? 1.0f : passes(x, y, blockers, 0);
    if (out <= 0)
        return;
    const float *here = l.glow_at(ui);
    const std::array<float, 3> mine = { here[0] * out, here[1] * out, here[2] * out };
    for (const auto &[dx, dy] : detail::around) {
        if (!inside(x + dx, y + dy))
            continue;
        const float loss =
                dx != 0 && dy != 0 ? detail::glow_step * detail::diagonal : detail::glow_step;
        const auto j = static_cast<std::size_t>(index(x + dx, y + dy));
        float *v = l.glow_at(j);
        bool more = false;
        for (std::size_t c = 0; c < 3; ++c)
            more = more || mine.at(c) - loss > v[c] + 1e-4f;
        if (!more)
            continue;
        if (v[0] == 0 && v[1] == 0 && v[2] == 0)
            l.glowed.push_back(static_cast<int>(j));
        for (std::size_t c = 0; c < 3; ++c)
            v[c] = std::max(v[c], mine.at(c) - loss);
        detail::wait_in(l, j, std::min(detail::glow_bucket(v), bucket));
    }
}

/// The glows, added to the light, with where each comes from: up its slope.
void World::Impl::add_glows()
{
    detail::Lighting &l = lighting;
    const auto lum = [&](int x, int y) {
        if (!inside(x, y))
            return 0.0f;
        const auto j = static_cast<std::size_t>(index(x, y));
        if (l.glow_mark[j] != l.mark)
            return 0.0f;
        return luminance({ l.glow[3 * j], l.glow[3 * j + 1], l.glow[3 * j + 2] });
    };
    for (const int i : l.glowed) {
        const auto ui = static_cast<std::size_t>(i);
        float *rgb = l.touch(ui);
        rgb[0] += l.glow[3 * ui];
        rgb[1] += l.glow[3 * ui + 1];
        rgb[2] += l.glow[3 * ui + 2];
        const int x = i % width;
        const int y = i / width;
        const float gx = lum(x + 1, y) - lum(x - 1, y);
        const float gy = lum(x, y + 1) - lum(x, y - 1);
        const float length = std::hypot(gx, gy);
        if (length > 1e-6f) {
            const float weight = lum(x, y) / length;
            l.dir[2 * ui] += gx * weight;
            l.dir[2 * ui + 1] += gy * weight;
        }
    }
}

/// D3: one fill from all the glowing cells together, brightest first, in buckets of what
/// is left of a glow: a cell is then filled about once, however many glows reach it.
void World::Impl::glow_fill()
{
    detail::Lighting &l = lighting;
    l.glowed.clear();
    l.glowing = 0;
    if (l.buckets.empty())
        l.buckets.resize(detail::glow_buckets);
    for (int bucket = seed_glows(); bucket >= 0; --bucket) {
        auto &waiting = l.buckets[static_cast<std::size_t>(bucket)];
        // Indexed: spreading may add to this bucket as it goes, which a range-for's
        // iterators wouldn't survive.
        // NOLINTNEXTLINE(modernize-loop-convert)
        for (std::size_t head = 0; head < waiting.size(); ++head) {
            const int i = waiting[head];
            const auto ui = static_cast<std::size_t>(i);
            if (l.queued[ui] != bucket + 1) // it waits in a brighter bucket, or was done
                continue;
            l.queued[ui] = 0;
            spread_glow(i, bucket);
        }
        waiting.clear();
    }
    add_glows();
}

void World::Impl::shine(const detail::LightSlot &slot, float lx, float ly)
{
    detail::Lighting &l = lighting;
    const Light &light = slot.light;
    if (!(light.radius > 0))
        return;
    const float dip = detail::flicker_dip(seed, tick, static_cast<float>(slot.id) * 7.0f, 0.5f,
                                          light.flicker);
    const Colour c = detail::flickered(light.colour, light.flicker, dip);
    const float brightness = luminance(c);
    const auto ox = static_cast<int>(std::floor(lx));
    const auto oy = static_cast<int>(std::floor(ly));
    const auto radius = static_cast<int>(std::ceil(light.radius));
    const std::uint32_t mask = category::terrain | category::body;
    const auto through = static_cast<std::uint32_t>(light.body);
    const std::uint32_t visible = next_generation(2);
    const auto blocks = [&](int x, int y) { return passes(x, y, mask, through) <= 0; };
    const auto reveal = [&](int x, int y) {
        if (inside(x, y))
            l.stamp[static_cast<std::size_t>(index(x, y))] = visible;
    };
    detail::field_of_view(ox, oy, radius, blocks, reveal);
    spread_light(ox, oy, visible, mask, through, [&](int i, int x, int y, float passed) {
        const float cx = static_cast<float>(x) + 0.5f - lx;
        const float cy = static_cast<float>(y) + 0.5f - ly;
        const float distance = std::hypot(cx, cy);
        const float b = std::max(0.0f, 1 - distance / light.radius) * passed;
        if (b <= 0)
            return;
        const auto ui = static_cast<std::size_t>(i);
        float *rgb = l.touch(ui);
        rgb[0] += c.r * b;
        rgb[1] += c.g * b;
        rgb[2] += c.b * b;
        if (distance > 1e-3f) {
            const float weight = brightness * b / distance;
            l.dir[2 * ui] -= cx * weight;
            l.dir[2 * ui + 1] -= cy * weight;
        }
    });
}

/// A cell as a sight remembers it (D7): its material and variant, but air for a
/// character's cell, since a creature that walks off isn't there to remember.
std::uint32_t World::Impl::remember(const Cell &cell) const noexcept
{
    const std::uint32_t slot = detail::slot_of(cell);
    if (slot != 0 && bodies[slot].character)
        return detail::remembered_bit;
    return std::uint32_t{ cell.material } | std::uint32_t{ cell.variant } << 16
            | detail::remembered_bit;
}

/// The sight sees cell i this tick, and remembers it as it is (D5, D7).
void World::Impl::see_cell(int i)
{
    auto &now = SightAccess::now(sight);
    const auto ui = static_cast<std::size_t>(i);
    const std::uint32_t mark = SightAccess::mark(sight);
    if (now[ui] == mark)
        return;
    now[ui] = mark;
    ++SightAccess::seen_count(sight);
    SightAccess::memory(sight)[ui] = remember(cells[ui]);
}

/// The eye (D5): what is in its field of view, and lit or within darkvision.
void World::Impl::see_from_eye()
{
    if (sight.follow == BodyId::none)
        return;
    const auto it = slot_of_id.find(static_cast<std::uint32_t>(sight.follow));
    if (it == slot_of_id.end())
        return;
    detail::Lighting &l = lighting;
    const std::uint32_t mask = category::terrain | category::body;
    const b2Vec2 centre = b2Body_GetWorldCenter(bodies[it->second].b2);
    const float ex = centre.x + sight.eye_x;
    const float ey = centre.y + sight.eye_y;
    const auto ox = static_cast<int>(std::floor(ex));
    const auto oy = static_cast<int>(std::floor(ey));
    const auto through = static_cast<std::uint32_t>(sight.follow);
    const std::uint32_t visible = next_generation(2);
    const auto blocks = [&](int x, int y) { return passes(x, y, mask, through) <= 0; };
    const auto reveal = [&](int x, int y) {
        if (inside(x, y))
            l.stamp[static_cast<std::size_t>(index(x, y))] = visible;
    };
    const int range = static_cast<int>(std::ceil(std::max(0.0f, sight.range)));
    detail::field_of_view(ox, oy, range, blocks, reveal);
    const float dark2 = sight.darkvision * sight.darkvision;
    spread_light(ox, oy, visible, mask, through, [&](int i, int x, int y, float passed) {
        const float dx = static_cast<float>(x) + 0.5f - ex;
        const float dy = static_cast<float>(y) + 0.5f - ey;
        const Colour c = l.at(static_cast<std::size_t>(i));
        if (dx * dx + dy * dy <= dark2 || luminance(c) * passed >= seen_luminance)
            see_cell(i);
    });
}

void World::Impl::see()
{
    auto &memory = SightAccess::memory(sight);
    auto &now = SightAccess::now(sight);
    auto &count = SightAccess::seen_count(sight);
    const std::size_t n = cells.size();
    if (memory.size() != n) {
        memory.assign(n, 0);
        SightAccess::width(sight) = width;
    }
    if (now.size() != n)
        now.assign(n, 0);
    auto &mark_of_tick = SightAccess::mark(sight);
    if (++mark_of_tick == 0) {
        std::fill(now.begin(), now.end(), 0);
        mark_of_tick = 1;
    }
    count = 0;
    if (!sight.on())
        return;
    const auto mark = [&](int i) { see_cell(i); };
    see_from_eye();
    const std::uint32_t mask = category::terrain | category::body;
    // Viewpoints: farvision and clairvoyance, lit or not.
    for (Viewpoint &v : sight.viewpoints) {
        const auto ox = static_cast<int>(std::floor(v.x));
        const auto oy = static_cast<int>(std::floor(v.y));
        const int radius = static_cast<int>(std::ceil(std::max(0.0f, v.radius)));
        if (v.through_walls) {
            for_each_in_circle(ox, oy, radius, [&](int x, int y) { mark(index(x, y)); });
        } else {
            const auto blocks = [&](int x, int y) { return passes(x, y, mask, 0) <= 0; };
            const auto reveal = [&](int x, int y) {
                if (inside(x, y))
                    mark(index(x, y));
            };
            detail::field_of_view(ox, oy, radius, blocks, reveal);
        }
        if (v.ticks > 0)
            --v.ticks;
    }
    std::erase_if(sight.viewpoints, [](const Viewpoint &v) { return v.ticks == 0; });
}

void World::Impl::light_step()
{
    const auto start = std::chrono::steady_clock::now();
    detail::Lighting &l = lighting;
    const std::size_t n = cells.size();
    if (l.stamp.size() != n) {
        l.rgb.assign(3 * n, 0.0f);
        l.dir.assign(2 * n, 0.0f);
        l.lit.assign(n, 0);
        l.stamp.assign(n, 0);
        l.generation = 0;
        l.trans.assign(n, 0.0f);
        l.glow.assign(3 * n, 0.0f);
        l.glow_mark.assign(n, 0);
        l.queued.assign(n, 0);
        l.mark = 0;
    }
    if (++l.mark == 0) {
        std::fill(l.lit.begin(), l.lit.end(), 0);
        std::fill(l.glow_mark.begin(), l.glow_mark.end(), 0);
        l.mark = 1;
    }
    glow_fill();
    // A light whose body is gone goes with it.
    std::erase_if(l.lights, [&](const detail::LightSlot &slot) {
        return slot.light.body != BodyId::none
                && !slot_of_id.contains(static_cast<std::uint32_t>(slot.light.body));
    });
    for (const detail::LightSlot &slot : l.lights) {
        float x = 0;
        float y = 0;
        if (light_position(slot, x, y))
            shine(slot, x, y);
    }
    see();
    l.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

// The World's light and sight API.

namespace {

void check_light(const Light &light)
{
    const auto ok = [](float v) { return std::isfinite(v) && v >= 0; };
    if (!std::isfinite(light.x) || !std::isfinite(light.y) || !ok(light.radius)
        || !ok(light.colour.r) || !ok(light.colour.g) || !ok(light.colour.b)) {
        throw std::invalid_argument("mote::World: a light needs a finite place, and a colour "
                                    "and radius of 0 or more");
    }
    const Flicker &f = light.flicker;
    // Written so that NaN fails each: a comparison with NaN is false.
    const bool amount = f.amount >= 0 && f.amount <= 1;
    const bool size = std::isfinite(f.size) && f.size >= 1;
    if (!amount || !ok(f.rate) || !size) {
        throw std::invalid_argument("mote::World: a light's flicker needs an amount from 0 to 1, "
                                    "a rate of 0 or more and a size of 1 or more");
    }
}

} // namespace

LightId World::add_light(const Light &light)
{
    check_light(light);
    detail::Lighting &l = d->lighting;
    const std::uint32_t id = l.next_id++;
    l.lights.push_back({ id, light });
    return LightId{ id };
}

namespace {

detail::LightSlot *find_light(detail::Lighting &l, LightId id) noexcept
{
    const auto it = std::find_if(l.lights.begin(), l.lights.end(), [id](const auto &slot) {
        return slot.id == static_cast<std::uint32_t>(id);
    });
    return it == l.lights.end() ? nullptr : &*it;
}

} // namespace

bool World::move_light(LightId id, float x, float y)
{
    detail::LightSlot *slot = find_light(d->lighting, id);
    if (slot == nullptr || !light(id))
        return false;
    Light moved = slot->light;
    moved.x = x;
    moved.y = y;
    check_light(moved);
    slot->light = moved;
    return true;
}

bool World::set_light(LightId id, const Light &light_)
{
    detail::LightSlot *slot = find_light(d->lighting, id);
    if (slot == nullptr || !light(id))
        return false;
    check_light(light_);
    slot->light = light_;
    return true;
}

bool World::remove_light(LightId id)
{
    const auto before = d->lighting.lights.size();
    std::erase_if(d->lighting.lights, [id](const detail::LightSlot &slot) {
        return slot.id == static_cast<std::uint32_t>(id);
    });
    return d->lighting.lights.size() != before;
}

std::optional<Light> World::light(LightId id) const
{
    detail::LightSlot *slot = find_light(d->lighting, id);
    if (slot == nullptr)
        return std::nullopt;
    if (slot->light.body != BodyId::none
        && !d->slot_of_id.contains(static_cast<std::uint32_t>(slot->light.body)))
        return std::nullopt;
    return slot->light;
}

std::size_t World::light_count() const noexcept
{
    return d->lighting.lights.size();
}

void World::set_ambient(const Colour &colour)
{
    const auto ok = [](float v) { return std::isfinite(v) && v >= 0; };
    if (!ok(colour.r) || !ok(colour.g) || !ok(colour.b))
        throw std::invalid_argument("mote::World: the ambient light must be finite and 0 or more");
    d->lighting.ambient = colour;
}

Colour World::ambient() const noexcept
{
    return d->lighting.ambient;
}

LightAt World::light_at(int x, int y) const noexcept
{
    const detail::Lighting &l = d->lighting;
    if (!d->inside(x, y))
        return { };
    const auto i = static_cast<std::size_t>(d->index(x, y));
    if (i >= l.lit.size() || l.lit[i] != l.mark) // before the first tick, or unlit
        return { l.ambient, 0, 0 };
    LightAt at{ l.at(i), l.dir[2 * i], l.dir[2 * i + 1] };
    const float brightness = luminance(at.colour);
    if (brightness > 1e-6f) {
        at.dx /= brightness;
        at.dy /= brightness;
    }
    return at;
}

std::size_t World::glowing_cells() const noexcept
{
    return d->lighting.glowing;
}

double World::light_seconds() const noexcept
{
    return d->lighting.seconds;
}

bool World::sees(int x0, int y0, int x1, int y1, const SeeFilter &filter) const
{
    if (!d->inside(x1, y1) || !d->inside(x0, y0))
        return false;
    const auto dx = static_cast<float>(x1 - x0);
    const auto dy = static_cast<float>(y1 - y0);
    const float distance2 = dx * dx + dy * dy;
    if (distance2 > filter.range * filter.range)
        return false;
    // The same line both ways: walk it from the lesser end (D6).
    int ax = x0;
    int ay = y0;
    int bx = x1;
    int by = y1;
    if (std::make_pair(bx, by) < std::make_pair(ax, ay)) {
        std::swap(ax, bx);
        std::swap(ay, by);
    }
    const auto through = static_cast<std::uint32_t>(filter.through);
    const auto pass = [&](int x, int y) { return d->passes(x, y, filter.mask, through); };
    // Bresenham's line, the ends left out.
    const int sx = ax < bx ? 1 : -1;
    const int sy = ay < by ? 1 : -1;
    const int ex = std::abs(bx - ax);
    const int ey = -std::abs(by - ay);
    int err = ex + ey;
    int x = ax;
    int y = ay;
    float passed = 1;
    while (true) {
        const int e2 = 2 * err;
        const int px = x;
        const int py = y;
        if (e2 >= ey) {
            err += ey;
            x += sx;
        }
        if (e2 <= ex) {
            err += ex;
            y += sy;
        }
        if (x == bx && y == by)
            break;
        // A diagonal step between two blocking cells is blocked.
        if (x != px && y != py && pass(x, py) <= 0 && pass(px, y) <= 0)
            return false;
        const float p = pass(x, y);
        if (p <= 0)
            return false;
        passed *= p;
    }
    if (distance2 <= filter.darkvision * filter.darkvision)
        return true;
    return luminance(light_at(x1, y1).colour) * passed >= seen_luminance;
}

Sight &World::sight() noexcept
{
    return d->sight;
}

const Sight &World::sight() const noexcept
{
    return d->sight;
}

void World::remember_all()
{
    auto &memory = SightAccess::memory(d->sight);
    if (memory.size() != d->cells.size()) {
        memory.assign(d->cells.size(), 0);
        SightAccess::width(d->sight) = d->width;
    }
    for (std::size_t i = 0; i < d->cells.size(); ++i)
        memory[i] = d->remember(d->cells[i]);
}

void World::shown(int x, int y, int width, int height, std::span<std::uint32_t> rgba,
                  std::span<std::uint16_t> light) const
{
    if (width < 0 || height < 0 || x < 0 || y < 0 || x + width > d->width
        || y + height > d->height) {
        throw std::out_of_range("mote::World::shown: the rectangle isn't inside the world");
    }
    const std::size_t n = static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
    if (rgba.size() < n || light.size() < 4 * n)
        throw std::invalid_argument("mote::World::shown: a buffer is smaller than the rectangle");
    colour(x, y, width, height, rgba);
    const detail::Lighting &l = d->lighting;
    const Sight &s = d->sight;
    const auto &memory = SightAccess::memory(s);
    const bool on = s.on() && memory.size() == d->cells.size();
    constexpr std::uint16_t one = 0x3c00;
    constexpr std::uint16_t half = 0x3800;
    for (int j = 0; j < height; ++j) {
        for (int i = 0; i < width; ++i) {
            const auto out = static_cast<std::size_t>(j * width + i);
            const auto at = static_cast<std::size_t>(d->index(x + i, y + j));
            std::uint16_t *px = &light[4 * out];
            if (!on || SightAccess::seen(s, at)) {
                const Colour c = l.at(at);
                px[0] = detail::to_half(c.r);
                px[1] = detail::to_half(c.g);
                px[2] = detail::to_half(c.b);
                px[3] = one;
            } else if ((memory[at] & detail::remembered_bit) != 0) {
                const auto material = static_cast<MaterialId>(memory[at] & 0xffff);
                const auto variant = static_cast<std::uint8_t>(memory[at] >> 16);
                const auto &colours = d->compiled.def(material).colours;
                rgba[out] = colours[variant % colours.size()];
                px[0] = px[1] = px[2] = one;
                px[3] = half;
            } else {
                rgba[out] = 0xff000000U;
                px[0] = px[1] = px[2] = px[3] = 0;
            }
        }
    }
}

bool Sight::seen(int x, int y) const noexcept
{
    if (x < 0 || y < 0 || x >= m_width || m_width == 0)
        return false;
    const auto i = static_cast<std::size_t>(y) * static_cast<std::size_t>(m_width)
            + static_cast<std::size_t>(x);
    return m_mark != 0 && i < m_now.size() && m_now[i] == m_mark;
}

bool Sight::remembered(int x, int y) const noexcept
{
    if (x < 0 || y < 0 || x >= m_width || m_width == 0)
        return false;
    const auto i = static_cast<std::size_t>(y) * static_cast<std::size_t>(m_width)
            + static_cast<std::size_t>(x);
    return i < m_memory.size() && (m_memory[i] & detail::remembered_bit) != 0;
}

void Sight::forget() noexcept
{
    std::fill(m_memory.begin(), m_memory.end(), 0);
}

std::size_t Sight::remembered_count() const noexcept
{
    return static_cast<std::size_t>(std::count_if(m_memory.begin(), m_memory.end(), [](auto v) {
        return (v & detail::remembered_bit) != 0;
    }));
}

} // namespace mote
