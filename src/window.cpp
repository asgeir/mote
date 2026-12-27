#include "window.h"

#include <SDL3/SDL.h>
#include <glad/glad.h>
#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <imgui_impl_sdl3.h>

#include <stdexcept>

namespace mote {

namespace {

[[noreturn]] void fail(const std::string &what)
{
    throw std::runtime_error(what + ": " + SDL_GetError());
}

} // namespace

struct Window::Private
{
    SDL_Window *window = nullptr;
    SDL_GLContext context = nullptr;
    bool imgui_sdl = false;
    bool imgui_gl = false;

    ~Private()
    {
        if (imgui_gl)
            ImGui_ImplOpenGL3_Shutdown();
        if (imgui_sdl)
            ImGui_ImplSDL3_Shutdown();
        if (ImGui::GetCurrentContext())
            ImGui::DestroyContext();
        if (context)
            SDL_GL_DestroyContext(context);
        if (window)
            SDL_DestroyWindow(window);
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
    }
};

Window::Window(const WindowConfig &config) : d(std::make_unique<Private>())
{
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO))
        fail("SDL_InitSubSystem(SDL_INIT_VIDEO)");

    // 3.3 core is the renderer's baseline (design 0002, D2); macOS gives it only with the
    // forward-compatible flag.
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

    d->window = SDL_CreateWindow(config.title.c_str(), config.width, config.height,
                                 SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE
                                         | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!d->window)
        fail("SDL_CreateWindow");
    d->context = SDL_GL_CreateContext(d->window);
    if (!d->context)
        fail("SDL_GL_CreateContext");
    if (!SDL_GL_MakeCurrent(d->window, d->context))
        fail("SDL_GL_MakeCurrent");
    SDL_GL_SetSwapInterval(config.vsync ? 1 : 0);

    if (!gladLoadGLLoader(reinterpret_cast<GLADloadproc>(SDL_GL_GetProcAddress)))
        throw std::runtime_error("gladLoadGLLoader: couldn't load OpenGL 3.3 core");

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    // ImGui's flags are ints, by its design.
    // NOLINTNEXTLINE(bugprone-signed-bitwise)
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    ImGui::GetIO().IniFilename = nullptr;
    d->imgui_sdl = ImGui_ImplSDL3_InitForOpenGL(d->window, d->context);
    d->imgui_gl = ImGui_ImplOpenGL3_Init("#version 330 core");
    if (!d->imgui_sdl || !d->imgui_gl)
        throw std::runtime_error("Dear ImGui's SDL3 or OpenGL3 backend didn't start");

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

void Window::begin_frame()
{
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
}

void Window::end_frame(const std::function<void()> &draw_scene)
{
    ImGui::Render();
    const Size size = pixel_size();
    glViewport(0, 0, size.width, size.height);
    glClearColor(0.04f, 0.04f, 0.05f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    draw_scene();
    glViewport(0, 0, size.width, size.height);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    SDL_GL_SwapWindow(d->window);
}

} // namespace mote
