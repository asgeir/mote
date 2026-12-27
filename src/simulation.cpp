// A world and its scripts without a window (design 0008, D6).

#include "simulation_impl.h"

#include <mote/marks.h>

namespace mote {

Simulation::Simulation(const Materials &materials, int chunks_x, int chunks_y, std::uint64_t seed,
                       std::filesystem::path scripts)
    : d(std::make_unique<Impl>(materials, chunks_x, chunks_y, seed, std::move(scripts)))
{
}

Simulation::~Simulation() = default;

World &Simulation::world() noexcept
{
    return d->world;
}

const World &Simulation::world() const noexcept
{
    return d->world;
}

bool Simulation::start()
{
    return d->scripts.start();
}

bool Simulation::reload(std::string *error)
{
    return d->scripts.reload(error);
}

void Simulation::step()
{
    MOTE_MARK("tick.start", d->world.tick() + 1);
    d->world.step(); // marks tick.grid_done, lift_done, box2d_done and stamp_done
    d->scripts.on_tick();
    MOTE_MARK("tick.scripts_done", d->world.tick());
}

void Simulation::event(const Event &event)
{
    d->scripts.on_event(event);
}

std::string Simulation::lua(std::string_view code)
{
    Scripts::Result result = d->scripts.run(code);
    if (!result.ok)
        throw std::runtime_error(result.text);
    return std::move(result.text);
}

const ScriptStatus &Simulation::script_status() const noexcept
{
    return d->scripts.status();
}

} // namespace mote
