// A world and its scripts without a window (design 0008, D6).

#include "loop/simulation_impl.h"

#include <mote/marks.h>

#include <vector>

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

Camera &Simulation::camera() noexcept
{
    return d->camera;
}

const Camera &Simulation::camera() const noexcept
{
    return d->camera;
}

Sound &Simulation::sound() noexcept
{
    return d->sound;
}

const Sound &Simulation::sound() const noexcept
{
    return d->sound;
}

Input &Simulation::input() noexcept
{
    return d->input;
}

const Input &Simulation::input() const noexcept
{
    return d->input;
}

const World &Simulation::world() const noexcept
{
    return d->world;
}

bool Simulation::start()
{
    const bool started = d->scripts.start();
    d->scripts.carry_out_read(); // one on_start asked for (design 0046, D2)
    return started;
}

void Simulation::set_saves_folder(std::filesystem::path folder)
{
    d->scripts.set_saves_folder(std::move(folder));
}

void Simulation::set_args(std::map<std::string, std::string> args)
{
    d->scripts.set_args(std::move(args));
}

void Simulation::write_save(const std::filesystem::path &file)
{
    d->scripts.write_save(file, { });
}

bool Simulation::read_save(const std::filesystem::path &file, std::string *error)
{
    return d->scripts.read_save(file, file.stem().string(), error);
}

void Simulation::write_world(const std::filesystem::path &file)
{
    d->scripts.write_world_file(file, { });
}

bool Simulation::read_world(const std::filesystem::path &file, std::string *error)
{
    try {
        d->scripts.read_world_file(file);
        return true;
    } catch (const std::runtime_error &e) {
        if (error != nullptr)
            *error = "reading the world " + file.filename().string() + ": " + e.what();
        return false;
    }
}

void Simulation::quit()
{
    d->scripts.quit();
}

bool Simulation::reload(std::string *error)
{
    return d->scripts.reload(error);
}

void Simulation::step()
{
    d->scripts.carry_out_read(); // one a hook asked for since the last tick (design 0046)
    MOTE_MARK("tick.start", d->world.tick() + 1);
    d->input.take(); // design 0045, D4
    d->world.step(); // marks tick.grid_done, lift_done, box2d_done and stamp_done
    // A copy: on_hit may clear the world, and the hits with it (design 0009, D3).
    const std::vector<Hit> hits(d->world.hits().begin(), d->world.hits().end());
    for (const Hit &hit : hits)
        d->scripts.on_hit(hit);
    // As hits are (design 0039, D5).
    const std::vector<TriggerEvent> changes(d->world.trigger_events().begin(),
                                            d->world.trigger_events().end());
    for (const TriggerEvent &change : changes)
        d->scripts.on_trigger(change);
    // As triggers' changes are (design 0040, D6).
    const std::vector<EffectEvent> effects(d->world.effect_events().begin(),
                                           d->world.effect_events().end());
    for (const EffectEvent &effect : effects)
        d->scripts.on_effect(effect);
    // As effects' are (design 0043, D8).
    const std::vector<AnimationEvent> animations(d->world.animation_events().begin(),
                                                 d->world.animation_events().end());
    for (const AnimationEvent &animation : animations)
        d->scripts.on_animation(animation);
    // Last of the events (design 0076, D3): a body removed in a hook is in the next list.
    const std::vector<BodyGone> gone(d->world.bodies_gone().begin(), d->world.bodies_gone().end());
    for (const BodyGone &body : gone)
        d->scripts.on_body_gone(body);
    d->scripts.on_tick();
    MOTE_MARK("tick.scripts_done", d->world.tick());
}

void Simulation::event(const Event &event)
{
    d->scripts.on_event(event);
    d->scripts.carry_out_read();
}

void Simulation::ui()
{
    d->scripts.on_ui();
    d->scripts.carry_out_read();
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
