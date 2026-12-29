#pragma once

#include <mote/camera.h>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace mote {

/// A sound effect (design 0044, D6): files picked among at random, its bus, its gain, a
/// range of pitch, and how many may play at once.
struct SoundDef
{
    /// Files, relative to the scripts' `sounds/` folder ("step1.ogg").
    std::vector<std::string> files = { };
    std::string bus = "effects";
    float gain = 1;
    /// Pitch as a frequency ratio, picked between the two each time it plays.
    float pitch_low = 1;
    float pitch_high = 1;
    /// At most this many at once; one more stops the oldest.
    int voices = 8;
};

/// A piece of music (design 0044, D5): its file, its gain, and where each loop starts
/// again. Tempo, metre, layers and transitions are for later.
struct MusicDef
{
    /// A file, relative to the scripts' `music/` folder.
    std::string file = { };
    float gain = 1;
    /// Seconds into the file where each loop starts again.
    float loop_from = 0;
};

/// How a sound is played (design 0044, D6, D7).
struct PlayOptions
{
    /// Where it is, in cells: panned and quieter by its distance from the listener. None: it
    /// is heard as it is.
    std::optional<Vec> at = std::nullopt;
    /// Multiplies its definition's gain and pitch.
    float gain = 1;
    float pitch = 1;
    bool loop = false;
    /// Cells from the listener at which a placed sound falls silent.
    float range = 400;
};

/// A bus's fields (design 0044, D4).
struct BusFields
{
    float gain = 1;
    /// The low-pass filter's cutoff, in hertz; 20 000 and above does nothing.
    float low_pass = 20000;
};

/// Some of a bus's fields, to ease to: those not given are kept.
struct BusChange
{
    std::optional<float> gain = std::nullopt;
    std::optional<float> low_pass = std::nullopt;
};

/// What the player hears (design 0044): sound effects and music on named buses, mixed by
/// SDL3_mixer on SDL's audio thread. Everything here is called on one thread, the loop's;
/// play(), stop() and music() are asks, carried out by the next update() (D8).
class Sound
{
public:
    /// A bus, as Sonde shows it.
    struct BusState
    {
        std::string name;
        BusFields fields;
        /// The loudest sample mixed on it since the update before last, from 0.
        float peak = 0;
    };
    /// A sound playing, as Sonde shows it.
    struct Playing
    {
        std::uint32_t id = 0;
        std::string name;
        std::string bus;
        float gain = 0; ///< With its distance's.
        float left = 1; ///< Its pan: each channel's gain.
        float right = 1;
        std::optional<Vec> at = std::nullopt;
        bool looping = false;
    };

    /// Mixes into memory, with no device, and draws random numbers from `seed`. Sounds
    /// and music are found in `folder`'s `sounds/` and `music/`.
    explicit Sound(std::filesystem::path folder = { }, std::uint64_t seed = 1);
    ~Sound();
    Sound(const Sound &) = delete;
    Sound &operator=(const Sound &) = delete;
    Sound(Sound &&) = delete;
    Sound &operator=(Sound &&) = delete;

    /// Moves the mix to the default audio device. False, with the reason in device_error(),
    /// if none opens: the mix stays in memory, silent (D8).
    bool open_device();
    bool has_device() const noexcept;
    const std::string &device_error() const noexcept;

    /// Keeps `def` by name, replacing one of that name. Throws std::invalid_argument for
    /// a definition with no files, or a voices below 1.
    void define(const std::string &name, SoundDef def);
    void define_music(const std::string &name, MusicDef def);
    bool defined(std::string_view name) const;
    bool music_defined(std::string_view name) const;
    /// Drops every definition: the scripts' are read again after a reload.
    void forget_definitions();

    /// Loads the sound's files now rather than when it first plays. Throws
    /// std::runtime_error naming what is wrong: no such sound, or a file that doesn't load.
    void load(std::string_view name);

    /// Asks for the sound `name`: its definition, else the file `sounds/NAME.ogg` or
    /// `.wav`. Its id, which it keeps until it ends. Throws std::runtime_error as load()
    /// does.
    std::uint32_t play(std::string_view name, const PlayOptions &options = { });
    /// Stops it, fading out over `fade` seconds. Nothing if it has ended.
    void stop(std::uint32_t id, float fade = 0);
    /// Moves a placed sound.
    void move(std::uint32_t id, Vec at);
    /// Plays the piece `name` (its definition, else `music/NAME.ogg` or `.wav`), fading
    /// the one before out and this one in over `fade` seconds; empty fades to silence.
    /// Throws std::runtime_error as load() does.
    void music(std::string_view name, float fade = 0);
    /// The piece playing or fading in; empty for none.
    const std::string &music() const noexcept;

    /// Eases the bus's fields given from where they are now over `seconds`, making the bus
    /// if it is new (D4). Throws std::invalid_argument for a gain below 0 or a cutoff
    /// below 10 Hz.
    void bus(const std::string &name, const BusChange &change, float seconds = 0,
             Ease ease = Ease::linear);
    /// The bus's fields now; nullopt if there is no such bus.
    std::optional<BusFields> bus(std::string_view name) const;
    std::vector<BusState> buses() const;
    std::vector<Playing> playing() const;

    /// Where placed sounds are heard from. None: the camera's centre, which update() is
    /// given.
    void listener(std::optional<Vec> at) noexcept;

    /// Once a frame (D8): carries out the asks, eases the buses, pans placed sounds from
    /// `camera` (or the listener set), and pauses all but the music bus while `paused`.
    /// With no device, it mixes `seconds` of sound into memory.
    void update(float seconds, bool paused, Vec camera);

private:
    struct Impl;
    std::unique_ptr<Impl> d;
};

} // namespace mote
