#pragma once

#include <memory>
#include <string>

namespace mote {

struct WindowConfig
{
    std::string title = "Mote";
    int width = 1280;
    int height = 720;
    bool vsync = true;
};

/// The game's window: an SDL3 window with an OpenGL 3.3 core context, and Dear ImGui
/// set up on both. A placeholder until milestone 1's design settles the engine's loop
/// and renderer; it exists so the sandbox exercises every dependency of design 0002.
///
/// Throws std::runtime_error when SDL, the context or the GL loader fails.
class Window
{
public:
    explicit Window(const WindowConfig &config);
    ~Window();
    Window(const Window &) = delete;
    Window &operator=(const Window &) = delete;

    /// Handles pending events. False once the window has been asked to close.
    bool poll_events();

    /// Starts a frame: ImGui calls are valid until end_frame().
    void begin_frame();

    /// Clears to the background, draws ImGui and presents the frame.
    void end_frame();

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mote
