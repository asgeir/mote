#pragma once

#include "loop/loop_state.h"
#include "mote/camera.h"

#include <memory>
#include <optional>
#include <string>

namespace mote {

class Camera;
class Input;
class Scripts;
class Sound;
class Window;
class World;
class WorldRenderer;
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
    /// The object `sound` (design 0044, D9): its buses, what plays, and the music. `sound`
    /// must outlive the Introspection.
    void show(Sound &sound);
    /// The object `input` (design 0045, D9): the actions, the pads, and methods that hold
    /// an action for some ticks. `input` must outlive the Introspection.
    void show(Input &input);
    /// Gives Sonde's input tools the window (design 0007): the surface "window", in
    /// points, and "world", in cells through `mapping`. Their events go onto SDL's queue.
    /// Their screenshots are the window as shown and the whole world at a pixel a cell,
    /// and the renderer's passes are surfaces of their own, "render.<pass>", for
    /// screenshots only (design 0019, D9). Shows the objects `camera` and `renderer` too.
    /// All must outlive the surfaces: call hide_surfaces() before the window goes.
    void show(Window &window, WorldRenderer &renderer, Camera &camera, const World &world,
              const PointToCell &mapping);
    /// Removes what show(Window...) added, but the camera, which the simulation keeps.
    void hide_surfaces();
    /// Runs agents' requests, on the loop's thread: once a frame, before anything else.
    void pump();
    /// Where Sonde's input last put the pointer, in the window's points; none before it
    /// has, and none without Sonde. For Window::begin_frame.
    std::optional<Vec> pointer() const;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mote
