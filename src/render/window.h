#pragma once

#include "mote/camera.h"
#include "render/gpu.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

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

/// The window, its GPU device (SDL's GPU API, design 0019) and Dear ImGui's backends, for
/// the loop (design 0003, D7). Make it and use it on one thread.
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
    /// Starts ImGui's frame. `pointer`, in points, is where Sonde's input put the pointer
    /// (design 0007): while the real mouse is outside the window, ImGui's SDL3 backend
    /// puts the real cursor there each frame, so it is given to ImGui again after that.
    void begin_frame(std::optional<Vec> pointer = std::nullopt);
    /// Draws and presents a frame: `copy` uploads, in a copy pass; `render` records passes
    /// of its own, for the window's size, before the window's (design 0026, D1); `draw`
    /// draws, in a render pass to the window cleared to the clear colour, and ImGui draws
    /// over it. Then, if a read-back is asked for, `capture` downloads, in a copy pass
    /// after the render pass; the window's own screenshot is taken there too.
    void
    end_frame(const std::function<void(SDL_GPUCopyPass *)> &copy,
              const std::function<void(SDL_GPUCommandBuffer *, Size)> &render,
              const std::function<void(SDL_GPUCommandBuffer *, SDL_GPURenderPass *, Size)> &draw,
              const std::function<void(SDL_GPUCopyPass *)> &capture);
    /// Finishes the read-backs whose frame the GPU has done. Call it once a frame, before
    /// Sonde's pump, which takes them.
    void poll_readbacks();
    /// A read-back that downloads in `capture`: the window finishes it with its frame.
    void watch(Readback &readback);

    /// The window as shown, the world and ImGui, for Sonde (design 0019, D9).
    Readback &screenshot();

    SDL_GPUDevice *device() const noexcept;
    SDL_GPUTextureFormat format() const noexcept; ///< The swapchain's.
    std::string_view backend() const noexcept; ///< "metal", "vulkan", "direct3d12".
    Size pixel_size() const; ///< The drawable, in pixels.
    Size point_size() const; ///< The window, in the points events and ImGui use.
    std::uint32_t id() const; ///< SDL's id of the window, which its events carry.

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mote
