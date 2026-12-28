#pragma once

#include <mote/materials.h>

#include <cstdint>
#include <vector>

namespace mote::detail {

/// A pattern's character as an index into the colours: `0` to `9`, then `a` to `z`; -1
/// for any other (design 0023, D1).
int pattern_index(char c) noexcept;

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
    /// Sideways, a liquid moves only into lighter gases (air included), so liquids don't mix
    /// by spreading, and a gas only into heavier gases.
    bool spreads_into(MaterialId moving, MaterialId target) const noexcept
    {
        return m_spreads[moving * m_count + target] != 0;
    }

    const std::vector<Rule> &rules(MaterialId material) const noexcept { return m_rules[material]; }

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

private:
    void compile_coatings(const Materials &materials);

    std::size_t m_count = 0;
    std::vector<MaterialDef> m_defs;
    std::vector<MaterialId> m_becomes;
    std::vector<float> m_clarity;
    std::vector<float> m_haze;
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
};

} // namespace mote::detail
