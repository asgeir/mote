#include <mote/materials.h>

#include "world/cell.h"
#include "world/compiled_materials.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace mote {

namespace detail {

int pattern_index(char c) noexcept
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'z')
        return c - 'a' + 10;
    return -1;
}

Colour flame_colour(const Flame &flame, float t) noexcept
{
    const std::vector<Colour> &c = flame.colours;
    if (c.empty())
        return { };
    const float at = std::clamp(t, 0.0f, 1.0f) * static_cast<float>(c.size() - 1);
    const auto i = std::min(static_cast<std::size_t>(at), c.size() - 1);
    const std::size_t j = std::min(i + 1, c.size() - 1);
    const float f = at - static_cast<float>(i);
    return { c[i].r + (c[j].r - c[i].r) * f, c[i].g + (c[j].g - c[i].g) * f,
             c[i].b + (c[j].b - c[i].b) * f };
}

float flame_mean(const Flame &flame) noexcept
{
    // Sampled finely along the colours, so it is the mean over a cell's life (D4).
    constexpr int samples = 64;
    float sum = 0;
    for (int k = 0; k < samples; ++k)
        sum += luminance(flame_colour(flame, (static_cast<float>(k) + 0.5f) / samples));
    return sum / samples;
}

} // namespace detail

namespace {

/// Design 0023's fields: the pattern's rows of one length, its indices among the colours,
/// and the numbers in their ranges.
void check_surface(const MaterialDef &material)
{
    // Written so that NaN fails: a comparison with NaN is false.
    const auto within = [](float v, float least, float most) { return v >= least && v <= most; };
    const auto fail = [&](const std::string &what) {
        throw std::invalid_argument("mote::Materials: \"" + material.name + "\"'s " + what);
    };
    for (const std::string &row : material.pattern) {
        if (row.empty() || row.size() != material.pattern.front().size())
            fail("pattern needs rows of one length, none empty");
        for (const char c : row) {
            const int i = detail::pattern_index(c);
            if (i < 0 || static_cast<std::size_t>(i) >= material.colours.size())
                fail("pattern names a colour it doesn't have: '" + std::string(1, c) + "'");
        }
    }
    if (!material.heights.empty() && material.heights.size() != material.colours.size())
        fail("heights need one for each colour");
    for (const float h : material.heights) {
        if (!within(h, 0, 1))
            fail("heights must be from 0 to 1");
    }
    if (!within(material.relief, 0, 1))
        fail("relief must be from 0 to 1");
    constexpr int deepest = 4;
    if (material.bevel > deepest || material.rim.top.depth > deepest
        || material.rim.side.depth > deepest || material.rim.bottom.depth > deepest) {
        fail("bevel and rims must be at most 4 cells deep");
    }
    for (const Rim *rim : { &material.rim.top, &material.rim.side, &material.rim.bottom }) {
        const Colour &t = rim->tint;
        if (!(t.r >= 0 && t.g >= 0 && t.b >= 0 && std::isfinite(t.r) && std::isfinite(t.g)
              && std::isfinite(t.b))) {
            fail("rims' tints must be finite and 0 or more");
        }
    }
}

/// Design 0027, D6: a flame's colours, two or more, finite and not negative, and a lifetime
/// to go along them by.
void check_flame(const MaterialDef &material)
{
    if (!material.flame)
        return;
    const auto fail = [&](const std::string &what) {
        throw std::invalid_argument("mote::Materials: \"" + material.name + "\"'s flame " + what);
    };
    if (material.flame->colours.size() < 2)
        fail("needs two colours or more");
    for (const Colour &c : material.flame->colours) {
        if (!(c.r >= 0 && c.g >= 0 && c.b >= 0 && std::isfinite(c.r) && std::isfinite(c.g)
              && std::isfinite(c.b))) {
            fail("colours must be finite and 0 or more");
        }
    }
    if (material.lifetime == 0)
        fail("needs a lifetime");
}

} // namespace

Materials::Materials()
{
    m_materials.push_back({ .name = "air",
                            .state = State::gas,
                            .density = 0.001f,
                            .colours = { rgb(18, 18, 24) } });
}

namespace {

/// What a material's surface does to what touches it: its covering, its friction, and its
/// hardness against an explosion (design 0040, D4). Written so that NaN fails each.
void check_contact(const MaterialDef &material)
{
    const auto within = [](float v, float least, float most) { return v >= least && v <= most; };
    if (!within(material.covering, 0, 1)) {
        throw std::invalid_argument("mote::Materials: \"" + material.name
                                    + "\"'s covering must be from 0 to 1");
    }
    if (!within(material.friction, 0, 1)) {
        throw std::invalid_argument("mote::Materials: \"" + material.name
                                    + "\"'s friction must be from 0 to 1");
    }
    if (!(material.hardness >= 0)) {
        throw std::invalid_argument("mote::Materials: \"" + material.name
                                    + "\"'s hardness must be 0 or more");
    }
}

} // namespace

namespace {

/// Its heat (design 0080): a conduction from 0 to 1, temperatures a cell can have, changes
/// that name what they become, and a temperature to hold. Written so that NaN fails each.
void check_thermal(const MaterialDef &material)
{
    const auto fail = [&](const std::string &what) {
        throw std::invalid_argument("mote::Materials: \"" + material.name + "\"'s " + what);
    };
    const auto within = [](float v, float least, float most) { return v >= least && v <= most; };
    const auto warm = [&](float t) { return within(t, absolute_zero, hottest); };
    if (material.conduction && !within(*material.conduction, 0, 1))
        fail("conduction must be from 0 to 1");
    if (material.temperature && !warm(*material.temperature))
        fail("temperature must be from -273.15 to 100000");
    for (const auto &[change, name] :
         { std::pair{ &material.melts, "melts" }, std::pair{ &material.freezes, "freezes" },
           std::pair{ &material.ignites, "ignites" } }) {
        if (!change->has_value())
            continue;
        if (!warm((*change)->at))
            fail(std::string(name) + " must be at a temperature from -273.15 to 100000");
        if ((*change)->becomes.empty())
            fail(std::string(name) + " must name what it becomes");
    }
    if (material.melts && material.freezes && !(material.freezes->at < material.melts->at))
        fail("freezes must be at a lower temperature than it melts");
    if (material.hold && !material.temperature)
        fail("hold needs a temperature to hold");
}

/// A liquid's yield, stickiness and bursts (design 0080, D5, D7, D9).
void check_ooze(const MaterialDef &material)
{
    const auto fail = [&](const std::string &what) {
        throw std::invalid_argument("mote::Materials: \"" + material.name + "\"'s " + what);
    };
    const auto within = [](float v, float least, float most) { return v >= least && v <= most; };
    const bool thick = material.yield || material.hot || material.cold || material.stickiness != 0
            || material.bursts != 0;
    if (!thick)
        return;
    if (material.state != State::liquid || !material.yield)
        fail("yield, stickiness, hot, cold and bursts are for a liquid with a yield");
    const auto check = [&](float yield, float stickiness) {
        if (!within(yield, 1, static_cast<float>(detail::max_move)))
            fail("yield must be from 1 to 32 cells");
        if (!within(stickiness, 0, 1))
            fail("stickiness must be from 0 to 1");
    };
    check(material.yield.value_or(0), material.stickiness);
    if (material.hot.has_value() != material.cold.has_value())
        fail("hot and cold go together");
    if (material.hot && material.cold) {
        const Thickness &hot = *material.hot;
        const Thickness &cold = *material.cold;
        check(hot.yield, hot.stickiness);
        check(cold.yield, cold.stickiness);
        if (!within(cold.at, absolute_zero, hottest) || !within(hot.at, absolute_zero, hottest)
            || !(cold.at < hot.at)) {
            fail("hot must be at a higher temperature than cold, both from -273.15 to 100000");
        }
    }
    if (!within(material.bursts, 0, 1))
        fail("bursts must be from 0 to 1");
}

} // namespace

namespace {

/// What add() and replace() check of a material's values (design 0067, D1). Throws
/// std::invalid_argument naming the material.
void check_material(const MaterialDef &material)
{
    if (material.colours.empty())
        throw std::invalid_argument("mote::Materials: \"" + material.name + "\" has no colours");
    const auto finite_non_negative = [](float v) { return std::isfinite(v) && v >= 0; };
    const Colour &glow = material.glow;
    if (!finite_non_negative(glow.r) || !finite_non_negative(glow.g)
        || !finite_non_negative(glow.b)) {
        throw std::invalid_argument("mote::Materials: \"" + material.name
                                    + "\"'s glow must be finite and 0 or more");
    }
    // Written so that NaN fails each: a comparison with NaN is false.
    const auto within = [](float v, float least, float most) { return v >= least && v <= most; };
    if (material.clarity && !within(*material.clarity, 0, 1)) {
        throw std::invalid_argument("mote::Materials: \"" + material.name
                                    + "\"'s clarity must be from 0 to 1");
    }
    if ((material.rise && !within(*material.rise, 0, 1))
        || (material.drift && !within(*material.drift, 0, 1))) {
        throw std::invalid_argument("mote::Materials: \"" + material.name
                                    + "\"'s rise and drift must be from 0 to 1");
    }
    if (material.haze && !within(*material.haze, 0, 1)) {
        throw std::invalid_argument("mote::Materials: \"" + material.name
                                    + "\"'s haze must be from 0 to 1");
    }
    // Not 0: a cell that never ages would keep its chunk awake for ever.
    const bool ages = material.ageing > 0 && material.ageing <= 1; // NaN fails
    if (!ages) {
        throw std::invalid_argument("mote::Materials: \"" + material.name
                                    + "\"'s ageing must be above 0 and at most 1");
    }
    check_contact(material);
    const Flicker &f = material.flicker;
    if (!within(f.amount, 0, 1) || !finite_non_negative(f.rate)
        || !within(f.size, 1, std::numeric_limits<float>::max())) {
        throw std::invalid_argument("mote::Materials: \"" + material.name
                                    + "\"'s flicker needs an amount from 0 to 1, a rate of 0 "
                                      "or more and a size of 1 or more");
    }
    check_surface(material);
    if (material.emits
        && (!within(material.emits->chance, 0, 1) || !std::isfinite(material.emits->vx)
            || !std::isfinite(material.emits->vy) || !within(material.emits->spread, 0, 1e6f))) {
        throw std::invalid_argument("mote::Materials: \"" + material.name
                                    + "\"'s emits needs a chance from 0 to 1, and finite speeds");
    }
    if (!std::isfinite(material.heat)) {
        throw std::invalid_argument("mote::Materials: \"" + material.name
                                    + "\"'s heat must be finite");
    }
    check_flame(material);
    check_thermal(material);
    check_ooze(material);
}

} // namespace

MaterialId Materials::add(MaterialDef material)
{
    if (contains(material.name)) {
        throw std::invalid_argument("mote::Materials: \"" + material.name
                                    + "\" is already a material");
    }
    check_material(material);
    if (m_materials.size() >= 0xffff)
        throw std::length_error("mote::Materials: too many materials");
    m_materials.push_back(std::move(material));
    return static_cast<MaterialId>(m_materials.size() - 1);
}

void Materials::replace(MaterialDef material)
{
    if (material.name == "air") {
        throw std::invalid_argument(
                "mote::Materials: air can't be replaced: the engine treats it as the empty cell");
    }
    const MaterialId id = this->id(material.name); // std::out_of_range if it isn't there
    check_material(material);
    m_materials[id] = std::move(material);
}

void Materials::add(Reaction reaction)
{
    m_reactions.push_back(std::move(reaction));
}

CoatingId Materials::add_coating(CoatingDef coating)
{
    const auto fail = [&](const std::string &what) {
        throw std::invalid_argument("mote::Materials: coating \"" + coating.name + "\" " + what);
    };
    if (coating.name.empty() || coating.name == "none" || contains_coating(coating.name))
        fail("needs a name of its own, not \"none\"");
    if (coating.colours.empty())
        fail("has no colours");
    if (coating.most < 1 || coating.most > 7)
        fail("needs a most from 1 to 7");
    // Written so that NaN fails: a comparison with NaN is false.
    const auto within = [](float v, float least, float most) { return v >= least && v <= most; };
    if (!within(coating.growth, 0, 1))
        fail("needs a growth from 0 to 1");
    const auto finite_non_negative = [](float v) { return std::isfinite(v) && v >= 0; };
    const Colour &g = coating.glow;
    if (!finite_non_negative(g.r) || !finite_non_negative(g.g) || !finite_non_negative(g.b))
        fail("needs a glow finite and 0 or more");
    if (m_coatings.size() >= max_coatings)
        throw std::length_error("mote::Materials: at most 7 coatings");
    m_coatings.push_back(std::move(coating));
    return static_cast<CoatingId>(m_coatings.size());
}

void Materials::add(CoatingReaction reaction)
{
    m_coating_reactions.push_back(std::move(reaction));
}

namespace {

/// What add_particle() and replace_particle() check of a particle's values (design 0067,
/// D2). Throws std::invalid_argument naming the particle.
void check_particle(const ParticleDef &particle)
{
    const auto fail = [&](const std::string &what) {
        throw std::invalid_argument("mote::Materials: particle \"" + particle.name + "\" " + what);
    };
    if (particle.colours.empty())
        fail("has no colours");
    // Written so that NaN fails: a comparison with NaN is false.
    const auto within = [](float v, float least, float most) { return v >= least && v <= most; };
    if (!within(particle.drag, 0, 1) || !within(particle.wind, 0, 1)
        || !within(particle.bounce, 0, 1) || !within(particle.friction, 0, 1)
        || !std::isfinite(particle.gravity)) {
        fail("needs a drag, wind, bounce and friction from 0 to 1, and a finite gravity");
    }
    const Colour &g = particle.glow;
    if (!within(g.r, 0, std::numeric_limits<float>::max())
        || !within(g.g, 0, std::numeric_limits<float>::max())
        || !within(g.b, 0, std::numeric_limits<float>::max())) {
        fail("needs a glow finite and 0 or more");
    }
    // As a material's: a size of 0 divides by 0 where the patches are found.
    const Flicker &f = particle.flicker;
    if (!within(f.amount, 0, 1) || !within(f.rate, 0, std::numeric_limits<float>::max())
        || !within(f.size, 1, std::numeric_limits<float>::max())) {
        fail("needs a flicker with an amount from 0 to 1, a rate of 0 or more and a size of 1 "
             "or more");
    }
}

} // namespace

ParticleId Materials::add_particle(ParticleDef particle)
{
    const auto fail = [&](const std::string &what) {
        throw std::invalid_argument("mote::Materials: particle \"" + particle.name + "\" " + what);
    };
    if (particle.name.empty() || contains_particle(particle.name))
        fail("needs a name of its own");
    check_particle(particle);
    if (m_particles.size() >= 0xffff)
        throw std::length_error("mote::Materials: too many particles");
    m_particles.push_back(std::move(particle));
    return static_cast<ParticleId>(m_particles.size() - 1);
}

void Materials::replace_particle(ParticleDef particle)
{
    const ParticleId id = this->particle(particle.name); // std::out_of_range if it isn't there
    check_particle(particle);
    m_particles[id] = std::move(particle);
}

ParticleId Materials::particle(std::string_view name) const
{
    for (std::size_t i = 0; i < m_particles.size(); ++i) {
        if (m_particles[i].name == name)
            return static_cast<ParticleId>(i);
    }
    throw std::out_of_range("mote::Materials: no particle \"" + std::string(name) + "\"");
}

bool Materials::contains_particle(std::string_view name) const noexcept
{
    return std::ranges::any_of(
            m_particles, [name](const ParticleDef &particle) { return particle.name == name; });
}

CoatingId Materials::coating(std::string_view name) const
{
    for (std::size_t i = 0; i < m_coatings.size(); ++i) {
        if (m_coatings[i].name == name)
            return static_cast<CoatingId>(i + 1);
    }
    throw std::out_of_range("mote::Materials: no coating \"" + std::string(name) + "\"");
}

bool Materials::contains_coating(std::string_view name) const noexcept
{
    return std::ranges::any_of(m_coatings,
                               [name](const CoatingDef &coating) { return coating.name == name; });
}

bool Materials::contains(std::string_view name) const noexcept
{
    return std::ranges::any_of(
            m_materials, [name](const MaterialDef &material) { return material.name == name; });
}

MaterialId Materials::id(std::string_view name) const
{
    for (std::size_t i = 0; i < m_materials.size(); ++i) {
        if (m_materials[i].name == name)
            return static_cast<MaterialId>(i);
    }
    throw std::out_of_range("mote::Materials: no material \"" + std::string(name) + "\"");
}

const MaterialDef &Materials::operator[](MaterialId id) const
{
    if (id >= m_materials.size())
        throw std::out_of_range("mote::Materials: no material " + std::to_string(id));
    return m_materials[id];
}

namespace detail {

namespace {

/// The fraction of light a cell passes on (design 0020, D4): by default, light passes
/// through gases and liquids.
/// The mean of `colours`, each part from 0 to 1, as the cell image holds them: a
/// covering's colour (design 0031, D6).
Colour mean_colour(const std::vector<std::uint32_t> &colours) noexcept
{
    if (colours.empty())
        return { };
    Colour sum{ };
    for (const std::uint32_t c : colours) {
        sum.r += static_cast<float>(c & 0xffU);
        sum.g += static_cast<float>((c >> 8) & 0xffU);
        sum.b += static_cast<float>((c >> 16) & 0xffU);
    }
    const float n = 255.0f * static_cast<float>(colours.size());
    return { sum.r / n, sum.g / n, sum.b / n };
}

/// Whether `moving` may move sideways into a cell of `target`. A liquid moves into lighter
/// liquids and gases, air included, as design 0003 says, so water under oil levels out
/// rather than resting in heaps (design 0028, implementation notes); a gas into heavier
/// gases.
bool spreads(const MaterialDef &moving, const MaterialDef &target) noexcept
{
    if (moving.state == State::gas)
        return target.state == State::gas && moving.density < target.density;
    return (target.state == State::gas || target.state == State::liquid)
            && moving.density > target.density;
}

float clarity_of(const MaterialDef &def) noexcept
{
    if (def.clarity)
        return *def.clarity;
    if (def.state == State::gas)
        return 1;
    if (def.state == State::liquid)
        return 0.9f;
    return 0;
}

/// How much light a cell scatters back (design 0021, D4): the air a little, and smoke
/// and steam, which dim light, more.
float haze_of(const MaterialDef &def, float clarity) noexcept
{
    if (def.haze)
        return *def.haze;
    if (def.state == State::gas)
        return clarity < 1 ? 0.3f : 0.08f;
    if (def.state == State::liquid)
        return 0.1f;
    return 0;
}

/// The chance a tick a gas rises (design 0022, D4): the lighter than air, the more
/// readily.
float rise_of(const MaterialDef &def, float air) noexcept
{
    if (def.rise)
        return *def.rise;
    if (def.state != State::gas || !(air > 0))
        return 1;
    return std::clamp(1 - def.density / air, 0.2f, 1.0f);
}

Surface surface_of(const MaterialDef &def)
{
    Surface s;
    if (!def.pattern.empty()) {
        s.width = static_cast<int>(def.pattern.front().size());
        s.height = static_cast<int>(def.pattern.size());
        for (const std::string &row : def.pattern) {
            for (const char c : row)
                s.pattern.push_back(static_cast<std::uint8_t>(pattern_index(c)));
        }
    }
    s.heights = def.heights.empty() ? std::vector<float>(def.colours.size(), 1.0f) : def.heights;
    s.relief = def.relief;
    s.bevel = def.bevel;
    s.rim = def.rim;
    s.rimmed = def.rim.top.depth > 0 || def.rim.side.depth > 0 || def.rim.bottom.depth > 0;
    s.reach = std::max({ s.bevel, static_cast<int>(def.rim.top.depth),
                         static_cast<int>(def.rim.side.depth),
                         static_cast<int>(def.rim.bottom.depth) });
    return s;
}

/// A material's heat, with the names of what it becomes resolved (design 0080).
Thermal thermal_of(const MaterialDef &def, const Materials &materials)
{
    Thermal t;
    float by_state = 0.1f;
    switch (def.state) {
    case State::solid:
        break;
    case State::powder:
        by_state = 0.05f;
        break;
    case State::liquid:
        by_state = 0.2f;
        break;
    case State::gas:
        by_state = 0.05f;
        break;
    }
    t.conduction = def.conduction.value_or(by_state);
    t.made_hot = def.temperature.has_value();
    t.temperature = def.temperature.value_or(0.0f);
    if (def.melts) {
        t.melts_at = def.melts->at;
        t.melts_to = materials.id(def.melts->becomes);
    }
    if (def.freezes) {
        t.freezes_at = def.freezes->at;
        t.freezes_to = materials.id(def.freezes->becomes);
    }
    if (def.ignites) {
        t.ignites_at = def.ignites->at;
        t.ignites_to = materials.id(def.ignites->becomes);
    }
    t.hold = def.hold;
    t.glows_when_hot = def.glows_when_hot;
    t.gas = def.state == State::gas;
    t.insulated = def.yield.has_value();
    t.changes = !def.hold && (def.melts || def.freezes || def.ignites);
    return t;
}

/// A liquid's yield and the rest, with names resolved (design 0080, D5, D7). Without hot
/// and cold, its yield and stickiness at every temperature.
Ooze ooze_of(const MaterialDef &def, const Materials &materials)
{
    Ooze o;
    if (!def.yield)
        return o;
    o.thick = true;
    const Thickness same{ .at = 0, .yield = *def.yield, .stickiness = def.stickiness };
    const Thickness hot = def.hot.value_or(same);
    const Thickness cold = def.cold.value_or(same);
    o.hot_at = hot.at; // both 0 without them, where hot and cold are the same
    o.cold_at = cold.at;
    o.hot_yield = hot.yield;
    o.cold_yield = cold.yield;
    o.hot_stickiness = hot.stickiness;
    o.cold_stickiness = cold.stickiness;
    o.bursts = def.bursts;
    o.bursts_gas = materials.id(def.bursts_gas);
    if (materials[o.bursts_gas].state != State::gas) {
        throw std::invalid_argument("mote::Materials: \"" + def.name + "\"'s bursts_gas \""
                                    + def.bursts_gas + "\" isn't a gas");
    }
    return o;
}

} // namespace

CompiledMaterials::CompiledMaterials(const Materials &materials)
    : m_count(materials.size()),
      m_defs(materials.all()),
      m_sinks(m_count * m_count),
      m_rises(m_count * m_count),
      m_spreads(m_count * m_count),
      m_rules(m_count)
{
    for (const MaterialDef &def : m_defs) {
        m_becomes.push_back(materials.id(def.becomes));
        const float clarity = clarity_of(def);
        m_clarity.push_back(clarity);
        m_glows.push_back(def.glow.r > 0 || def.glow.g > 0 || def.glow.b > 0 ? 1 : 0);
        m_haze.push_back(haze_of(def, clarity));
        m_rise.push_back(rise_of(def, m_defs.front().density));
        m_drift.push_back(def.drift.value_or(0.3f));
        m_surfaces.push_back(surface_of(def));
        m_reach = std::max(m_reach, m_surfaces.back().reach);
        m_relief = m_relief || def.relief > 0;
        m_flame_mean.push_back(def.flame ? detail::flame_mean(*def.flame) : 0.0f);
        m_covering.push_back(def.covering);
        m_cover_colour.push_back(mean_colour(def.colours));
        m_covers = m_covers || def.covering > 0;
        const bool cloud = def.state == State::gas && def.covering > 0 && !def.flame;
        m_clouds.push_back(cloud ? 1 : 0);
        m_clouding = m_clouding || cloud;
        m_flaming = m_flaming || def.flame.has_value();
        m_thermal.push_back(thermal_of(def, materials));
        m_ooze.push_back(ooze_of(def, materials));
    }
    for (std::size_t m = 0; m < m_count; ++m) {
        for (std::size_t t = 0; t < m_count; ++t) {
            if (m == t || m_defs[t].state == State::solid)
                continue;
            const float mine = m_defs[m].density;
            const float theirs = m_defs[t].density;
            m_sinks[m * m_count + t] = mine > theirs;
            m_rises[m * m_count + t] = mine < theirs;
            m_spreads[m * m_count + t] = spreads(m_defs[m], m_defs[t]);
        }
    }
    const auto resolve = [&](const std::string &name) {
        return name.empty() ? unchanged : materials.id(name);
    };
    for (const Reaction &reaction : materials.reactions()) {
        m_rules[materials.id(reaction.material)].push_back(
                { materials.id(reaction.neighbour), resolve(reaction.material_becomes),
                  resolve(reaction.neighbour_becomes), reaction.probability });
    }
    compile_coatings(materials);
    compile_particles(materials);
}

/// Visual particles (design 0025): what each material emits, by id, and its heat.
void CompiledMaterials::compile_particles(const Materials &materials)
{
    for (const MaterialDef &def : m_defs) {
        m_heat.push_back(def.heat);
        m_blocks_wind.push_back(def.state == State::solid || def.state == State::powder ? 1 : 0);
        Emitting e;
        if (def.emits) {
            e = { .particle = materials.particle(def.emits->particle),
                  .chance = def.emits->chance,
                  .open = def.emits->open,
                  .vx = def.emits->vx,
                  .vy = def.emits->vy,
                  .spread = def.emits->spread };
            m_emitting = true;
        }
        m_emits.push_back(e);
        m_hot = m_hot || def.heat != 0;
    }
    m_particles = materials.particles();
}

/// The coatings and their reactions, with names resolved (design 0024).
void CompiledMaterials::compile_coatings(const Materials &materials)
{
    const auto resolve = [&](const std::string &name) {
        return name.empty() ? unchanged : materials.id(name);
    };
    const auto becomes = [&](const std::string &name) -> std::uint8_t {
        if (name.empty())
            return Coating::kept;
        if (name == "none")
            return 0;
        return materials.coating(name);
    };
    for (const CoatingDef &def : materials.coatings()) {
        Coating c{ .colours = def.colours,
                   .grows_on = std::vector<std::uint8_t>(m_count),
                   .growth = def.growth,
                   .most = def.most,
                   .glow = def.glow,
                   .glows = def.glow.r > 0 || def.glow.g > 0 || def.glow.b > 0,
                   .rules = { } };
        for (const std::string &name : def.grows_on)
            c.grows_on[materials.id(name)] = 1;
        m_coating_glows = m_coating_glows || c.glows;
        m_coatings.push_back(std::move(c));
    }
    for (const CoatingReaction &reaction : materials.coating_reactions()) {
        m_coatings[materials.coating(reaction.coating) - 1U].rules.push_back(
                { materials.id(reaction.neighbour), becomes(reaction.coating_becomes),
                  resolve(reaction.neighbour_becomes), reaction.probability });
    }
}

} // namespace detail

namespace {

/// Design 0027, D2: fire is drawn as one body, pale yellow when young, through orange and
/// red to nothing as it dies.
Flame fire_flame()
{
    return { .colours = { { 3, 2.6f, 1.6f },
                          { 2.4f, 1.3f, 0.35f },
                          { 1.6f, 0.5f, 0.1f },
                          { 0.7f, 0.12f, 0.03f },
                          { 0.15f, 0.02f, 0.01f } } };
}

/// The standard materials' reactions: what burns, what puts fire out, and what acid eats.
void add_reactions(Materials &m)
{
    // Fire spreads into what burns. Wood smoulders as embers, which spread through it and
    // give off flames; slowly, so a block of wood burns for the better part of a minute
    // (design 0035, D4). What burns gives off the smoke, not the fire, so a fire's smoke
    // is as much as its fuel's (design 0037, D4).
    m.add({ .material = "wood",
            .neighbour = "fire",
            .material_becomes = "embers",
            .probability = 0.05f });
    m.add({ .material = "wood",
            .neighbour = "embers",
            .material_becomes = "embers",
            .probability = 0.008f });
    m.add({ .material = "embers",
            .neighbour = "air",
            .neighbour_becomes = "fire",
            .probability = 0.05f });
    m.add({ .material = "embers",
            .neighbour = "air",
            .neighbour_becomes = "smoke",
            .probability = 0.03f });
    m.add({ .material = "embers",
            .neighbour = "water",
            .material_becomes = "smoke",
            .probability = 0.3f });
    // Oil burns as burning oil, which floats on it and burns at the pool's surface, giving
    // off flames, so a pool burns down steadily from its top (design 0035, D3).
    m.add({ .material = "oil",
            .neighbour = "fire",
            .material_becomes = "burning oil",
            .probability = 0.12f });
    m.add({ .material = "oil",
            .neighbour = "burning oil",
            .material_becomes = "burning oil",
            .probability = 0.01f });
    m.add({ .material = "burning oil",
            .neighbour = "air",
            .neighbour_becomes = "fire",
            .probability = 0.1f });
    m.add({ .material = "burning oil",
            .neighbour = "air",
            .neighbour_becomes = "smoke",
            .probability = 0.03f });
    // Water puts fire out, at once (D2).
    m.add({ .material = "fire",
            .neighbour = "water",
            .material_becomes = "steam",
            .probability = 1 });
    // Acid eats stone and wood, and is used up doing it.
    m.add({ .material = "acid",
            .neighbour = "stone",
            .material_becomes = "air",
            .neighbour_becomes = "air",
            .probability = 0.03f });
    m.add({ .material = "acid",
            .neighbour = "wood",
            .material_becomes = "air",
            .neighbour_becomes = "air",
            .probability = 0.06f });
}

/// The standard table's smoke and steam, after its other materials.
void add_gases(Materials &m)
{
    m.add({ .name = "smoke",
            .state = State::gas,
            .density = 0.0006f,
            // Design 0027, D5: neutral, apart from the flame; design 0037, D5: light enough
            // to see against dark air.
            .colours = { rgb(84, 84, 86), rgb(96, 96, 98), rgb(74, 74, 76) },
            // Design 0037, D1: it spreads only under a ceiling, which a gas waiting to rise
            // doesn't, so a puff keeps together (design 0035, D5).
            .spread = 4,
            // Design 0037, D2: about 8 seconds.
            .lifetime = 200,
            .lifetime_variation = 55,
            .ageing = 0.4f,
            .clarity = 0.85f,
            .covering = 0.6f, // a cloud, not specks (design 0031, D4)
            .rise = 0.5f, // it billows (design 0022, D4)
            .drift = 0.6f });
    m.add({ .name = "steam",
            .state = State::gas,
            .density = 0.0005f,
            .colours = { rgb(200, 206, 214), rgb(186, 194, 204) },
            .spread = 4, // as smoke (design 0037, D1)
            // Design 0037, D3: about 15 seconds, so it fills the top of a room before it
            // rains back down.
            .lifetime = 200,
            .lifetime_variation = 55,
            .ageing = 0.25f,
            .becomes = "water",
            .clarity = 0.85f,
            .covering = 0.5f,
            .rise = 0.9f, // steadily, so a puff keeps together (design 0035, D5)
            .drift = 0.4f,
            .temperature = 100 }); // design 0080, D8
}

/// Oil that has caught (design 0035, D3): a liquid lighter than oil, so it rises to the
/// top of the pool and burns there, giving off flames, where fire, a gas, would leave the
/// pool. After its standard materials, so theirs keep their ids.
void add_burning_oil(Materials &m)
{
    m.add({ .name = "burning oil",
            .state = State::liquid,
            .density = 0.78f,
            .colours = { rgb(200, 90, 30), rgb(230, 130, 40), rgb(170, 70, 25) },
            .spread = 9,
            .lifetime = 180,
            .lifetime_variation = 60,
            .becomes = "smoke",
            .glow = { 0.7f, 0.28f, 0.06f },
            .flicker = { .amount = 0.3f, .rate = 3, .size = 2 },
            .emits = Emits{ .particle = "spark", .chance = 0.1f, .vy = -4, .spread = 3 },
            .heat = 0.5f,
            // Design 0080, D8: hot, lighting by its own glow rather than its heat's.
            .temperature = 600,
            .glows_when_hot = false });
}

/// Lava, its crust and the rock it sets into (design 0080, D5 to D7). After the other
/// standard materials, so theirs keep their ids.
void add_lava(Materials &m)
{
    // Thicker than honey: it holds a lobe a cell or two deep when hot, and stiffens as it
    // cools, clinging to what it runs over. Its own glow is its heat's (D4).
    m.add({ .name = "lava",
            .state = State::liquid,
            .density = 2.6f,
            .colours = { rgb(150, 50, 20), rgb(170, 64, 24), rgb(130, 40, 18) },
            .spread = 10,
            .clarity = 0,
            .heat = 0.6f,
            .conduction = 0.002f,
            .temperature = 1150,
            .freezes = Change{ .at = 700, .becomes = "lava crust" },
            .yield = 1.5f,
            .stickiness = 0.75f,
            .hot = Thickness{ .at = 1100, .yield = 1.5f, .stickiness = 0.75f },
            .cold = Thickness{ .at = 750, .yield = 5, .stickiness = 0.95f },
            .bursts = 0.01f,
            .bursts_gas = "smoke" });
    // Its surface, set into loose dark blocks that ride on the flow beneath (D6). Lighter
    // than lava, so it floats; lava hot enough melts it again.
    m.add({ .name = "lava crust",
            .state = State::powder,
            .density = 2.3f,
            .colours = { rgb(52, 44, 40), rgb(40, 35, 33), rgb(62, 52, 46), rgb(34, 30, 29) },
            .friction = 0.2f,
            .hardness = 8,
            .conduction = 0.008f,
            .melts = Change{ .at = 1000, .becomes = "lava" },
            .freezes = Change{ .at = 300, .becomes = "basalt" } });
    m.add({ .name = "basalt",
            .state = State::solid,
            .density = 2.8f,
            .colours = { rgb(60, 58, 60), rgb(50, 48, 51), rgb(68, 65, 66), rgb(44, 43, 46) },
            .heights = { 0.7f, 0.5f, 1, 0.45f },
            .relief = 0.35f,
            .hardness = 20,
            .conduction = 0.01f,
            .melts = Change{ .at = 1200, .becomes = "lava" } });
    // Water that meets lava boils, and quenches the lava there into crust (design 0080,
    // D10).
    m.add({ .material = "lava",
            .neighbour = "water",
            .material_becomes = "lava crust",
            .neighbour_becomes = "steam",
            .probability = 0.05f });
    // Rock conducts heat poorly, and melts hotter than lava is made ("The standard
    // materials").
    MaterialDef stone = m[m.id("stone")];
    stone.conduction = 0.01f;
    stone.melts = Change{ .at = 1200, .becomes = "lava" };
    m.replace(std::move(stone));
}

} // namespace

Materials standard_materials()
{
    Materials m;
    // Design 0025, D10: sparks, thrown up by fire and embers. They glow, rise on the heat,
    // swirl in the wind and bounce off what they meet.
    m.add_particle({ .name = "spark",
                     .colours = { rgb(255, 200, 90), rgb(255, 150, 50), rgb(255, 230, 140) },
                     .life = 30,
                     .life_variation = 40,
                     .gravity = -0.15f,
                     .drag = 0.03f,
                     .wind = 1,
                     .touch = Touch::bounce,
                     .bounce = 0.3f,
                     .friction = 0.5f,
                     .glow = { 0.5f, 0.25f, 0.06f },
                     .flicker = { .amount = 0.5f, .rate = 8, .size = 1 } });
    m.add({ .name = "sand",
            .state = State::powder,
            .density = 1.6f,
            .colours = { rgb(214, 184, 112), rgb(201, 170, 99), rgb(224, 196, 128),
                         rgb(190, 160, 95) },
            .friction = 0.1f,
            .hardness = 2 });
    m.add({ .name = "water",
            .state = State::liquid,
            .density = 1.0f,
            .colours = { rgb(46, 104, 196), rgb(52, 112, 204), rgb(42, 98, 188) },
            .spread = 15,
            .clarity = 0.95f,
            // Design 0031, D6: what is in it looks in it.
            .covering = 0.45f,
            // Design 0080: it carries heat better than rock or air, and boils.
            .conduction = 0.3f,
            .melts = Change{ .at = 100, .becomes = "steam" } });
    m.add({ .name = "oil",
            .state = State::liquid,
            .density = 0.8f,
            .colours = { rgb(70, 52, 30), rgb(78, 58, 34), rgb(64, 48, 28) },
            .spread = 9,
            .clarity = 0.5f,
            .covering = 0.7f });
    m.add({ .name = "stone",
            .state = State::solid,
            .density = 2.5f,
            .colours = { rgb(110, 110, 116), rgb(100, 100, 106), rgb(120, 118, 124),
                         rgb(94, 94, 100) },
            // Design 0023, D7: rough, worn lighter along its top and darker underneath.
            .heights = { 0.8f, 0.65f, 1, 0.55f },
            .relief = 0.3f,
            .rim = { .top = { .tint = { 1.15f, 1.15f, 1.12f }, .depth = 1 },
                     .bottom = { .tint = { 0.8f, 0.8f, 0.82f }, .depth = 1 } },
            .hardness = 20 });
    m.add({ .name = "wood",
            .state = State::solid,
            .density = 0.7f,
            .colours = { rgb(112, 76, 42), rgb(122, 84, 46), rgb(102, 70, 38) },
            .hardness = 5,
            .ignites = Change{ .at = 300, .becomes = "embers" } }); // design 0080, D8
    m.add({ .name = "acid",
            .state = State::liquid,
            .density = 1.1f,
            .colours = { rgb(110, 230, 70), rgb(96, 214, 60), rgb(124, 240, 84) },
            .spread = 12 });
    m.add({ .name = "fire",
            .state = State::gas,
            .density = 0.0004f,
            .colours = { rgb(255, 120, 20), rgb(255, 170, 40), rgb(240, 80, 20),
                         rgb(255, 210, 90) },
            .lifetime = 16,
            .lifetime_variation = 16,
            // Design 0037, D4: what burns gives off the smoke, so a brazier's flames don't
            // fill a room with it.
            .becomes = "air",
            // Design 0020: it lights what is round it, and wavers, dipping towards red;
            // design 0021, D5: in patches the size of a crowd's tile, so a flame wavers
            // as a whole. Design 0027, D4: more, and by its age.
            .glow = { 2.2f, 1.1f, 0.3f },
            .flicker = { .amount = 0.6f,
                         .colour = Colour{ 1.2f, 0.35f, 0.08f },
                         .rate = 6,
                         .size = 8 },
            // Design 0022, D4: a flame rises by chance, so it doesn't rise in step, and
            // doesn't spread sideways as it waits, so it stays a body of flame rather than
            // fraying into specks; it sways a little.
            .rise = 0.8f,
            .drift = 0.25f,
            // Design 0025: it throws sparks, and lifts the wind above it.
            .emits = Emits{ .particle = "spark", .chance = 0.3f, .vy = -6, .spread = 4 },
            .heat = 1,
            .flame = fire_flame(),
            // Design 0080, D8: hot, lighting by its flame rather than its heat. It passes
            // on little of it, so a brazier warms its alcove without making it glow
            // (implementation notes).
            .conduction = 0.01f,
            .temperature = 800,
            .glows_when_hot = false });
    // Wood that has caught: it stays put and burns down, giving off flames, where fire,
    // a gas, would rise off the wood before the fire could spread into it.
    m.add({ .name = "embers",
            .state = State::solid,
            .density = 0.7f,
            .colours = { rgb(220, 90, 30), rgb(250, 140, 40), rgb(180, 60, 20) },
            .lifetime = 150, // to 250 (design 0035, D4)
            .lifetime_variation = 100,
            .becomes = "smoke",
            .glow = { 0.7f, 0.28f, 0.06f },
            .flicker = { .amount = 0.3f, .rate = 3, .size = 2 },
            .emits = Emits{ .particle = "spark", .chance = 0.3f, .vy = -4, .spread = 3 },
            .heat = 0.5f,
            .hardness = 5,
            .temperature = 700, // design 0080, D8
            .glows_when_hot = false });
    add_gases(m);
    add_burning_oil(m);
    add_lava(m);
    add_reactions(m);
    return m;
}

} // namespace mote
