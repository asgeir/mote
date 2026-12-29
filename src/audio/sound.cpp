// What the player hears (design 0044): SDL3_mixer's tracks on groups, one a bus, each with
// its gain, low-pass and meter (audio/bus_mix.h), and the asks of the loop's thread carried
// out once a frame (D8).

#include <mote/sound.h>

#include "audio/bus_mix.h"

#include <SDL3/SDL.h>
#include <SDL3_mixer/SDL_mixer.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <numbers>
#include <stdexcept>
#include <utility>

namespace mote {

namespace {

constexpr const char *master = "master";
constexpr const char *music_bus = "music";
constexpr const char *effects_bus = "effects";
/// The memory mix's format, and the one asked of a device.
constexpr SDL_AudioSpec mix_spec{ SDL_AUDIO_F32, 2, 48000 };
/// A sound stopped to make room for another fades over this, so it doesn't click.
constexpr float make_room_fade = 0.01f;

/// splitmix64: random numbers of the sound's own, so the world's are untouched (D6).
std::uint64_t next_random(std::uint64_t &state) noexcept
{
    std::uint64_t z = (state += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30U)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27U)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31U);
}

/// From 0 to 1, below 1.
float unit(std::uint64_t &state) noexcept
{
    return static_cast<float>(next_random(state) >> 40U) / static_cast<float>(1U << 24U);
}

/// A name: letters, digits and _, so it can't name a file outside its folder.
bool valid_name(std::string_view name) noexcept
{
    return !name.empty() && std::ranges::all_of(name, [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')
                || c == '_';
    });
}

/// A file within its folder: relative, and no part of it "..".
bool inside(const std::filesystem::path &file) noexcept
{
    if (file.empty() || file.is_absolute() || file.has_root_name())
        return false;
    return std::ranges::none_of(file,
                                [](const std::filesystem::path &part) { return part == ".."; });
}

std::string sdl_error()
{
    return SDL_GetError();
}

/// Each channel's gain for a sound at `dx` cells across from the listener and `distance`
/// away, silent at `range` (D7): equal power across, 1 in the middle, and falling off as
/// the square of the distance left.
std::pair<float, float> panned(float dx, float distance, float range) noexcept
{
    if (range <= 0)
        return { 0.0f, 0.0f };
    const float left_over = std::clamp(1.0f - distance / range, 0.0f, 1.0f);
    const float near = left_over * left_over;
    const float pan = std::clamp(dx / (range * 0.5f), -1.0f, 1.0f);
    const float angle = (pan + 1.0f) * std::numbers::pi_v<float> / 4.0f;
    const float left = std::fmin(1.0f, std::numbers::sqrt2_v<float> * std::cos(angle));
    const float right = std::fmin(1.0f, std::numbers::sqrt2_v<float> * std::sin(angle));
    return { left * near, right * near };
}

} // namespace

struct Sound::Impl
{
    struct Bus
    {
        std::string name;
        MIX_Group *group = nullptr; ///< None for the master, the mixer's own mix.
        std::unique_ptr<audio::BusMix> mix = std::make_unique<audio::BusMix>();
        BusFields from{ }, to{ }, now{ };
        float seconds = 0;
        float time = 0;
        Ease ease = Ease::linear;
        float peak = 0;
    };

    struct Voice
    {
        std::uint32_t id = 0;
        std::string name;
        std::string bus;
        MIX_Audio *audio = nullptr;
        MIX_Track *track = nullptr;
        float gain = 1;
        float pitch = 1;
        float range = 400;
        std::optional<Vec> at;
        bool loop = false;
        std::optional<float> stop; ///< Asked to stop, fading over these seconds.
        bool stopping = false; ///< Its track told to.
        float left = 1, right = 1;
    };

    struct Piece
    {
        std::string name;
        MIX_Track *track = nullptr;
    };

    std::filesystem::path folder;
    std::uint64_t random = 1;
    MIX_Mixer *mixer = nullptr;
    int rate = mix_spec.freq;
    int channels = mix_spec.channels;
    bool device = false;
    std::string device_error = "not asked for";
    std::map<std::string, SoundDef, std::less<>> sounds;
    std::map<std::string, MusicDef, std::less<>> pieces;
    std::map<std::filesystem::path, MIX_Audio *> loaded;
    std::vector<Bus> buses;
    std::vector<Voice> voices;
    std::uint32_t next_id = 1;
    std::optional<Vec> listener;
    bool paused = false;
    std::string music;
    std::optional<std::pair<std::string, float>> music_ask;
    Piece piece;
    std::vector<MIX_Track *> fading;
    std::vector<float> scratch;

    Impl(std::filesystem::path f, std::uint64_t seed) : folder(std::move(f)), random(seed)
    {
        if (!MIX_Init())
            throw std::runtime_error("mote::Sound: MIX_Init: " + sdl_error());
        mixer = MIX_CreateMixer(&mix_spec);
        if (mixer == nullptr) {
            MIX_Quit();
            throw std::runtime_error("mote::Sound: MIX_CreateMixer: " + sdl_error());
        }
        make_buses();
    }

    ~Impl()
    {
        close();
        MIX_Quit();
    }
    Impl(const Impl &) = delete;
    Impl &operator=(const Impl &) = delete;
    Impl(Impl &&) = delete;
    Impl &operator=(Impl &&) = delete;

    /// Ends everything on the mixer, and the mixer: what open_device() moves from.
    void close()
    {
        for (const Voice &v : voices) {
            if (v.track != nullptr)
                MIX_DestroyTrack(v.track);
        }
        voices.clear();
        if (piece.track != nullptr)
            MIX_DestroyTrack(piece.track);
        piece = { };
        music.clear();
        music_ask.reset();
        for (MIX_Track *t : fading)
            MIX_DestroyTrack(t);
        fading.clear();
        for (auto &[path, audio] : loaded)
            MIX_DestroyAudio(audio);
        loaded.clear();
        // The mixer first: its callbacks use the buses' mixes.
        MIX_DestroyMixer(mixer);
        mixer = nullptr;
        for (Bus &b : buses)
            b.group = nullptr; // destroyed with the mixer
    }

    /// The buses' groups and callbacks on the mixer, keeping their fields.
    void make_buses()
    {
        if (buses.empty()) {
            for (const char *name : { master, music_bus, effects_bus })
                buses.push_back(Bus{ .name = name });
        }
        for (Bus &b : buses)
            attach(b);
        SDL_AudioSpec spec{ };
        if (MIX_GetMixerFormat(mixer, &spec)) {
            rate = spec.freq;
            channels = spec.channels;
        }
    }

    void attach(Bus &b) const
    {
        if (b.name == master) {
            MIX_SetPostMixCallback(
                    mixer,
                    [](void *mix, MIX_Mixer *, const SDL_AudioSpec *spec, float *pcm, int n) {
                        static_cast<audio::BusMix *>(mix)->process(pcm, n, spec->channels,
                                                                   spec->freq);
                    },
                    b.mix.get());
            return;
        }
        b.group = MIX_CreateGroup(mixer);
        if (b.group == nullptr)
            throw std::runtime_error("mote::Sound: MIX_CreateGroup: " + sdl_error());
        MIX_SetGroupPostMixCallback(
                b.group,
                [](void *mix, MIX_Group *, const SDL_AudioSpec *spec, float *pcm, int n) {
                    static_cast<audio::BusMix *>(mix)->process(pcm, n, spec->channels, spec->freq);
                },
                b.mix.get());
        b.mix->set(b.now.gain, b.now.low_pass);
    }

    Bus *find_bus(std::string_view name)
    {
        const auto it = std::ranges::find(buses, name, &Bus::name);
        return it != buses.end() ? &*it : nullptr;
    }

    Bus &bus(const std::string &name)
    {
        if (Bus *b = find_bus(name))
            return *b;
        Bus &b = buses.emplace_back(Bus{ .name = name });
        attach(b);
        return b;
    }

    MIX_Audio *load_file(const std::filesystem::path &path, bool predecode)
    {
        if (const auto it = loaded.find(path); it != loaded.end())
            return it->second;
        MIX_Audio *audio = MIX_LoadAudio(mixer, path.string().c_str(), predecode);
        if (audio == nullptr)
            throw std::runtime_error("can't load " + path.string() + ": " + sdl_error());
        loaded.emplace(path, audio);
        return audio;
    }

    /// The file `kind/NAME.ogg` or `.wav`, if there is one.
    std::optional<std::string> found_file(std::string_view kind, std::string_view name) const
    {
        for (const char *extension : { ".ogg", ".wav" }) {
            std::string file = std::string(name) + extension;
            std::error_code error;
            if (std::filesystem::is_regular_file(folder / kind / file, error))
                return file;
        }
        return std::nullopt;
    }

    /// The sound's definition: its own, else its file's.
    SoundDef sound_def(std::string_view name) const
    {
        if (const auto it = sounds.find(name); it != sounds.end())
            return it->second;
        if (!valid_name(name)) {
            throw std::runtime_error("\"" + std::string(name)
                                     + "\" isn't a sound's name: letters, digits and _");
        }
        if (std::optional<std::string> file = found_file("sounds", name))
            return SoundDef{ .files = { std::move(*file) } };
        throw std::runtime_error("no sound \"" + std::string(name) + "\": no definition, and no "
                                 + (folder / "sounds" / name).string() + ".ogg or .wav");
    }

    MusicDef music_def(std::string_view name) const
    {
        if (const auto it = pieces.find(name); it != pieces.end())
            return it->second;
        if (!valid_name(name)) {
            throw std::runtime_error("\"" + std::string(name)
                                     + "\" isn't a piece's name: letters, digits and _");
        }
        if (std::optional<std::string> file = found_file("music", name))
            return MusicDef{ .file = std::move(*file) };
        throw std::runtime_error("no music \"" + std::string(name) + "\": no definition, and no "
                                 + (folder / "music" / name).string() + ".ogg or .wav");
    }

    std::vector<MIX_Audio *> load_sound(const SoundDef &def)
    {
        std::vector<MIX_Audio *> audio;
        audio.reserve(def.files.size());
        for (const std::string &file : def.files)
            audio.push_back(load_file(folder / "sounds" / file, true));
        return audio;
    }

    Sint64 frames(float seconds) const
    {
        return static_cast<Sint64>(std::fmax(0.0f, seconds) * static_cast<float>(rate));
    }

    void start(Voice &v)
    {
        v.track = MIX_CreateTrack(mixer);
        if (v.track == nullptr)
            return;
        MIX_SetTrackAudio(v.track, v.audio);
        MIX_SetTrackGroup(v.track, bus(v.bus).group);
        MIX_TagTrack(v.track, v.bus.c_str());
        MIX_SetTrackGain(v.track, v.gain);
        MIX_SetTrackFrequencyRatio(v.track, std::clamp(v.pitch, 0.01f, 100.0f));
        const SDL_PropertiesID options = SDL_CreateProperties();
        SDL_SetNumberProperty(options, MIX_PROP_PLAY_LOOPS_NUMBER, v.loop ? -1 : 0);
        MIX_PlayTrack(v.track, options);
        SDL_DestroyProperties(options);
        if (paused && v.bus != music_bus)
            MIX_PauseTrack(v.track);
    }

    void place(Voice &v, Vec listening)
    {
        if (!v.at)
            return;
        const float dx = v.at->x - listening.x;
        const float dy = v.at->y - listening.y;
        const auto [left, right] = panned(dx, std::hypot(dx, dy), v.range);
        v.left = left;
        v.right = right;
        if (v.track != nullptr) {
            const MIX_StereoGains gains{ left, right };
            MIX_SetTrackStereo(v.track, &gains);
        }
    }

    void change_music()
    {
        if (!music_ask)
            return;
        const auto [name, fade] = *music_ask;
        music_ask.reset();
        if (piece.track != nullptr) {
            MIX_StopTrack(piece.track, frames(fade));
            fading.push_back(piece.track);
            piece = { };
        }
        if (name.empty())
            return;
        const MusicDef def = music_def(name);
        MIX_Audio *audio = load_file(folder / "music" / def.file, false);
        piece.name = name;
        piece.track = MIX_CreateTrack(mixer);
        if (piece.track == nullptr)
            return;
        MIX_SetTrackAudio(piece.track, audio);
        MIX_SetTrackGroup(piece.track, bus(music_bus).group);
        MIX_TagTrack(piece.track, music_bus);
        MIX_SetTrackGain(piece.track, def.gain);
        const SDL_PropertiesID options = SDL_CreateProperties();
        SDL_SetNumberProperty(options, MIX_PROP_PLAY_LOOPS_NUMBER, -1);
        SDL_SetNumberProperty(
                options, MIX_PROP_PLAY_LOOP_START_FRAME_NUMBER,
                MIX_AudioMSToFrames(audio, static_cast<Sint64>(def.loop_from * 1000)));
        if (fade > 0)
            SDL_SetNumberProperty(options, MIX_PROP_PLAY_FADE_IN_FRAMES_NUMBER, frames(fade));
        MIX_PlayTrack(piece.track, options);
        SDL_DestroyProperties(options);
    }

    void ease_buses(float seconds)
    {
        for (Bus &b : buses) {
            if (b.time < b.seconds) {
                b.time = std::fmin(b.seconds, b.time + std::fmax(0.0f, seconds));
                const float t = eased(b.ease, b.time / b.seconds);
                b.now.gain = b.from.gain + (b.to.gain - b.from.gain) * t;
                b.now.low_pass = b.from.low_pass + (b.to.low_pass - b.from.low_pass) * t;
            } else {
                b.now = b.to;
            }
            b.mix->set(b.now.gain, b.now.low_pass);
        }
    }

    void pause(bool now)
    {
        if (now == paused)
            return;
        paused = now;
        for (const Bus &b : buses) {
            if (b.name == music_bus || b.name == master)
                continue;
            if (paused) {
                MIX_PauseTag(mixer, b.name.c_str());
            } else {
                MIX_ResumeTag(mixer, b.name.c_str());
            }
        }
    }

    /// Without a device, mixes `seconds` into memory, so sounds play on and end.
    void generate(float seconds)
    {
        if (device || seconds <= 0)
            return;
        const auto n =
                static_cast<std::size_t>(frames(seconds)) * static_cast<std::size_t>(channels);
        scratch.resize(n);
        if (n > 0)
            MIX_Generate(mixer, scratch.data(), static_cast<int>(n * sizeof(float)));
    }

    /// Drops the sounds that have ended.
    void reap()
    {
        std::erase_if(voices, [](Voice &v) {
            if (v.track == nullptr || MIX_TrackPlaying(v.track) || MIX_TrackPaused(v.track))
                return false;
            MIX_DestroyTrack(v.track);
            return true;
        });
        std::erase_if(fading, [](MIX_Track *t) {
            if (MIX_TrackPlaying(t))
                return false;
            MIX_DestroyTrack(t);
            return true;
        });
    }
};

Sound::Sound(std::filesystem::path folder, std::uint64_t seed)
    : d(std::make_unique<Impl>(std::move(folder), seed))
{
}

Sound::~Sound() = default;

bool Sound::open_device()
{
    if (d->device)
        return true;
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        d->device_error = "SDL_InitSubSystem(SDL_INIT_AUDIO): " + sdl_error();
        return false;
    }
    MIX_Mixer *mixer = MIX_CreateMixerDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &mix_spec);
    if (mixer == nullptr) {
        d->device_error = "MIX_CreateMixerDevice: " + sdl_error();
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        return false;
    }
    d->close();
    d->mixer = mixer;
    d->device = true;
    d->device_error.clear();
    d->make_buses();
    return true;
}

bool Sound::has_device() const noexcept
{
    return d->device;
}

const std::string &Sound::device_error() const noexcept
{
    return d->device_error;
}

void Sound::define(const std::string &name, SoundDef def)
{
    if (!valid_name(name))
        throw std::invalid_argument("\"" + name + "\" isn't a sound's name: letters, digits and _");
    if (def.files.empty())
        throw std::invalid_argument("sound \"" + name + "\" has no files");
    for (const std::string &file : def.files) {
        if (!inside(file)) {
            std::string message = "sound \"" + name + "\": \"";
            message += file;
            message += "\" isn't a file in sounds/";
            throw std::invalid_argument(message);
        }
    }
    if (def.voices < 1)
        throw std::invalid_argument("sound \"" + name + "\": voices must be 1 or more");
    if (!(def.gain >= 0) || !(def.pitch_low > 0) || !(def.pitch_high >= def.pitch_low)) {
        throw std::invalid_argument("sound \"" + name
                                    + "\": gain must be 0 or more, and pitch a range above 0");
    }
    d->sounds.insert_or_assign(name, std::move(def));
}

void Sound::define_music(const std::string &name, MusicDef def)
{
    if (!valid_name(name))
        throw std::invalid_argument("\"" + name + "\" isn't a piece's name: letters, digits and _");
    if (!inside(def.file)) {
        throw std::invalid_argument("music \"" + name + "\": \"" + def.file
                                    + "\" isn't a file in music/");
    }
    if (!(def.gain >= 0) || !(def.loop_from >= 0))
        throw std::invalid_argument("music \"" + name + "\": gain and loop_from must be 0 or more");
    d->pieces.insert_or_assign(name, std::move(def));
}

bool Sound::defined(std::string_view name) const
{
    return d->sounds.contains(name);
}

bool Sound::music_defined(std::string_view name) const
{
    return d->pieces.contains(name);
}

void Sound::forget_definitions()
{
    d->sounds.clear();
    d->pieces.clear();
}

void Sound::load(std::string_view name)
{
    d->load_sound(d->sound_def(name));
}

std::uint32_t Sound::play(std::string_view name, const PlayOptions &options)
{
    const SoundDef def = d->sound_def(name);
    const std::vector<MIX_Audio *> audio = d->load_sound(def);
    Impl::Voice v;
    v.id = d->next_id++;
    v.name = std::string(name);
    v.bus = def.bus;
    v.audio = audio[static_cast<std::size_t>(unit(d->random) * static_cast<float>(audio.size()))
                    % audio.size()];
    v.gain = def.gain * std::fmax(0.0f, options.gain);
    v.pitch = (def.pitch_low + (def.pitch_high - def.pitch_low) * unit(d->random)) * options.pitch;
    v.range = options.range;
    v.at = options.at;
    v.loop = options.loop;
    // Room for it: the oldest of its name that isn't already going stops (D6).
    const auto same = [&](const Impl::Voice &o) { return o.name == v.name && !o.stop; };
    if (std::ranges::count_if(d->voices, same) >= def.voices) {
        const auto oldest = std::ranges::find_if(d->voices, same);
        oldest->stop = make_room_fade;
    }
    d->voices.push_back(std::move(v));
    return d->voices.back().id;
}

void Sound::stop(std::uint32_t id, float fade)
{
    const auto it = std::ranges::find(d->voices, id, &Impl::Voice::id);
    if (it != d->voices.end())
        it->stop = std::fmax(0.0f, fade);
}

void Sound::move(std::uint32_t id, Vec at)
{
    const auto it = std::ranges::find(d->voices, id, &Impl::Voice::id);
    if (it != d->voices.end() && it->at)
        it->at = at;
}

void Sound::music(std::string_view name, float fade)
{
    if (name == d->music)
        return;
    if (!name.empty())
        d->load_file(d->folder / "music" / d->music_def(name).file, false);
    d->music = std::string(name);
    d->music_ask = { d->music, std::fmax(0.0f, fade) };
}

const std::string &Sound::music() const noexcept
{
    return d->music;
}

void Sound::bus(const std::string &name, const BusChange &change, float seconds, Ease ease)
{
    if (!valid_name(name))
        throw std::invalid_argument("\"" + name + "\" isn't a bus's name: letters, digits and _");
    if (change.gain && !(*change.gain >= 0))
        throw std::invalid_argument("bus \"" + name + "\": gain must be 0 or more");
    if (change.low_pass && !(*change.low_pass >= 10))
        throw std::invalid_argument("bus \"" + name + "\": low_pass must be 10 Hz or more");
    Impl::Bus &b = d->bus(name);
    b.from = b.now;
    if (change.gain)
        b.to.gain = *change.gain;
    if (change.low_pass)
        b.to.low_pass = std::fmin(*change.low_pass, audio::low_pass_off);
    b.seconds = std::isfinite(seconds) ? std::fmax(0.0f, seconds) : 0.0f;
    b.time = 0;
    b.ease = ease;
    if (b.seconds == 0) {
        b.now = b.to;
        b.mix->set(b.now.gain, b.now.low_pass);
    }
}

std::optional<BusFields> Sound::bus(std::string_view name) const
{
    const auto it = std::ranges::find(d->buses, name, &Impl::Bus::name);
    if (it == d->buses.end())
        return std::nullopt;
    return it->now;
}

std::vector<Sound::BusState> Sound::buses() const
{
    std::vector<BusState> out;
    for (const Impl::Bus &b : d->buses)
        out.push_back({ b.name, b.now, b.peak });
    return out;
}

std::vector<Sound::Playing> Sound::playing() const
{
    std::vector<Playing> out;
    for (const Impl::Voice &v : d->voices) {
        out.push_back({ .id = v.id,
                        .name = v.name,
                        .bus = v.bus,
                        .gain = v.gain * (v.at ? std::fmax(v.left, v.right) : 1.0f),
                        .left = v.left,
                        .right = v.right,
                        .at = v.at,
                        .looping = v.loop });
    }
    return out;
}

void Sound::listener(std::optional<Vec> at) noexcept
{
    d->listener = at;
}

void Sound::update(float seconds, bool paused, Vec camera)
{
    d->change_music();
    d->pause(paused);
    const Vec listening = d->listener.value_or(camera);
    for (Impl::Voice &v : d->voices) {
        if (v.track == nullptr && !v.stop)
            d->start(v);
        d->place(v, listening);
        if (v.stop && !v.stopping && v.track != nullptr) {
            MIX_StopTrack(v.track, d->frames(*v.stop));
            v.stopping = true;
        }
    }
    // A sound stopped before it started never starts.
    std::erase_if(d->voices, [](const Impl::Voice &v) { return v.track == nullptr && v.stop; });
    d->ease_buses(seconds);
    d->generate(seconds);
    for (Impl::Bus &b : d->buses)
        b.peak = b.mix->take_peak();
    d->reap();
}

} // namespace mote
