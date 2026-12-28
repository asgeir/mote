// Visual particles (design 0025): specks a cell in size, only looked at. Nothing in the
// simulation reads them, and a save leaves them out (D1).

#include "world/world_impl.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>

namespace mote {

using detail::Speck;

namespace {

constexpr float pull = 0.1f; ///< How fast a speck takes the wind's speed, a tick (D5).

/// The next of a series of well-mixed values from one draw.
std::uint64_t next(std::uint64_t &h) noexcept
{
    h = detail::mix(h + 0x9e3779b97f4a7c15ULL);
    return h;
}

/// From -1 to 1.
float signed_unit(std::uint64_t value) noexcept
{
    return 2 * detail::unit(value) - 1;
}

} // namespace

bool World::Impl::open_for_speck(int x, int y) const noexcept
{
    if (!inside(x, y))
        return false;
    const detail::Cell &cell = at(x, y);
    return cell.material == 0 || compiled.def(cell.material).state == State::gas;
}

/// A speck of `kind` at (x, y), with a speed and a spread, and the colour given or one of
/// its own (D3). Its draws are the tick's, told apart by a count, so the same calls in the
/// same order make the same specks.
void World::Impl::add_speck(float x, float y, ParticleId kind, float vx, float vy, float spread,
                            std::optional<std::uint32_t> colour)
{
    ++specks_emitted;
    if (speck_cap == 0) {
        ++specks_dropped;
        return;
    }
    const ParticleDef &def = compiled.particle(kind);
    std::uint64_t h = draw(static_cast<int>(std::floor(x)), static_cast<int>(std::floor(y)),
                           detail::Purpose::emit)
            ^ detail::mix(++emit_serial);
    Speck s;
    s.x = x;
    s.y = y;
    s.vx = vx + signed_unit(next(h)) * spread;
    s.vy = vy + signed_unit(next(h)) * spread;
    s.kind = kind;
    s.colour = colour ? *colour : def.colours[next(h) % def.colours.size()];
    s.life = static_cast<std::uint16_t>(std::min<std::uint32_t>(
            0xffff, def.life + static_cast<std::uint32_t>(next(h) % (def.life_variation + 1U))));
    if (s.life == 0)
        return;
    if (specks.size() >= speck_cap) {
        specks.pop_front();
        ++specks_dropped;
    }
    specks.push_back(s);
}

/// Along its path a cell at a time, as the simulation's particles go (design 0005); at a
/// cell that isn't open it stops, bounces or vanishes (D2).
void World::Impl::move_speck(Speck &s, const ParticleDef &def, bool &gone) const
{
    const float dx = s.vx * detail::tick_seconds;
    const float dy = s.vy * detail::tick_seconds;
    const int steps =
            std::max(1, static_cast<int>(std::ceil(std::fmax(std::fabs(dx), std::fabs(dy)))));
    int cx = static_cast<int>(std::floor(s.x));
    int cy = static_cast<int>(std::floor(s.y));
    for (int k = 1; k <= steps; ++k) {
        const float f = static_cast<float>(k) / static_cast<float>(steps);
        const float px = s.x + dx * f;
        const float py = s.y + dy * f;
        const int nx = static_cast<int>(std::floor(px));
        const int ny = static_cast<int>(std::floor(py));
        if (nx == cx && ny == cy)
            continue;
        if (!inside(nx, ny)) {
            gone = true;
            return;
        }
        if (open_for_speck(nx, ny)) {
            cx = nx;
            cy = ny;
            continue;
        }
        // It touched (nx, ny), from (cx, cy): stays in its cell, at the face.
        switch (def.touch) {
        case Touch::vanish:
            gone = true;
            return;
        case Touch::stop:
            s.vx = 0;
            s.vy = 0;
            s.resting = true;
            break;
        case Touch::bounce: {
            // Which face: across x, across y, or a corner, by which way is open.
            bool across_x = nx != cx;
            bool across_y = ny != cy;
            if (across_x && across_y) {
                if (open_for_speck(nx, cy)) {
                    across_x = false;
                } else if (open_for_speck(cx, ny)) {
                    across_y = false;
                }
            }
            const float keep = 1 - def.friction;
            s.vx = across_x ? -s.vx * def.bounce : s.vx * keep;
            s.vy = across_y ? -s.vy * def.bounce : s.vy * keep;
            break;
        }
        }
        s.x = std::clamp(s.x + dx * (static_cast<float>(k - 1) / static_cast<float>(steps)),
                         static_cast<float>(cx), static_cast<float>(cx) + 0.999f);
        s.y = std::clamp(s.y + dy * (static_cast<float>(k - 1) / static_cast<float>(steps)),
                         static_cast<float>(cy), static_cast<float>(cy) + 0.999f);
        return;
    }
    s.x += dx;
    s.y += dy;
}

/// The specks' tick (D1): their lives, gravity, the wind and drag, and their moves; then
/// what materials in view emit (D4).
void World::Impl::step_specks()
{
    specks_emitted = 0;
    specks_dropped = 0;
    emit_serial = 0;
    if (compiled.particles() == 0)
        return;
    place_wind();
    step_wind();
    constexpr float max_speed = static_cast<float>(detail::max_move) / detail::tick_seconds;
    std::erase_if(specks, [&](Speck &s) {
        if (s.life <= 1)
            return true;
        --s.life;
        if (s.resting)
            return false;
        const ParticleDef &def = compiled.particle(s.kind);
        const auto [wx, wy] = wind_at(s.x, s.y);
        s.vy += def.gravity * detail::gravity * detail::tick_seconds;
        s.vx += (wx - s.vx) * def.wind * pull;
        s.vy += (wy - s.vy) * def.wind * pull;
        s.vx *= 1 - def.drag;
        s.vy *= 1 - def.drag;
        const float speed2 = s.vx * s.vx + s.vy * s.vy;
        if (speed2 > max_speed * max_speed) {
            const float scale = max_speed / std::sqrt(speed2);
            s.vx *= scale;
            s.vy *= scale;
        }
        bool gone = false;
        move_speck(s, def, gone);
        return gone;
    });
    emit_in_view();
}

/// Picks among the cells of the view; a picked cell of a material that emits, facing the
/// open if it must, emits one with its chance (D4).
void World::Impl::emit_in_view()
{
    if (!compiled.emitting() || emit_picks <= 0)
        return;
    const int x0 = view_w > 0 ? std::clamp(view_x, 0, width) : 0;
    const int y0 = view_h > 0 ? std::clamp(view_y, 0, height) : 0;
    const int x1 = view_w > 0 ? std::clamp(view_x + view_w, 0, width) : width;
    const int y1 = view_h > 0 ? std::clamp(view_y + view_h, 0, height) : height;
    if (x1 <= x0 || y1 <= y0)
        return;
    const auto w = static_cast<std::uint64_t>(x1 - x0);
    const auto h = static_cast<std::uint64_t>(y1 - y0);
    for (int k = 0; k < emit_picks; ++k) {
        const std::uint64_t pick = draw(k, 0, detail::Purpose::emit_pick);
        const int x = x0 + static_cast<int>(pick % w);
        const int y = y0 + static_cast<int>((pick >> 32) % h);
        const detail::Cell &cell = at(x, y);
        const detail::Emitting &e = compiled.emits(cell.material);
        if (e.chance <= 0)
            continue;
        if (detail::unit(draw(x, y, detail::Purpose::emit)) >= e.chance)
            continue;
        if (e.open) {
            const bool faces = open_for_speck(x - 1, y) || open_for_speck(x + 1, y)
                    || open_for_speck(x, y - 1) || open_for_speck(x, y + 1);
            if (!faces)
                continue;
        }
        // A speck starts with what it is in: a spark off a flame rises with it, rather than
        // hanging in it as the flame races past, and slows later as the wind takes it.
        add_speck(static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f, e.particle, e.vx,
                  e.vy - rising_round(x, y), e.spread, std::nullopt);
    }
}

float World::Impl::rising_round(int x, int y) const noexcept
{
    // A gas cell rises a row a tick with its `rise` chance (design 0022, D1); air doesn't
    // move.
    float sum = 0;
    int gases = 0;
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            if (!inside(x + dx, y + dy))
                continue;
            const MaterialId m = at(x + dx, y + dy).material;
            if (m == 0 || compiled.def(m).state != State::gas)
                continue;
            sum += compiled.rise(m);
            ++gases;
        }
    }
    return gases > 0 ? sum / static_cast<float>(gases) / detail::tick_seconds : 0.0f;
}

// ---- The public API (D9) ----

namespace {

void check_particle(const detail::CompiledMaterials &compiled, ParticleId particle,
                    const char *what)
{
    if (particle >= compiled.particles()) {
        throw std::out_of_range(std::string("mote::World::") + what + ": particle "
                                + std::to_string(particle) + " isn't one");
    }
}

/// From the draw's chance for the cell, the tick's and the call's.
bool chosen(std::uint64_t h, float chance) noexcept
{
    return chance >= 1 || detail::unit(h) < chance;
}

} // namespace

std::size_t World::emit(float x, float y, ParticleId particle, int n, EmitSpeed speed)
{
    check_particle(d->compiled, particle, "emit");
    const std::size_t before = d->specks_emitted;
    for (int k = 0; k < n; ++k)
        d->add_speck(x, y, particle, speed.vx, speed.vy, speed.spread, std::nullopt);
    return d->specks_emitted - before;
}

std::size_t World::emit_rect(int x0, int y0, int x1, int y1, ParticleId particle, float chance,
                             EmitSpeed speed)
{
    check_particle(d->compiled, particle, "emit_rect");
    const std::size_t before = d->specks_emitted;
    const std::uint64_t call = detail::mix(++d->emit_serial);
    for (int y = std::max(0, std::min(y0, y1)); y <= std::min(d->height - 1, std::max(y0, y1));
         ++y) {
        for (int x = std::max(0, std::min(x0, x1)); x <= std::min(d->width - 1, std::max(x0, x1));
             ++x) {
            if (chosen(d->draw(x, y, detail::Purpose::emit) ^ call, chance)) {
                d->add_speck(static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f, particle,
                             speed.vx, speed.vy, speed.spread, std::nullopt);
            }
        }
    }
    return d->specks_emitted - before;
}

std::size_t World::emit_circle(int x, int y, int radius, ParticleId particle, float chance,
                               EmitSpeed speed)
{
    check_particle(d->compiled, particle, "emit_circle");
    const std::size_t before = d->specks_emitted;
    const std::uint64_t call = detail::mix(++d->emit_serial);
    d->for_each_in_circle(x, y, radius, [&](int cx, int cy) {
        if (chosen(d->draw(cx, cy, detail::Purpose::emit) ^ call, chance)) {
            d->add_speck(static_cast<float>(cx) + 0.5f, static_cast<float>(cy) + 0.5f, particle,
                         speed.vx, speed.vy, speed.spread, std::nullopt);
        }
    });
    return d->specks_emitted - before;
}

std::size_t World::emit_stencil(int x, int y, std::span<const std::string_view> rows,
                                ParticleId particle, EmitSpeed speed)
{
    check_particle(d->compiled, particle, "emit_stencil");
    const std::size_t before = d->specks_emitted;
    for (std::size_t j = 0; j < rows.size(); ++j) {
        for (std::size_t i = 0; i < rows[j].size(); ++i) {
            const char c = rows[j][i];
            const int cx = x + static_cast<int>(i);
            const int cy = y + static_cast<int>(j);
            if (c != ' ' && c != '.' && d->inside(cx, cy)) {
                d->add_speck(static_cast<float>(cx) + 0.5f, static_cast<float>(cy) + 0.5f, particle,
                             speed.vx, speed.vy, speed.spread, std::nullopt);
            }
        }
    }
    return d->specks_emitted - before;
}

std::size_t World::emit_from(int x0, int y0, int x1, int y1, MaterialId material,
                             ParticleId particle, float chance, EmitSpeed speed)
{
    check_particle(d->compiled, particle, "emit_from");
    if (material >= d->compiled.count())
        throw std::out_of_range("mote::World::emit_from: no material " + std::to_string(material));
    const std::size_t before = d->specks_emitted;
    const std::uint64_t call = detail::mix(++d->emit_serial);
    for (int y = std::max(0, std::min(y0, y1)); y <= std::min(d->height - 1, std::max(y0, y1));
         ++y) {
        for (int x = std::max(0, std::min(x0, x1)); x <= std::min(d->width - 1, std::max(x0, x1));
             ++x) {
            const detail::Cell &cell = d->at(x, y);
            if (cell.material != material
                || !chosen(d->draw(x, y, detail::Purpose::emit) ^ call, chance)) {
                continue;
            }
            const auto &colours = d->compiled.def(material).colours;
            d->add_speck(static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f, particle,
                         speed.vx, speed.vy, speed.spread, colours[cell.variant % colours.size()]);
        }
    }
    return d->specks_emitted - before;
}

std::vector<World::SpeckAt> World::specks() const
{
    std::vector<SpeckAt> out;
    out.reserve(d->specks.size());
    for (const Speck &s : d->specks) {
        out.push_back({ .x = s.x,
                        .y = s.y,
                        .vx = s.vx,
                        .vy = s.vy,
                        .particle = s.kind,
                        .colour = s.colour,
                        .life = s.life });
    }
    return out;
}

std::size_t World::speck_count() const noexcept
{
    return d->specks.size();
}

void World::set_speck_cap(std::size_t cap)
{
    d->speck_cap = cap;
    while (d->specks.size() > cap)
        d->specks.pop_front();
}

std::size_t World::speck_cap() const noexcept
{
    return d->speck_cap;
}

void World::set_emit_picks(int picks)
{
    if (picks < 0 || picks > 65536)
        throw std::out_of_range("mote::World::set_emit_picks: from 0 to 65536");
    d->emit_picks = picks;
}

int World::emit_picks() const noexcept
{
    return d->emit_picks;
}

std::size_t World::specks_emitted() const noexcept
{
    return d->specks_emitted;
}

std::size_t World::specks_dropped() const noexcept
{
    return d->specks_dropped;
}

void World::set_view(int x, int y, int width, int height)
{
    d->view_x = x;
    d->view_y = y;
    d->view_w = std::max(0, width);
    d->view_h = std::max(0, height);
}

} // namespace mote
