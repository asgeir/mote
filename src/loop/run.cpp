#include <mote/game.h>
#include <mote/introspection.h>
#include <mote/marks.h>
#include <mote/version.h>

#include "introspection/introspection.h"
#include "loop/loop_state.h"
#include "loop/effects_editor.h"
#include "loop/point_to_cell.h"
#include "render/renderer.h"
#include "scripting/scripts.h"
#include "loop/sdl_input.h"
#include "loop/simulation_impl.h"
#include "render/window.h"
#include "world/world_access.h"

#include <SDL3/SDL.h>
#include <imgui.h>

#include <cmath>
#include <cstdio>
#include <exception>
#include <string>
#include <string_view>
#include <vector>

namespace mote {

namespace {

/// 60 ticks a second (design 0003, D7).
constexpr std::uint64_t tick_ns = 1'000'000'000 / 60;
/// The most ticks a frame runs; time beyond them is dropped.
constexpr int max_ticks_per_frame = 4;

/// The engine's own panel: the loop's state and controls.
/// The scripts' part of the panel (design 0006, D10).
void scripts_panel(Scripts &scripts)
{
    ImGui::Separator();
    if (!scripts.enabled()) {
        ImGui::TextUnformatted("Scripts: none");
        return;
    }
    const Scripts::Status &status = scripts.status();
    ImGui::Text("Scripts: %s, %llu reloads, %llu errors", status.loaded ? "running" : "not running",
                static_cast<unsigned long long>(status.reloads),
                static_cast<unsigned long long>(status.errors));
    if (ImGui::Button("Reload scripts (F5)"))
        scripts.reload();
    if (!status.last_error.empty()) {
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 40.0f);
        ImGui::TextColored(ImVec4(1, 0.5f, 0.3f, 1), "%s", status.last_error.c_str());
        ImGui::PopTextWrapPos();
    }
}

/// The sound's part of the panel (design 0044, D8): whether it reaches a device, and each
/// bus's level.
void sound_panel(const Sound &sound)
{
    if (sound.has_device()) {
        ImGui::TextUnformatted("Sound:");
    } else {
        ImGui::Text("Sound: silent (%s)", sound.device_error().c_str());
        return;
    }
    for (const Sound::BusState &bus : sound.buses()) {
        ImGui::SameLine();
        ImGui::Text("%s %.2f", bus.name.c_str(), static_cast<double>(bus.peak));
    }
}

void engine_panel(const World &world, LoopState &state, const Introspection &introspection,
                  Scripts &scripts, const Sound &sound, EffectsEditor &editor,
                  std::string_view backend)
{
    ImGui::SetNextWindowPos(ImVec2(10, 10), ImGuiCond_FirstUseEver);
    ImGui::Begin("Mote");
    ImGui::Text("Mote %s, %.0f frames a second", std::string(version()).c_str(),
                static_cast<double>(ImGui::GetIO().Framerate));
    const char *sonde = nullptr;
    if (!introspection_available()) {
        sonde = "not in this build";
    } else if (introspection.running()) {
        sonde = "listening";
    } else {
        sonde = "didn't start";
    }
    ImGui::Text("Sonde: %s; GPU: %.*s", sonde, static_cast<int>(backend.size()), backend.data());
    sound_panel(sound);
    ImGui::Separator();
    ImGui::Text("Tick %llu, %d this frame", static_cast<unsigned long long>(world.tick()),
                state.ticks_last_frame);
    ImGui::Text("%zu chunks awake, %zu cells changed", world.awake_chunks(), world.updated_cells());
    ImGui::Text("%zu bodies, %zu awake, %zu shapes; %zu particles", world.body_count(),
                world.awake_bodies(), world.shape_count(), world.particle_count());
    ImGui::Checkbox("Pause", &state.paused);
    ImGui::SameLine();
    if (ImGui::Button("Step")) {
        state.paused = true;
        state.step();
    }
    // The effects editor (design 0041, D1), on this row, so the panel keeps its height.
    ImGui::SameLine();
    if (ImGui::Button("Effects..."))
        editor.open = !editor.open;
    ImGui::Checkbox("Show the chunks' dirty rectangles", &state.show_chunks);
    ImGui::Checkbox("Show the bodies' shapes and the terrain's chains", &state.show_shapes);
    ImGui::Checkbox("Show the triggers", &state.show_triggers);
    // The back layer and the backdrops hidden (design 0042, D10), on this row, so the
    // panel keeps its height.
    ImGui::SameLine();
    ImGui::Checkbox("Hide what's behind", &state.hide_behind);
    scripts_panel(scripts);
    ImGui::End();
}

/// Outlines the rectangle each awake chunk visited, and the chunks' grid, through the
/// camera's view (design 0019).
void chunk_overlay(const World &world, const PointToCell &mapping)
{
    ImDrawList *draw = ImGui::GetBackgroundDrawList();
    const auto at = [&mapping](float x, float y) {
        float px = 0;
        float py = 0;
        mapping.unmap(x, y, px, py);
        return ImVec2(px, py);
    };
    const auto w = static_cast<float>(world.width());
    const auto h = static_cast<float>(world.height());
    for (int x = 0; x <= world.width(); x += World::chunk_size) {
        draw->AddLine(at(static_cast<float>(x), 0), at(static_cast<float>(x), h),
                      IM_COL32(255, 255, 255, 30));
    }
    for (int y = 0; y <= world.height(); y += World::chunk_size) {
        draw->AddLine(at(0, static_cast<float>(y)), at(w, static_cast<float>(y)),
                      IM_COL32(255, 255, 255, 30));
    }
    WorldAccess::for_each_dirty_rect(world, [&](int x0, int y0, int x1, int y1) {
        const ImVec2 a = at(static_cast<float>(x0), static_cast<float>(y0));
        const ImVec2 b = at(static_cast<float>(x1 + 1), static_cast<float>(y1 + 1));
        draw->AddRect(a, b, IM_COL32(255, 60, 60, 200));
    });
}

/// The trigger volumes (design 0039, D7): each outlined, brighter while something is in it.
void trigger_overlay(const World &world, const PointToCell &mapping)
{
    ImDrawList *draw = ImGui::GetBackgroundDrawList();
    const auto at = [&mapping](float x, float y) {
        float px = 0;
        float py = 0;
        mapping.unmap(x, y, px, py);
        return ImVec2(px, py);
    };
    world.for_each_trigger([&](TriggerId, const TriggerState &t) {
        const bool holds = !t.bodies.empty() || t.filled;
        const ImU32 colour = holds ? IM_COL32(255, 120, 255, 255) : IM_COL32(200, 90, 200, 140);
        const float thickness = holds ? 2.0f : 1.0f;
        const TriggerDef &d = t.def;
        if (d.radius > 0) {
            // Round the cells' centres the circle takes: (x0, y0) is a cell, so its centre
            // is half a cell in.
            const ImVec2 centre =
                    at(static_cast<float>(d.x0) + 0.5f, static_cast<float>(d.y0) + 0.5f);
            const ImVec2 edge = at(static_cast<float>(d.x0) + 0.5f + static_cast<float>(d.radius),
                                   static_cast<float>(d.y0) + 0.5f);
            draw->AddCircle(centre, edge.x - centre.x, colour, 0, thickness);
        } else {
            const ImVec2 a = at(static_cast<float>(std::min(d.x0, d.x1)),
                                static_cast<float>(std::min(d.y0, d.y1)));
            const ImVec2 b = at(static_cast<float>(std::max(d.x0, d.x1) + 1),
                                static_cast<float>(std::max(d.y0, d.y1) + 1));
            draw->AddRect(a, b, colour, 0, 0, thickness);
        }
    });
}

/// The wireframe (design 0005, D10): bodies' polygons in yellow, terrain chains in cyan.
void shape_overlay(const World &world, const PointToCell &mapping)
{
    ImDrawList *draw = ImGui::GetBackgroundDrawList();
    std::vector<ImVec2> points;
    const auto outline = [&](std::span<const float> xy, ImU32 colour) {
        points.clear();
        for (std::size_t i = 0; i + 1 < xy.size(); i += 2) {
            float px = 0;
            float py = 0;
            mapping.unmap(xy[i], xy[i + 1], px, py);
            points.emplace_back(px, py);
        }
        draw->AddPolyline(points.data(), static_cast<int>(points.size()), colour,
                          ImDrawFlags_Closed, 1.0f);
    };
    WorldAccess::for_each_terrain_loop(
            world, [&](std::span<const float> xy) { outline(xy, IM_COL32(60, 220, 255, 200)); });
    WorldAccess::for_each_body_shape(
            world, [&](std::span<const float> xy) { outline(xy, IM_COL32(255, 230, 60, 220)); });
}

bool to_event(const SDL_Event &in, const PointToCell &mapping, Event &out)
{
    const ImGuiIO &io = ImGui::GetIO();
    switch (in.type) {
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (io.WantCaptureMouse && in.type == SDL_EVENT_MOUSE_BUTTON_DOWN)
            return false;
        out.type = in.type == SDL_EVENT_MOUSE_BUTTON_DOWN ? Event::Type::mouse_down
                                                          : Event::Type::mouse_up;
        out.button = in.button.button;
        mapping.map(in.button.x, in.button.y, out.x, out.y);
        return true;
    case SDL_EVENT_MOUSE_MOTION:
        out.type = Event::Type::mouse_move;
        mapping.map(in.motion.x, in.motion.y, out.x, out.y);
        return true;
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
        // A release always comes through, so that a key held into a panel is let go
        // (design 0045, D8).
        if (io.WantCaptureKeyboard && in.type == SDL_EVENT_KEY_DOWN)
            return false;
        out.type = in.type == SDL_EVENT_KEY_DOWN ? Event::Type::key_down : Event::Type::key_up;
        out.key = SDL_GetKeyName(in.key.key);
        return true;
    default:
        return false;
    }
}

/// The back layer and the backdrops (design 0042): hidden by the panel's checkbox, and
/// the backdrops' pictures read again after a reload (D5).
void behind(World &world, const LoopState &state, const Scripts &scripts, WorldRenderer &renderer,
            std::uint64_t &reloads)
{
    if (scripts.status().reloads != reloads) {
        reloads = scripts.status().reloads;
        renderer.forget_backdrops();
    }
    world.set_back_drawn(!state.hide_behind);
    renderer.hide_backdrops(state.hide_behind);
}

/// Hands an input event on: F5 reloads the scripts, before the scripts or the game see it
/// (design 0006, D10); the rest goes to the scripts, then the game (D3).
void dispatch(const Event &event, Simulation &simulation, Game &game)
{
    if (SimulationAccess::scripts(simulation).enabled() && event.key == "F5") {
        if (event.type == Event::Type::key_down)
            simulation.reload();
        return;
    }
    simulation.event(event);
    game.on_event(event);
}

/// An SDL event, to the effects editor, the actions (design 0045) and the hooks. What
/// the editor takes, the actions see only the releases of (D8).
void handle(const SDL_Event &in, EffectsEditor &editor, const PointToCell &mapping,
            SdlInput &sdl_input, Simulation &simulation, Game &game)
{
    const bool taken = editor.take(in, mapping);
    const ImGuiIO &io = ImGui::GetIO();
    sdl_input.handle(in, taken || io.WantCaptureKeyboard, taken || io.WantCaptureMouse);
    if (taken)
        return;
    Event event;
    if (to_event(in, mapping, event))
        dispatch(event, simulation, game);
}

/// The renderer's images Sonde's screenshots read back (designs 0019, 0020, 0026, 0027,
/// 0031).
void watch_readbacks(Window &window, WorldRenderer &renderer)
{
    window.watch(renderer.cells());
    window.watch(renderer.light());
    window.watch(renderer.scene());
    window.watch(renderer.glow());
    window.watch(renderer.flames());
    window.watch(renderer.medium());
    window.watch(renderer.cloud());
}

/// Removes Sonde's surfaces of the window when it goes.
struct SurfacesShown
{
    Introspection &introspection;
    explicit SurfacesShown(Introspection &shown) : introspection(shown) { }
    ~SurfacesShown() { introspection.hide_surfaces(); }
    SurfacesShown(const SurfacesShown &) = delete;
    SurfacesShown &operator=(const SurfacesShown &) = delete;
    SurfacesShown(SurfacesShown &&) = delete;
    SurfacesShown &operator=(SurfacesShown &&) = delete;
};

/// The overlays the engine's panel turned on.
/// Runs the ticks the time since the last frame, `elapsed`, owes with what was left over,
/// at most max_ticks_per_frame of them, dropping the rest when too slow; none while
/// paused. Returns how many ran.
int catch_up(const LoopState &state, std::uint64_t &accumulated, std::uint64_t elapsed)
{
    int ticks = 0;
    if (state.paused) {
        accumulated = 0;
        return 0;
    }
    accumulated += elapsed;
    while (accumulated >= tick_ns && ticks < max_ticks_per_frame) {
        state.step();
        accumulated -= tick_ns;
        ++ticks;
    }
    if (accumulated >= tick_ns) // too slow: drop the rest
        accumulated = 0;
    return ticks;
}

void overlays(const World &world, const LoopState &state, const PointToCell &mapping)
{
    if (state.show_chunks)
        chunk_overlay(world, mapping);
    if (state.show_shapes)
        shape_overlay(world, mapping);
    if (state.show_triggers)
        trigger_overlay(world, mapping);
}

/// The simulation's sound, moved to a device, or left silent in memory if none opens
/// (design 0044, D8), and shown to Sonde, with the actions (design 0045). Updated once a
/// frame, after the ticks.
Sound &open_sound(Simulation &simulation, Introspection &introspection)
{
    Sound &sound = simulation.sound();
    if (!sound.open_device())
        (void)std::fprintf(stderr, "mote: no sound: %s\n", sound.device_error().c_str());
    introspection.show(sound);
    introspection.show(simulation.input()); // design 0045, D9
    return sound;
}

/// Where the saves are (design 0046, D3): the run's folder, or SDL's pref path for the
/// game's name, which SDL makes. None if SDL can't give one.
std::filesystem::path saves_folder(const RunConfig &config)
{
    if (!config.saves.empty())
        return config.saves;
    char *pref = SDL_GetPrefPath("Mote", config.name.c_str());
    if (pref == nullptr) {
        (void)std::fprintf(stderr, "mote: no folder for saves: %s\n", SDL_GetError());
        return { };
    }
    std::filesystem::path folder(pref);
    SDL_free(pref);
    return folder;
}

/// The minimap's picture brought up to date where the sight saw (design 0078, D4), timed.
void keep_minimap(World &world, std::uint64_t frame)
{
    MOTE_MARK("minimap.start", frame);
    world.update_minimap();
    MOTE_MARK("minimap.done", frame);
}

int run_loop(Game &game, const Materials &materials, const RunConfig &config)
{
    Simulation simulation(materials, config.chunks_x, config.chunks_y, config.seed, config.scripts);
    World &world = simulation.world();
    Scripts &scripts = SimulationAccess::scripts(simulation);
    LoopState state;
    state.paused = config.paused;
    state.step = [&] {
        simulation.step();
        game.on_tick(world);
    };

    // Sonde starts before the window, and stops after it (Sonde's design 0068).
    Introspection introspection(config.name, std::string(version()));
    introspection.show(world, state, scripts);
    Sound &sound = open_sound(simulation, introspection);

    Window window(
            { .title = config.title, .width = world.width() * 2, .height = world.height() * 2 });
    WorldRenderer renderer(window.device(), window.format());
    SdlInput sdl_input(simulation.input(), scripts.folder()); // design 0045
    renderer.set_folder(scripts.folder()); // the backdrops' pictures (design 0042, D5)
    std::uint64_t reloads = 0;
    watch_readbacks(window, renderer);
    Camera &camera = simulation.camera();
    PointToCell mapping;
    EffectsEditor editor;
    std::uint64_t laid_out = SDL_GetTicksNS();
    float frame_seconds = 0;
    // The camera moves once a frame, by the frame's time (design 0019, D4).
    const auto lay_out = [&] {
        const Size pixels = window.pixel_size();
        const Size points = window.point_size();
        mapping.density = points.width > 0
                ? static_cast<float>(pixels.width) / static_cast<float>(points.width)
                : 1.0f;
        const std::uint64_t now = SDL_GetTicksNS();
        const float seconds = static_cast<float>(now - laid_out) / 1e9f;
        laid_out = now;
        frame_seconds = std::fmin(seconds, 0.25f);
        mapping.view = camera.update(frame_seconds, world, pixels.width, pixels.height);
        mapping.pixels_wide = static_cast<float>(pixels.width);
        mapping.pixels_high = static_cast<float>(pixels.height);
    };
    // Sonde's input tools and screenshots, through the window (designs 0007 and 0019).
    // Removed before the window goes, which is before Sonde's port.
    introspection.show(window, renderer, camera, world, mapping);
    const SurfacesShown surfaces_shown{ introspection };

    simulation.set_saves_folder(saves_folder(config));
    simulation.set_args(config.args);
    simulation.start();
    // A game's hook that throws ends the run, but the scripts still get on_quit and the
    // player's settings are still written, as when the window closes.
    try {
        game.on_start(world);

        std::uint64_t accumulated = 0;
        std::uint64_t last = SDL_GetTicksNS();
        for (std::uint64_t frame = 0; config.frame_limit == 0 || frame < config.frame_limit;
             ++frame) {
            MOTE_MARK("frame.start", frame);
            // Laid out before the pump, so that the world surface maps cells through this
            // frame's layout (design 0007).
            lay_out();
            window.poll_readbacks();
            introspection.pump();
            const bool open = window.poll_events([&](const SDL_Event &in) {
                introspection.report(in); // design 0065, D3
                handle(in, editor, mapping, sdl_input, simulation, game);
            });
            if (!open)
                break;
            sdl_input.point(mapping); // the cell under the mouse (design 0058, D3)
            game.on_frame(world, frame_seconds); // design 0066, D4

            const std::uint64_t now = SDL_GetTicksNS();
            state.ticks_last_frame = catch_up(state, accumulated, now - last);
            last = now;
            sound.update(frame_seconds, state.paused, camera.view().centre); // design 0044, D8

            window.begin_frame(introspection.pointer());
            engine_panel(world, state, introspection, scripts, sound, editor, window.backend());
            editor.draw(world, scripts, mapping);
            simulation.ui();
            game.on_ui(world);
            overlays(world, state, mapping);
            introspection.show_handover(); // design 0065, D5
            // ImGui focuses the first panel it makes, and with keyboard navigation on, a
            // focused panel takes the keys: the game would get none until the world was
            // clicked. The world has the keys at the start.
            if (frame == 0)
                ImGui::SetWindowFocus(nullptr);
            const View &view = camera.view();
            behind(world, state, scripts, renderer, reloads);
            keep_minimap(world, frame);
            window.end_frame(
                    [&](SDL_GPUCopyPass *copy) {
                        renderer.upload(copy, world, view, static_cast<int>(mapping.pixels_wide),
                                        static_cast<int>(mapping.pixels_high));
                    },
                    [&](SDL_GPUCommandBuffer *commands, Size size) {
                        renderer.render(commands, world, view, size.width, size.height,
                                        frame_seconds);
                    },
                    [&](SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, Size) {
                        renderer.draw(commands, pass, world, view, mapping.density);
                    },
                    [&](SDL_GPUCopyPass *copy) { renderer.capture(copy); });
            // Where materials emit visual particles and the wind is worked out (design 0025,
            // D4, D5): what was just drawn.
            world.set_view(renderer.cells_x(), renderer.cells_y(), renderer.cells_wide(),
                           renderer.cells_high());
            MOTE_MARK("render.done", frame);
        }
    } catch (...) {
        simulation.quit();
        throw;
    }
    simulation.quit(); // on_quit, then the settings written (design 0046, D9)
    return 0;
}

} // namespace

int run(Game &game, const Materials &materials, const RunConfig &config)
{
    try {
        return run_loop(game, materials, config);
    } catch (const std::exception &error) {
        (void)std::fprintf(stderr, "%s: %s\n", config.name.c_str(), error.what());
        return 1;
    }
}

} // namespace mote
