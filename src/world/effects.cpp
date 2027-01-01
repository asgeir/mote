// Effects (design 0040): spells, explosions and the like, as data the world runs each tick.

#include "base/maths.h"
#include "world/world_impl.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>
#include <string>

namespace mote {

using detail::Cell;

namespace {

/// The most effects and projectiles in flight; past them, a play or a shot does nothing.
constexpr std::size_t max_effects = 4096;
constexpr std::size_t max_projectiles = 4096;

/// The usual visitor of lambdas, for std::visit.
template <typename... F>
struct Overloaded : F... // NOLINT(misc-multiple-inheritance): only lambdas
{
    using F::operator()...;
};

[[noreturn]] void bad(const std::string &what)
{
    throw std::invalid_argument("mote::World::define_effect: " + what);
}

// Written so that NaN fails each: a comparison with NaN is false.
bool at_least(float v, float low)
{
    return std::isfinite(v) && v >= low;
}
bool fraction(float v)
{
    return v >= 0 && v <= 1;
}

/// Checks a definition's parts, naming the first that is wrong.
class Checker
{
public:
    explicit Checker(const detail::CompiledMaterials &compiled) : m_compiled(compiled) { }

    void parts(const std::vector<EffectPart> &parts, bool trail, const std::string &where) const
    {
        for (std::size_t i = 0; i < parts.size(); ++i) {
            const std::string at =
                    where + (trail ? "trail part " : "part ") + std::to_string(i + 1);
            const EffectPart &part = parts[i];
            if (part.at < 0 || part.every < 0 || part.times < 0 || !fraction(part.chance))
                bad(at + ": needs an at, every and times of 0 or more, and a chance from 0 to 1");
            if (!trail && part.times != 1 && part.every == 0)
                bad(at + ": a part that runs more than once needs an every of 1 or more");
            std::visit([&](const auto &action) { check(action, at); }, part.action);
        }
    }

private:
    void material(MaterialId m) const
    {
        if (m >= m_compiled.count())
            throw std::out_of_range("mote::World::define_effect: no material " + std::to_string(m));
    }

    void check(const ExplodePart &p, const std::string &at) const
    {
        if (!at_least(p.radius, 0) || !(p.strength >= 0) || !std::isfinite(p.push)
            || !fraction(p.throw_fraction) || !at_least(p.throw_speed, 0)
            || !fraction(p.leave_chance)) {
            bad(at
                + ": an explosion needs a radius, strength and throw_speed of 0 or more, a "
                  "finite push, and a throw and leave chance from 0 to 1");
        }
        material(p.leave);
    }
    void check(const SpawnPart &p, const std::string &at) const
    {
        if (p.radius < 0 || !fraction(p.chance))
            bad(at + ": spawn needs a radius of 0 or more, and a chance from 0 to 1");
        material(p.material);
        for (const MaterialId m : p.over)
            material(m);
    }
    void check(const EmitPart &p, const std::string &at) const
    {
        if (p.particle >= m_compiled.particles()) {
            throw std::out_of_range("mote::World::define_effect: particle "
                                    + std::to_string(p.particle) + " isn't one");
        }
        if (p.n < 0 || !std::isfinite(p.vx) || !std::isfinite(p.vy) || !at_least(p.spread, 0))
            bad(at + ": emit needs an n and spread of 0 or more, and a finite vx and vy");
    }
    static void light(const LightPart &p, const std::string &at, bool timed)
    {
        const Colour &c = p.colour;
        if (!at_least(c.r, 0) || !at_least(c.g, 0) || !at_least(c.b, 0) || !at_least(p.radius, 0)
            || (timed && p.ticks < 1)) {
            bad(at + ": a light needs a colour and radius of 0 or more"
                + (timed ? std::string(", and ticks of 1 or more") : std::string()));
        }
    }
    static void check(const LightPart &p, const std::string &at) { light(p, at, true); }
    static void check(const PushPart &p, const std::string &at)
    {
        if (!at_least(p.radius, 0) || !std::isfinite(p.speed))
            bad(at + ": push needs a radius of 0 or more, and a finite speed");
    }
    void check(const ProjectilePart &p, const std::string &at) const
    {
        if (!at_least(p.speed, 0) || !std::isfinite(p.angle) || !at_least(p.spread, 0)
            || !std::isfinite(p.gravity) || !fraction(p.drag) || p.lifetime < 1 || p.bounces < 0
            || !fraction(p.bounce)) {
            bad(at
                + ": a projectile needs a speed and spread of 0 or more, a finite angle and "
                  "gravity, a drag and bounce from 0 to 1, a lifetime of 1 or more, and "
                  "bounces of 0 or more");
        }
        for (const MaterialId m : p.through)
            material(m);
        light(p.light, at, false);
        parts(p.trail, true, at + ", ");
    }
    static void check(const PlayPart &p, const std::string &at)
    {
        if (p.name.empty() || p.count < 1 || !std::isfinite(p.angle) || !at_least(p.spread, 0)
            || !at_least(p.speed, 0)) {
            bad(at
                + ": effect needs a name, a count of 1 or more, a finite angle, and a spread "
                  "and speed of 0 or more");
        }
    }
    static void check(const SignalPart &p, const std::string &at)
    {
        if (p.name.empty())
            bad(at + ": a signal needs a name");
    }

    const detail::CompiledMaterials &m_compiled;
};

/// Whether a part runs at this age of its effect (D2).
bool due(const EffectPart &part, int age) noexcept
{
    if (age < part.at)
        return false;
    if (part.every <= 0)
        return age == part.at;
    const int k = age - part.at;
    return k % part.every == 0 && (part.times == 0 || k / part.every < part.times);
}

/// Whether a part has run for the last time by this age: never, for one that repeats until
/// its effect is stopped.
bool finished(const EffectPart &part, int age) noexcept
{
    if (part.every > 0 && part.times == 0)
        return false;
    const int last = part.at + (part.every > 0 ? part.every * (part.times - 1) : 0);
    return age >= last;
}

float direction(float vx, float vy) noexcept
{
    return vx == 0 && vy == 0 ? 0.0f : maths::atan2(vy, vx);
}

EffectState state_of(const detail::Effect &effect, std::size_t projectiles)
{
    return { effect.name, effect.x, effect.y, effect.age, projectiles };
}

} // namespace

float World::Impl::effect_unit(std::uint32_t effect) noexcept
{
    return detail::unit(detail::mix(draw(static_cast<int>(effect), static_cast<int>(effect_draws++),
                                         detail::Purpose::effect)));
}

std::uint32_t World::Impl::new_light(const Light &light)
{
    const std::uint32_t id = lighting.next_id++;
    lighting.lights.push_back({ id, light });
    return id;
}

void World::Impl::drop_light(std::uint32_t id)
{
    if (id == 0)
        return;
    std::erase_if(lighting.lights, [id](const detail::LightSlot &slot) { return slot.id == id; });
}

EffectId World::Impl::start_effect(const detail::Play &play)
{
    if (!effect_defs.contains(play.name) || effects.size() >= max_effects)
        return EffectId::none;
    const std::uint32_t id = next_effect++;
    detail::Effect effect;
    effect.name = play.name;
    effect.x = play.at.x;
    effect.y = play.at.y;
    effect.vx = play.at.vx;
    effect.vy = play.at.vy;
    effect.by = static_cast<std::uint32_t>(play.at.by);
    effects.emplace(id, std::move(effect));
    return EffectId{ id };
}

void World::Impl::step_effects()
{
    effect_events.clear();
    effect_draws = 0;
    run_due_parts();
    step_projectiles();
    end_effects();
    for (const detail::Play &play : plays)
        start_effect(play);
    plays.clear();
}

/// The parts due at each effect's age, in the order of the effects' ids. What they start
/// starts at the end of the tick, so a chain can't run away within one.
void World::Impl::run_due_parts()
{
    for (auto &[id, effect] : effects) {
        const auto found = effect_defs.find(effect.name);
        if (found == effect_defs.end())
            continue; // it ends below
        const std::shared_ptr<const EffectDef> &def = found->second;
        for (const EffectPart &part : def->parts) {
            if (!due(part, effect.age) || (part.chance < 1 && effect_unit(id) >= part.chance))
                continue;
            run_part(part.action, def, id, effect.x, effect.y, effect.vx, effect.vy);
        }
    }
    projectiles.insert(projectiles.end(), std::make_move_iterator(fired.begin()),
                       std::make_move_iterator(fired.end()));
    fired.clear();
}

/// The projectiles, in the order they were fired. Those their trails fire start moving at
/// the next tick.
void World::Impl::step_projectiles()
{
    std::size_t kept = 0;
    for (std::size_t i = 0; i < projectiles.size(); ++i) {
        detail::Projectile &p = projectiles[i];
        bool gone = false;
        move_projectile(p, gone);
        if (!gone && ++p.age >= p.def->lifetime) {
            if (!p.def->on_end.empty())
                plays.push_back({ p.def->on_end, { p.x, p.y, p.vx, p.vy, BodyId{ p.by } } });
            gone = true;
        }
        if (gone) {
            drop_light(p.light);
            continue;
        }
        if (detail::LightSlot *slot = light_slot(p.light)) {
            slot->light.x = p.x;
            slot->light.y = p.y;
        }
        if (kept != i)
            projectiles[kept] = std::move(p);
        ++kept;
    }
    projectiles.resize(kept);
    projectiles.insert(projectiles.end(), std::make_move_iterator(fired.begin()),
                       std::make_move_iterator(fired.end()));
    fired.clear();
}

detail::LightSlot *World::Impl::light_slot(std::uint32_t id) noexcept
{
    if (id == 0)
        return nullptr;
    const auto found = std::ranges::find(lighting.lights, id, &detail::LightSlot::id);
    return found != lighting.lights.end() ? &*found : nullptr;
}

void World::Impl::fade_lights(detail::Effect &effect)
{
    std::erase_if(effect.lights, [this](detail::EffectLight &l) {
        if (--l.left <= 0) {
            drop_light(l.light);
            return true;
        }
        detail::LightSlot *slot = light_slot(l.light);
        if (l.def.fade && slot != nullptr) {
            const float f = static_cast<float>(l.left) / static_cast<float>(l.def.ticks);
            slot->light.colour = { l.def.colour.r * f, l.def.colour.g * f, l.def.colour.b * f };
        }
        return false;
    });
}

void World::Impl::end_effects()
{
    std::vector<std::uint32_t> flying;
    flying.reserve(projectiles.size());
    for (const detail::Projectile &p : projectiles)
        flying.push_back(p.effect);
    std::sort(flying.begin(), flying.end());
    for (auto it = effects.begin(); it != effects.end();) {
        detail::Effect &effect = it->second;
        fade_lights(effect);
        const auto found = effect_defs.find(effect.name);
        const bool done = found == effect_defs.end()
                || std::ranges::all_of(found->second->parts, [&](const EffectPart &part) {
                              return finished(part, effect.age);
                          });
        if (done && effect.lights.empty()
            && !std::binary_search(flying.begin(), flying.end(), it->first)) {
            effect_events.push_back({ EffectEvent::Type::end,
                                      EffectId{ it->first },
                                      effect.name,
                                      { },
                                      effect.x,
                                      effect.y,
                                      BodyId::none,
                                      0,
                                      BodyId{ effect.by } });
            it = effects.erase(it);
            continue;
        }
        ++effect.age;
        ++it;
    }
}

void World::Impl::run_part(const EffectPart::Action &action,
                           const std::shared_ptr<const void> &owner, std::uint32_t effect, float x,
                           float y, float vx, float vy)
{
    const auto found = effects.find(effect);
    if (found == effects.end())
        return;
    detail::Effect &e = found->second;
    std::visit(Overloaded{
                       [&](const ExplodePart &p) {
                           explode(p, x, y, effect);
                           if (p.push != 0)
                               push_round(x, y, p.radius, p.push);
                       },
                       [&](const SpawnPart &p) { spawn_part(p, x, y, effect); },
                       [&](const EmitPart &p) {
                           for (int k = 0; k < p.n; ++k)
                               add_speck(x, y, p.particle, p.vx, p.vy, p.spread, std::nullopt);
                       },
                       [&](const LightPart &p) {
                           Light light;
                           light.x = x;
                           light.y = y;
                           light.colour = p.colour;
                           light.radius = p.radius;
                           e.lights.push_back({ new_light(light), p.ticks, p });
                       },
                       [&](const PushPart &p) { push_round(x, y, p.radius, p.speed); },
                       [&](const ProjectilePart &p) {
                           fire(std::shared_ptr<const ProjectilePart>(owner, &p), effect, x, y, vx,
                                vy);
                       },
                       [&](const PlayPart &p) {
                           const float base = direction(vx, vy) + p.angle;
                           const float speed = p.speed > 0 ? p.speed : maths::length(vx, vy);
                           for (int k = 0; k < p.count; ++k) {
                               const float fan = p.count > 1 ? p.spread
                                               * (static_cast<float>(k)
                                                          / static_cast<float>(p.count - 1)
                                                  - 0.5f)
                                                             : 0.0f;
                               const float a = base + fan;
                               plays.push_back({ p.name,
                                                 { x, y, maths::cos(a) * speed,
                                                   maths::sin(a) * speed, BodyId{ e.by } } });
                           }
                       },
                       [&](const SignalPart &p) {
                           effect_events.push_back({ EffectEvent::Type::signal, EffectId{ effect },
                                                     e.name, p.name, x, y, BodyId::none, 0,
                                                     BodyId{ e.by } });
                       },
               },
               action);
}

/// Carves along rays from (x, y) (D4), and throws or leaves what it carves (D5).
void World::Impl::explode(const ExplodePart &part, float x, float y, std::uint32_t effect)
{
    // Every ray reads the world as it was before the blast: a ray that found a cell an
    // earlier ray had carved would go on through it for nothing, so the blast would reach
    // further the more rays it had.
    const int rays =
            std::max(8, static_cast<int>(std::ceil(2 * std::numbers::pi_v<float> * part.radius)));
    std::vector<std::pair<int, float>> carved; // each cell, and how far from the centre
    for (int k = 0; k < rays; ++k) {
        const float a =
                2 * std::numbers::pi_v<float> * static_cast<float>(k) / static_cast<float>(rays);
        cast_ray(part, x, y, maths::cos(a), maths::sin(a), carved);
    }
    // Each cell once, in the order of the grid, at the nearest a ray reached it: sorted by
    // both, so which of two rays' distances is kept doesn't depend on the library's sort,
    // which needn't keep equal cells in order.
    std::sort(carved.begin(), carved.end());
    carved.erase(std::unique(carved.begin(), carved.end(),
                             [](const auto &l, const auto &r) { return l.first == r.first; }),
                 carved.end());
    for (const auto &[i, t] : carved) {
        const int cx = i % width;
        const int cy = i / width;
        const Cell cell = at(cx, cy);
        const float u = effect_unit(effect);
        make(cx, cy, 0);
        wake(cx, cy);
        if (u < part.throw_fraction) {
            throw_cell(part, cx, cy, cell, x, y, t, effect);
        } else if (part.leave != 0 && u < part.throw_fraction + part.leave_chance) {
            make(cx, cy, part.leave);
            wake(cx, cy);
        }
    }
}

void World::Impl::cast_ray(const ExplodePart &part, float x, float y, float dx, float dy,
                           std::vector<std::pair<int, float>> &carved) const
{
    float left = part.strength;
    int last = -1;
    // Half a cell a step, so a ray misses no cell on its line.
    const int steps = static_cast<int>(std::floor(part.radius * 2));
    for (int s = 0; s <= steps; ++s) {
        const float t = 0.5f * static_cast<float>(s);
        const int cx = static_cast<int>(std::floor(x + dx * t));
        const int cy = static_cast<int>(std::floor(y + dy * t));
        if (!inside(cx, cy))
            return;
        const int i = index(cx, cy);
        if (i == last)
            continue;
        last = i;
        const Cell &cell = at(cx, cy);
        if (cell.material == 0)
            continue;
        const MaterialDef &def = compiled.def(cell.material);
        if (def.state == State::gas || def.state == State::liquid)
            continue;
        const std::uint32_t slot = detail::slot_of(cell);
        if (slot != 0 && bodies[slot].character != nullptr)
            continue; // characters aren't carved
        if (!(left >= def.hardness))
            return;
        left -= def.hardness;
        carved.emplace_back(i, t);
    }
}

/// Throws a carved cell away from the centre (x, y), faster nearer it, as a body throws
/// what it pushes aside (design 0005, D7): a slow powder is put back at once rather than
/// thrown, and with too many cells in flight it lands.
void World::Impl::throw_cell(const ExplodePart &part, int cx, int cy, Cell cell, float x, float y,
                             float t, std::uint32_t effect)
{
    cell.flags &= detail::coating_bits; // the coating flies with it
    cell.body = 0;
    cell.vx = 0;
    cell.vy = 0;
    const float ox = static_cast<float>(cx) + 0.5f - x;
    const float oy = static_cast<float>(cy) + 0.5f - y;
    const float far = maths::length(ox, oy);
    const float ux = far > 1e-3f ? ox / far : 0.0f;
    const float uy = far > 1e-3f ? oy / far : -1.0f;
    const float near = part.radius > 0 ? std::max(0.0f, 1 - t / part.radius) : 1.0f;
    const float speed = part.throw_speed * near * (0.5f + 0.5f * effect_unit(effect));
    displace(cx, cy, cell, ux * speed, uy * speed);
}

/// Pushes each body with a cell within `radius` of (x, y) away from it, `speed` cells a
/// second at the centre, less towards the edge.
void World::Impl::push_round(float x, float y, float radius, float speed)
{
    std::vector<std::uint32_t> slots;
    for_each_in_circle(static_cast<int>(std::floor(x)), static_cast<int>(std::floor(y)),
                       static_cast<int>(std::ceil(radius)), [&](int cx, int cy) {
                           const std::uint32_t slot = detail::slot_of(at(cx, cy));
                           if (slot != 0)
                               slots.push_back(slot);
                       });
    std::sort(slots.begin(), slots.end());
    slots.erase(std::unique(slots.begin(), slots.end()), slots.end());
    for (const std::uint32_t slot : slots) {
        const b2BodyId b2 = bodies[slot].b2;
        const b2Vec2 centre = b2Body_GetWorldCenter(b2);
        const float dx = centre.x - x;
        const float dy = centre.y - y;
        const float distance = maths::length(dx, dy);
        const float near = radius > 0 ? std::max(0.1f, 1 - distance / radius) : 1.0f;
        const float ux = distance > 1e-3f ? dx / distance : 0.0f;
        const float uy = distance > 1e-3f ? dy / distance : -1.0f;
        const float impulse = b2Body_GetMass(b2) * speed * near;
        b2Body_ApplyLinearImpulseToCenter(b2, b2Vec2{ ux * impulse, uy * impulse }, true);
    }
}

void World::Impl::spawn_part(const SpawnPart &part, float x, float y, std::uint32_t effect)
{
    for_each_in_circle(static_cast<int>(std::floor(x)), static_cast<int>(std::floor(y)),
                       part.radius, [&](int cx, int cy) {
                           const Cell &cell = at(cx, cy);
                           if (detail::slot_of(cell) != 0)
                               return;
                           if (cell.material != 0
                               && std::ranges::find(part.over, cell.material) == part.over.end())
                               return;
                           if (part.chance < 1 && effect_unit(effect) >= part.chance)
                               return;
                           make(cx, cy, part.material);
                           wake(cx, cy);
                       });
}

void World::Impl::fire(std::shared_ptr<const ProjectilePart> part, std::uint32_t effect, float x,
                       float y, float vx, float vy)
{
    if (projectiles.size() + fired.size() >= max_projectiles)
        return;
    const ProjectilePart &def = *part;
    const float spread = def.spread > 0 ? (effect_unit(effect) * 2 - 1) * def.spread : 0.0f;
    const float a = direction(vx, vy) + def.angle + spread;
    const float speed = def.speed > 0 ? def.speed : maths::length(vx, vy);
    detail::Projectile p;
    p.effect = effect;
    p.x = x;
    p.y = y;
    p.vx = maths::cos(a) * speed;
    p.vy = maths::sin(a) * speed;
    p.bounces = def.bounces;
    p.by = effects.at(effect).by;
    const int cx = static_cast<int>(std::floor(x));
    const int cy = static_cast<int>(std::floor(y));
    p.clear_of_by = p.by == 0 || !inside(cx, cy) || detail::slot_of(at(cx, cy)) == 0
            || bodies[detail::slot_of(at(cx, cy))].id != p.by;
    p.trail.assign(def.trail.size(), 0.0f);
    if (def.light.radius > 0) {
        Light light;
        light.x = x;
        light.y = y;
        light.colour = def.light.colour;
        light.radius = def.light.radius;
        p.light = new_light(light);
    }
    p.def = std::move(part);
    fired.push_back(std::move(p));
}

/// Whether the cell at (x, y) stops the projectile (D3).
bool World::Impl::blocks(const detail::Projectile &p, int x, int y) const noexcept
{
    if (!inside(x, y))
        return true;
    const Cell &cell = at(x, y);
    if (cell.material == 0)
        return false;
    const ProjectilePart &def = *p.def;
    if (std::ranges::find(def.through, cell.material) != def.through.end())
        return false;
    const std::uint32_t slot = detail::slot_of(cell);
    if (slot != 0)
        return p.clear_of_by || bodies[slot].id != p.by;
    switch (compiled.def(cell.material).state) {
    case State::gas:
        return false;
    case State::liquid:
        return def.liquids;
    default:
        return true;
    }
}

void World::Impl::move_projectile(detail::Projectile &p, bool &gone)
{
    const ProjectilePart &def = *p.def;
    p.vy += def.gravity * detail::gravity * detail::tick_seconds;
    p.vx *= 1 - def.drag;
    p.vy *= 1 - def.drag;
    const float dx = p.vx * detail::tick_seconds;
    const float dy = p.vy * detail::tick_seconds;
    const int steps =
            std::max(1, static_cast<int>(std::ceil(std::fmax(std::fabs(dx), std::fabs(dy)))));
    int cx = static_cast<int>(std::floor(p.x));
    int cy = static_cast<int>(std::floor(p.y));
    for (int s = 1; s <= steps; ++s) {
        const float f = static_cast<float>(s) / static_cast<float>(steps);
        const int nx = static_cast<int>(std::floor(p.x + dx * f));
        const int ny = static_cast<int>(std::floor(p.y + dy * f));
        if (nx == cx && ny == cy)
            continue;
        if (!inside(nx, ny)) {
            gone = true; // out of the world, with nothing played
            return;
        }
        if (blocks(p, nx, ny)) {
            if (p.bounces > 0) {
                bounce(p, cx, cy, nx, ny);
            } else {
                hit(p, cx, cy, nx, ny);
                gone = true;
            }
            return;
        }
        if (!p.clear_of_by) {
            const std::uint32_t slot = detail::slot_of(at(nx, ny));
            p.clear_of_by = slot == 0 || bodies[slot].id != p.by;
        }
        run_trail(p, nx, ny);
        cx = nx;
        cy = ny;
    }
    p.x += dx;
    p.y += dy;
}

/// Bounces off the cell (nx, ny), back into (cx, cy): the axis whose cell blocks flips, or
/// both at a corner.
void World::Impl::bounce(detail::Projectile &p, int cx, int cy, int nx, int ny) const
{
    --p.bounces;
    bool flip_x = nx != cx && blocks(p, nx, cy);
    bool flip_y = ny != cy && blocks(p, cx, ny);
    if (!flip_x && !flip_y) { // a corner
        flip_x = nx != cx;
        flip_y = ny != cy;
    }
    p.vx = (flip_x ? -p.vx : p.vx) * p.def->bounce;
    p.vy = (flip_y ? -p.vy : p.vy) * p.def->bounce;
    p.x = static_cast<float>(cx) + 0.5f;
    p.y = static_cast<float>(cy) + 0.5f;
}

/// Hits the cell (nx, ny) from (cx, cy): an event for the game, and `on_hit` played in the
/// last free cell.
void World::Impl::hit(detail::Projectile &p, int cx, int cy, int nx, int ny)
{
    const float hx = static_cast<float>(cx) + 0.5f;
    const float hy = static_cast<float>(cy) + 0.5f;
    const Cell &cell = at(nx, ny);
    const std::uint32_t slot = detail::slot_of(cell);
    const detail::Effect &effect = effects.at(p.effect);
    effect_events.push_back({ EffectEvent::Type::hit,
                              EffectId{ p.effect },
                              effect.name,
                              { },
                              static_cast<float>(nx) + 0.5f,
                              static_cast<float>(ny) + 0.5f,
                              BodyId{ slot != 0 ? bodies[slot].id : 0 },
                              cell.material,
                              BodyId{ effect.by } });
    p.x = hx;
    p.y = hy;
    if (!p.def->on_hit.empty())
        plays.push_back({ p.def->on_hit, { hx, hy, p.vx, p.vy, BodyId{ p.by } } });
}

/// The trail (D2), every so many cells along the path.
void World::Impl::run_trail(detail::Projectile &p, int x, int y)
{
    const ProjectilePart &def = *p.def;
    for (std::size_t j = 0; j < def.trail.size(); ++j) {
        const EffectPart &part = def.trail[j];
        const auto every = static_cast<float>(std::max(1, part.every));
        p.trail[j] += 1;
        if (p.trail[j] < every)
            continue;
        p.trail[j] -= every;
        if (part.chance < 1 && effect_unit(p.effect) >= part.chance)
            continue;
        run_part(part.action, p.def, p.effect, static_cast<float>(x) + 0.5f,
                 static_cast<float>(y) + 0.5f, p.vx, p.vy);
    }
}

// ---- The API ----

void World::define_effect(std::string_view name, EffectDef def)
{
    if (name.empty())
        throw std::invalid_argument("mote::World::define_effect: an effect needs a name");
    Checker(d->compiled).parts(def.parts, false, "\"" + std::string(name) + "\" ");
    const auto shared = std::make_shared<const EffectDef>(std::move(def));
    const auto found = d->effect_defs.find(name);
    if (found != d->effect_defs.end()) {
        found->second = shared;
    } else {
        d->effect_defs.emplace(std::string(name), shared);
    }
}

const EffectDef *World::effect_def(std::string_view name) const
{
    const auto found = d->effect_defs.find(name);
    return found == d->effect_defs.end() ? nullptr : found->second.get();
}

std::vector<std::string> World::effect_names() const
{
    std::vector<std::string> names;
    names.reserve(d->effect_defs.size());
    for (const auto &[name, def] : d->effect_defs)
        names.push_back(name);
    return names;
}

EffectId World::play(std::string_view name, const PlayAt &at)
{
    if (!std::isfinite(at.x) || !std::isfinite(at.y) || !std::isfinite(at.vx)
        || !std::isfinite(at.vy)) {
        throw std::invalid_argument("mote::World::play: needs a finite place and velocity");
    }
    return d->start_effect({ std::string(name), at });
}

bool World::stop_effect(EffectId id)
{
    const auto key = static_cast<std::uint32_t>(id);
    const auto found = d->effects.find(key);
    if (found == d->effects.end())
        return false;
    for (const detail::EffectLight &l : found->second.lights)
        d->drop_light(l.light);
    d->effects.erase(found);
    std::erase_if(d->projectiles, [&](const detail::Projectile &p) {
        if (p.effect != key)
            return false;
        d->drop_light(p.light);
        return true;
    });
    return true;
}

std::optional<EffectState> World::effect(EffectId id) const
{
    const auto key = static_cast<std::uint32_t>(id);
    const auto found = d->effects.find(key);
    if (found == d->effects.end())
        return std::nullopt;
    const auto n = static_cast<std::size_t>(std::ranges::count_if(
            d->projectiles, [key](const detail::Projectile &p) { return p.effect == key; }));
    return state_of(found->second, n);
}

void World::for_each_effect(const std::function<void(EffectId, const EffectState &)> &f) const
{
    for (const auto &[id, effect] : d->effects) {
        const auto n = static_cast<std::size_t>(
                std::ranges::count_if(d->projectiles, [key = id](const detail::Projectile &p) {
                    return p.effect == key;
                }));
        f(EffectId{ id }, state_of(effect, n));
    }
}

std::optional<std::vector<ProjectileState>> World::projectiles(EffectId id) const
{
    const auto key = static_cast<std::uint32_t>(id);
    if (!d->effects.contains(key))
        return std::nullopt;
    std::vector<ProjectileState> out;
    for (const detail::Projectile &p : d->projectiles) {
        if (p.effect == key)
            out.push_back({ p.x, p.y, p.vx, p.vy, p.age });
    }
    return out;
}

std::size_t World::effect_count() const noexcept
{
    return d->effects.size();
}

std::size_t World::projectile_count() const noexcept
{
    return d->projectiles.size();
}

std::span<const EffectEvent> World::effect_events() const noexcept
{
    return d->effect_events;
}

} // namespace mote
