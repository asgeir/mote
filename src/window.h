#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>

union SDL_Event;

namespace mote {

struct WindowConfig
{
    std::string title = "Mote";
    int width = 1280;
    int height = 768;
    bool vsync = true;
};

struct Size
{
    int width = 0;
    int height = 0;
};

/// The window, its OpenGL 3.3 core context and Dear ImGui's backends, for the loop
/// (design 0003, D7). Make it and use it on one thread.
class Window
{
public:
    /// Throws std::runtime_error, with SDL's reason, when it can't.
    explicit Window(const WindowConfig &config);
    ~Window();
    Window(const Window &) = delete;
    Window &operator=(const Window &) = delete;

    /// Gives each pending event to Dear ImGui, then to `handle`. Returns false once the
    /// window has been asked to close.
    bool poll_events(const std::function<void(const SDL_Event &)> &handle);
    /// Starts Dear ImGui's frame.
    void begin_frame();
    /// Clears, calls `draw_scene` with the viewport the whole window, draws ImGui over it,
    /// and presents.
    void end_frame(const std::function<void()> &draw_scene);

    Size pixel_size() const; ///< The drawable, in pixels.
    Size point_size() const; ///< The window, in the points events and ImGui use.
    std::uint32_t id() const; ///< SDL's id of the window, which its events carry.

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mote
