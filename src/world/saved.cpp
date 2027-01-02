// Saving the world and loading it again (design 0016, D2).

#include "world/world_impl.h"

#include <algorithm>
#include <stdexcept>

namespace mote {

using detail::Body;
using detail::SavedBody;

World::Saved::Saved() = default;
World::Saved::~Saved() = default;
World::Saved::Saved(const Saved &) = default;
World::Saved &World::Saved::operator=(const Saved &) = default;
World::Saved::Saved(Saved &&) noexcept = default;
World::Saved &World::Saved::operator=(Saved &&) noexcept = default;

bool World::Saved::empty() const noexcept
{
    return d == nullptr;
}

std::size_t World::Saved::bytes() const noexcept
{
    if (!d)
        return 0;
    std::size_t n = sizeof(Data) + d->cells.size() * sizeof(detail::Cell)
            + d->chunks.size() * sizeof(d->chunks[0])
            + d->particles.size() * sizeof(detail::Particle)
            + d->memory.size() * sizeof(std::uint32_t)
            + d->lights.size() * sizeof(detail::LightSlot)
            + d->back.size() * sizeof(detail::BackCell) + d->heat.size() * sizeof(d->heat[0]);
    for (const auto &[id, trigger] : d->triggers) {
        n += sizeof(trigger) + trigger.counts.size() + trigger.bodies.size() * sizeof(std::uint32_t)
                + trigger.def.materials.size() * sizeof(MaterialId);
    }
    for (const SavedBody &body : d->bodies) {
        n += sizeof(SavedBody) + body.cells.size() * sizeof(detail::Cell)
                + body.stamped.size() * sizeof(detail::Stamp) + body.was.size() * sizeof(int);
    }
    return n;
}

std::size_t World::Saved::bodies() const noexcept
{
    return d ? d->bodies.size() : 0;
}

World::Saved World::save() const
{
    auto data = std::make_shared<Saved::Data>();
    data->width = d->width;
    data->height = d->height;
    data->materials = d->compiled.count();
    data->cells = d->cells;
    data->chunks.reserve(d->chunks.size());
    for (const detail::Chunk &chunk : d->chunks)
        data->chunks.emplace_back(chunk.current, chunk.next);
    data->particles = d->particles;
    // Design 0020: a floor keeps its lights, its ambient light, and what the player saw.
    data->lights = d->lighting.lights;
    data->next_light = d->lighting.next_id;
    data->ambient = d->lighting.ambient;
    data->memory = SightAccess::memory(d->sight);
    data->triggers = d->triggers;
    data->next_trigger = d->next_trigger;
    data->effects = d->effects; // design 0040, D7
    data->projectiles = d->projectiles;
    data->next_effect = d->next_effect;
    data->back = d->back; // design 0042, D9
    data->back_shade = d->back_shade;
    data->backdrops = d->backdrops;
    data->ambient_temperature = d->ambient_temperature; // design 0080, D9
    for (std::size_t i = 0; i < d->temperature.size(); ++i) {
        if (d->temperature[i] != d->ambient_temperature)
            data->heat.emplace_back(static_cast<std::uint32_t>(i), d->temperature[i]);
    }
    for (std::uint32_t slot = 1; slot < d->bodies.size(); ++slot) {
        const Body &body = d->bodies[slot];
        if (body.id == 0)
            continue;
        SavedBody saved;
        saved.slot = slot;
        saved.id = body.id;
        saved.width = body.width;
        saved.height = body.height;
        saved.cells = body.cells;
        saved.stamped = body.stamped;
        saved.was = body.was;
        saved.in_world = body.in_world;
        saved.damaged = body.damaged;
        saved.submerged = body.submerged;
        saved.liquid_density = body.liquid_density;
        saved.watch = body.watch;
        saved.category = body.category;
        saved.where = b2Body_GetTransform(body.b2);
        saved.velocity = b2Body_GetLinearVelocity(body.b2);
        saved.spin = b2Body_GetAngularVelocity(body.b2);
        saved.awake = b2Body_IsAwake(body.b2);
        if (body.character) {
            saved.character = *body.character;
            saved.character->mover = b2_nullJointId;
            saved.character->pogo = b2_nullJointId;
        }
        data->bodies.push_back(std::move(saved));
    }
    Saved result;
    result.d = std::move(data);
    return result;
}

void World::load(const Saved &saved)
{
    if (!saved.d)
        throw std::invalid_argument("mote::World: load of an empty Saved");
    const Saved::Data &data = *saved.d;
    if (data.materials != d->compiled.count())
        throw std::invalid_argument("mote::World: load of a world of other materials");
    d->destroy_all_bodies();
    if (data.width != d->width || data.height != d->height)
        d->resize(data.width / chunk_size, data.height / chunk_size); // design 0048, D1
    d->cells = data.cells;
    for (std::size_t k = 0; k < d->chunks.size(); ++k) {
        detail::Chunk &chunk = d->chunks[k];
        chunk.current = data.chunks[k].first;
        chunk.next = data.chunks[k].second;
        chunk.moved.clear();
        chunk.terrain_changed = true;
        chunk.coated = true; // found again by the scan (design 0024, D3)
    }
    d->particles = data.particles;
    d->back = data.back; // design 0042, D9
    // Its heat (design 0080, D9): the ambient, and the cells that differ from it, which the
    // heat pass visits again.
    d->ambient_temperature = data.ambient_temperature;
    std::fill(d->temperature.begin(), d->temperature.end(), d->ambient_temperature);
    for (detail::Chunk &chunk : d->chunks)
        chunk.heat_current = chunk.heat_next = detail::Rect{ };
    for (const auto &[i, t] : data.heat) {
        d->temperature[i] = t;
        d->warm_up(static_cast<int>(i) % d->width, static_cast<int>(i) / d->width);
    }
    d->back_shade = data.back_shade;
    d->backdrops = data.backdrops;
    d->specks.clear(); // never saved (design 0025, D1)
    d->wind_rescan = true; // its walls are read again, as after clear()
    d->gusts.clear();
    for (const SavedBody &saved_body : data.bodies) {
        const std::uint32_t slot = d->create_body(
                saved_body.id, saved_body.width, saved_body.height, saved_body.cells,
                saved_body.where, saved_body.velocity, saved_body.spin, saved_body.slot);
        if (saved_body.character) {
            d->make_character(slot, saved_body.character->def, saved_body.character->offset_x,
                              saved_body.character->offset_y);
        }
        Body &body = d->bodies[slot];
        body.stamped = saved_body.stamped;
        body.was = saved_body.was;
        body.in_world = saved_body.in_world;
        body.damaged = saved_body.damaged;
        body.submerged = saved_body.submerged;
        body.liquid_density = saved_body.liquid_density;
        body.category = saved_body.category;
        d->watch(slot, saved_body.watch);
        if (saved_body.character) {
            detail::Character &character = *body.character;
            const b2JointId mover = character.mover;
            const b2JointId pogo = character.pogo;
            character = *saved_body.character;
            character.mover = mover;
            character.pogo = pogo;
            // Its capsule's, not its frame's cells' (design 0043).
            b2Body_SetMassData(body.b2, character.mass);
        } else {
            b2Body_SetAwake(body.b2, saved_body.awake);
        }
        d->next_id = std::max(d->next_id, saved_body.id + 1);
        // The bodies whose cells the grid changed since they were stamped wait to be
        // lifted at the next tick, asleep or not, and that list isn't saved: changing the
        // save's format would lose every save. It is found again instead, from a cell of
        // the body's that the grid no longer holds as it was: another material, or not
        // the body's. A cell made again as the same material is missed; it is lifted
        // when the body next wakes.
        for (const detail::Stamp &stamp : body.stamped) {
            const detail::Cell &mine = body.cells[static_cast<std::size_t>(stamp.local)];
            const detail::Cell &cell = d->cells[static_cast<std::size_t>(stamp.world)];
            if (mine.material != 0
                && (detail::slot_of(cell) != slot || cell.material != mine.material)) {
                d->touched.push_back(slot);
                break;
            }
        }
    }
    // Design 0039, D6: with what was in them, so the first tick reports only what changes.
    d->triggers = data.triggers;
    d->next_trigger = std::max(d->next_trigger, data.next_trigger);
    d->trigger_events.clear();
    d->effects = data.effects; // design 0040, D7: their lights are among the lights
    d->projectiles = data.projectiles;
    d->next_effect = std::max(d->next_effect, data.next_effect);
    d->fired.clear();
    d->plays.clear();
    d->effect_events.clear();
    d->animation_events.clear();
    d->lighting.lights = data.lights;
    d->lighting.next_id = std::max(d->lighting.next_id, data.next_light);
    d->lighting.ambient = data.ambient;
    auto &memory = SightAccess::memory(d->sight);
    memory = data.memory;
    if (memory.size() != d->cells.size())
        memory.assign(d->cells.size(), 0);
    SightAccess::width(d->sight) = d->width;
    SightAccess::now(d->sight).assign(d->cells.size(), 0);
    d->lighting.look_everywhere = true;
    SightAccess::seen_count(d->sight) = 0;
    ++SightAccess::generation(d->sight);
    d->minimap_state.active = false; // its blocks were for the old size (design 0078)
}

} // namespace mote
