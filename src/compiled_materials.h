#pragma once

#include <mote/materials.h>

#include <cstdint>
#include <vector>

namespace mote::detail {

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

private:
    std::size_t m_count = 0;
    std::vector<MaterialDef> m_defs;
    std::vector<MaterialId> m_becomes;
    std::vector<float> m_clarity;
    std::vector<float> m_haze;
    std::vector<float> m_rise;
    std::vector<float> m_drift;
    std::vector<std::uint8_t> m_glows;
    std::vector<std::uint8_t> m_sinks;
    std::vector<std::uint8_t> m_rises;
    std::vector<std::uint8_t> m_spreads;
    std::vector<std::vector<Rule>> m_rules;
};

} // namespace mote::detail
