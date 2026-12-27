// The sandbox: for now a window with an ImGui panel, so the engine's dependencies are
// exercised end to end. Milestone 1 turns it into the material sandbox.
//
//     mote-sandbox [--frames N]     N: quit after N frames, for a scripted run

#include <mote/introspection.h>
#include <mote/marks.h>
#include <mote/version.h>
#include <mote/window.h>

#include <imgui.h>

#include <charconv>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <string>
#include <string_view>

namespace {

[[noreturn]] void usage(const char *problem)
{
    std::fprintf(stderr, "mote-sandbox: %s\nusage: mote-sandbox [--frames N]\n", problem);
    std::exit(2);
}

// 0 means no limit.
std::uint64_t frame_limit(int argc, char **argv)
{
    std::uint64_t frames = 0;
    for (int i = 1; i < argc; ++i) {
        if (std::string_view(argv[i]) != "--frames")
            usage((std::string("unknown argument \"") + argv[i] + "\"").c_str());
        if (i + 1 == argc)
            usage("--frames needs a number");
        const std::string_view value(argv[++i]);
        const auto [end, error] =
                std::from_chars(value.data(), value.data() + value.size(), frames);
        if (error != std::errc() || end != value.data() + value.size() || frames == 0)
            usage((std::string("--frames takes a number above 0, not \"") + argv[i] + "\"")
                          .c_str());
    }
    return frames;
}

const char *sonde_state(const mote::Introspection &introspection)
{
    if (!mote::introspection_available())
        return "not in this build";
    return introspection.running() ? "listening" : "didn't start";
}

} // namespace

int main(int argc, char **argv)
{
    const std::uint64_t limit = frame_limit(argc, argv);

    // Sonde starts before the window, and stops after it (Sonde's design 0068).
    mote::Introspection introspection("mote-sandbox", std::string(mote::version()));

    try {
        mote::Window window({ .title = "Mote sandbox" });
        std::uint64_t frame = 0;
        while (window.poll_events() && (limit == 0 || frame < limit)) {
            introspection.pump();
            MOTE_MARK("frame.start", frame);

            window.begin_frame();
            ImGui::Begin("Mote");
            ImGui::Text("Mote %s", std::string(mote::version()).c_str());
            ImGui::Text("%.1f frames a second", static_cast<double>(ImGui::GetIO().Framerate));
            ImGui::Text("Sonde: %s", sonde_state(introspection));
            ImGui::End();
            window.end_frame();

            MOTE_MARK("render.done", frame);
            ++frame;
        }
        std::printf("mote-sandbox: %llu frames\n", static_cast<unsigned long long>(frame));
    } catch (const std::exception &error) {
        std::fprintf(stderr, "mote-sandbox: %s\n", error.what());
        return 1;
    }
    return 0;
}
