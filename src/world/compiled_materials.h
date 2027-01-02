#pragma once

#include <mote/materials.h>

#include <algorithm>
#include <cstdint>
#include <limits>
#include <vector>

namespace mote::detail {

/// A pattern's character as an index into the colours: `0` to `9`, then `a` to `z`; -1
/// for any other (design 0023, D1).
int pattern_index(char c) noexcept;

/// How far along its flame's colours a cell is, from 0 (young) to 1 (design 0027, D2): 0
/// while it has more than its material's lifetime left, then along them over its last
/// `lifetime` ticks.
inline float flame_age(std::uint8_t life, std::uint8_t lifetime) noexcept
{
    if (lifetime == 0 || life >= lifetime)
        return 0;
    return 1 - static_cast<float>(life) / static_cast<float>(lifetime);
}

/// A flame's colour at `t`, from 0 to 1: linear between its colours.
Colour flame_colour(const Flame &flame, float t) noexcept;

/// The mean luminance along a flame's colours.
float flame_mean(const Flame &flame) noexcept;

/// Rec. 709 luminance.
inline float luminance(const Colour &c) noexcept
{
    return 0.2126f * c.r + 0.7152f * c.g + 0.0722f * c.b;
}

/// How a material's cells are drawn beyond their colour (design 0023).
struct Surface
{
    int width = 0; ///< The pattern's, 0 for none.
    int height = 0;
    std::vector<std::uint8_t> pattern; ///< Row by row: indices into the colours.
    std::vector<float> heights; ///< One a colour.
    float relief = 0;
    int bevel = 0;
    Rims rim = { };
    bool rimmed = false; ///< Any rim has a depth.
    /// The deepest of its rims and bevel: how far from a face drawing must look.
    int reach = 0;
};

/// A coating, with names resolved (design 0024).
struct Coating
{
    struct Rule
    {
        MaterialId neighbour;
        std::uint8_t coating_becomes; ///< A coating, 0 for none, or `kept`.
        MaterialId neighbour_becomes; ///< Or CompiledMaterials::unchanged.
        float probability;
    };
    static constexpr std::uint8_t kept = 0xff;

    std::vector<std::uint32_t> colours;
    std::vector<std::uint8_t> grows_on; ///< One a material: 1 where it grows.
    float growth = 0;
    std::uint8_t most = 7;
    Colour glow = { };
    bool glows = false;
    std::vector<Rule> rules;
};

/// What a material emits (design 0025, D4), with its particle's id; none if `chance` is 0.
struct Emitting
{
    std::uint16_t particle = 0;
    float chance = 0;
    bool open = true;
    float vx = 0;
    float vy = 0;
    float spread = 0;
};

/// Below this, in degrees Celsius, nothing glows by its temperature; at `white_hot`, it is
/// white (design 0080, D4).
constexpr float red_hot = 500.0f;
constexpr float white_hot = 1500.0f;

/// How far from red hot to white hot a temperature is, from 0 to 1.
inline float hotness(float t) noexcept
{
    return std::clamp((t - red_hot) / (white_hot - red_hot), 0.0f, 1.0f);
}

/// The hue of a hot thing, from 0 to 1 a channel: dull red through orange and yellow to
/// white as it gets hotter.
inline Colour hot_hue(float hot) noexcept
{
    return { 1.0f, std::clamp(1.6f * hot - 0.25f, 0.0f, 1.0f),
             std::clamp(2.5f * hot - 1.5f, 0.0f, 1.0f) };
}

/// The light a cell at temperature `t` gives off by its heat, in light's units (design
/// 0020, D4): none below red hot, about as bright as fire at 1500 °C.
inline Colour incandescence(float t) noexcept
{
    const float hot = hotness(t);
    const float k = 2.5f * hot * hot;
    const Colour h = hot_hue(hot);
    return { h.r * k, h.g * k, h.b * k };
}

/// A cell in flight goes this share of the way to the ambient a tick, times the lesser of
/// its conduction and air's: as the heat pass's exchange with one neighbour (design 0080,
/// D7).
constexpr float in_flight_cooling = 0.25f;

/// A material's heat, with names resolved (design 0080). A change that can't happen has a
/// threshold of infinity (or minus infinity) and becomes `CompiledMaterials::unchanged`.
struct Thermal
{
    float conduction = 0;
    bool made_hot = false; ///< It has a `temperature` of its own, not the ambient.
    float temperature = 0;
    float melts_at = std::numeric_limits<float>::infinity();
    MaterialId melts_to = 0xffff;
    float freezes_at = -std::numeric_limits<float>::infinity();
    MaterialId freezes_to = 0xffff;
    float ignites_at = std::numeric_limits<float>::infinity();
    MaterialId ignites_to = 0xffff;
    bool hold = false;
    bool glows_when_hot = true;
    bool gas = false;
    /// It cools only by conduction, as a liquid with a yield does under its crust (design
    /// 0080, implementation notes).
    bool insulated = false;
    bool changes = false; ///< It melts, freezes or ignites.
};

/// A liquid with a yield (design 0080, D5, D7): its yield and stickiness at its hot and
/// cold temperatures, and how it bursts.
struct Ooze
{
    bool thick = false;
    float hot_at = 0;
    float cold_at = 0;
    float hot_yield = 1;
    float cold_yield = 1;
    float hot_stickiness = 0;
    float cold_stickiness = 0;
    float bursts = 0;
    MaterialId bursts_gas = 0;

    /// How far from hot to cold it is at `t`: 0 at its hot or hotter, 1 at its cold or
    /// colder.
    float cooled(float t) const noexcept
    {
        if (!(t < hot_at))
            return 0;
        if (!(t > cold_at))
            return 1;
        return (hot_at - t) / (hot_at - cold_at);
    }
    float yield(float t) const noexcept { return hot_yield + (cold_yield - hot_yield) * cooled(t); }
    float stickiness(float t) const noexcept
    {
        return hot_stickiness + (cold_stickiness - hot_stickiness) * cooled(t);
    }
};

/// A Materials, with names resolved to ids and what the tick asks precomputed.
struct CompiledMaterials
{
    struct Rule
    {
        MaterialId neighbour;
        MaterialId material_becomes; ///< Or `unchanged`.
        MaterialId neighbour_becomes;
        float probability;
    };
    static constexpr MaterialId unchanged = 0xffff;

    explicit CompiledMaterials(const Materials &materials);

    /// Whether a cell of `moving` moving down (or, for a gas, up) may swap with `target`:
    /// the target isn't solid, and is lighter (heavier, for a gas). Like The Powder Toy's
    /// can_move table (design 0003, D2).
    bool sinks_into(MaterialId moving, MaterialId target) const noexcept
    {
        return m_sinks[moving * m_count + target] != 0;
    }
    bool rises_into(MaterialId moving, MaterialId target) const noexcept
    {
        return m_rises[moving * m_count + target] != 0;
    }
    /// Sideways, a liquid moves into lighter liquids and gases (air included), and a gas only
    /// into heavier gases.
    bool spreads_into(MaterialId moving, MaterialId target) const noexcept
    {
        return m_spreads[moving * m_count + target] != 0;
    }

    const std::vector<Rule> &rules(MaterialId material) const noexcept { return m_rules[material]; }
    /// Its heat (design 0080).
    const Thermal &thermal(MaterialId id) const noexcept { return m_thermal[id]; }
    /// Its yield and the rest, for a liquid with one (design 0080, D5).
    const Ooze &ooze(MaterialId id) const noexcept { return m_ooze[id]; }

    std::size_t count() const noexcept { return m_count; }
    const MaterialDef &def(MaterialId id) const noexcept { return m_defs[id]; }
    MaterialId becomes(MaterialId id) const noexcept { return m_becomes[id]; }
    /// The fraction of light a cell passes on (design 0020, D4).
    float clarity(MaterialId id) const noexcept { return m_clarity[id]; }
    bool glows(MaterialId id) const noexcept { return m_glows[id] != 0; }
    /// How much light a cell scatters back to the eye (design 0021, D4).
    float haze(MaterialId id) const noexcept { return m_haze[id]; }
    /// A gas's chance a tick to rise, and how much the breeze sways it (design 0022).
    float rise(MaterialId id) const noexcept { return m_rise[id]; }
    float drift(MaterialId id) const noexcept { return m_drift[id]; }
    /// Its pattern, heights, relief, bevel and rims (design 0023).
    const Surface &surface(MaterialId id) const noexcept { return m_surfaces[id]; }
    /// Whether any material has a rim, a bevel or relief, so drawing must look round each
    /// cell; and the deepest any looks.
    bool surfaced() const noexcept { return m_reach > 0 || m_relief; }
    int reach() const noexcept { return m_reach; }
    bool relief() const noexcept { return m_relief; }
    /// Coating `c`, 1 to 7 (design 0024); coatings() is how many there are.
    const Coating &coating(std::uint8_t c) const noexcept { return m_coatings[c - 1U]; }
    std::size_t coatings() const noexcept { return m_coatings.size(); }
    bool coating_glows() const noexcept { return m_coating_glows; }
    /// Visual particles (design 0025): each material's emission and heat, and the kinds.
    const Emitting &emits(MaterialId id) const noexcept { return m_emits[id]; }
    float heat(MaterialId id) const noexcept { return m_heat[id]; }
    /// Solid or powder: the wind is still in a square that holds one.
    bool blocks_wind(MaterialId id) const noexcept { return m_blocks_wind[id] != 0; }
    bool emitting() const noexcept { return m_emitting; }
    bool hot() const noexcept { return m_hot; }
    /// Whether any material is a flame (design 0027), and a flame's mean luminance along
    /// its colours, which its glow is scaled against (D4).
    bool flaming() const noexcept { return m_flaming; }
    float flame_mean(MaterialId id) const noexcept { return m_flame_mean[id]; }
    /// How much it covers what is in it, and in what colour; and whether any material
    /// covers (design 0031, D6).
    float covering(MaterialId id) const noexcept { return m_covering[id]; }
    const Colour &cover_colour(MaterialId id) const noexcept { return m_cover_colour[id]; }
    bool covers() const noexcept { return m_covers; }
    /// A gas with a covering, drawn as a cloud, its cells as air (design 0036); and
    /// whether any material is.
    bool clouds(MaterialId id) const noexcept { return m_clouds[id] != 0; }
    bool clouding() const noexcept { return m_clouding; }
    /// Drawn in the medium image: covers, and isn't a cloud (design 0031; design 0036).
    bool in_medium(MaterialId id) const noexcept { return m_covering[id] > 0 && !clouds(id); }
    /// Drawn as air in the cell image: a flame's cells (design 0027, D3) and a cloud's
    /// (design 0036, D2).
    bool drawn_as_air(MaterialId id) const noexcept
    {
        return m_defs[id].flame.has_value() || clouds(id);
    }
    const ParticleDef &particle(std::uint16_t id) const noexcept { return m_particles[id]; }
    std::size_t particles() const noexcept { return m_particles.size(); }

private:
    std::vector<Thermal> m_thermal;
    std::vector<Ooze> m_ooze;
    void compile_coatings(const Materials &materials);

    std::size_t m_count = 0;
    std::vector<MaterialDef> m_defs;
    std::vector<MaterialId> m_becomes;
    std::vector<float> m_clarity;
    std::vector<float> m_haze;
    std::vector<float> m_covering;
    std::vector<Colour> m_cover_colour;
    std::vector<std::uint8_t> m_clouds;
    bool m_covers = false;
    bool m_clouding = false;
    std::vector<float> m_rise;
    std::vector<float> m_drift;
    std::vector<Surface> m_surfaces;
    int m_reach = 0;
    bool m_relief = false;
    std::vector<std::uint8_t> m_glows;
    std::vector<std::uint8_t> m_sinks;
    std::vector<std::uint8_t> m_rises;
    std::vector<std::uint8_t> m_spreads;
    std::vector<std::vector<Rule>> m_rules;
    std::vector<Coating> m_coatings;
    bool m_coating_glows = false;
    std::vector<Emitting> m_emits;
    std::vector<float> m_heat;
    std::vector<std::uint8_t> m_blocks_wind;

    void compile_particles(const Materials &materials);
    std::vector<ParticleDef> m_particles;
    bool m_emitting = false;
    bool m_hot = false;
    std::vector<float> m_flame_mean;
    bool m_flaming = false;
};

} // namespace mote::detail
