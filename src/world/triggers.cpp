// Trigger volumes (design 0039): areas that report the bodies that enter and leave them,
// and a material that fills them or drains from them.

#include "world/world_impl.h"

#include <algorithm>
#include <iterator>
#include <stdexcept>
#include <string>

namespace mote {

namespace {

/// Visits each cell of the trigger's area inside the world (D3). `Impl` is World::Impl,
/// which is private to World.
template <typename Impl, typename F>
void for_each_cell(const Impl &impl, const TriggerDef &def, const F &f)
{
    if (def.radius > 0) {
        impl.for_each_in_circle(def.x0, def.y0, def.radius, f);
        return;
    }
    const int x0 = std::max(0, std::min(def.x0, def.x1));
    const int x1 = std::min(impl.width - 1, std::max(def.x0, def.x1));
    const int y0 = std::max(0, std::min(def.y0, def.y1));
    const int y1 = std::min(impl.height - 1, std::max(def.y0, def.y1));
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x)
            f(x, y);
    }
}

TriggerState state_of(const detail::Trigger &trigger)
{
    TriggerState state;
    state.def = trigger.def;
    state.bodies.reserve(trigger.bodies.size());
    for (const std::uint32_t id : trigger.bodies)
        state.bodies.push_back(BodyId{ id });
    state.count = trigger.count;
    state.filled = trigger.filled;
    return state;
}

} // namespace

void World::Impl::check_triggers()
{
    trigger_events.clear();
    for (auto &[id, trigger] : triggers) {
        // D1: the bodies with a cell in it, of a category in its mask; D2: the count of its
        // materials, bodies' cells left out.
        trigger_found.clear();
        std::uint32_t count = 0;
        std::uint32_t last_slot = 0;
        for_each_cell(*this, trigger.def, [&](int x, int y) {
            const detail::Cell &cell = at(x, y);
            const std::uint32_t slot = detail::slot_of(cell);
            if (slot == 0) {
                count += trigger.counts.empty() ? 0U : trigger.counts[cell.material];
                return;
            }
            if (slot == last_slot)
                return; // most cells of a body are beside each other
            last_slot = slot;
            const detail::Body &body = bodies[slot];
            if ((body.category & trigger.def.mask) != 0)
                trigger_found.push_back(body.id);
        });
        std::sort(trigger_found.begin(), trigger_found.end());
        trigger_found.erase(std::unique(trigger_found.begin(), trigger_found.end()),
                            trigger_found.end());

        const TriggerId self{ id };
        // Those that left, then those that entered, each in the order of their ids.
        std::vector<std::uint32_t> changed;
        std::set_difference(trigger.bodies.begin(), trigger.bodies.end(), trigger_found.begin(),
                            trigger_found.end(), std::back_inserter(changed));
        for (const std::uint32_t body : changed)
            trigger_events.push_back({ self, TriggerEvent::Type::leave, BodyId{ body }, 0 });
        changed.clear();
        std::set_difference(trigger_found.begin(), trigger_found.end(), trigger.bodies.begin(),
                            trigger.bodies.end(), std::back_inserter(changed));
        for (const std::uint32_t body : changed)
            trigger_events.push_back({ self, TriggerEvent::Type::enter, BodyId{ body }, 0 });
        trigger.bodies.assign(trigger_found.begin(), trigger_found.end());

        const bool filled = !trigger.counts.empty() && count >= trigger.def.at_least;
        if (filled != trigger.filled) {
            trigger_events.push_back(
                    { self, filled ? TriggerEvent::Type::filled : TriggerEvent::Type::emptied,
                      BodyId::none, count });
        }
        trigger.filled = filled;
        trigger.count = count;
    }
}

TriggerId World::add_trigger(const TriggerDef &def)
{
    if (def.radius < 0)
        throw std::invalid_argument("mote::World: a trigger's radius is negative");
    if (!def.materials.empty() && def.at_least == 0)
        throw std::invalid_argument("mote::World: a trigger's at_least is 0");
    detail::Trigger trigger;
    trigger.def = def;
    if (!def.materials.empty()) {
        trigger.counts.assign(d->compiled.count(), 0);
        for (const MaterialId material : def.materials) {
            if (material >= d->compiled.count())
                throw std::out_of_range("mote::World: no material " + std::to_string(material));
            trigger.counts[material] = 1;
        }
    }
    const std::uint32_t id = d->next_trigger++;
    d->triggers.emplace(id, std::move(trigger));
    return TriggerId{ id };
}

bool World::move_trigger(TriggerId id, int x, int y)
{
    const auto found = d->triggers.find(static_cast<std::uint32_t>(id));
    if (found == d->triggers.end())
        return false;
    TriggerDef &def = found->second.def;
    def.x1 += x - def.x0;
    def.y1 += y - def.y0;
    def.x0 = x;
    def.y0 = y;
    return true;
}

bool World::remove_trigger(TriggerId id)
{
    return d->triggers.erase(static_cast<std::uint32_t>(id)) > 0;
}

std::optional<TriggerState> World::trigger(TriggerId id) const
{
    const auto found = d->triggers.find(static_cast<std::uint32_t>(id));
    if (found == d->triggers.end())
        return std::nullopt;
    return state_of(found->second);
}

void World::for_each_trigger(const std::function<void(TriggerId, const TriggerState &)> &f) const
{
    for (const auto &[id, trigger] : d->triggers)
        f(TriggerId{ id }, state_of(trigger));
}

std::size_t World::trigger_count() const noexcept
{
    return d->triggers.size();
}

std::span<const TriggerEvent> World::trigger_events() const noexcept
{
    return d->trigger_events;
}

} // namespace mote
