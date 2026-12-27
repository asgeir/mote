#pragma once

#include "loop_state.h"

#include <memory>
#include <string>

namespace mote {

class Scripts;
class Window;
class World;
struct PointToCell;

/// Sonde in the engine (design 0002, D4): its server, and the game loop's port with the
/// objects sim_stats and world_debug (design 0003, D9). Without Sonde in the build it
/// does nothing.
class Introspection
{
public:
    /// Starts Sonde's server; make it before the window (Sonde's design 0068).
    Introspection(std::string name, std::string version);
    ~Introspection();
    Introspection(const Introspection &) = delete;
    Introspection &operator=(const Introspection &) = delete;

    bool running() const noexcept;
    /// Shows `world`, `state` and `scripts` to agents, until the Introspection ends. They
    /// must outlive it.
    void show(World &world, LoopState &state, Scripts &scripts);
    /// Gives Sonde's input tools the window (design 0007): the surface "window", in
    /// points, and "world", in cells through `mapping`. Their events go onto SDL's queue.
    /// All three must outlive the surfaces: call hide_surfaces() before the window goes.
    void show(const Window &window, const World &world, const PointToCell &mapping);
    /// Removes the surfaces show(Window...) added.
    void hide_surfaces();
    /// Runs agents' requests, on the loop's thread: once a frame, before anything else.
    void pump();

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mote
