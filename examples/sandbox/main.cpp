// The material sandbox (milestones 1 and 2): paint the standard materials into a stone
// basin and watch them settle, burn and dissolve; drop boxes and balls of the solids and
// watch them fall, float, burn and break. The engine's panel pauses and steps the world.
//
//     mote-sandbox [--frames N] [--seed S]
//
//     --frames N   quit after N frames, for a scripted run
//     --seed S     the world's seed (1 by default)
//
// Left button paints the chosen material, drops a box or a ball of it, or pushes the body
// under the pointer up, by the chosen tool; right button carves.

#include <mote/game.h>

#include <imgui.h>

#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>

namespace {

/// A wrong command line: main() says what, with the usage, and exits with 2.
struct Usage : std::runtime_error
{
    using std::runtime_error::runtime_error;
};

[[noreturn]] void usage(const std::string &problem)
{
    throw Usage(problem);
}

std::uint64_t number(std::string_view option, const char *text, bool allow_zero)
{
    const std::string_view value(text);
    std::uint64_t n = 0;
    const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), n);
    if (error != std::errc() || end != value.data() + value.size() || (n == 0 && !allow_zero)) {
        usage(std::string(option) + " takes a number" + (allow_zero ? "" : " above 0") + ", not \""
              + std::string(value) + "\"");
    }
    return n;
}

mote::RunConfig parse(int argc, char *const *argv)
{
    // The scripts' source folder, so an edit takes effect at F5 with no build (design
    // 0006, D9).
    mote::RunConfig config{ .title = "Mote sandbox",
                            .name = "mote-sandbox",
                            .scripts = MOTE_SANDBOX_SCRIPTS };
    for (int i = 1; i < argc; ++i) {
        const std::string_view option(argv[i]);
        if (option != "--frames" && option != "--seed" && option != "--scripts")
            usage("unknown argument \"" + std::string(option) + "\"");
        if (i + 1 == argc) {
            usage(std::string(option)
                  + (option == "--scripts" ? " needs a folder" : " needs a number"));
        }
        if (option == "--frames") {
            config.frame_limit = number(option, argv[++i], false);
        } else if (option == "--seed") {
            config.seed = number(option, argv[++i], true);
        } else {
            config.scripts = argv[++i];
        }
    }
    return config;
}

enum class Tool { paint, box, ball, push };

const char *tool_hint(Tool tool)
{
    switch (tool) {
    case Tool::paint:
        return "paints";
    case Tool::push:
        return "pushes a body up";
    case Tool::box:
    case Tool::ball:
        break;
    }
    return "drops a body of a solid";
}

class Sandbox : public mote::Game
{
public:
    void on_start(mote::World &world) override
    {
        const mote::MaterialId stone = world.materials().id("stone");
        const int w = world.width();
        const int h = world.height();
        world.fill_rect(0, h - 8, w - 1, h - 1, stone);
        world.fill_rect(0, h / 3, 7, h - 1, stone);
        world.fill_rect(w - 8, h / 3, w - 1, h - 1, stone);
        m_material = world.materials().id("sand");
    }

    void on_event(const mote::Event &event) override
    {
        using Type = mote::Event::Type;
        m_x = static_cast<int>(std::floor(event.x));
        m_y = static_cast<int>(std::floor(event.y));
        if (event.type == Type::mouse_down && event.button == 1) {
            if (m_tool == Tool::paint) {
                m_painting = true;
            } else {
                m_click = true;
            }
        }
        if (event.type == Type::mouse_down && event.button == 3)
            m_carving = true;
        if (event.type == Type::mouse_up && event.button == 1)
            m_painting = false;
        if (event.type == Type::mouse_up && event.button == 3)
            m_carving = false;
    }

    void on_ui(mote::World &world) override
    {
        // The brush works while the world is paused too, so it isn't tied to ticks.
        if (m_painting)
            world.spawn_circle(m_x, m_y, m_radius, m_material);
        if (m_carving)
            world.carve_circle(m_x, m_y, m_radius);
        if (m_click)
            click(world);
        m_click = false;

        // At the top right, clear of the engine's panel at the top left, which grows as
        // the engine shows more.
        ImGui::SetNextWindowPos(ImVec2(ImGui::GetIO().DisplaySize.x - 10, 10),
                                ImGuiCond_FirstUseEver, ImVec2(1, 0));
        ImGui::Begin("Brush");
        const auto &materials = world.materials().all();
        for (std::size_t i = 1; i < materials.size(); ++i) {
            if (ImGui::RadioButton(materials[i].name.c_str(), m_material == i))
                m_material = static_cast<mote::MaterialId>(i);
        }
        ImGui::SliderInt("Radius", &m_radius, 1, 24);
        ImGui::Separator();
        int tool = static_cast<int>(m_tool);
        ImGui::RadioButton("Paint", &tool, static_cast<int>(Tool::paint));
        ImGui::SameLine();
        ImGui::RadioButton("Box", &tool, static_cast<int>(Tool::box));
        ImGui::SameLine();
        ImGui::RadioButton("Ball", &tool, static_cast<int>(Tool::ball));
        ImGui::SameLine();
        ImGui::RadioButton("Push", &tool, static_cast<int>(Tool::push));
        m_tool = static_cast<Tool>(tool);
        ImGui::Text("Left %s, right carves", tool_hint(m_tool));
        if (!m_problem.empty())
            ImGui::TextColored(ImVec4(1, 0.5f, 0.3f, 1), "%s", m_problem.c_str());
        ImGui::Text("(%d, %d): %s", m_x, m_y, materials[world.material_at(m_x, m_y)].name.c_str());
        if (const auto body = world.body(world.body_at(m_x, m_y)))
            ImGui::Text("a body of %zu cells, %s", body->cells, body->awake ? "awake" : "asleep");
        if (ImGui::Button("Clear")) {
            world.clear();
            on_start(world);
        }
        ImGui::End();
    }

private:
    void click(mote::World &world)
    {
        m_problem.clear();
        if (m_tool == Tool::push) {
            if (const auto body = world.body(world.body_at(m_x, m_y)))
                world.push_body(world.body_at(m_x, m_y), 0, -60.0f * body->mass); // 60 cells/s up
            return;
        }
        if (world.materials()[m_material].state != mote::State::solid) {
            m_problem = "Bodies are made of solids: stone, wood or embers";
            return;
        }
        if (m_tool == Tool::box) {
            world.spawn_box(m_x - m_radius, m_y - m_radius, 2 * m_radius, 2 * m_radius, m_material);
        } else {
            world.spawn_ball(m_x, m_y, m_radius, m_material);
        }
    }

    mote::MaterialId m_material = 1;
    Tool m_tool = Tool::paint;
    std::string m_problem;
    bool m_click = false;
    int m_radius = 6;
    int m_x = 0;
    int m_y = 0;
    bool m_painting = false;
    bool m_carving = false;
};

} // namespace

int main(int argc, char *const *argv)
{
    mote::RunConfig config;
    try {
        config = parse(argc, argv);
    } catch (const Usage &wrong) {
        (void)std::fprintf(
                stderr,
                "mote-sandbox: %s\nusage: mote-sandbox [--frames N] [--seed S] [--scripts DIR]\n",
                wrong.what());
        return 2;
    }
    Sandbox sandbox;
    return mote::run(sandbox, mote::standard_materials(), config);
}
