# 0048: Places in the engine

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-30 |
| **Updated** | 2026-12-31 |
| **Implemented in** | "Implement design 0048: places in the engine" (2026-12-30) |
| **Updated by** | [0062](0062-small-fixes-to-the-scripting-api.md) (`world.clear(chunks_x, chunks_y)` clears the backdrops), [0065](0065-adopting-sonde-1-32.md) (`world_debug.clear` to a size), [0068](0068-a-clock-that-lasts-across-sessions.md) (the tick and the next body's id go on across sessions), [0069](0069-how-far-a-save-file-is-trusted.md) (what reading a world's file checks) |
| **Related** | [0016](0016-the-game-loop.md) (`world.save`, saved worlds in memory), [0046](0046-saving-to-disk.md) (the save file and its folder), [0047](0047-a-world-to-explore.md) (the requirements this builds the engine's part of) |

## Summary

Design 0047 settled that a place in the roguelike's world is a world of its own, of a
size it picks (D1, D2), and that a place left is kept in a file of its own, in a folder
for the world, with the world's index written last (D7). This is the first of its steps
(D9): what the engine gives for that. The map, travel and everything else of 0047 stay
the game's, for later designs.

- A world takes a **new size** when the scripts clear it to one, or load a saved world
  of another size. What the scripts defined (materials, effects, figures, settings)
  stays; only the content goes, as `world.clear()` does now (D1).
- A saved world can be **written to a file and read back**, as well as kept in memory:
  `saves.write_world(name)` and `saves.read_world(file)` (D2).
- **Saves can go in folders**, so a world's files are kept together: a name may be
  `"Amber Vale/places/floor 3"` (D3).
- **Each write of a place makes a new file**, so the world's index can be written last
  and a crash never leaves it naming a file that has changed under it (D4).
- **Plain data gets a file of its own**, for the world's index: `saves.write_data(name,
  t)` and `saves.read_data(name)` (D5).
- Writing happens **on the frame**, as a save does now. It is measured at 0047's cap, and
  a thread is a later change if the measurement asks for one (D6).
- The engine **doesn't enforce** 0047's cap; the implementation measures a world at it
  (D7).
- **Sonde** lists a world's files and writes and reads places (D8).

## Motivation

Today a world is the size `RunConfig` gives at start, for the whole run:
`World::load` refuses a saved world of another size (`src/world/saved.cpp`), and
`World::clear` has no size to give. Saved worlds live only in memory, in the scripts'
`world.save(name)` table, and a save to disk (design 0046) writes them all into one
file, with a section each. The saves folder is flat, and a save's name is letters,
digits, spaces, `-` and `_`.

0047 needs places of different sizes, kept on disk a file each, in a folder per world,
with an index that stays in step with them. Each of those is a change to the engine,
through its public C++ and Lua APIs, so the roguelike can build its world on them rather
than around them.

The rest of the engine already copes with a world of another size, as far as reading
the code shows: the renderer draws only the cells in view (`Renderer::upload`), the light
and the sights make their buffers again when the number of cells changes
(`src/light/light.cpp`), and the camera reads the world's size each frame. What has a
fixed size is inside `World::Impl`: the cells, the chunks, the back layer, the terrain
by chunk and the wind's region.

### Goals

- Places of different sizes, made, saved and loaded from Lua and C++.
- A place written to a file and read back, quick enough for a transition between
  places, and measured at 0047's cap (24 × 16 chunks).
- Files a world can keep together and in step, safe against a crash at any moment.
- Checked in the sandbox, through Sonde, before the roguelike uses it.

### Non-goals

- The map, travel, the world's clock, places' summaries and the history (0047, D3 to
  D8). They are the game's, and later steps.
- Compression. Design 0046 left a byte for it; resource bundles will pick a compressor.
- Writing on a thread (D6), unless the measurement asks for it.

## Prior art

- **Mote's own saves** (design 0046): a save file of sections with CRCs, written to a
  temporary file, synced and renamed. *Used*: a place's file is a save file with the
  world's sections only, and a data file one with a plain-data section (D2, D5).
- **Minecraft's region files** ([Minecraft wiki: Region file
  format](https://minecraft.fandom.com/wiki/Region_file_format)): a world is a folder,
  with the world's own data apart from its chunks, which are kept 32 × 32 to a region
  file, each file with a table of where its chunks are and when each was last written.
  *Used* for D3: a world as a folder, its places' files beside its index. *Not suitable*
  for the files themselves: a region file is rewritten in place, chunk by chunk, which
  is what D4 avoids.
- **SQLite as an application file format** ([sqlite.org: SQLite as an application file
  format](https://sqlite.org/appfileformat.html), [atomic
  commit](https://www.sqlite.org/atomiccommit.html)): one file whose writes are atomic,
  however many things change in them, by a rollback journal. *Not suitable now* (D4, C):
  it would keep a world's index and its places in step for free, but it is a new
  dependency, and a place of 25 MB written as a row is copied to the journal as well as
  written. *Watched*, if a world comes to want more than D4 gives.
- **Caves of Qud's frozen zones** (in design 0047's prior art): kept apart from the
  character's save, and once left out of step with it after a crash. *Used*: the reason
  for D4.
- **Write-then-rename and copy-on-write**, as design 0046 uses for one file: a new
  version goes to a new place, and the pointer to it changes last. *Used* for D4: the
  index is the pointer, and each place's file a new version.

## Decisions

### D1. How a world takes a new size

- **A (recommended): `world.clear(chunks_x, chunks_y)` clears it to a new size, and
  `world.load` takes a saved world of any size.** A place's generator clears the world
  to the place's size, then builds; a place read back brings its own size. Everything
  the scripts defined stays, as it does across `world.clear()` today: the materials, the
  effects and figures defined, the settings (coating picks, back shade, the specks'
  cap), the seed, the tick, which goes on, and the next body's id, so an id is never
  given twice, in any place. The content goes: cells, back layer, bodies, particles,
  triggers, effects in flight. The sight's memory belongs to the place, and comes with a
  saved one. In C++, `World::clear(int chunks_x, int chunks_y)`, and `World::load` drops
  its size check. The world stays the same object, so what holds a reference to it (the
  scripts, Sonde, the effects editor) needs no change.
- B: make a new `World` of the new size in its place. The constructor already does
  everything a size needs. But what the scripts defined would have to be carried over
  one by one, or defined again by the scripts at every place: effects, figures,
  settings. It is A's work in a worse place.
- C: one world at the largest size, a place using part of it. No change of size, but
  every place costs the largest's memory, and the light, the wind and the edges of the
  world would all need to know where the place ends.

*Decided (2026-12-30):* A, as recommended.

### D2. A saved world in a file

Today `world.save(name)` keeps a world in memory, and `world.load(name)` puts it back.

- **A (recommended): `saves.write_world(name)` writes the live world to a file, and
  `saves.read_world(file)` loads one into the live world.** Beside `saves.write`, which
  writes the whole game, these write and read one world: no `keep`, no scripts' saved
  worlds. A read happens at once, as `world.load` does, not after the hook as
  `saves.read` does: it replaces the world, not the scripts' state. Each returns nil and
  a message on failure, as the rest of `saves` does. The file is design 0046's format,
  with its `INFO`, `MATS` and `WRLD` sections, and its own name, `.world`. `world.save`
  and `world.load` stay as they are, for what is kept in memory. In C++,
  `Simulation::write_world(file)` and `read_world(file)`.
- B: `world.save(name)` and `world.load(name)` spill to disk on their own when memory
  grows. The scripts would not know when a write happens, or what a crash would lose.
- C: `world.save(name, { to_disk = true })`. One name for two things with different
  failures: a write to disk can fail; a save in memory can't.

*Decided (2026-12-30):* A, as recommended.

### D3. Folders for saves

0047 (D7) keeps a world's files in a folder of their own. Today the saves folder is
flat.

- **A (recommended): a name may have folders, joined by `/`.** `"Amber Vale/world"`,
  `"Amber Vale/places/floor 3"`. Each part follows design 0046's rule (letters, digits,
  spaces, `-` and `_`, at most 64), at most four parts, so no name reaches outside the
  saves folder. A write makes the folders it needs. `saves.list(folder)` lists one
  folder, its files and the folders in it, with a kind for each (save, world, data,
  folder). `saves.remove(name)` removes a file, or a folder and everything in it, which
  is how a world is deleted.
- B: a current folder the scripts set (`saves.folder("Amber Vale")`), and names within
  it. Shorter names, but a hidden state, and every call depends on what was set last.
- C: flat names with a prefix (`"Amber Vale - floor 3"`). Nothing to change, but a list
  of every world's places in one folder, and deleting a world is a search.

*Decided (2026-12-30):* A, as recommended.

### D4. Keeping a world's index and its places in step

0047 (D7) writes the index last, naming only files already written. But if a place's
file is overwritten, the old index, still on disk after a crash, names a file that has
changed under it.

- **A (recommended): every write of a world is a new file, and the engine gives it its
  name.** `saves.write_world("Amber Vale/places/floor 3")` writes
  `floor 3.17.world` and returns `"Amber Vale/places/floor 3.17"`, the number one more
  than any of that name in the folder. The scripts put that name in their index, write
  the index, and only then remove the old file. A crash at any moment leaves an index
  naming files that are whole and as they were when it was written. A file no index
  names, left by a crash, is removed by the scripts' next tidy, or by
  `saves.tidy(folder, keep)`, which removes the world files in a folder that `keep`
  doesn't name.
- B: overwrite in place, written atomically as a save is now. Simple, but a crash
  between a place's write and the index's leaves them out of step: the mistake 0047
  names.
- C: one file per world, in SQLite, with a transaction for each change. In step for free,
  but a new dependency, and each place written twice (see Prior art).

*Decided (2026-12-30):* A, as recommended.

### D5. A file of plain data, for the index

The world's index (its map, history and the names of its places' files) is plain Lua
data, and outlives any adventurer's save.

- **A (recommended): `saves.write_data(name, t)` and `saves.read_data(name)`.** A table
  of plain data, as `keep` holds, in a file of design 0046's format with an `INFO` and a
  `DATA` section, named `.data`. Binary, as a save's `keep` is, so shared tables and
  cycles come back as they were. Written atomically, as a save is. A read returns the
  table, or nil and a message.
- B: as Lua text, as `settings.lua` is. Readable by a person, but slower for a large
  history, and no cycles.
- C: no new file; the index goes in `keep`, in the adventurer's save. But the world
  outlives the adventurer (0047, D6), and their save is removed when they die.

*Decided (2026-12-30):* A, as recommended.

### D6. On the frame, or on a thread

A place at 0047's cap is 1.57 million cells. A saved world is about 16 bytes a cell, so
about 25 MB, which at design 0046's measured rate (16 ms for 3 MB, release, M2 Max) is
about 130 ms to write: an estimate, not a measurement.

- **A (recommended): on the frame, as a save is now; measured at the cap, and a thread
  only if the measurement asks for one.** A place is written when the player leaves it,
  a moment a fade can cover. A `World::Saved` holds data that never changes, so writing
  it on a thread later is a change to `saves.write_world` alone, not to its callers:
  the scripts would get the name at once and the file a moment after.
- B: on a thread now. No hitch, but a thread in the engine is an architecture change
  that `AGENTS.md` wants measured first, and a read of a place still being written has
  to wait for it.

*Decided (2026-12-30):* A, as recommended.

### D7. The cap

0047 (D2) caps a place at 24 × 16 chunks, to be measured.

- **A (recommended): the engine enforces no cap; the implementation measures a world at
  24 × 16 chunks** (memory, the tick in the sandbox, a write and a read) and records it in
  the implementation notes and the guide. The cap is the game's, and the roguelike's
  generators keep to it. The engine's limit stays what the constructor checks now: a
  number of cells that fits.
- B: a maximum in `RunConfig`, which `world.clear` refuses to pass. A game would set it
  once; but nothing in the engine needs it, and a sandbox wants to try larger.

*Decided (2026-12-30):* A, as recommended.

### D8. Sonde

- **A (recommended): the `saves` object shows a folder at a time, and writes and reads
  worlds.** Its rows get a `kind` column (save, world, data, folder), and a `folder`
  property chooses which folder its rows list (the top by default). Methods
  `write_world(name)`, answering with the file's name, its `bytes` and its `ms` (by
  `PortMethod::callForValues`), and `read_world(file)`. `world_debug` already shows the
  world's `width` and `height`; its `clear` gets `chunks_x` and `chunks_y`.
- B: a new `places` object for worlds' files. Two objects to look in for one folder of
  files.

*Decided (2026-12-30):* A, as recommended.

## Design

As decided.

**Size.** `World::clear(int chunks_x, int chunks_y)` makes the sized parts of
`World::Impl` again (cells, chunks, back layer, terrain, the wind's region) and clears
the rest as `clear()` does; `World::load` makes them again when the saved world's size
differs. The light and the sights follow, as they already do. In Lua, `world.clear()`
keeps the size, and `world.clear(chunks_x, chunks_y)` changes it. A save of the whole
game (design 0046) reads a world of any size, and saved worlds of different sizes.

**Files.** In the saves folder, names may have up to four parts joined by `/`. Three
kinds of file:

| Kind | Extension | Sections (design 0046's format) | Written by |
|---|---|---|---|
| save | `.save` | `INFO`, `MATS`, `KEEP`, `WRLD`, `SAVD` | `saves.write` |
| world | `.N.world` | `INFO`, `MATS`, `WRLD` | `saves.write_world` |
| data | `.data` | `INFO`, `DATA` | `saves.write_data` |

**Lua.**

| Call | What |
|---|---|
| `saves.write_world(name, info)` | Writes the live world to a new file, `name.N.world`; returns its name, `"name.N"` |
| `saves.read_world(file)` | Loads that world into the live one, at once; true, or nil and a message |
| `saves.write_data(name, t)` | Writes plain data |
| `saves.read_data(name)` | The data, or nil and a message |
| `saves.list(folder)` | As now, for one folder, with each entry's `kind` |
| `saves.remove(name)` | A file, or a folder with all in it |
| `saves.tidy(folder, keep)` | Removes the world files in `folder` that `keep`, a list of names, doesn't name |
| `world.clear(chunks_x, chunks_y)` | Clears to a new size |

**How a world's index stays in step** (D4): leaving a place, the scripts write it with
`saves.write_world`, put the name it returns in the index, write the index with
`saves.write_data`, and remove the place's old file. On start, `saves.tidy` removes what
a crash left.

**Checking it.** Unit tests for each call, a crash between each step (by a failed write),
and a world cleared to a new size and loaded back. In the sandbox, a scene that switches
between two places of different sizes, driven through Sonde, and a world at 24 × 16
chunks measured.

## Alternatives considered

- **Keep places in memory, and only add sizes.** 0047 (D7) settled that places live on
  disk; this would be its B.
- **A place's file holding only what changed since it was made,** generated again from
  the seed and the changes applied. Smaller files, but a generator can never change
  without breaking every world, and the falling sand changes nearly every cell anyway.

## Open questions

- Should a world file hold a small picture of the place, for a map or a menu? It waits
  for a game's own interface, as a save's picture does (design 0046).
- When the history grows large, should it be a file apart from the index, so the index
  stays quick to write? For the history's design (0047, D9, step 4).

## Implementation notes

All in "Implement design 0048: places in the engine" (2026-12-30).

- **The measurements at the cap (D6, D7).** A world of 24 × 16 chunks, 1536 × 1024
  cells, in the sandbox's cavern, in an optimised build with Sonde on an Apple M2 Max:
  - a world's file is 18,886,941 bytes, about 12 bytes a cell;
  - a write takes 98 to 102 ms (three writes, as `write_world` answered them), and
    about 2.3 s in the Debug `dev` build;
  - a read takes about 65 ms: 0.09 s a `read_world` call, less the 0.02 to 0.03 s a
    bare Sonde call takes. Lua has no clock to time it from the scripts;
  - the tick, with 17 to 42 chunks awake: 600 ticks stepped in 0.18 to 0.22 s through
    Sonde, about 0.3 ms a tick, and the light 0.08 ms of it;
  - the process's resident memory went from 155 MB in the basin to 279 MB in the
    cavern.
  A write is a frame of about 100 ms: enough for a fade to cover, so D6's thread is not
  needed yet.
- **The `saves` object's folder is `showing`, not `folder` (D8).** `folder` was already
  its property for the path of the folder for saves (design 0046), so the folder it
  shows is `showing`: a name as the scripts give it, `""` for the top one.
- **`world_debug`'s sized clear is `clear_to(chunks_x, chunks_y)` (D8).** D8 gave
  `clear` the two arguments. A Sonde port method's arguments can't be left out, so
  `clear` with them would no longer clear at the same size; and a second method named
  `clear` is never called (docs/rough-edges.md). `clear()` stays as it was.
- **`saves.remove(name)` (D3).** A name that `write_world` gave (`name.N`) removes that
  world's file. Any other removes the save and the data file of that name; if there was
  neither, the folder of that name, with all in it. It answers whether anything went.
- **`saves.write_data(name, t)` takes no `info` (D5).** The data is small and plain,
  and the scripts put in it what they would have put in the info.
- **`saves.tidy` also removes the temporary files of writes a crash cut short** (D4),
  `.tmp` beside a world's, a data file's or a save's, as they are never a file to keep.
- **A saved world's bytes are now checked against themselves.** With the size check
  gone (D1), a damaged world could have claimed a size its cells don't fill; it is
  refused if its size is not a positive multiple of 64 cells, or its cells, chunks,
  memory or back layer are not that size.
- **Two tests changed with the rule.** "load refuses an empty Saved, and one of another
  world" now checks only the empty one, and the save-reading test whose 3 × 2 world read
  a 2 × 2 save now expects it to be read at 2 × 2.

## References

- `include/mote/world.h`, `src/world/world.cpp`, `src/world/world_impl.h`: `World`,
  its constructor, `clear` and `World::Impl`.
- `src/world/saved.cpp`: `World::load` and its size check.
- `src/world/saved_file.cpp`: a saved world's bytes, and their size check.
- `src/scripting/save_file.cpp`, `src/scripting/lua_saves.cpp`: the save file and the
  `saves` table.
- `src/light/light.cpp`: buffers made again when the number of cells changes.
- `src/introspection/introspection.cpp`: the `saves` and `world_debug` objects.
