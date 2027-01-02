// Light, sight and memory (design 0020): computed at the end of each tick, from that
// tick's world.

#include "light/light.h"

#include "light/fov.h"
#include "base/noise.h"
#include "base/maths.h"
#include "world/world_impl.h"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <numbers>
#include <cstring>
#include <stdexcept>
#include <string>

namespace mote::detail {

namespace {

/// The flicker's own noise, apart from the breeze's (design 0022, D2).
constexpr std::uint64_t light_salt = 0x6c69676874ULL;

// Design 0021, D2: a glow keeps this fraction a cell, and loses `glow_step` more, so that
// it ends: fire's own glow reaches about 23 cells, and a tile full of fire about 36.
constexpr float glow_keep = 0.9f;
constexpr float glow_step = 1.0f / 64;
constexpr float diagonal = std::numbers::sqrt2_v<float>;
// Buckets by the logarithm of what is left (D2): bucket b holds glows from
// glow_top × glow_ratio^(top − b + 1) to glow_top × glow_ratio^(top − b), brightest last.
constexpr int glow_buckets = 254;
constexpr float glow_top = 6.4f;
constexpr float glow_ratio = 0.97f;
// Design 0021, D1: glowing cells crowded in a tile of this many cells across shine more.
constexpr int crowd_tile = 8;
constexpr float crowd_most = 4;
/// How many cells a glow of `most`, its brightest channel, reaches before it is gone: each
/// cell keeps glow_keep of it, less glow_step (design 0021, D2), so after d cells it is
/// (most + s) × glow_keep^d − s, with s = glow_step / (1 − glow_keep). Diagonal steps lose
/// more, so the straight line is the farthest (design 0063).
float glow_reach(float most) noexcept
{
    constexpr float s = glow_step / (1 - glow_keep);
    if (!(most > 0))
        return 0;
    return std::ceil(maths::log(s / (most + s)) / maths::log(glow_keep)) + 1;
}
constexpr std::array<std::array<int, 2>, 8> around = {
    { { -1, -1 }, { 0, -1 }, { 1, -1 }, { -1, 0 }, { 1, 0 }, { -1, 1 }, { 0, 1 }, { 1, 1 } }
};

} // namespace

/// Two layers of noise (design 0021, D5): one at the flicker's size and rate, and one at
/// half the size and twice the rate, at half the strength, so a flame both sways and
/// flutters.
float flicker_dip(std::uint64_t seed, std::uint64_t tick, float x, float y,
                  const Flicker &flicker) noexcept
{
    if (flicker.amount <= 0)
        return 0;
    const float broad = noise(seed ^ light_salt, tick, x, y, flicker.size, flicker.rate);
    const float fine = noise(seed ^ 0x666c757474ULL ^ light_salt, tick, x, y,
                             std::max(1.0f, flicker.size / 2), flicker.rate * 2);
    return (broad + 0.5f * fine) / 1.5f;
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

/// The bucket a glow waits in: by the logarithm of its brightest part, brightest highest.
int glow_bucket(const float *v) noexcept
{
    const float most = std::max({ v[0], v[1], v[2] });
    if (!(most > 0))
        return 0;
    const float below = maths::log(glow_top / most) / maths::log(1 / glow_ratio);
    if (below <= 0)
        return glow_buckets - 1;
    if (below >= static_cast<float>(glow_buckets - 1))
        return 0;
    return glow_buckets - 1 - static_cast<int>(below);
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

/// The cell's material glows, or its coating does (design 0024, D7).
bool World::Impl::glows(const detail::Cell &cell) const noexcept
{
    if (compiled.glows(cell.material))
        return true;
    const std::uint8_t coating = detail::coating_of(cell);
    return coating != 0 && compiled.coating(coating).glows;
}

bool World::Impl::glows_at(std::size_t i) const noexcept
{
    if (glows(cells[i]) || glows_hot(i))
        return true;
    if (back.empty())
        return false;
    const std::uint8_t coating = detail::coating_of(back[i]);
    return coating != 0 && compiled.coating(coating).glows
            && compiled.def(cells[i].material).state == State::gas;
}

/// Cell i, if it glows and wasn't found already this tick, is a glowing cell, and counts
/// in its tile's crowd (design 0021, D1).
bool World::Impl::find_glow(std::size_t i)
{
    detail::Lighting &l = lighting;
    if (!glows_at(i) || l.glow_mark[i] == l.mark)
        return false;
    l.glow_at(i); // marks it found
    l.found.push_back(static_cast<int>(i));
    const int x = static_cast<int>(i) % width;
    const int y = static_cast<int>(i) / width;
    ++l.crowd[static_cast<std::size_t>(y / detail::crowd_tile * l.crowd_width
                                       + x / detail::crowd_tile)];
    return true;
}

/// Seeds the fill from glowing cell i, its glow flickered, and boosted by its tile's
/// crowd: √n at most 4 times, wavering by the tile's own flicker (design 0021, D1, D5).
/// Returns its bucket, or -1 if it can't reach the sight's area and is left out.
int World::Impl::seed_glow(std::size_t i)
{
    detail::Lighting &l = lighting;
    const MaterialDef &def = compiled.def(cells[i].material);
    const int x = static_cast<int>(i) % width;
    const int y = static_cast<int>(i) / width;
    Colour c = own_glow(i);
    const int tx = x / detail::crowd_tile;
    const int ty = y / detail::crowd_tile;
    const int n = l.crowd[static_cast<std::size_t>(ty * l.crowd_width + tx)];
    if (n > 1) {
        const float centre = (static_cast<float>(detail::crowd_tile) - 1) / 2;
        const float tile_dip = detail::flicker_dip(
                seed, tick, static_cast<float>(tx * detail::crowd_tile) + centre,
                static_cast<float>(ty * detail::crowd_tile) + centre, def.flicker);
        const float boost = std::min(std::sqrt(static_cast<float>(n)), detail::crowd_most)
                * (1 - def.flicker.amount * tile_dip);
        c = { c.r * boost, c.g * boost, c.b * boost };
    }
    // Left out if it can't reach what the sight sees (design 0063, D1).
    if (!reaches_area(static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f,
                      detail::glow_reach(std::max({ c.r, c.g, c.b })))) {
        ++l.skipped;
        ++l.glowing;
        return -1;
    }
    float *v = l.glow_at(i);
    v[0] = std::max(v[0], c.r);
    v[1] = std::max(v[1], c.g);
    v[2] = std::max(v[2], c.b);
    const int k = detail::glow_bucket(v);
    detail::wait_in(l, i, k);
    l.glowed.push_back(static_cast<int>(i));
    ++l.glowing;
    return k;
}

Colour World::Impl::own_glow(std::size_t i) const noexcept
{
    const MaterialDef &def = compiled.def(cells[i].material);
    const int x = static_cast<int>(i) % width;
    const int y = static_cast<int>(i) / width;
    const float dip = detail::flicker_dip(seed, tick, static_cast<float>(x), static_cast<float>(y),
                                          def.flicker);
    Colour c = detail::flickered(def.glow, def.flicker, dip);
    // A flame lights by its age, as much on average as its glow says (design 0027, D4).
    if (def.flame) {
        const float mean = compiled.flame_mean(cells[i].material);
        const float k = mean > 0
                ? detail::luminance(detail::flame_colour(
                          *def.flame, detail::flame_age(cells[i].life, def.lifetime)))
                        / mean
                : 1.0f;
        c = { c.r * k, c.g * k, c.b * k };
    }
    // A coating's glow, by how thick it is, and steady (design 0024, D7).
    if (const std::uint8_t coating = detail::coating_of(cells[i]); coating != 0) {
        const detail::Coating &on = compiled.coating(coating);
        const float k =
                static_cast<float>(detail::amount_of(cells[i])) / static_cast<float>(on.most);
        c = { c.r + on.glow.r * k, c.g + on.glow.g * k, c.b + on.glow.b * k };
    }
    // By its heat (design 0080, D4).
    if (glows_hot(i)) {
        const Colour h = detail::incandescence(temperature[i]);
        c = { c.r + h.r, c.g + h.g, c.b + h.b };
    }
    // The back's coating's, where the front is open, not darkened (design 0042, D3).
    if (!back.empty() && compiled.def(cells[i].material).state == State::gas) {
        if (const std::uint8_t coating = detail::coating_of(back[i]); coating != 0) {
            const detail::Coating &on = compiled.coating(coating);
            const float k =
                    static_cast<float>(detail::amount_of(back[i])) / static_cast<float>(on.most);
            c = { c.r + on.glow.r * k, c.g + on.glow.g * k, c.b + on.glow.b * k };
        }
    }
    return c;
}

/// Glowing cells are looked for where the world changed this tick (an awake chunk), where
/// they were last tick, and in the bodies (D3): a chunk that sleeps doesn't change, so
/// its cells needn't be looked at again. They are all found first, to count each tile's
/// crowd, then seeded. Returns the brightest bucket.
int World::Impl::seed_glows()
{
    detail::Lighting &l = lighting;
    if (l.chunk_glows.size() != chunks.size())
        l.chunk_glows.assign(chunks.size(), 1);
    l.crowd_width = (width + detail::crowd_tile - 1) / detail::crowd_tile;
    const int crowd_height = (height + detail::crowd_tile - 1) / detail::crowd_tile;
    if (l.crowd.size() != static_cast<std::size_t>(l.crowd_width * crowd_height))
        l.crowd.assign(static_cast<std::size_t>(l.crowd_width * crowd_height), 0);
    l.found.clear();
    for (std::size_t k = 0; k < chunks.size(); ++k) {
        // Or where heat moved, which may make a cell glow without moving it (design 0080).
        if (!l.look_everywhere && chunks[k].current.empty() && chunks[k].heat_current.empty()
            && l.chunk_glows[k] == 0)
            continue;
        const int cx = static_cast<int>(k) % chunks_x * World::chunk_size;
        const int cy = static_cast<int>(k) / chunks_x * World::chunk_size;
        bool found = false;
        for (int y = cy; y < cy + World::chunk_size; ++y) {
            for (int x = cx; x < cx + World::chunk_size; ++x)
                found = find_glow(static_cast<std::size_t>(index(x, y))) || found;
        }
        l.chunk_glows[k] = found ? 1 : 0;
    }
    l.look_everywhere = false;
    for (const detail::Body &body : bodies) {
        if (body.id == 0 || !body.in_world)
            continue;
        for (const detail::Stamp &stamp : body.stamped) {
            if (!find_glow(static_cast<std::size_t>(stamp.world)))
                continue;
            const detail::Chunk &chunk = chunk_of(stamp.world % width, stamp.world / width);
            l.chunk_glows[static_cast<std::size_t>(&chunk - chunks.data())] = 1;
        }
    }
    int top = 0;
    for (const int i : l.found)
        top = std::max(top, seed_glow(static_cast<std::size_t>(i)));
    for (const int i : l.found) {
        const int x = i % width;
        const int y = i / width;
        l.crowd[static_cast<std::size_t>(y / detail::crowd_tile * l.crowd_width
                                         + x / detail::crowd_tile)] = 0;
    }
    return top;
}

/// The cell i, in `bucket`, passes its glow on to its neighbours, keeping a fraction and
/// less a step each (design 0021, D2), keeping the brightest of what reaches each, channel
/// by channel (design 0020, D3).
void World::Impl::spread_glow(int i, int bucket)
{
    detail::Lighting &l = lighting;
    const auto ui = static_cast<std::size_t>(i);
    const int x = i % width;
    const int y = i / width;
    // A glowing cell gives off its glow, whatever it is, as does one hot enough to glow
    // (design 0080, D4); others pass on what they let through.
    const std::uint32_t blockers = category::terrain | category::body;
    const float out = glows(cells[ui]) || glows_hot(ui) ? 1.0f : passes(x, y, blockers, 0);
    if (out <= 0)
        return;
    static const float keep_diagonal = maths::pow(detail::glow_keep, detail::diagonal);
    const float *here = l.glow_at(ui);
    const std::array<float, 3> mine = { here[0] * out, here[1] * out, here[2] * out };
    for (const auto &[dx, dy] : detail::around) {
        if (!inside(x + dx, y + dy))
            continue;
        const bool slant = dx != 0 && dy != 0;
        const float keep = slant ? keep_diagonal : detail::glow_keep;
        const float loss = slant ? detail::glow_step * detail::diagonal : detail::glow_step;
        const auto j = static_cast<std::size_t>(index(x + dx, y + dy));
        float *v = l.glow_at(j);
        bool more = false;
        for (std::size_t c = 0; c < 3; ++c)
            more = more || mine.at(c) * keep - loss > v[c] + 1e-4f;
        if (!more)
            continue;
        if (v[0] == 0 && v[1] == 0 && v[2] == 0)
            l.glowed.push_back(static_cast<int>(j));
        for (std::size_t c = 0; c < 3; ++c)
            v[c] = std::max(v[c], mine.at(c) * keep - loss);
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
        const float length = maths::length(gx, gy);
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
        const float distance = maths::length(cx, cy);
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

/// The sight sees cell i this tick, as well as `visibility` says, and remembers it as it is
/// (design 0020, D5, D7; design 0021, D6). Seen twice, it keeps the better.
void World::Impl::see_cell(int i, float visibility)
{
    auto &now = SightAccess::now(sight);
    auto &clear = SightAccess::clear(sight);
    const auto ui = static_cast<std::size_t>(i);
    const std::uint32_t mark = SightAccess::mark(sight);
    const auto v = static_cast<std::uint8_t>(std::lround(std::clamp(visibility, 0.0f, 1.0f) * 255));
    if (now[ui] == mark) {
        clear[ui] = std::max(clear[ui], v);
        return;
    }
    now[ui] = mark;
    clear[ui] = v;
    ++SightAccess::seen_count(sight);
    SightAccess::memory(sight)[ui] = remember(cells[ui]);
    if (minimap_state.active)
        minimap_saw(i, mark);
}

namespace detail {
namespace {

/// How well a cell is seen by its light (design 0021, D6): 0 at the threshold, 1 at three
/// times it.
float by_light(float light) noexcept
{
    const float t = std::clamp((light - seen_luminance) / (2 * seen_luminance), 0.0f, 1.0f);
    return smooth(t);
}

constexpr int wall_most = 12; ///< Cells the eye sees into a wall, at most (design 0021, D6).
constexpr float range_fade = 16; ///< Cells over which sight fades at its range's end.

/// How much of a cell `distance` from the eye is seen, as sight fades at its range's end.
float fade(float range, float distance) noexcept
{
    return std::clamp((range - distance) / range_fade, 0.0f, 1.0f);
}

} // namespace
} // namespace detail

/// The eye (design 0020, D5): what is in its field of view, and lit or within darkvision;
/// and into walls as far as their faces' light allows, seen better the more light, and
/// fading at the range's end (design 0021, D6).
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
    auto &reached = SightAccess::reached(sight);
    const std::uint32_t mark = SightAccess::mark(sight);
    const auto reveal = [&](int x, int y) {
        if (inside(x, y)) {
            const auto i = static_cast<std::size_t>(index(x, y));
            l.stamp[i] = visible;
            reached[i] = mark;
        }
    };
    const int range = static_cast<int>(std::ceil(std::max(0.0f, sight.range)));
    detail::field_of_view(ox, oy, range, blocks, reveal);
    const float dark2 = sight.darkvision * sight.darkvision;
    const float far = std::max(0.0f, sight.range);
    spread_light(ox, oy, visible, mask, through, [&](int i, int x, int y, float passed) {
        const float dx = static_cast<float>(x) + 0.5f - ex;
        const float dy = static_cast<float>(y) + 0.5f - ey;
        const float d2 = dx * dx + dy * dy;
        const Colour c = l.at(static_cast<std::size_t>(i));
        const float light = luminance(c) * passed;
        const bool dark = d2 <= dark2;
        if (!dark && light < seen_luminance)
            return;
        const float distance = std::sqrt(d2);
        see_cell(i, (dark ? 1.0f : detail::by_light(light)) * detail::fade(far, distance));
        if (passes(x, y, mask, through) > 0 || distance < 1e-3f)
            return;
        see_into_wall({ .i = i,
                        .ux = dx / distance,
                        .uy = dy / distance,
                        .colour = c,
                        .light = light,
                        .distance = distance,
                        .dark = dark,
                        .mask = mask,
                        .through = through });
    });
}

/// The cells behind a face the eye sees, away from the eye, while they are solid and lit
/// enough through what lies before them, a fraction a cell (design 0021, D6); within
/// darkvision, one deep. Each takes the face's light, where nothing lights it more.
void World::Impl::see_into_wall(const detail::Face &face)
{
    detail::Lighting &l = lighting;
    const float wall = std::clamp(sight.wall_clarity, 0.0f, 1.0f);
    const float far = std::max(0.0f, sight.range);
    const int column = face.i % width;
    const int row = face.i / width;
    const float cx = static_cast<float>(column) + 0.5f;
    const float cy = static_cast<float>(row) + 0.5f;
    const int most = face.dark ? 1 : detail::wall_most;
    float behind = face.light;
    int last = face.i;
    for (int k = 1; k <= most; ++k) {
        const auto step = static_cast<float>(k);
        const auto wx = static_cast<int>(std::floor(cx + face.ux * step));
        const auto wy = static_cast<int>(std::floor(cy + face.uy * step));
        if (!inside(wx, wy) || passes(wx, wy, face.mask, face.through) > 0)
            return;
        const int j = index(wx, wy);
        if (j == last)
            continue;
        last = j;
        behind *= wall;
        if (!face.dark && behind < seen_luminance)
            return;
        float *rgb = l.touch(static_cast<std::size_t>(j));
        rgb[0] = std::max(rgb[0], face.colour.r);
        rgb[1] = std::max(rgb[1], face.colour.g);
        rgb[2] = std::max(rgb[2], face.colour.b);
        const float v = face.dark ? 1.0f : detail::by_light(behind);
        see_cell(j, v * detail::fade(far, face.distance + step));
    }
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
    if (SightAccess::clear(sight).size() != n)
        SightAccess::clear(sight).assign(n, 0);
    auto &reached = SightAccess::reached(sight);
    if (reached.size() != n)
        reached.assign(n, 0);
    auto &mark_of_tick = SightAccess::mark(sight);
    if (++mark_of_tick == 0) {
        std::fill(now.begin(), now.end(), 0);
        std::fill(reached.begin(), reached.end(), 0);
        mark_of_tick = 1;
    }
    count = 0;
    if (!sight.on())
        return;
    const auto mark = [&](int i) { see_cell(i, 1); };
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

/// Where the sight can see (design 0063, D1): its range round its eye, and each
/// viewpoint's radius round it, a cell more each for the field of view's rounding.
void World::Impl::light_area()
{
    auto &area = lighting.area;
    area.clear();
    if (sight.follow != BodyId::none) {
        const auto it = slot_of_id.find(static_cast<std::uint32_t>(sight.follow));
        if (it != slot_of_id.end()) {
            const b2Vec2 centre = b2Body_GetWorldCenter(bodies[it->second].b2);
            area.push_back({ centre.x + sight.eye_x, centre.y + sight.eye_y,
                             std::ceil(std::max(0.0f, sight.range)) + 1 });
        }
    }
    for (const Viewpoint &v : sight.viewpoints)
        area.push_back({ v.x, v.y, std::ceil(std::max(0.0f, v.radius)) + 1 });
}

/// Whether something at (x, y) that reaches `reach` cells can light a cell of the area;
/// always, with no area.
bool World::Impl::reaches_area(float x, float y, float reach) const noexcept
{
    const auto &area = lighting.area;
    if (area.empty())
        return true;
    return std::ranges::any_of(area, [&](const std::array<float, 3> &c) {
        const float r = c[2] + reach;
        const float dx = x - c[0];
        const float dy = y - c[1];
        return dx * dx + dy * dy <= r * r;
    });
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
    light_area();
    l.skipped = 0;
    glow_fill();
    // A light whose body is gone goes with it.
    std::erase_if(l.lights, [&](const detail::LightSlot &slot) {
        return slot.light.body != BodyId::none
                && !slot_of_id.contains(static_cast<std::uint32_t>(slot.light.body));
    });
    for (const detail::LightSlot &slot : l.lights) {
        float x = 0;
        float y = 0;
        if (!light_position(slot, x, y))
            continue;
        if (reaches_area(x, y, slot.light.radius + 1)) {
            shine(slot, x, y);
        } else {
            ++l.skipped;
        }
    }
    see();
    l.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

// The World's light and sight API.

void detail::check_light(const Light &light)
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

LightId World::add_light(const Light &light)
{
    detail::check_light(light);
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
    detail::check_light(moved);
    slot->light = moved;
    return true;
}

bool World::set_light(LightId id, const Light &light_)
{
    detail::LightSlot *slot = find_light(d->lighting, id);
    if (slot == nullptr || !light(id))
        return false;
    detail::check_light(light_);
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

std::vector<LightId> World::lights() const
{
    std::vector<LightId> out;
    for (const detail::LightSlot &slot : d->lighting.lights) {
        if (light(LightId{ slot.id }))
            out.push_back(LightId{ slot.id });
    }
    std::ranges::sort(out);
    return out;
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

std::size_t World::light_skipped() const noexcept
{
    return d->lighting.skipped;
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
    ++SightAccess::generation(d->sight);
}

namespace detail {

/// Throws if one of World::shown's buffers, by their sizes, is too small for `n` cells:
/// the colours, the light (four a cell), and, if given, the relief, the glow (four a
/// cell), the offsets, the flames and the medium (four a cell each).
void check_shown(std::size_t n, const std::array<std::size_t, 8> &sizes)
{
    constexpr std::array<std::size_t, 8> each{ 1, 4, 1, 4, 1, 4, 4, 4 };
    constexpr std::array<bool, 8> optional{ false, false, true, true, true, true, true, true };
    for (std::size_t i = 0; i < sizes.size(); ++i) {
        if ((!optional.at(i) || sizes.at(i) != 0) && sizes.at(i) < each.at(i) * n) {
            throw std::invalid_argument(
                    "mote::World::shown: a buffer is smaller than the rectangle");
        }
    }
}

} // namespace detail

void World::shown(int x, int y, int width, int height, std::span<std::uint32_t> rgba,
                  std::span<std::uint16_t> light, std::span<std::uint8_t> relief,
                  std::span<std::uint16_t> glow, std::span<std::uint8_t> offsets,
                  std::span<std::uint16_t> flames, std::span<std::uint16_t> medium,
                  std::span<std::uint16_t> cloud) const
{
    if (width < 0 || height < 0 || x < 0 || y < 0 || x + width > d->width
        || y + height > d->height) {
        throw std::out_of_range("mote::World::shown: the rectangle isn't inside the world");
    }
    const std::size_t n = static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
    detail::check_shown(n,
                        { rgba.size(), light.size(), relief.size(), glow.size(), offsets.size(),
                          flames.size(), medium.size(), cloud.size() });
    if (!relief.empty())
        std::fill_n(relief.begin(), n, std::uint8_t{ 128 });
    const bool shaded = d->compiled.relief();
    // Each cell's height for relief, once, for the rectangle and a cell round it (D4).
    std::vector<float> heights;
    if (shaded)
        d->relief_heights(x, y, width + 2, height + 2, heights);
    d->colour_cells(x, y, width, height, rgba);
    d->drawn_as_air(x, y, width, height, rgba);
    const detail::Lighting &l = d->lighting;
    const Sight &s = d->sight;
    const auto &memory = SightAccess::memory(s);
    const auto &clear = SightAccess::clear(s);
    const bool on = s.on() && memory.size() == d->cells.size() && clear.size() == d->cells.size();
    // Visual particles (design 0025): those the sight shows, and the light their glow
    // adds to the look, at their cells and round them (D7, D8).
    std::vector<detail::ShownSpeck> specks;
    std::vector<Colour> extra;
    d->shown_specks(x, y, width, height, on, specks, extra);
    constexpr std::uint16_t one = 0x3c00;
    constexpr std::uint16_t half = 0x3800;
    // The cell's haze in its colour's alpha, for the composite (design 0021, D4).
    const auto hazed = [&](std::uint32_t colour, std::size_t at) {
        // A flame's cell is drawn as air, haze and all (design 0027, D3), and so is a
        // cloud's (design 0036, D2).
        const MaterialId material = d->cells[at].material;
        const float haze = d->compiled.haze(d->compiled.drawn_as_air(material) ? 0 : material);
        return (colour & 0x00ffffffU) | static_cast<std::uint32_t>(std::lround(haze * 255)) << 24;
    };
    // The cell's light, shaded by its relief (design 0023, D4).
    const auto lit = [&](std::uint16_t *px, std::size_t at, float alpha) {
        Colour c = l.at(at);
        if (shaded) {
            const int cx = static_cast<int>(at % static_cast<std::size_t>(d->width));
            const int cy = static_cast<int>(at / static_cast<std::size_t>(d->width));
            const float shade = d->shading_in(heights, x, y, width + 2, cx, cy);
            c = { c.r * shade, c.g * shade, c.b * shade };
            if (!relief.empty()) {
                const auto out = static_cast<std::size_t>((cy - y) * width + (cx - x));
                relief[out] = static_cast<std::uint8_t>(
                        std::lround(std::clamp(shade * 128, 0.0f, 255.0f)));
            }
        }
        if (!extra.empty()) {
            const int cx = static_cast<int>(at % static_cast<std::size_t>(d->width));
            const int cy = static_cast<int>(at / static_cast<std::size_t>(d->width));
            const Colour &e = extra[static_cast<std::size_t>((cy - y) * width + (cx - x))];
            c = { c.r + e.r, c.g + e.g, c.b + e.b };
        }
        px[0] = detail::to_half(c.r);
        px[1] = detail::to_half(c.g);
        px[2] = detail::to_half(c.b);
        px[3] = detail::to_half(alpha);
    };
    for (int j = 0; j < height; ++j) {
        for (int i = 0; i < width; ++i) {
            const auto out = static_cast<std::size_t>(j * width + i);
            const auto at = static_cast<std::size_t>(d->index(x + i, y + j));
            std::uint16_t *px = &light[4 * out];
            if (!on) {
                rgba[out] = hazed(rgba[out], at);
                lit(px, at, 1);
            } else if (SightAccess::seen(s, at)) {
                // Seen: from 0.5 (barely, drawn as remembered) to 1 (well), design 0021, D6.
                rgba[out] = hazed(rgba[out], at);
                lit(px, at, 0.5f + 0.5f * static_cast<float>(clear[at]) / 255);
            } else if (s.outside == Outside::dimmed) {
                // Out of view on a lit floor: as it is now, lit, and dimmed (D7).
                rgba[out] &= 0x00ffffffU;
                lit(px, at, 0.5f);
            } else if ((memory[at] & detail::remembered_bit) != 0) {
                rgba[out] = d->remembered_colour(memory[at], x + i, y + j) & 0x00ffffffU;
                px[0] = px[1] = px[2] = one;
                px[3] = half;
            } else {
                rgba[out] = 0;
                px[0] = px[1] = px[2] = px[3] = 0;
            }
        }
    }
    detail::draw_shown(specks, extra, rgba, light);
    d->shown_glow(x, y, width, height, on, specks, glow);
    d->shown_offsets(x, y, width, height, offsets);
    d->mark_open(x, y, width, height, offsets);
    d->shown_flames(x, y, width, height, on, flames);
    d->shown_medium(x, y, width, height, on, medium);
    d->shown_cloud(x, y, width, height, on, cloud);
}

void World::Impl::shown_medium(int x0, int y0, int w, int h, bool on,
                               std::span<std::uint16_t> medium) const
{
    if (medium.empty())
        return;
    const std::size_t n = static_cast<std::size_t>(w) * static_cast<std::size_t>(h);
    std::fill_n(medium.begin(), 4 * n, std::uint16_t{ 0 });
    if (!compiled.covers())
        return;
    std::vector<Medium> found;
    media(x0, y0, w, h, found);
    const auto &memory = SightAccess::memory(sight);
    // A liquid's top cells are drawn this much brighter, a line at its surface (D3).
    constexpr float surface = 1.35f;
    for (int j = 0; j < h; ++j) {
        for (int i = 0; i < w; ++i) {
            const auto out = static_cast<std::size_t>(j * w + i);
            const auto at = static_cast<std::size_t>(index(x0 + i, y0 + j));
            Medium m = found[out];
            // Lit as the medium's cell it takes its light from, so a body in it doesn't
            // darken it (D3), where it is seen (or out of view on a lit floor). Where
            // remembered, by the remembered material alone, with no body in it, and lit at
            // 1 as remembered cells are; else none.
            Colour light = lighting.at(static_cast<std::size_t>(index(m.lit_from, y0 + j)));
            if (on && !SightAccess::seen(sight, at) && sight.outside != Outside::dimmed) {
                m = { no_medium, false, 0 };
                light = { 1, 1, 1 };
                if (at < memory.size() && (memory[at] & detail::remembered_bit) != 0) {
                    const auto remembered = static_cast<MaterialId>(memory[at] & 0xffff);
                    if (compiled.in_medium(remembered))
                        m.material = remembered;
                }
            }
            if (m.material == no_medium)
                continue;
            const Colour mean = compiled.cover_colour(m.material);
            const Colour c{ mean.r * light.r, mean.g * light.g, mean.b * light.b };
            // Premultiplied, so that the composite's smoothing fades it to nothing at its
            // edge rather than toward black.
            const float covering = compiled.covering(m.material);
            const float k = covering * (m.surface ? surface : 1.0f);
            std::uint16_t *px = &medium[4 * out];
            px[0] = detail::to_half(c.r * k);
            px[1] = detail::to_half(c.g * k);
            px[2] = detail::to_half(c.b * k);
            px[3] = detail::to_half(covering);
        }
    }
}

void World::Impl::drawn_as_air(int x0, int y0, int w, int h, std::span<std::uint32_t> rgba) const
{
    if (!compiled.flaming() && !compiled.clouding())
        return;
    const std::uint32_t air = compiled.def(0).colours.front();
    for (int j = 0; j < h; ++j) {
        for (int i = 0; i < w; ++i) {
            const MaterialId m = cells[static_cast<std::size_t>(index(x0 + i, y0 + j))].material;
            if (compiled.drawn_as_air(m)) {
                rgba[static_cast<std::size_t>(j * w + i)] =
                        back_shows(x0 + i, y0 + j) ? back_colour(x0 + i, y0 + j) : air;
            }
        }
    }
}

/// From 0.15 to 1.85, by a pulse of the cell's churn, so the blur (design 0036, D2) turns
/// cells that started near each other into a patch of denser or thinner cloud, which moves
/// with the gas and breaks up as it mixes (design 0037, D6). A cell with no churn yet
/// weighs 1.
float World::Impl::churn(const detail::Cell &cell) const noexcept
{
    if (cell.vx <= 0)
        return 1;
    constexpr float turn = 6.2831853f;
    // Two turns across the churn's range, so neighbours a little apart differ.
    constexpr float across = 2 * turn;
    const float phase = static_cast<float>(cell.vx) / detail::churn_most * across
            + turn * static_cast<float>(tick % detail::churn_ticks) / detail::churn_ticks;
    const float pulse = 0.5f + 0.5f * maths::sin(phase);
    return 0.15f + 1.7f * pulse;
}

void World::Impl::shown_cloud(int x0, int y0, int w, int h, bool on,
                              std::span<std::uint16_t> cloud) const
{
    if (cloud.empty())
        return;
    const std::size_t n = static_cast<std::size_t>(w) * static_cast<std::size_t>(h);
    std::fill_n(cloud.begin(), 4 * n, std::uint16_t{ 0 });
    if (!compiled.clouding())
        return;
    constexpr std::uint16_t closed = 0xbc00; // -1 as a half float
    for (int j = 0; j < h; ++j) {
        for (int i = 0; i < w; ++i) {
            const auto out = static_cast<std::size_t>(j * w + i);
            const auto at = static_cast<std::size_t>(index(x0 + i, y0 + j));
            const detail::Cell &cell = cells[at];
            std::uint16_t *px = &cloud[4 * out];
            // A cloud lies over the cells a gas could be in: a gas's and a body's (D4).
            if (compiled.def(cell.material).state != State::gas
                && (cell.flags & detail::body_flag) == 0) {
                px[3] = closed;
                continue;
            }
            if (!compiled.clouds(cell.material))
                continue;
            // Where seen, or with the sight off or dimmed outside, as the medium is; a
            // remembered gas isn't drawn, since it has moved on.
            if (on && !SightAccess::seen(sight, at) && sight.outside != Outside::dimmed)
                continue;
            const Colour mean = compiled.cover_colour(cell.material);
            const Colour light = lighting.at(at);
            const float covering = compiled.covering(cell.material) * churn(cell);
            px[0] = detail::to_half(mean.r * light.r * covering);
            px[1] = detail::to_half(mean.g * light.g * covering);
            px[2] = detail::to_half(mean.b * light.b * covering);
            px[3] = detail::to_half(covering);
        }
    }
}

void World::Impl::shown_flames(int x0, int y0, int w, int h, bool on,
                               std::span<std::uint16_t> flames) const
{
    if (flames.empty())
        return;
    const std::size_t n = static_cast<std::size_t>(w) * static_cast<std::size_t>(h);
    std::fill_n(flames.begin(), 4 * n, std::uint16_t{ 0 });
    if (!compiled.flaming())
        return;
    for (int j = 0; j < h; ++j) {
        for (int i = 0; i < w; ++i) {
            const auto at = static_cast<std::size_t>(index(x0 + i, y0 + j));
            const detail::Cell &cell = cells[at];
            const MaterialDef &def = compiled.def(cell.material);
            if (!def.flame)
                continue;
            const auto out = static_cast<std::size_t>(j * w + i);
            // Where seen, where the eye's view reaches, as glow is, and out of view on a lit
            // floor (design 0020, D7), so the walls it lights aren't lit by a fire that
            // isn't there. A flame is a light, so it isn't dimmed there as the cells are.
            if (on && !SightAccess::seen(sight, at) && !SightAccess::reached(sight, at)
                && sight.outside != Outside::dimmed)
                continue;
            const float dip = detail::flicker_dip(seed, tick, static_cast<float>(x0 + i),
                                                  static_cast<float>(y0 + j), def.flicker);
            const Colour c = detail::flickered(
                    detail::flame_colour(*def.flame, detail::flame_age(cell.life, def.lifetime)),
                    def.flicker, dip);
            std::uint16_t *px = &flames[4 * out];
            px[0] = detail::to_half(c.r);
            px[1] = detail::to_half(c.g);
            px[2] = detail::to_half(c.b);
            px[3] = detail::to_half(1);
        }
    }
}

void World::Impl::shown_glow(int x0, int y0, int w, int h, bool on,
                             std::span<const detail::ShownSpeck> drawn,
                             std::span<std::uint16_t> glow) const
{
    if (glow.empty())
        return;
    const std::size_t n = static_cast<std::size_t>(w) * static_cast<std::size_t>(h);
    std::fill_n(glow.begin(), 4 * n, std::uint16_t{ 0 });
    const auto add = [&](std::size_t out, const Colour &c) {
        std::uint16_t *px = &glow[4 * out];
        px[0] = detail::to_half(detail::from_half(px[0]) + c.r);
        px[1] = detail::to_half(detail::from_half(px[1]) + c.g);
        px[2] = detail::to_half(detail::from_half(px[2]) + c.b);
        px[3] = detail::to_half(1);
    };
    // A fire across a dark cave glows; one behind a wall doesn't (D2).
    const auto shows = [&](std::size_t at) {
        return !on || SightAccess::seen(sight, at) || SightAccess::reached(sight, at);
    };
    for (int j = 0; j < h; ++j) {
        for (int i = 0; i < w; ++i) {
            const auto at = static_cast<std::size_t>(index(x0 + i, y0 + j));
            if (glows_at(at) && shows(at))
                add(static_cast<std::size_t>(j * w + i), own_glow(at));
        }
    }
    for (const detail::ShownSpeck &sp : drawn) {
        if (sp.glow.r > 0 || sp.glow.g > 0 || sp.glow.b > 0)
            add(sp.out, sp.glow);
    }
}

/// Bit 7 of the offsets image where the backdrops show: the cell is air, or drawn as air,
/// and so is the back behind it (design 0042). The codes use 0 to 8 of the byte.
void World::Impl::mark_open(int x0, int y0, int w, int h, std::span<std::uint8_t> offsets) const
{
    if (offsets.empty() || backdrops.empty())
        return;
    for (int j = 0; j < h; ++j) {
        for (int i = 0; i < w; ++i) {
            const auto at = static_cast<std::size_t>(index(x0 + i, y0 + j));
            const MaterialId m = cells[at].material;
            if ((m == 0 || compiled.drawn_as_air(m)) && (back.empty() || back[at].material == 0))
                offsets[static_cast<std::size_t>(j * w + i)] |= open_bit;
        }
    }
}

void World::Impl::shown_offsets(int x0, int y0, int w, int h, std::span<std::uint8_t> offsets) const
{
    if (offsets.empty())
        return;
    // Air or gas in wind rising faster than this, in cells a second, wavers (D8), more
    // often the faster it rises, up to `most` of the cells at `full`. The wind rises about
    // 5 a second just over heat, and half as fast each square higher: so about 10 cells.
    constexpr float from = 1.5f;
    constexpr float full = 6;
    constexpr float most = 0.35f;
    constexpr std::uint8_t none = 4;
    // The noise holds for a few ticks, so the shimmer is seen, not a blur.
    constexpr std::uint64_t hold = 3;
    const std::size_t n = static_cast<std::size_t>(w) * static_cast<std::size_t>(h);
    std::fill_n(offsets.begin(), n, none);
    if (!compiled.hot())
        return;
    // The wind is the same over a square: looked up once for each, a row of squares at a
    // time.
    constexpr int sq = detail::wind_square;
    const int first = x0 / sq;
    std::vector<float> rises(static_cast<std::size_t>((x0 + w - 1) / sq - first + 1));
    int row = -1;
    for (int j = 0; j < h; ++j) {
        const int cy = y0 + j;
        if (cy / sq != row) {
            row = cy / sq;
            for (std::size_t k = 0; k < rises.size(); ++k) {
                const auto sx = static_cast<float>((first + static_cast<int>(k)) * sq);
                rises[k] = -wind_at(sx, static_cast<float>(cy)).second;
            }
        }
        for (int i = 0; i < w; ++i) {
            const int cx = x0 + i;
            const float rise = rises[static_cast<std::size_t>(cx / sq - first)];
            if (rise <= from)
                continue;
            const auto at = static_cast<std::size_t>(index(cx, cy));
            if (compiled.def(cells[at].material).state != State::gas)
                continue;
            const float chance = most * std::min(1.0f, (rise - from) / (full - from));
            const std::uint64_t r =
                    detail::draw(seed, tick / hold, cx, cy, detail::Purpose::shimmer);
            if (detail::unit(r) < chance)
                offsets[static_cast<std::size_t>(j * w + i)] = (r >> 63) != 0 ? none + 1 : none - 1;
        }
    }
}

namespace detail {

/// The specks over the cells: where the cell isn't seen, a glowing speck shows by its
/// own light (design 0025, D7).
void draw_shown(std::span<const ShownSpeck> specks, std::span<const Colour> extra,
                std::span<std::uint32_t> rgba, std::span<std::uint16_t> light) noexcept
{
    for (const ShownSpeck &sp : specks) {
        std::uint16_t *px = &light[4 * sp.out];
        // A speck that glows is a light, not a surface: drawn as its own colour, whatever
        // the light where it is, and with no haze (design 0027, implementation notes).
        if (sp.seen && (sp.glow.r > 0 || sp.glow.g > 0 || sp.glow.b > 0)) {
            rgba[sp.out] = sp.colour & 0x00ffffffU;
            px[0] = px[1] = px[2] = 0x3c00; // 1
            continue;
        }
        rgba[sp.out] = (rgba[sp.out] & 0xff000000U) | (sp.colour & 0x00ffffffU);
        if (sp.seen)
            continue;
        const Colour &e = extra[sp.out];
        px[0] = to_half(e.r);
        px[1] = to_half(e.g);
        px[2] = to_half(e.b);
        px[3] = 0x3c00; // 1
    }
}

} // namespace detail

/// The specks in the rectangle the sight shows (design 0025, D7), and the light their glow adds,
/// at their cell and falling off over 2 cells (D8): `extra` is left empty if none glows.
void World::Impl::shown_specks(int x0, int y0, int w, int h, bool on,
                               std::vector<detail::ShownSpeck> &out,
                               std::vector<Colour> &extra) const
{
    constexpr std::array<float, 3> falloff = { 1, 0.5f, 0.25f };
    for (const detail::Speck &sp : specks) {
        const int cx = static_cast<int>(std::floor(sp.x));
        const int cy = static_cast<int>(std::floor(sp.y));
        if (cx < x0 || cy < y0 || cx >= x0 + w || cy >= y0 + h)
            continue;
        const auto at = static_cast<std::size_t>(index(cx, cy));
        const auto [colour, glow] = speck_look(sp);
        const bool glows = glow.r > 0 || glow.g > 0 || glow.b > 0;
        const bool seen = !on || SightAccess::seen(sight, at);
        if (!seen && !(glows && SightAccess::reached(sight, at)))
            continue;
        out.push_back({ static_cast<std::size_t>((cy - y0) * w + (cx - x0)), colour, seen, glow });
        if (!glows)
            continue;
        if (extra.empty())
            extra.assign(static_cast<std::size_t>(w) * static_cast<std::size_t>(h), Colour{ });
        for (int dy = -2; dy <= 2; ++dy) {
            for (int dx = -2; dx <= 2; ++dx) {
                const int ex = cx + dx - x0;
                const int ey = cy + dy - y0;
                if (ex < 0 || ey < 0 || ex >= w || ey >= h)
                    continue;
                const float f =
                        falloff[static_cast<std::size_t>(std::max(std::abs(dx), std::abs(dy)))];
                Colour &e = extra[static_cast<std::size_t>(ey * w + ex)];
                e = { e.r + glow.r * f, e.g + glow.g * f, e.b + glow.b * f };
            }
        }
    }
}

std::pair<std::uint32_t, Colour> World::Impl::speck_look(const detail::Speck &s) const noexcept
{
    const ParticleDef &def = compiled.particle(s.kind);
    if (def.flicker.amount <= 0)
        return { s.colour, def.glow };
    const float dip = detail::flicker_dip(seed, tick, s.x, s.y, def.flicker);
    return { s.colour, detail::flickered(def.glow, def.flicker, dip) };
}

void World::Impl::draw_specks(int x0, int y0, int w, int h, std::span<std::uint32_t> rgba) const
{
    for (const detail::Speck &s : specks) {
        const int px = static_cast<int>(std::floor(s.x)) - x0;
        const int py = static_cast<int>(std::floor(s.y)) - y0;
        if (px >= 0 && py >= 0 && px < w && py < h)
            rgba[static_cast<std::size_t>(py * w + px)] = s.colour;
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

float Sight::visibility(int x, int y) const noexcept
{
    if (x < 0 || y < 0 || x >= m_width || m_width == 0)
        return 0;
    const auto i = static_cast<std::size_t>(y) * static_cast<std::size_t>(m_width)
            + static_cast<std::size_t>(x);
    if (m_mark == 0 || i >= m_now.size() || m_now[i] != m_mark || i >= m_clear.size())
        return 0;
    return static_cast<float>(m_clear[i]) / 255;
}

bool Sight::reached(int x, int y) const noexcept
{
    if (x < 0 || y < 0 || x >= m_width || m_width == 0)
        return false;
    return SightAccess::reached(*this,
                                static_cast<std::size_t>(y) * static_cast<std::size_t>(m_width)
                                        + static_cast<std::size_t>(x));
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
    ++m_generation;
}

std::size_t Sight::remembered_count() const noexcept
{
    return static_cast<std::size_t>(std::count_if(m_memory.begin(), m_memory.end(), [](auto v) {
        return (v & detail::remembered_bit) != 0;
    }));
}

} // namespace mote
