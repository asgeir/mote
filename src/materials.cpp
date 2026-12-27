#include <mote/materials.h>

#include "compiled_materials.h"

#include <algorithm>
#include <stdexcept>

namespace mote {

Materials::Materials()
{
    m_materials.push_back({ .name = "air",
                            .state = State::gas,
                            .density = 0.001f,
                            .colours = { rgb(18, 18, 24) } });
}

MaterialId Materials::add(MaterialDef material)
{
    if (contains(material.name)) {
        throw std::invalid_argument("mote::Materials: \"" + material.name
                                    + "\" is already a material");
    }
    if (material.colours.empty())
        throw std::invalid_argument("mote::Materials: \"" + material.name + "\" has no colours");
    if (m_materials.size() >= 0xffff)
        throw std::length_error("mote::Materials: too many materials");
    m_materials.push_back(std::move(material));
    return static_cast<MaterialId>(m_materials.size() - 1);
}

void Materials::add(Reaction reaction)
{
    m_reactions.push_back(std::move(reaction));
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

CompiledMaterials::CompiledMaterials(const Materials &materials)
    : m_count(materials.size()),
      m_defs(materials.all()),
      m_sinks(m_count * m_count),
      m_rises(m_count * m_count),
      m_spreads(m_count * m_count),
      m_rules(m_count)
{
    for (const MaterialDef &def : m_defs)
        m_becomes.push_back(materials.id(def.becomes));
    for (std::size_t m = 0; m < m_count; ++m) {
        for (std::size_t t = 0; t < m_count; ++t) {
            if (m == t || m_defs[t].state == State::solid)
                continue;
            const float mine = m_defs[m].density;
            const float theirs = m_defs[t].density;
            m_sinks[m * m_count + t] = mine > theirs;
            m_rises[m * m_count + t] = mine < theirs;
            // A liquid spreads into lighter gases; a gas into heavier ones, air included.
            m_spreads[m * m_count + t] = m_defs[t].state == State::gas
                    && (m_defs[m].state == State::gas ? mine < theirs : mine > theirs);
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
}

} // namespace detail

Materials standard_materials()
{
    Materials m;
    m.add({ .name = "sand",
            .state = State::powder,
            .density = 1.6f,
            .colours = { rgb(214, 184, 112), rgb(201, 170, 99), rgb(224, 196, 128),
                         rgb(190, 160, 95) } });
    m.add({ .name = "water",
            .state = State::liquid,
            .density = 1.0f,
            .colours = { rgb(46, 104, 196), rgb(52, 112, 204), rgb(42, 98, 188) },
            .spread = 5 });
    m.add({ .name = "oil",
            .state = State::liquid,
            .density = 0.8f,
            .colours = { rgb(70, 52, 30), rgb(78, 58, 34), rgb(64, 48, 28) },
            .spread = 3 });
    m.add({ .name = "stone",
            .state = State::solid,
            .density = 2.5f,
            .colours = { rgb(110, 110, 116), rgb(100, 100, 106), rgb(120, 118, 124),
                         rgb(94, 94, 100) } });
    m.add({ .name = "wood",
            .state = State::solid,
            .density = 0.7f,
            .colours = { rgb(112, 76, 42), rgb(122, 84, 46), rgb(102, 70, 38) } });
    m.add({ .name = "acid",
            .state = State::liquid,
            .density = 1.1f,
            .colours = { rgb(110, 230, 70), rgb(96, 214, 60), rgb(124, 240, 84) },
            .spread = 4 });
    m.add({ .name = "fire",
            .state = State::gas,
            .density = 0.0004f,
            .colours = { rgb(255, 120, 20), rgb(255, 170, 40), rgb(240, 80, 20),
                         rgb(255, 210, 90) },
            .spread = 1,
            .lifetime = 30,
            .lifetime_variation = 30,
            .becomes = "smoke" });
    // Wood that has caught: it stays put and burns down, giving off flames, where fire,
    // a gas, would rise off the wood before the fire could spread into it.
    m.add({ .name = "embers",
            .state = State::solid,
            .density = 0.7f,
            .colours = { rgb(220, 90, 30), rgb(250, 140, 40), rgb(180, 60, 20) },
            .lifetime = 90,
            .lifetime_variation = 90,
            .becomes = "smoke" });
    m.add({ .name = "smoke",
            .state = State::gas,
            .density = 0.0006f,
            .colours = { rgb(70, 70, 74), rgb(84, 84, 88), rgb(60, 60, 64) },
            .spread = 2,
            .lifetime = 120,
            .lifetime_variation = 60 });
    m.add({ .name = "steam",
            .state = State::gas,
            .density = 0.0005f,
            .colours = { rgb(200, 206, 214), rgb(186, 194, 204) },
            .spread = 2,
            .lifetime = 180,
            .lifetime_variation = 60,
            .becomes = "water" });

    // Fire spreads into what burns, and leaves smoke (its lifetime). Wood smoulders as
    // embers, which spread through it and give off flames.
    m.add({ .material = "wood",
            .neighbour = "fire",
            .material_becomes = "embers",
            .probability = 0.05f });
    m.add({ .material = "wood",
            .neighbour = "embers",
            .material_becomes = "embers",
            .probability = 0.02f });
    m.add({ .material = "embers",
            .neighbour = "air",
            .neighbour_becomes = "fire",
            .probability = 0.05f });
    m.add({ .material = "embers",
            .neighbour = "water",
            .material_becomes = "smoke",
            .probability = 0.3f });
    m.add({ .material = "oil",
            .neighbour = "fire",
            .material_becomes = "fire",
            .probability = 0.12f });
    // Water puts fire out.
    m.add({ .material = "fire",
            .neighbour = "water",
            .material_becomes = "steam",
            .probability = 0.5f });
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
    return m;
}

} // namespace mote
