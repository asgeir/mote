#include "render/window.h"

#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlgpu3.h>

#include <algorithm>
#include <stdexcept>
#include <vector>

namespace mote {

namespace {

[[noreturn]] void fail(const std::string &what)
{
    throw std::runtime_error(what + ": " + SDL_GetError());
}

/// The colour beyond the world, and under ImGui.
constexpr SDL_FColor clear_colour{ 0.04f, 0.04f, 0.05f, 1.0f };

} // namespace

struct Window::Private
{
    SDL_Window *window = nullptr;
    SDL_GPUDevice *device = nullptr;
    bool claimed = false;
    bool imgui_sdl = false;
    bool imgui_gpu = false;
    SDL_GPUTextureFormat format = SDL_GPU_TEXTUREFORMAT_INVALID;

    /// The frame drawn here when a screenshot is asked for, then copied to the window.
    SDL_GPUTexture *frame = nullptr;
    Size frame_size;
    std::unique_ptr<Readback> screenshot;
    std::vector<Readback *> readbacks; ///< Watched, the screenshot first.
    SDL_GPUFence *fence = nullptr; ///< The last frame that downloaded something.

    ~Private()
    {
        if (device != nullptr)
            SDL_WaitForGPUIdle(device);
        if (fence != nullptr)
            SDL_ReleaseGPUFence(device, fence);
        screenshot.reset();
        if (frame != nullptr)
            SDL_ReleaseGPUTexture(device, frame);
        if (imgui_gpu)
            ImGui_ImplSDLGPU3_Shutdown();
        if (imgui_sdl)
            ImGui_ImplSDL3_Shutdown();
        if (ImGui::GetCurrentContext())
            ImGui::DestroyContext();
        if (claimed)
            SDL_ReleaseWindowFromGPUDevice(device, window);
        if (device != nullptr)
            SDL_DestroyGPUDevice(device);
        if (window)
            SDL_DestroyWindow(window);
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
    }
};

Window::Window(const WindowConfig &config) : d(std::make_unique<Private>())
{
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO))
        fail("SDL_InitSubSystem(SDL_INIT_VIDEO)");
    d->window = SDL_CreateWindow(config.title.c_str(), config.width, config.height,
                                 SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!d->window)
        fail("SDL_CreateWindow");

    // The shader formats Mote builds (design 0019, D1); SDL picks the backend (D2).
#ifdef NDEBUG
    constexpr bool debug = false;
#else
    constexpr bool debug = true;
#endif
    d->device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_MSL, debug,
                                    nullptr);
    if (d->device == nullptr)
        fail("SDL_CreateGPUDevice");
    if (!SDL_ClaimWindowForGPUDevice(d->device, d->window))
        fail("SDL_ClaimWindowForGPUDevice");
    d->claimed = true;
    SDL_GPUPresentMode mode = SDL_GPU_PRESENTMODE_VSYNC;
    if (!config.vsync) {
        mode = SDL_WindowSupportsGPUPresentMode(d->device, d->window, SDL_GPU_PRESENTMODE_MAILBOX)
                ? SDL_GPU_PRESENTMODE_MAILBOX
                : SDL_GPU_PRESENTMODE_IMMEDIATE;
    }
    if (!SDL_SetGPUSwapchainParameters(d->device, d->window, SDL_GPU_SWAPCHAINCOMPOSITION_SDR,
                                       mode))
        fail("SDL_SetGPUSwapchainParameters");
    d->format = SDL_GetGPUSwapchainTextureFormat(d->device, d->window);
    d->screenshot = std::make_unique<Readback>(d->device);
    d->readbacks.push_back(d->screenshot.get());

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    // ImGui's flags are ints, by its design.
    // NOLINTNEXTLINE(bugprone-signed-bitwise)
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    ImGui::GetIO().IniFilename = nullptr;
    d->imgui_sdl = ImGui_ImplSDL3_InitForSDLGPU(d->window);
    ImGui_ImplSDLGPU3_InitInfo info;
    info.Device = d->device;
    info.ColorTargetFormat = d->format;
    d->imgui_gpu = ImGui_ImplSDLGPU3_Init(&info);
    if (!d->imgui_sdl || !d->imgui_gpu)
        throw std::runtime_error("Dear ImGui's SDL3 or SDL GPU backend didn't start");

    SDL_ShowWindow(d->window);
}

Window::~Window() = default;

bool Window::poll_events(const std::function<void(const SDL_Event &)> &handle)
{
    bool open = true;
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        ImGui_ImplSDL3_ProcessEvent(&event);
        if (event.type == SDL_EVENT_QUIT)
            open = false;
        if (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED
            && event.window.windowID == SDL_GetWindowID(d->window))
            open = false;
        handle(event);
    }
    return open;
}

Size Window::pixel_size() const
{
    Size size;
    SDL_GetWindowSizeInPixels(d->window, &size.width, &size.height);
    return size;
}

std::uint32_t Window::id() const
{
    return SDL_GetWindowID(d->window);
}

Size Window::point_size() const
{
    Size size;
    SDL_GetWindowSize(d->window, &size.width, &size.height);
    return size;
}

SDL_GPUDevice *Window::device() const noexcept
{
    return d->device;
}

SDL_GPUTextureFormat Window::format() const noexcept
{
    return d->format;
}

std::string_view Window::backend() const noexcept
{
    const char *name = SDL_GetGPUDeviceDriver(d->device);
    return name != nullptr ? name : "";
}

Readback &Window::screenshot()
{
    return *d->screenshot;
}

void Window::watch(Readback &readback)
{
    d->readbacks.push_back(&readback);
}

void Window::poll_readbacks()
{
    if (d->fence == nullptr || !SDL_QueryGPUFence(d->device, d->fence))
        return;
    SDL_ReleaseGPUFence(d->device, d->fence);
    d->fence = nullptr;
    for (Readback *readback : d->readbacks)
        readback->done();
}

void Window::begin_frame(std::optional<Vec> pointer)
{
    ImGui_ImplSDLGPU3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    if (pointer && SDL_GetMouseFocus() == nullptr)
        ImGui::GetIO().AddMousePosEvent(pointer->x, pointer->y);
    ImGui::NewFrame();
}

void Window::end_frame(
        const std::function<void(SDL_GPUCopyPass *)> &copy,
        const std::function<void(SDL_GPUCommandBuffer *, Size)> &render,
        const std::function<void(SDL_GPUCommandBuffer *, SDL_GPURenderPass *, Size)> &draw,
        const std::function<void(SDL_GPUCopyPass *)> &capture)
{
    ImGui::Render();
    ImDrawData *imgui = ImGui::GetDrawData();
    SDL_GPUCommandBuffer *commands = SDL_AcquireGPUCommandBuffer(d->device);
    if (commands == nullptr)
        fail("SDL_AcquireGPUCommandBuffer");
    SDL_GPUTexture *swapchain = nullptr;
    Uint32 width = 0;
    Uint32 height = 0;
    if (!SDL_WaitAndAcquireGPUSwapchainTexture(commands, d->window, &swapchain, &width, &height))
        fail("SDL_WaitAndAcquireGPUSwapchainTexture");
    if (swapchain == nullptr) { // minimised: nothing to draw on
        SDL_SubmitGPUCommandBuffer(commands);
        return;
    }
    const Size size{ static_cast<int>(width), static_cast<int>(height) };

    SDL_GPUCopyPass *uploads = SDL_BeginGPUCopyPass(commands);
    copy(uploads);
    SDL_EndGPUCopyPass(uploads);
    render(commands, size);
    ImGui_ImplSDLGPU3_PrepareDrawData(imgui, commands);

    // A screenshot draws the frame into a texture of its own, which then goes to the
    // window: the swapchain's texture may not be downloadable.
    const bool screenshot = d->screenshot->asked();
    if (screenshot
        && (d->frame == nullptr || d->frame_size.width != size.width
            || d->frame_size.height != size.height)) {
        if (d->frame != nullptr)
            SDL_ReleaseGPUTexture(d->device, d->frame);
        SDL_GPUTextureCreateInfo info{ };
        info.type = SDL_GPU_TEXTURETYPE_2D;
        info.format = d->format;
        info.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
        info.width = width;
        info.height = height;
        info.layer_count_or_depth = 1;
        info.num_levels = 1;
        d->frame = SDL_CreateGPUTexture(d->device, &info);
        if (d->frame == nullptr)
            fail("SDL_CreateGPUTexture");
        d->frame_size = size;
    }
    SDL_GPUColorTargetInfo target{ };
    target.texture = screenshot ? d->frame : swapchain;
    target.clear_color = clear_colour;
    target.load_op = SDL_GPU_LOADOP_CLEAR;
    target.store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(commands, &target, 1, nullptr);
    draw(commands, pass, size);
    ImGui_ImplSDLGPU3_RenderDrawData(imgui, commands, pass);
    SDL_EndGPURenderPass(pass);

    if (screenshot) {
        SDL_GPUBlitInfo blit{ };
        blit.source.texture = d->frame;
        blit.source.w = width;
        blit.source.h = height;
        blit.destination.texture = swapchain;
        blit.destination.w = width;
        blit.destination.h = height;
        blit.load_op = SDL_GPU_LOADOP_DONT_CARE;
        blit.filter = SDL_GPU_FILTER_NEAREST;
        SDL_BlitGPUTexture(commands, &blit);
    }
    const bool downloads = d->fence == nullptr
            && std::ranges::any_of(d->readbacks, [](const Readback *r) { return r->asked(); });
    if (downloads) {
        SDL_GPUCopyPass *downloading = SDL_BeginGPUCopyPass(commands);
        if (screenshot) {
            SDL_GPUTextureRegion region{ };
            region.texture = d->frame;
            region.w = width;
            region.h = height;
            region.d = 1;
            d->screenshot->download(downloading, region, d->format);
        }
        capture(downloading);
        SDL_EndGPUCopyPass(downloading);
        d->fence = SDL_SubmitGPUCommandBufferAndAcquireFence(commands);
        if (d->fence == nullptr)
            fail("SDL_SubmitGPUCommandBufferAndAcquireFence");
    } else {
        SDL_SubmitGPUCommandBuffer(commands);
    }
}

} // namespace mote
