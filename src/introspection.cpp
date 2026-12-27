#include "introspection.h"

#include <mote/world.h>

#if MOTE_WITH_SONDE
#  include <sonde/embedded.h>
#  include <sonde/threadport.h>

#  include <cmath>
#  include <stdexcept>
#endif

namespace mote {

#if MOTE_WITH_SONDE

namespace {

const char *state_name(State state)
{
    switch (state) {
    case State::solid:
        return "solid";
    case State::powder:
        return "powder";
    case State::liquid:
        return "liquid";
    case State::gas:
        return "gas";
    }
    return "?";
}

const Sonde::Value &argument(const Sonde::Values &arguments, const std::string &name)
{
    const auto it = arguments.find(name);
    if (it == arguments.end())
        throw std::invalid_argument("missing argument \"" + name + "\"");
    return it->second;
}

int int_argument(const Sonde::Values &arguments, const std::string &name)
{
    const auto &value = argument(arguments, name).variant();
    // Within ±1,000,000: far beyond any world, and safe to add and square as an int.
    constexpr double limit = 1'000'000;
    double number = 0;
    if (const auto *i = std::get_if<std::int64_t>(&value))
        number = static_cast<double>(*i);
    else if (const auto *d = std::get_if<double>(&value); d && std::floor(*d) == *d)
        number = *d;
    else
        throw std::invalid_argument("\"" + name + "\" must be a whole number");
    if (number < -limit || number > limit)
        throw std::invalid_argument("\"" + name + "\" must be within ±1000000");
    return static_cast<int>(number);
}

MaterialId material_argument(const World &world, const Sonde::Values &arguments)
{
    const auto &value = argument(arguments, "material").variant();
    const auto *name = std::get_if<std::string>(&value);
    if (!name)
        throw std::invalid_argument("\"material\" must be a material's name, such as \"sand\"");
    if (!world.materials().contains(*name))
        throw std::invalid_argument("no material \"" + *name + "\"");
    return world.materials().id(*name);
}

Sonde::PortObject sim_stats(World &world, LoopState &state)
{
    Sonde::PortObject object{ "mote::SimStats", "sim_stats", [&world, &state] {
                                 return Sonde::Values{
                                     { "tick", world.tick() },
                                     { "paused", state.paused },
                                     { "ticks_per_frame", state.ticks_last_frame },
                                     { "awake_chunks", world.awake_chunks() },
                                     { "updated_cells", world.updated_cells() },
                                 };
                             } };
    object.write = [&state](const std::string &name, const Sonde::Value &value) {
        const auto *paused = std::get_if<bool>(&value.variant());
        if (name != "paused" || !paused)
            return false;
        state.paused = *paused;
        return true;
    };
    object.methods.push_back({ "step_once", { }, [&world, &state](const Sonde::Values &) {
                                  state.paused = true;
                                  state.step();
                                  return Sonde::Value(world.tick());
                              } });
    return object;
}

Sonde::PortObject world_debug(World &world)
{
    Sonde::PortObject object{ "mote::WorldDebug", "world_debug", [&world] {
                                 return Sonde::Values{
                                     { "width", world.width() },
                                     { "height", world.height() },
                                     { "seed", world.seed() },
                                     { "materials", world.materials().size() },
                                 };
                             } };
    object.rows = [&world](int first, int count) -> std::optional<Sonde::PortRows> {
        const auto &all = world.materials().all();
        Sonde::PortRows rows{ static_cast<int>(all.size()),
                              { "id", "name", "state", "density", "spread", "lifetime",
                                "becomes" } };
        for (int i = std::max(0, first); i < static_cast<int>(all.size()) && i < first + count;
             ++i) {
            const MaterialDef &m = all[static_cast<std::size_t>(i)];
            rows.rows.push_back({ { std::to_string(i), m.name, state_name(m.state),
                                    std::to_string(m.density), std::to_string(m.spread),
                                    std::to_string(m.lifetime), m.lifetime ? m.becomes : "" } });
        }
        return rows;
    };
    using Args = const Sonde::Values &;
    object.methods = {
        { "spawn_circle",
          { "x", "y", "radius", "material" },
          [&world](Args a) {
              world.spawn_circle(int_argument(a, "x"), int_argument(a, "y"),
                                 int_argument(a, "radius"), material_argument(world, a));
              return Sonde::Value(true);
          } },
        { "carve_circle",
          { "x", "y", "radius" },
          [&world](Args a) {
              world.carve_circle(int_argument(a, "x"), int_argument(a, "y"),
                                 int_argument(a, "radius"));
              return Sonde::Value(true);
          } },
        { "material_at",
          { "x", "y" },
          [&world](Args a) {
              return Sonde::Value(world.materials()[world.material_at(int_argument(a, "x"),
                                                                      int_argument(a, "y"))]
                                          .name);
          } },
        { "count_material",
          { "x", "y", "radius", "material" },
          [&world](Args a) {
              return Sonde::Value(world.count(int_argument(a, "x"), int_argument(a, "y"),
                                              int_argument(a, "radius"),
                                              material_argument(world, a)));
          } },
        { "clear",
          { },
          [&world](Args) {
              world.clear();
              return Sonde::Value(true);
          } },
    };
    return object;
}

} // namespace

struct Introspection::Private
{
    Private(std::string name, std::string version)
        : server(std::move(name), std::move(version)), port("game-loop")
    {
    }

    Sonde::EmbeddedServer server;
    Sonde::ThreadPort port;
    bool running = false;
};

Introspection::Introspection(std::string name, std::string version)
    : d(std::make_unique<Private>(std::move(name), std::move(version)))
{
    d->server.setInstructions(
            "A game built on the Mote engine. The game loop is the port \"game-loop\", which "
            "runs agents' requests once a frame, before the frame's ticks. sim_stats has the "
            "tick, whether the loop is paused (writable) and a method step_once, which pauses "
            "and runs one tick. world_debug's methods spawn and carve circles of a material "
            "and read the world; its table lists the materials. Cells are counted from the "
            "top left; y grows downwards.");
    d->running = d->server.start();
}

Introspection::~Introspection() = default;

bool Introspection::running() const noexcept
{
    return d->running;
}

void Introspection::show(World &world, LoopState &state)
{
    d->port.addObject(sim_stats(world, state));
    d->port.addObject(world_debug(world));
}

void Introspection::pump()
{
    d->port.pump();
}

#else

struct Introspection::Private
{
};

Introspection::Introspection(std::string, std::string) { }

Introspection::~Introspection() = default;

bool Introspection::running() const noexcept
{
    return false;
}

void Introspection::show(World &, LoopState &) { }

void Introspection::pump() { }

#endif

} // namespace mote
