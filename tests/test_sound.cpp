// What the player hears (design 0044): mixed into memory, with no device, and checked by
// the buses' peak meters.

#include <mote/materials.h>
#include <mote/simulation.h>
#include <mote/sound.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <numbers>
#include <string>
#include <vector>

using Catch::Matchers::ContainsSubstring;
using Catch::Matchers::WithinAbs;

namespace {

constexpr int rate = 48000;

/// A folder of files, removed at the end of the test.
class Folder
{
public:
    Folder()
    {
        static std::atomic<int> next = 0;
        m_path = std::filesystem::temp_directory_path()
                / ("mote-sound-" + std::to_string(next++) + "-"
                   + std::to_string(reinterpret_cast<std::uintptr_t>(this)));
        std::filesystem::remove_all(m_path);
        std::filesystem::create_directories(m_path);
    }
    ~Folder() { std::filesystem::remove_all(m_path); }
    Folder(const Folder &) = delete;
    Folder &operator=(const Folder &) = delete;

    /// A mono WAV of a sine at `hz`, `seconds` long, at full scale × `level`.
    void tone(const std::string &name, float hz, float seconds, float level = 0.8f) const
    {
        const auto frames = static_cast<std::uint32_t>(seconds * rate);
        std::vector<std::int16_t> pcm(frames);
        for (std::uint32_t i = 0; i < frames; ++i) {
            const float t = static_cast<float>(i) / rate;
            pcm[i] = static_cast<std::int16_t>(
                    32767.0f * level * std::sin(2.0f * std::numbers::pi_v<float> * hz * t));
        }
        const std::filesystem::path file = m_path / name;
        std::filesystem::create_directories(file.parent_path());
        std::ofstream out(file, std::ios::binary);
        const auto u32 = [&out](std::uint32_t v) {
            out.write(reinterpret_cast<const char *>(&v), 4);
        };
        const auto u16 = [&out](std::uint16_t v) {
            out.write(reinterpret_cast<const char *>(&v), 2);
        };
        const std::uint32_t bytes = frames * 2;
        out.write("RIFF", 4);
        u32(36 + bytes);
        out.write("WAVEfmt ", 8);
        u32(16);
        u16(1); // PCM
        u16(1); // mono
        u32(rate);
        u32(rate * 2);
        u16(2);
        u16(16);
        out.write("data", 4);
        u32(bytes);
        out.write(reinterpret_cast<const char *>(pcm.data()), bytes);
    }
    void write(const std::string &name, const std::string &text) const
    {
        const std::filesystem::path file = m_path / name;
        std::filesystem::create_directories(file.parent_path());
        std::ofstream(file) << text;
    }
    const std::filesystem::path &path() const { return m_path; }

private:
    std::filesystem::path m_path;
};

float peak(const mote::Sound &sound, const std::string &bus)
{
    for (const mote::Sound::BusState &b : sound.buses()) {
        if (b.name == bus)
            return b.peak;
    }
    FAIL("no bus " << bus);
    return 0;
}

/// A frame of 1/60 s, unpaused, the camera at the origin.
void frame(mote::Sound &sound, float seconds = 1.0f / 60, bool paused = false)
{
    sound.update(seconds, paused, { 0, 0 });
}

} // namespace

TEST_CASE("a sound plays on its bus, is heard there, and ends")
{
    const Folder folder;
    folder.tone("sounds/beep.wav", 440, 0.2f);
    mote::Sound sound(folder.path());
    CHECK(peak(sound, "effects") == 0);
    const std::uint32_t id = sound.play("beep");
    CHECK(id != 0);
    frame(sound, 0.05f);
    REQUIRE(sound.playing().size() == 1);
    CHECK(sound.playing()[0].name == "beep");
    CHECK(sound.playing()[0].bus == "effects");
    CHECK(peak(sound, "effects") > 0.5f);
    CHECK(peak(sound, "master") > 0.5f);
    CHECK(peak(sound, "music") == 0);
    frame(sound, 0.3f);
    frame(sound, 0.05f);
    CHECK(sound.playing().empty());
    CHECK(peak(sound, "effects") == 0);
}

TEST_CASE("a sound that isn't there is named, with where it was looked for")
{
    const Folder folder;
    mote::Sound sound(folder.path());
    try {
        sound.play("nothing");
        FAIL("played");
    } catch (const std::runtime_error &e) {
        CHECK_THAT(e.what(), ContainsSubstring("no sound \"nothing\""));
        CHECK_THAT(e.what(), ContainsSubstring("nothing.ogg or .wav"));
    }
    CHECK_THROWS_WITH(sound.play("../main"), ContainsSubstring("letters, digits and _"));
    CHECK_THROWS_WITH(sound.define("x", mote::SoundDef{ .files = { "../x.wav" } }),
                      ContainsSubstring("isn't a file in sounds/"));
}

TEST_CASE("a bus's low-pass keeps the low and cuts the high")
{
    const Folder folder;
    folder.tone("sounds/low.wav", 100, 2);
    folder.tone("sounds/high.wav", 8000, 2);
    const auto level = [&folder](const char *name, float cutoff) {
        mote::Sound sound(folder.path());
        sound.bus("effects", { .low_pass = cutoff });
        sound.play(name);
        frame(sound, 0.2f); // past the filter's start
        frame(sound, 0.2f);
        return peak(sound, "effects");
    };
    CHECK(level("low", 20000) > 0.75f);
    CHECK(level("low", 500) > 0.75f);
    // A second order, 4 octaves above the cutoff: about 1/256 of it.
    const float high = level("high", 20000);
    CHECK(high > 0.5f);
    CHECK(level("high", 500) < high / 100);
}

TEST_CASE("a bus's fields ease from where they are over seconds, and the rest are kept")
{
    const Folder folder;
    folder.tone("sounds/hum.wav", 200, 1);
    mote::Sound sound(folder.path());
    sound.play("hum", { .loop = true });
    frame(sound, 0.1f);
    CHECK(peak(sound, "effects") > 0.75f);

    sound.bus("effects", { .low_pass = 800 });
    sound.bus("effects", { .gain = 0 }, 1.0f);
    frame(sound, 0.5f);
    CHECK(sound.bus("effects")->gain == 0.5f);
    CHECK(sound.bus("effects")->low_pass == 800);
    frame(sound, 0.6f);
    CHECK(sound.bus("effects")->gain == 0);
    frame(sound, 0.1f);
    CHECK(peak(sound, "effects") == 0);

    CHECK_FALSE(sound.bus("voices"));
    sound.bus("voices", { .gain = 0.5f });
    CHECK(sound.bus("voices")->gain == 0.5f);
    CHECK_THROWS_WITH(sound.bus("effects", { .gain = -1 }), ContainsSubstring("0 or more"));
}

TEST_CASE("a placed sound is panned across the listener, and fades out with distance")
{
    const Folder folder;
    folder.tone("sounds/hum.wav", 200, 1);
    mote::Sound sound(folder.path());
    const std::uint32_t right = sound.play("hum", { .at = mote::Vec{ 100, 0 }, .loop = true });
    sound.play("hum", { .at = mote::Vec{ -100, 0 }, .loop = true });
    sound.play("hum", { .at = mote::Vec{ 0, 0 }, .loop = true });
    sound.play("hum", { .at = mote::Vec{ 0, 500 }, .loop = true });
    frame(sound);
    const std::vector<mote::Sound::Playing> p = sound.playing();
    REQUIRE(p.size() == 4);
    CHECK(p[0].right > p[0].left);
    CHECK(p[1].left > p[1].right);
    CHECK(p[2].left == p[2].right);
    CHECK_THAT(p[2].left, WithinAbs(1, 1e-6));
    CHECK(p[3].left == 0);
    CHECK(p[3].right == 0);

    // The listener moves to it, and so does the sound.
    sound.listener(mote::Vec{ 100, 0 });
    frame(sound);
    CHECK(sound.playing()[0].left == sound.playing()[0].right);
    sound.move(right, { 300, 0 });
    frame(sound);
    CHECK(sound.playing()[0].right > sound.playing()[0].left);
    // Without a listener, it is the camera.
    sound.listener(std::nullopt);
    sound.update(1.0f / 60, false, { 300, 0 });
    CHECK(sound.playing()[0].left == sound.playing()[0].right);
}

TEST_CASE("a definition limits how many of it play at once, stopping the oldest")
{
    const Folder folder;
    folder.tone("sounds/a.wav", 300, 1);
    folder.tone("sounds/b.wav", 400, 1);
    mote::Sound sound(folder.path());
    sound.define(
            "step",
            { .files = { "a.wav", "b.wav" }, .pitch_low = 0.9f, .pitch_high = 1.1f, .voices = 2 });
    const std::uint32_t first = sound.play("step");
    sound.play("step");
    frame(sound);
    sound.play("step");
    frame(sound);
    frame(sound, 0.05f); // the oldest's fade
    std::vector<std::uint32_t> ids;
    for (const mote::Sound::Playing &p : sound.playing())
        ids.push_back(p.id);
    CHECK(ids.size() == 2);
    CHECK(std::ranges::find(ids, first) == ids.end());
    CHECK_THROWS_WITH(sound.define("none", { }), ContainsSubstring("has no files"));
}

TEST_CASE("music crossfades from one piece to the next, and to silence")
{
    const Folder folder;
    folder.tone("music/calm.wav", 220, 2);
    folder.tone("music/fight.wav", 330, 2);
    mote::Sound sound(folder.path());
    sound.music("calm");
    CHECK(sound.music() == "calm");
    frame(sound, 0.1f);
    CHECK(peak(sound, "music") > 0.5f);
    CHECK(peak(sound, "effects") == 0);
    CHECK(sound.playing().empty()); // music isn't a sound effect

    sound.music("fight", 0.5f);
    CHECK(sound.music() == "fight");
    frame(sound, 0.25f);
    CHECK(peak(sound, "music") > 0.3f);
    sound.music("", 0.5f);
    CHECK(sound.music().empty());
    frame(sound, 0.6f);
    frame(sound, 0.1f);
    CHECK(peak(sound, "music") == 0);
    CHECK_THROWS_WITH(sound.music("none"), ContainsSubstring("no music \"none\""));
}

TEST_CASE("a paused loop silences all but the music")
{
    const Folder folder;
    folder.tone("sounds/hum.wav", 200, 1);
    folder.tone("music/tune.wav", 220, 2);
    mote::Sound sound(folder.path());
    sound.play("hum", { .loop = true });
    sound.music("tune");
    frame(sound, 0.1f);
    CHECK(peak(sound, "effects") > 0.5f);
    frame(sound, 0.1f, true);
    frame(sound, 0.1f, true);
    CHECK(peak(sound, "effects") == 0);
    CHECK(peak(sound, "music") > 0.5f);
    // Asked for while paused, it waits too.
    sound.play("hum");
    frame(sound, 0.1f, true);
    CHECK(peak(sound, "effects") == 0);
    frame(sound, 0.1f);
    frame(sound, 0.1f);
    CHECK(peak(sound, "effects") > 0.5f);
}

TEST_CASE("the scripts play sounds and music, from files and from definitions")
{
    const Folder folder;
    folder.write("main.lua", "");
    folder.tone("sounds/beep.wav", 440, 0.5f);
    folder.tone("sounds/step1.wav", 300, 0.5f);
    folder.write("sounds/step.lua",
                 R"(return { files = { "step1.wav" }, gain = 0.5, voices = 3 })");
    folder.tone("music/tune.wav", 220, 1);
    folder.write("music/fancy.lua", R"(return { file = "tune.wav", tempo = 120 })");
    folder.write("sounds/bad.lua", R"(return { files = { "step1.wav" }, loudness = 2 })");
    mote::Simulation simulation(mote::standard_materials(), 2, 2, 1, folder.path());
    REQUIRE(simulation.start());
    mote::Sound &sound = simulation.sound();

    CHECK(simulation.lua("return type(sound.play('beep'))") == "number");
    CHECK(simulation.lua("return sound.play('step', { x = 10, y = 0, loop = true })") == "2");
    CHECK(sound.defined("step"));
    CHECK(simulation.lua("return sound.play('nothing')")
                  .starts_with("nil, sound.play: no sound \"nothing\""));
    CHECK_THROWS_WITH(simulation.lua("sound.play('bad')"),
                      ContainsSubstring("sounds/bad.lua has no field \"loudness\""));
    CHECK_THROWS_WITH(simulation.lua("sound.play('beep', { x = 1 })"),
                      ContainsSubstring("both x and y"));
    CHECK(simulation.lua("return sound.music('tune', { fade = 0.5 })") == "true");
    CHECK_THROWS_WITH(simulation.lua("sound.music('fancy')"),
                      ContainsSubstring("tempo isn't done yet (design 0044, D5)"));
    sound.update(0.1f, false, { 0, 0 });
    CHECK(sound.playing().size() == 2);
    CHECK(sound.music() == "tune");

    CHECK(simulation.lua("sound.bus('effects', { low_pass = 800 }, 0.5, 'out')") == "true");
    sound.update(0.5f, false, { 0, 0 });
    CHECK(simulation.lua("local b = sound.bus('effects') return b.gain, b.low_pass") == "1, 800");
    CHECK(simulation.lua("return sound.bus('nowhere')") == "nil");
    CHECK(simulation.lua("sound.stop(2, 0.1) sound.listener(5, 5) sound.listener()").empty());
    CHECK(simulation.lua("sound.load({ 'beep', 'step' })").empty());
    CHECK_THROWS_WITH(simulation.lua("sound.load('nothing')"),
                      ContainsSubstring("no sound \"nothing\""));

    // A reload reads the definitions again.
    folder.write("sounds/step.lua", R"(return { files = { "step1.wav" }, voices = 1 })");
    REQUIRE(simulation.reload());
    CHECK_FALSE(sound.defined("step"));
    simulation.lua("sound.play('step')");
    CHECK(sound.defined("step"));
}
