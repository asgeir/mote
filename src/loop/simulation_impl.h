#pragma once

// Simulation's insides, for run() (design 0008, D6): it adds the window, the panel and
// Sonde to a Simulation, and needs its scripts for them.

#include <mote/simulation.h>

#include "scripting/scripts.h"

namespace mote {

struct Simulation::Impl
{
    Impl(const Materials &materials, int chunks_x, int chunks_y, std::uint64_t seed,
         std::filesystem::path folder)
        : world(materials, chunks_x, chunks_y, seed),
          sound(folder, seed),
          scripts(world, camera, sound, input, std::move(folder))
    {
    }

    World world;
    Camera camera; ///< Design 0019, D4.
    Sound sound; ///< Design 0044: in memory, until run() opens a device.
    Input input; ///< Design 0045.
    Scripts scripts; ///< After what it holds: the world, the camera, the sound and the input.
};

struct SimulationAccess
{
    static Scripts &scripts(Simulation &simulation) { return simulation.d->scripts; }
};

} // namespace mote
