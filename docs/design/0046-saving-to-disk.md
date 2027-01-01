# 0046: Saving to disk

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-29 |
| **Updated** | 2026-12-29 |
| **Implemented in** | "Implement design 0046: saving to disk" (2026-12-29) |
| **Updated by** | [0068](0068-a-clock-that-lasts-across-sessions.md) (a world's file gains a `NEXT` section), [0069](0069-how-far-a-save-file-is-trusted.md) (what reading a file checks) |
| **Related** | [0006](0006-scripting.md) (the scripts, and their reload), [0010](0010-state-that-survives-a-reload.md) (`keep`), [0016](0016-the-game-loop.md) (`world.save`, saved worlds in memory), [0044](0044-sound.md) (the volume, a setting), [0045](0045-input-as-actions.md) (the bindings, a setting) |

## Summary

A Mote game can't be quit and continued. `world.save` keeps a world in memory, through
a reload but not past quitting, and `keep` holds the scripts' data the same way. This
document adds **saves on disk**. A save holds what a reload keeps: the world, the
worlds the scripts saved, and `keep`. Reading one is a reload from disk: the scripts
start again with the save's `keep`, in the save's world, and their `on_load` runs. The
global `saves` writes, reads, lists and removes them. Beside the saves, a `settings`
table, plain data as `keep` is, is read when the game starts and written when it quits:
the volume and the key bindings go there, if the game puts them there.

## Motivation

The roguelike's run lasts as long as the process. Closing the window ends it, and a
crash loses it. A game made with Mote can't offer the most basic thing a game does:
"Continue".

Saving to disk also unblocks two other things:
- **The bindings** of [design 0045](0045-input-as-actions.md) last until the game quits.
  Its D1 left saving them for this design.
- **A world to explore** (the roadmap) keeps the places the player has left. Its
  requirements ask how places left behind are kept, which needs saving to disk.

Mote already has most of a save. `World::Saved` is a whole world as a value: its cells,
bodies with their ids, particles, lights, triggers, effects in flight, back layer and
the player's memory of what they saw ([design 0016](0016-the-game-loop.md), and those
that added to it). The scripts' host keeps saved worlds by name, outside the Lua
state. `keep` is plain data, checked when it is copied ([design
0010](0010-state-that-survives-a-reload.md)). What is missing is writing these to a
file and reading them back in another process.

**Goals:**
- A game writes a save, by name, and reads it in a later run, in the same state as a
  reload would leave it.
- A save written half-way, by a crash or a full disk, never replaces a good one.
- A save from another version of the game or the engine fails with a message, rather
  than loading wrong.
- Settings that outlive a run: the volume, the bindings, anything plain the game wants.
- Tests and Sonde runs write their saves to a folder of their own, not the user's.

**Non-goals:**
- Saving the whole Lua state. What isn't in `keep` is lost, as it is at a reload.
- Migrating old saves to a new format. Before 1.0, a save of another format is refused.
- Cloud saves, and consoles' storage.
- A load menu or a title screen. They wait for a game's own interface (the roadmap).
- Saving a C++ `Game`'s own state. The roguelike lives in Lua; a C++ game keeps its own.
- Compressing saves. The format leaves room for it (D4).

## Prior art

- **SDL3's `SDL_GetPrefPath`** ([wiki](https://wiki.libsdl.org/SDL3/SDL_GetPrefPath)):
  gives each user a folder to write in, and creates it. On macOS it is in
  `~/Library/Application Support/`, on Linux in `~/.local/share/`, on Windows in
  `AppData\Roaming`. The organisation's name should be the same for all of its apps, and
  the app's name should never change. *Used* (D3).
- **SDL3's Storage API** ([wiki](https://wiki.libsdl.org/SDL3/CategoryStorage),
  [`SDL_WriteStorageFile`](https://wiki.libsdl.org/SDL3/SDL_WriteStorageFile)):
  storage that may need mounting and must be polled until it is ready, made for
  consoles and Steam Cloud. Its pages don't say whether a write is atomic. Every
  function is new in SDL 3.2. *Not suitable now*: it gives a desktop game nothing that
  plain files in the pref path don't, and says less about safety. *Watched*, for cloud
  saves.
- **The Powder Toy's OPS saves**
  ([`GameSave.cpp`](https://github.com/The-Powder-Toy/The-Powder-Toy/blob/master/src/client/GameSave.cpp)):
  a 12-byte header with a format version, then a BSON document compressed with bzip2.
  The cells and the other planes are binary blobs inside it, not BSON arrays. A
  *palette* maps each element's name to the number it has in that save, and a load maps
  the names to this version's numbers: an element no longer known becomes empty, and is
  reported. *Used*: materials by name, through a palette (D5); big planes as blobs (D4).
  *Not used*: BSON and bzip2, which are two dependencies for what a few hundred lines
  do.
- **Godot's "Saving games"**
  ([docs](https://docs.godotengine.org/en/stable/tutorials/io/saving_games.html)): each
  object that persists writes a dictionary, as JSON lines or as Godot's binary
  `store_var`, to `user://`. A load frees what is there and makes each object again from
  its scene. JSON is readable but large, and has no vectors or colours. *Used*: plain
  data for what the game keeps, read back into fresh objects; text for what a person
  may edit (D8).
- **Box2D v3** ([FAQ](https://box2d.org/documentation/md_faq.html),
  [determinism](https://box2d.org/posts/2024/08/determinism/)): has no serialisation and
  no snapshot. Its FAQ says it has no rollback determinism; the post says its internal
  state can't be rolled back, and that bodies made in another order give contacts in
  another order. *Used as it is*: a load makes the bodies again, as `World::load`
  already does ([design 0016](0016-the-game-loop.md)'s notes), and a loaded world
  isn't bit-for-bit the world that was saved (D7).
- **Eris** ([repository](https://github.com/fnuecke/eris)): persists a whole Lua state,
  functions and coroutines included. *Not suitable*: its README says it won't work with
  LuaJIT, because it works on vanilla Lua's internals. And unpersisting functions is
  loading code from a file.
- **Replacing a file atomically.** POSIX's
  [`rename()`](https://pubs.opengroup.org/onlinepubs/9799919799/functions/rename.html)
  replaces an existing file atomically: at every moment, the name is either the old file
  or the new. It says nothing of flushing, so the file must be synced first. Windows'
  [`MoveFileExW`](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-movefileexw)
  replaces a file with `MOVEFILE_REPLACE_EXISTING`, but its page doesn't say the
  replacement is atomic. *Used* (D6): write a temporary file in the same folder, sync
  it, rename it over the save.
- **NetHack** ([save scumming](https://nethackwiki.com/wiki/Save_scumming)): saves only
  when the player saves and quits, with no way to save a running game. *Used* for the
  roguelike: it saves when the player quits (D11).
- **Noita**: its wiki's pages on save files didn't load (one gone, one behind a
  payment wall), so how it stores its world wasn't checked.

## Decisions

### D1. What a save holds

- **A (recommended): what a reload keeps.** The world as it is, with its tick and seed;
  the worlds the scripts saved by name; and `keep`. Nothing of the Lua state outside
  `keep`. A game already puts in `keep` what must survive a reload, so a game that
  reloads well saves well, and the rule is one the scripts' authors know. The
  roguelike keeps its whole `game` table in `keep` already.
- B: the whole Lua state, functions and all. Nothing to change in a game, but it needs
  something like Eris, which doesn't work with LuaJIT, and loading functions from a
  file runs whatever a changed file holds.
- C: only what the game writes itself, with a file API. The most flexible, but every
  game would write its own world serialisation, which is the hard part and the
  engine's to do.

*Decided (2026-12-29):* A, as recommended.

### D2. How a game saves and reads

- **A (recommended): a global `saves`, and a read carried out between ticks.**
  `saves.write(name, info)` writes the save at once, and gives true, or nil and a
  message. `info` is a small plain table the game wants to show in a list without
  reading the save, such as the depth and the run. `saves.read(name)` asks for a read,
  which is carried out when the hook that asked has returned, before the next tick. It
  works as F5's reload does: a new Lua state, `keep` from the save, `main.lua` run, then
  `on_load(name)`, or `on_reload()` if the game has no `on_load`. `saves.list()` gives
  each save's name, time and `info`; `saves.remove(name)` removes one. To continue a
  run at start, `on_start` reads the save and returns.
- B: a read at once, inside the call. The scripts would be replaced while one of their
  functions is still running.
- C: a save read only at start, named on the command line. Simple, but a game can't
  offer "Continue" or a load menu.

*Decided (2026-12-29):* A, as recommended.

### D3. Where saves live

- **A (recommended): in SDL's pref path, or a folder the run names.** By default,
  `SDL_GetPrefPath("Mote", name)`, with the game's `RunConfig::name`, as
  `~/Library/Application Support/mote-roguelike/` on macOS. `RunConfig::saves` names
  another folder, and the roguelike takes `--saves DIR`. Tests and `.sonde/config.json`
  give a folder of their own, so a check never touches a player's saves. A save is one
  file, `NAME.save`; names are letters, digits, spaces, `-` and `_`, so a name is never
  a path.
- B: SDL3's Storage API. Ready for consoles and Steam Cloud, but new, polled until
  ready, and silent on whether a write is atomic.
- C: beside the game. Often not writable once a game is installed.

*Decided (2026-12-29):* A, as recommended, with "Mote" as the organisation.

### D4. The format

- **A (recommended): Mote's own binary format, in sections.** A header: `MOTESAVE`, the
  format's version, and the engine's version as text. Then sections, each a four-letter
  tag, a length and a CRC-32: `INFO` (the info, as plain data), `MATS` (the material
  palette, D5), `KEEP` (keep, as plain data), `WRLD` (the world), and a `SAVD` for each
  saved world, with its name. Numbers are little-endian, and floats are their IEEE
  bits. Each field is written by name in code, never a struct's memory as it is, so
  padding and layout don't leak into the file. Big planes (cells, back, memory) are
  blobs, as in the Powder Toy. A section has a byte for its compression, 0 for none,
  so compression can come later without a new version. Its plain data is written in
  the same form as `keep`'s copy: nil, booleans, numbers, strings and tables, with
  shared tables and cycles kept.
- B: a zip archive, a file for each section. Tools can open it, but it needs a zip
  library, and resource bundles (the roadmap) may choose another archive.
- C: SQLite. Robust and queryable, but a large dependency for a file read whole and
  written whole.
- D: a serialisation library (cereal, FlatBuffers). One more dependency, and the
  versioning is still ours to design.

*Decided (2026-12-29):* A, as recommended.

### D5. A save from another version

- **A (recommended): refuse another format version, and map materials by name.** A
  save whose format version isn't this engine's is refused, naming both versions:
  before 1.0, nothing is migrated. The materials are written as a palette, name by
  number, as the Powder Toy does, and a read maps them to this run's numbers, so adding
  or reordering a material doesn't break a save. A material the save names that this
  run doesn't have fails the read, naming it. Effect and character definitions are
  saved with the effects and characters that use them, by value, as the world holds
  them now. The game's own data is the game's to version: it can keep a version number
  in `keep`, and its `on_load` sees it.
- B: refuse any save from another engine version. Simple, but every engine build would
  end every save, even when nothing in the format changed.
- C: migrate old formats. Needed after 1.0, not before, when the format will change
  often.

*Decided (2026-12-29):* A, as recommended.

### D6. Writing safely, and on which thread

- **A (recommended): a temporary file renamed over the save, on the loop's thread.**
  `saves.write` writes `NAME.save.tmp` in the same folder, syncs it, then renames it
  over `NAME.save`: POSIX's `rename`, and on Windows `MoveFileExW` with
  `MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH`. A failure removes the temporary
  file, leaves the old save as it was, and gives nil and a message. The write happens
  on the loop's thread, during the call. A world of the roguelike's size is about 2 MB
  in memory (design 0016) and takes 0.8 ms to snapshot; a game of six floors is about
  12 MB on disk, written once, when the player quits or at the stairs. The
  implementation measures how long a write takes. If it is long enough to drop frames,
  the snapshot already in hand (`World::Saved` never changes) can be written on a
  thread of its own later.
- B: write on a thread of its own now. No hitch however big the save, but a game would
  learn of a failed write later, through a hook. That is more to design before we know
  it is needed.
- C: write the save in place. Simple, but a crash or a full disk half-way leaves a
  broken save and no good one.

*Decided (2026-12-29):* A, as recommended.

### D7. Randomness after a read

- **A (recommended): `math.random` is seeded again from the seed and the save's tick.**
  The grid's randomness comes from the seed and the tick (design 0003), so it goes on
  as it would have. `math.random`'s state is inside LuaJIT, and can't be read. So a read
  seeds it from the seed and the tick, and a save read twice plays the same both times.
  It doesn't play exactly as a game never saved would: neither does Box2D, whose
  contacts start afresh (design 0016). A reload, as now, seeds it from the seed alone.
- B: replace `math.random` with the engine's own generator, whose state is saved. It
  goes on exactly, but Box2D wouldn't. And the roguelike's tests, which depend on the
  numbers they draw, would all change.
- C: leave it seeded from the seed alone. A read would then draw the same numbers as
  the start of the game.

*Decided (2026-12-29):* A, as recommended.

### D8. Settings

- **A (recommended): a global `settings`, plain data, read at start and written at
  quit.** As `keep` is copied over a reload, `settings` is copied over a quit.
  `settings.lua` in the saves' folder is read before `main.lua` runs, and written when
  the game quits normally and when the scripts call `saves.write_settings()`. It is
  text, a Lua table literal, so a player can edit it. It is read as data only: a
  literal in an empty environment, with no calls. The engine puts nothing in it by
  itself. A game that wants its bindings kept writes `input.bindings` into it and binds
  them at start, and the same goes for the volume.
- B: the engine keeps the bindings and the volume itself. Nothing for a game to do,
  but the engine decides what a game's settings are, and a game with its own settings
  still needs A.
- C: settings in each save. A new run would forget them.

*Decided (2026-12-29):* A, as recommended.

### D9. Quitting

- **A (recommended): an `on_quit()` hook, called before the window closes.** In it, a
  game can write its save. It runs when the window is closed or the frame limit is
  reached; a crash runs nothing. `settings` is written after it.
- B: no hook; a game saves at points of its own choosing, such as the stairs. Closing
  the window would lose what happened since.

*Decided (2026-12-29):* A, as recommended.

### D10. Sonde

- **A (recommended): an object `saves`.** It shows the folder, and a row for each save
  (name, time, bytes, info). Its methods are `write(name)`, `read(name)` and
  `remove(name)`, so an agent can save a moment, change it, and go back to it, and can
  check that a read gives what was written.
- B: no object; an agent uses `lua.run`. That works, but every check would need its
  own Lua, and the folder and sizes wouldn't show.

*Decided (2026-12-29):* A, as recommended.

### D11. The roguelike

- **A (recommended): one save, `run`, written on quitting and read on starting.** On
  start, if `run` exists, the roguelike reads it and continues; otherwise it starts a
  run. It writes `run` in `on_quit`. A death or a win removes it, so a death is final,
  as a roguelike's should be: a quit doesn't undo one. R still starts the next run.
  Before a write, the roguelike saves the floor it is on, as it does at the stairs, so
  the save holds every floor.
- B: also save at each stairs, so a crash loses at most one floor. More writes, and a
  crash is rare; worth it later, if the game gets long.
- C: several saves, chosen in a menu. That waits for a game's own interface.

*Decided (2026-12-29):* A, as recommended.

## Design

**What a save is.** A file of the saves' folder, `NAME.save`. It holds the world as it
is, with its tick and seed; each world the scripts saved, by name; `keep`; and the
`info` the game gave. Reading it is a reload from disk.

**In Lua:**

| Call | What it does |
|---|---|
| `saves.write(name, info)` | Writes the save now; true, or nil and a message |
| `saves.read(name)` | Reads it once the hook that asked returns, before the next tick; true if it exists, or nil and a message |
| `saves.list()` | Each save's `name`, `time` (seconds since 1970) and `info`, newest first |
| `saves.remove(name)` | Removes it; false if there was none |
| `saves.write_settings()` | Writes `settings` now |

A read checks the header and the palette before anything changes; a save that can't be
read leaves the game as it was, and the read's error is reported as a reload's is. A
read sets the world's tick and seed to the save's, puts back its worlds, makes a new
Lua state with the save's `keep`, seeds `math.random` from the seed and the tick, runs
`main.lua`, and calls `on_load(name)`, or `on_reload()` if there is no `on_load`.

**Hooks.** `on_load(name)`, after a read, in place of `on_reload`. `on_quit()`, before
the window closes.

**Settings.** The global `settings`, plain data, read from `settings.lua` in the saves'
folder before `main.lua` runs, and written after `on_quit` and by
`saves.write_settings()`.

**C++.** `Simulation::write_save(path, info)` and `Simulation::read_save(path)` do the
same with a path. `RunConfig::saves` names the folder; empty, the pref path.

**The format.** As D4: a header, then tagged sections with lengths and CRCs, every
field written by name, little-endian, materials through a palette.

**Sonde.** The object `saves` (D10).

**The roguelike.** As D11. A save of six floors is about 12 MB.

## Alternatives considered

- **Saving only `keep`, and making the world again from the seed.** A world made from a
  seed is the same at the start, but not after the player has dug, burned and flooded
  it. In a falling-sand game, the changes to the world are the save.
- **Text for everything.** A world is 245,760 cells of 8 bytes; text would be several
  times larger and slower, for a file nobody reads.

## Implementation notes

All in "Implement design 0046: saving to disk" (2026-12-29).

- **A read never calls `on_start`.** D2 says a read calls `on_load(name)`, or
  `on_reload()` without it. A reload falls back to `on_start()` when there is no
  `on_reload`; a read doesn't, since `on_start` would build the game again over the
  save's. The first test found this: the scene was built twice, with four bodies where
  the save had two.
- **The roguelike saves no floor before writing.** D11 says the roguelike saves the floor
  it is on before a write, as at the stairs. The save's own world is that floor, with
  the player in it, and the other floors are the scripts' saved worlds, so the save holds
  every floor without it. Saving it as the stairs do would also have taken the player
  out of the world.
- **The roguelike builds a new run, then asks for the read.** A read is carried out once
  `on_start` returns. If `on_start` only asked, a save that couldn't be read would leave
  no game at all; so it makes a new run first, and a read that works replaces it.
- **A read that fails puts the game back.** The whole file is decoded before anything
  changes. If `main.lua` or `on_load` then fails, the world, its tick and seed, and the
  saved worlds are put back, and the old Lua state keeps running, as at a reload.
- **A read is carried out after any hook.** It is carried out at the start of the next
  tick, and also after the frame's `on_event` and `on_ui`, so a read asked for while the
  game is paused, or through Sonde, happens in that frame.
- **What isn't saved is made again.** A character's figure is saved by value and
  compiled again for it: `define_figure` was split, and `World::Impl::compile_figure`
  compiles a figure without defining it. A character's joints are made again by
  `World::load`, as for a world saved in memory. A trigger's counts are worked out again
  from its materials. A projectile's part is saved by value, with the parts it plays.
- **The plain data's bytes.** A value is a tag byte (nil, false, true, number, string,
  table, again, end), then its data: a number as a double, a string with its length, a
  table as its keys and values until "end". A table met a second time is "again" and its
  number in the order the tables were met, so shared tables and cycles come back as they
  were. Info, `keep` and the settings (on their way from text) all use it.
- **The settings are read in a bare state.** `settings.lua` runs in a Lua state of its
  own with no libraries, so even a string's methods aren't there; with the JIT off, since
  LuaJIT calls no hooks from compiled code; and with a hook that stops it after a million
  instructions. What it returns is copied out as plain data. Text can't hold a cycle, so
  `settings` mustn't have one.
- **The seed after a read** is the world's seed and the save's tick mixed by
  SplitMix64's finaliser, so that saves at nearby ticks draw unrelated numbers. Two reads
  of one save drew the same number, through Sonde and in the tests.
- **A game without scripts can save.** `Simulation::write_save` and `read_save` work
  without scripts: `keep` is then nil, and a read loads the world alone.
- **The sandbox takes `--saves` too,** and `.sonde/config.json` gives each app a folder
  of its own under `build/dev/saves/`, so a run through Sonde never touches the player's
  saves.
- **Windows waits.** The write uses POSIX's `open`, `fsync` and `rename`, and syncs the
  folder after the rename. Mote isn't built on Windows yet; `MoveFileExW`, as D6 says,
  comes with that build.
- **The write's time (D6).** The first measurement, of a 3 MB save in the release
  build on an Apple M2 Max, was 30 ms to write and 27 ms to read. The CRC went a bit at a
  time; with a table, a byte at a time, and each value appended in one insert, it is
  16 ms to write and 12 ms to read. `World::save()` takes 0.05 ms of that. The `dev`
  build, which is Debug, takes about 230 ms for the roguelike's 4 MB save. That is
  enough for a save on quitting; a save in play may want the write moved off the loop's
  thread later.
- **A save after a load is bigger.** A world that has never been loaded has no sight
  memory yet, and `World::load` makes one, 4 bytes a cell. So a fresh world's first save
  is smaller, by 983,040 bytes for 640 × 384 cells, than one written after any load.
  That is how a load already worked (design 0016); the roguelike has a memory from its
  first tick, so its saves don't change size.
- **Sonde's `write` returns text.** A Sonde method returns one value, so `saves.write`
  through Sonde returns "3956947 bytes in 230.0 ms", not a record
  ([rough edges](../rough-edges.md)). That was a mistake: Sonde's
  `PortMethod::callForValues` returns named values, and `write` now answers
  `{"bytes":3956943,"ms":482.357666}`: "Return a record from the saves object's write"
  (2026-12-30).

## Open questions

- Should saves be compressed? Cells are mostly long runs of the same material.
  Resource bundles will choose a compressor; saves can use it then (D4 leaves a byte).
- Should a save have a picture of the game, for a load menu? That waits for one.
- How big a save does a world to explore make, and does it want a file per place
  rather than one file? That world's requirements will say.

## References

- `src/world/saved.cpp`, `src/world/world_impl.h`: `World::save`, `World::load`, and
  `World::Saved::Data`.
- `src/scripting/keep.cpp`: the copy of `keep`, whose rules a save's plain data follows.
- `src/scripting/scripts.cpp`: `Scripts::reload`, which a read follows, and the seeding
  of `math.random`.
- `include/mote/game.h`: `RunConfig`.
- `examples/roguelike/scripts/main.lua`: `on_start`, `on_reload`, and the floors it
  saves at the stairs.
