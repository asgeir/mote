# 0044: Sound

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-29 |
| **Updated** | 2026-12-29 |
| **Implemented in** | "Implement design 0044: sound" (2026-12-29) |
| **Related** | [0019](0019-the-gpu-renderer-and-the-camera.md) (the camera, whose easing the buses copy), [0026](0026-post-processing.md) (`camera:look`, fields eased over seconds), [0030](0030-a-structure-for-the-source-files.md) (the source's directories), [0040](0040-effects.md) (definitions in files of their own, loaded by name), [0042](0042-a-background-layer.md) (files beside the scripts), [0043](0043-animated-characters.md) (a figure's events, for footsteps and a swing) |

## Summary

Mote makes no sound. This document adds what the player hears: sound effects and
music, played from Lua. Every sound goes to a **bus**, a named mix with its own volume
and a low-pass filter, both eased over seconds as `camera:look` eases its fields. A
sound effect is a file, or a definition in `sounds/NAME.lua` that picks among files and
varies their pitch, and it can be played at a place in the world, panned and quieter by
its distance from the listener. Music is played by name, and a new piece crossfades
from the old. So combat music that starts when a fight does is one call, and a muffled
world under water is one call to the effects bus. Music that changes on the beat, and
music in layers, are left for later, and the shape of a piece's definition leaves room
for them. The mixing is SDL3_mixer's, on SDL's audio thread.

## Motivation

A game without sound feels unfinished, however it looks. The roguelike has fights,
swords, potions that shatter, fire and water, and they are all silent.

### Goals

- Sound effects, played from Lua, once or looping, at a place in the world or not.
- Music, which changes from one piece to another with a crossfade.
- A mix the game can shape as it plays: each bus's volume and a low-pass filter, eased
  over seconds. Under water is the effects bus's low-pass, eased down as the player
  dives.
- Variation, so that a footstep repeated is not the same sound each time.
- Seen through Sonde, so an agent can check what plays without hearing it.
- Room for adaptive music: changes on the next beat or bar, a piece in layers whose
  volumes follow the game, and a short phrase that bridges two pieces.

### Non-goals

- **Sound in the simulation:** noise that spreads through the grid and round corners,
  which monsters hear. The roadmap's Later list has it, and it stays there, for a
  document of its own. This document is what the player hears, as the renderer is what
  the player sees.
- Changes on the beat, layers and bridges: their shape is set here (D5), and their code
  comes in a later document.
- Reverb, echo and other effects than a low-pass. A bus's effects are a list, so more
  can be added.
- Occlusion: a sound behind a wall is as loud as one in the open.
- Sound from materials and bodies by themselves, such as an impact's thud. The game
  plays them from `on_hit`.

## Prior art

- **SDL3_mixer 3**
  ([wiki](https://wiki.libsdl.org/SDL3_mixer/CategorySDLMixer),
  [MIX_PlayTrack](https://wiki.libsdl.org/SDL3_mixer/MIX_PlayTrack),
  [MIX_StopTrack](https://wiki.libsdl.org/SDL3_mixer/MIX_StopTrack),
  [MIX_SetTrackCookedCallback](https://wiki.libsdl.org/SDL3_mixer/MIX_SetTrackCookedCallback),
  [source](https://github.com/libsdl-org/SDL_mixer/blob/main/CMakeLists.txt),
  [releases](https://github.com/libsdl-org/SDL_mixer/releases)). The mixer for SDL3,
  under the zlib licence. 3.2.6 is the latest release (30 November 2026), and vcpkg's
  baseline already has it; it needs SDL 3.4 or later, and Mote has 3.5.2. Tracks play
  loaded audio with loops, a fade in (`MIX_PROP_PLAY_FADE_IN_MILLISECONDS_NUMBER`) and a
  fade out (`MIX_StopTrack(track, fade_out_frames)`); `MIX_SetTrackGain`,
  `MIX_SetTrackStereo` and `MIX_SetTrackFrequencyRatio` set a track's volume, pan and
  pitch; tags start and stop tracks together; groups of tracks have a callback on their
  mix. WAV, FLAC, MP3 and Ogg Vorbis decode with no other library (dr_flac, dr_mp3 and
  stb_vorbis, built in). It has no filters: a group's or a track's callback is where
  one goes. Timing is in sample frames. `MIX_CreateMixer` mixes into memory, with no
  device. *Used* (D2).
- **miniaudio** ([manual](https://miniaud.io/docs/manual/index.html),
  [source](https://github.com/mackron/miniaudio)). One C file, public domain or MIT-0,
  0.11.26 in vcpkg's baseline. A node graph under an engine of sounds and groups, with
  low-pass filters (`ma_lpf`), fades, starts scheduled in sample frames, and
  spatialisation. WAV, FLAC and MP3 are built in; Vorbis is not, so stb_vorbis would be
  wired in by hand. *Not suitable* as the mixer: more than Mote needs, a device layer of
  its own beside SDL's, and no Vorbis. Its Butterworth low-pass is the shape of the
  filter here (D4).
- **Godot's audio buses**
  ([Audio buses](https://docs.godotengine.org/en/stable/tutorials/audio/audio_buses.html)).
  Any number of named buses, each with effects applied in order, routed into the master
  bus. *Used*: named buses, each with its effects in order (D3, D4); only a low-pass now.
- **Godot's AudioStreamInteractive and AudioStreamSynchronized**
  ([interactive](https://docs.godotengine.org/en/stable/classes/class_audiostreaminteractive.html),
  [synchronized](https://docs.godotengine.org/en/stable/classes/class_audiostreamsynchronized.html)).
  Interactive music is clips with names and transitions between them: from a clip (or
  any) to another, leaving now, on the next beat, on the next bar or at the end, entering
  at the start or at the same position, with a fade in beats and an optional filler clip
  between. Synchronized music is up to 32 streams started at the same moment, each with
  its own volume. *Used* as the shape of a piece's definition that later work fills in
  (D5): a piece's tempo and metre, layers, and transitions with `at`, a fade and a
  bridge. Only crossfades now.
- **FMOD Studio and Wwise.** Proprietary middleware, used by many games for adaptive
  music. *Not suitable*: their licences, and a tool of their own to author in. Their
  documentation pages came back empty to our fetch, so nothing here rests on them.
- **The camera's easing** ([design 0019](0019-the-gpu-renderer-and-the-camera.md),
  [0026](0026-post-processing.md)). `camera:look(fields, seconds)` eases the fields
  given from where they are, and leaves the rest. *Used*: a bus's fields are eased the
  same way (D4).

## Decisions

### D1. What this document covers

- **A (recommended): what the player hears: sound effects and music, on buses whose
  volume and low-pass the game eases, with room for adaptive music.** The combat music
  and the underwater muffle the maintainer asked for both work with it.
- B: A, and changes on the beat and layers now. More to build and to check, for music
  the roguelike doesn't have yet.
- C: A, and sound in the simulation, which monsters hear. Two different things: one is a
  mixer, the other a field in the grid like light. Each is enough for a document.

*Decided (2026-12-29):* A, as recommended.

### D2. What mixes the sound

- **A (recommended): SDL3_mixer.** It is SDL's own, under the same licence, in vcpkg's
  baseline, and built on the SDL Mote already opens. It decodes WAV, FLAC, MP3 and Ogg
  Vorbis with nothing else, fades, pans, changes pitch, groups tracks, and mixes into
  memory for tests. A low-pass is Mote's own: a biquad filter of some thirty lines, run
  in a group's callback.
- B: miniaudio. Filters and scheduled starts are built in, but it has a device layer of
  its own beside SDL's, and Vorbis needs wiring in.
- C: SDL3's audio streams, with Mote's own mixing and stb_vorbis. No new library but
  stb, and everything else (fades, pans, groups, decoding) written here.

*Decided (2026-12-29):* A, as recommended.

### D3. How the mix is shaped

- **A (recommended): named buses, each with a volume and effects, into a master.** A
  bus is a group of tracks in SDL3_mixer. The engine makes `master`, `music` and
  `effects`, and the game can make more (`voices`, `ambience`) with
  `sound.bus(name, fields)`. Every sound plays on a bus; the master's fields act on all.
- B: two fixed buses, music and effects. Enough for the roguelike today, but the first
  "everything but the music" needs a third.
- C: a graph of nodes, as miniaudio has. Any routing, but more than a 2D game needs.

*Decided (2026-12-29):* A, as recommended.

### D4. What a bus can change, and how

- **A (recommended): its `gain` and a `low_pass` cutoff in hertz, eased over seconds:
  `sound.bus("effects", { low_pass = 800 }, 0.4)`.** The low-pass is a second-order
  Butterworth filter, with nothing done above 20 000 Hz, its default. Easing works as
  `camera:look`'s: the fields given, from where they are now, the rest kept. Its effects
  are a list in the code, so a high-pass or a reverb is one more entry later.
- B: A, with a high-pass and a reverb now. Nothing asks for them yet.
- C: values set at once, eased by the game each tick. Every game writes the same ramp,
  and 60 changes a second click unless the filter smooths them anyway.

*Decided (2026-12-29):* A, as recommended.

### D5. How music changes

- **A (recommended): `sound.music(name, { fade = seconds })` plays a piece and fades out
  the one before; `sound.music(nil)` fades to silence.** A piece is a file in `music/`,
  or a definition `music/NAME.lua` naming its file, its gain and its loop point. The
  definition's shape leaves room for later work: `tempo` and `metre`, which a change `at
  = "bar"` or `"beat"` needs; `layers`, files played together whose volumes the game
  sets; and `transitions`, from one piece to another with an `at`, a fade and a
  `bridge`. Now they are refused with a message that they are not done yet, rather than
  ignored.
- B: music as one more sound on the music bus, started and stopped by the game. No
  crossfade but the game's own, and no shape for what comes later.
- C: Godot's interactive music now: clips, transitions on the beat, bridges. D1, B.

*Decided (2026-12-29):* A, as recommended.

### D6. What a sound effect is

- **A (recommended): a file, or a definition `sounds/NAME.lua` with its files, picked
  among at random, its bus, gain, a range of pitch, and how many may play at once.**
  `sound.play("step")` finds `sounds/step.lua`, else `sounds/step.ogg`, `.wav`, `.flac`
  or `.mp3`. A random pick and pitch take random numbers of the sound's own, seeded
  from the world's seed, so the world's are untouched and a replay picks the same. When
  too many play, the oldest stops. Loaded when first played, or ahead
  with `sound.load(names)`.
- B: files only, with any variation in the game's scripts. Every game writes the same
  random pick.
- C: definitions only. A one-off sound then needs a file of its own to name it.

*Decided (2026-12-29):* A, as recommended.

### D7. Where a sound is

- **A (recommended): a sound played with `x` and `y` is panned by where it is across
  the listener, and quieter with distance, to silence at a `range` in cells (default
  400).** The listener is the camera's centre, unless the game sets it:
  `sound.listener(x, y)`, which the roguelike sets to the player. A looping sound can
  move: `sound.move(id, x, y)`. A sound without a place is heard as it is.
- B: SDL3_mixer's 3D position, with the world as a plane. Its attenuation is not in
  cells, and the wiki calls it "not meant to be a full 3D audio engine".
- C: no places; the game pans and sets the gain. Every game computes the same.

*Decided (2026-12-29):* A, as recommended.

### D8. When sounds are played, and on what thread

- **A (recommended): Lua and C++ ask on the loop's thread, during a tick or a frame,
  and the asks are applied once a frame, after the ticks; the mixing is on SDL's audio
  thread.** A tick never waits on audio. A bus's eased values and the listener are
  passed to the filters by atomics. When the loop pauses (the panel's Pause, or a run
  stepped through Sonde), the effects bus pauses and the music plays on. If no device
  opens, as on CI, Mote mixes into memory and says so in the panel: the game runs the
  same, silent.
- B: applied at once, from inside the tick. Ticks run several to a frame and in bursts,
  so sounds would start in bunches anyway, and the tick would lock the mixer.
- C: sound on a thread of Mote's own. SDL3_mixer already has one.

*Decided (2026-12-29):* A, as recommended.

### D9. What Lua and Sonde see

- **A (recommended): a `sound` global, as `camera` is, and a `sound` object in
  Sonde.** In Lua: `sound.play(name, opts)` gives an id; `sound.stop(id, fade)`,
  `sound.move`, `sound.music`, `sound.bus`, `sound.listener` and `sound.load`. In
  Sonde: the buses with their gain, low-pass and a peak meter of the last frame; the
  sounds playing, with name, bus, gain and place; the music and where it is fading to;
  and methods `play`, `stop` and `music`. A peak meter lets an agent see that a sound
  played, and a low-pass, without hearing.
- B: sound functions on `world`. The world is the simulation, and sound is not in it
  (design 0030).
- C: no Sonde object. An agent could only check through Lua what it asked for, not what
  is heard.

*Decided (2026-12-29):* A, as recommended.

### D10. Sounds for the games

- **A (recommended): the roguelike gets a few effects and two pieces, made by a script
  in `tools/` from noise and tones, and checked in.** Footsteps on the figures' walk
  frames (a `step` event), the sword's swing on its `hit` frame, a potion's break, an
  explosion, a bite; a dungeon piece and a combat piece, which plays while a monster
  hunts the player; and the effects bus muffled while the player is under water. Made
  here, they need no licence and no download. They will sound plain, and better ones
  replace them later.
- B: a free pack of sounds (CC0), downloaded and checked in. Better sounds, with a
  licence to record and a download for the maintainer to agree to.
- C: no sounds in the games yet. Nothing would use the engine's sound (AGENTS.md:
  use Mote on Mote).

*Decided (2026-12-29):* A, as recommended.

## Design

### The pieces

```
Lua / C++ (loop's thread)          SDL3_mixer (SDL's audio thread)
  sound.play, sound.music  ──asks──►  tracks ─► bus groups ─► master ─► device
  sound.bus (eased)        ──atomics─►            low-pass     low-pass   (or memory)
```

A new directory, `src/audio/`, holds the mixer, the buses and the filter. It is outside
the simulation, so design 0030's check keeps the world from including it. The public
API is `include/mote/sound.h`, with a `Sound` class that `run()` owns beside the
renderer and hands to the scripts.

### Buses

| Field | Meaning | Default |
|---|---|---|
| `gain` | The bus's volume, 0 and up | 1 |
| `low_pass` | The low-pass filter's cutoff, in hertz | 20 000 (off) |

`sound.bus(name, fields, seconds, ease)` eases the fields given, as `camera:look` does,
making the bus if it is new; `sound.bus(name)` gives its fields now, as a table.
`master`, `music` and `effects` always exist.

### Sound effects

```lua
-- sounds/step.lua
return {
    files = { "step1.ogg", "step2.ogg", "step3.ogg" },
    bus = "effects",       -- default
    gain = 0.6,
    pitch = { 0.9, 1.1 },  -- a range, picked at random each time
    voices = 4,            -- at most this many at once; a fifth stops the oldest
}
```

`sound.play(name, { x =, y =, gain =, pitch =, loop = false, range = 400 })` gives an
id, or nil and a message if the sound doesn't exist.

### Music

```lua
-- music/combat.lua
return {
    file = "combat.ogg",
    gain = 0.8,
    loop_from = 4.0,  -- seconds into the file where each loop starts again
    -- Later (refused now): tempo, metre, layers, transitions.
}
```

`sound.music("combat", { fade = 1.5 })`. Only one piece plays; a new one fades in while
the old fades out over the same time.

## Alternatives considered

- **Sound in the simulation first.** Monsters that hear are more of the game than
  music is, but the player hearing nothing would still need this document's mixer.
  This comes first because everything after it needs it.
- **A sound definition and a music definition as one kind.** Music loops, crossfades
  and later changes on the beat; an effect varies and is placed. They share a file
  format and little else.

## Implementation notes

All in "Implement design 0044: sound" (2026-12-29).

- **Only WAV and Ogg Vorbis.** D2 and D6 counted on SDL3_mixer decoding FLAC and MP3
  with nothing else. Its own build does, with dr_flac and dr_mp3, but vcpkg's port turns
  both off and offers libflac and mpg123 as features instead. Rather than two more
  libraries, a name finds `NAME.ogg` or `NAME.wav`, and a definition may name any file
  that one of SDL3_mixer's decoders reads.
- **The master bus is the mixer's own mix.** SDL3_mixer's groups don't nest: each mixes
  into the final mix. So `music`, `effects` and the game's buses are groups, and
  `master` is the callback on the whole mix (`MIX_SetPostMixCallback`). A bus's gain is
  applied in its callback with its low-pass, ramped across each buffer so that a change
  doesn't click, not by `MIX_SetTagGain`. The low-pass is the second-order Butterworth
  of Robert Bristow-Johnson's "Audio EQ Cookbook". Denormals in its tail are flushed to
  0: through Sonde, a paused bus's peak read 5.6e-45.
- **Where the sound lives.** `Simulation` owns the `Sound`, as it owns the camera, mixed
  into memory, so that tests and tools hear it through the meters with no device.
  `run()` moves it to the default device before the scripts start. In memory, each
  `update()` mixes its frame's seconds, so sounds end and the meters move as they would.
- **A sound asked for while the loop is paused starts paused** (D8), with the rest of
  its bus, rather than playing alone.
- **A definition may give one `file`** instead of a list of `files`.
- **Sonde's `play`** finds a definition only once a script has used its name, or a file.
  Reading `sounds/NAME.lua` needs the scripts' state, which the `sound` object doesn't
  have.
- **`eased` is public,** in `camera.h`: the buses ease by the camera's curves (D4).
- **The roguelike's sounds are WAV.** Python's standard library writes WAV and no Ogg,
  and `tools/make_sounds.py` needs nothing else. They take 1.1 MB, most of it the two
  pieces of music, at 22 050 Hz and mono. Footsteps are a `step` event on the walk
  frames of the player, people, goblins and rats; the combat piece plays while any
  creature's foe is the player, and for 300 ticks after.
- **Checked through Sonde,** with `SDL_AUDIO_DRIVER=dummy`, so the checks made no sound
  on the machine. In the roguelike:
  - the dungeon piece played from the start;
  - walking played footsteps, and the swing, a goblin's bites and a blast were heard,
    counted by wrapping `sound.play` in Lua: "bite=2 step=3 swing=1" in two seconds;
  - with an awake goblin after the player, the music changed to `combat`;
  - diving in a walled pool took the effects bus's low-pass to 600 Hz;
  - paused, a blast asked for through Sonde left the effects bus's peak at 0 and the
    music's at 0.25; unpaused, the blast's peak was 0.64.

## Open questions

- Should a material carry sounds (a footstep on stone or in water), as it carries
  light? It would make D10's footsteps the engine's, not the game's.
- Does the hearing document reuse `sound.play`'s places, so that one call is both what
  the player hears and what monsters hear?

## References

- [docs/roadmap.md](../roadmap.md): the Later entry on sound in the simulation.
- `src/loop/run.cpp`: the loop, where the asks are applied once a frame.
- `src/scripting/lua_camera.cpp`: the camera's easing, which the buses follow.
