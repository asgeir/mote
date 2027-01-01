# 0069: How far a save file is trusted

| | |
|---|---|
| **Status** | Implemented |
| **Implemented in** | "Implement design 0069: how far a save file is trusted" (2027-01-01) |
| **Created** | 2027-01-01 |
| **Updated** | 2027-01-01 |
| **Updates** | [0046](0046-saving-to-disk.md) (D4 and D5: what reading a file checks), [0048](0048-places-in-the-engine.md) (D2: a world's file is read as carefully) |
| **Related** | [0068](0068-a-clock-that-lasts-across-sessions.md) (the `NEXT` section) |

## Summary

A save or a world's file is checked for its format, its sections' CRCs, its palette and
its size, but not for whether what is inside agrees with itself: a chunk's rectangle, a
body's size, the indices of its cells, the body a cell names. A file that was damaged
and still passes its CRC, or was edited, makes the engine read and write outside its
arrays, or ask for gigabytes. This design says what a file is trusted for: nothing that
could harm the process. Reading it checks every index and reference against the rest
of the file, and refuses it with a message naming what is wrong, before the world is
touched.

## Motivation

The whole-engine review's finding on `src/world/saved_file.cpp` (2027-01-01), traced by
the reviewer in the code, and checked again on `main` at "Implement design 0068: a clock
that lasts across sessions" (2027-01-01):

- **What is checked.** `decode_save` checks the magic, the format version, each
  section's CRC, and that the palette's materials are this game's. `WorldAccess::
  read_saved` checks that materials, particles and coatings are in the palette, the
  world's size, and that its cells, chunks, back layer and memory are that size.
  `ByteReader::count(each)` checks a list's count against the bytes left, with `each`
  the least size of one item.
- **What is not.** In `read_saved`, nothing checks:
  - **chunk rectangles.** `World::load` copies them into each chunk. A rectangle past
    its chunk makes the next tick's sweep read and write cells past the grid.
  - **a body's size.** `width * height` is never compared with its cells, and
    `create_body` indexes past them.
  - **a body's stamps.** `stamped.world` and `stamped.local` index the grid and the
    body's cells unchecked, in `lift` and in the wind.
  - **the body a cell names.** A cell's slot bits may name no saved body; `bodies[slot]`
    then reads past the list in the triggers, rays and pushes.
  - **a body's slot.** Up to 2<sup>24</sup>, and `take_slot` resizes the bodies to it:
    about 16 million `Body` entries from a file of a few bytes.
  - **projectiles.** A projectile's part can be read as none, and `move_projectile`
    follows it; its trail can be shorter than its part's, and `run_trail` indexes past
    it.
  - **lists' least sizes.** `In::list` counts with `each = 1`, so a list of bodies or
    projectiles can ask for many times the file's size, though `bytes.h` says a broken
    count "can't ask for gigabytes".
  - **lights and backdrops**: a flicker's size, a backdrop's texel size and count.
  - **numbers Box2D is given**: a body's place, speed and spin may be NaN or infinite.
- **Who makes these files.** The game writes them, and a CRC catches most damage. But
  a player may edit one, or share one with another player, and a tool may write one
  wrongly. The engine's own bugs (a writer that wrote a wrong index) would also show
  here first, as a crash far from their cause.

Non-goals:

- **The game's own data** in `keep`, a file's info and `saves.write_data`: plain data,
  read by `read_plain`, which already limits depth and refuses what isn't plain. What a
  game makes of it is the game's to check.
- **A world that is strange but safe**: a body of stone floating still, a trigger that
  is already full. A file that passes is the world as written.
- **Signing saves** against editing: see D1, C.
- **Whole saves' `SAVD` worlds** are read by the same `read_saved`, so they are covered
  without more.

## Prior art

- **The Powder Toy** ([GameSave.cpp](https://github.com/The-Powder-Toy/The-Powder-Toy/blob/master/src/client/GameSave.cpp),
  read 2027-01-01 through a subagent, up to line 1000 of 2914): `readOPS` refuses a
  save whose size or header is wrong ("Save extends beyond canvas", "Save data too
  large, refusing") and one with too many particles ("Too many particles"); a particle
  of no known element is skipped, and an unknown wall is set to none. *Used*: check
  what is read against the world's bounds, and refuse with a message saying what. *Not
  used*: skipping or mending a bad part, which would give a world the file didn't hold;
  Mote refuses the whole file, as it already does for a material it doesn't know
  (design 0046, D5).
- **libFuzzer** ([LibFuzzer](https://llvm.org/docs/LibFuzzer.html), read 2027-01-01):
  a target defines `LLVMFuzzerTestOneInput(const uint8_t *Data, size_t Size)`, and the
  page advises combining it with AddressSanitizer (`-fsanitize=fuzzer,address`). *Used*
  for D4. Xcode's clang on this machine has AddressSanitizer but not libFuzzer's
  runtime (`libclang_rt.fuzzer_osx.a` not found, checked 2027-01-01).
- **OSS-Fuzz** ([Ideal
  integration](https://google.github.io/oss-fuzz/advanced-topics/ideal-integration/),
  read 2027-01-01): a fuzz target "should be part of the project's source code
  repository", with its seed corpus in revision control, and targets are run as
  regression tests on that corpus ("not necessarily fuzzed!"). *Used* for D4.

## Decisions

### D1. What a save file is trusted for

- **A (recommended): for nothing that could harm the process.** Any file may be
  damaged or edited, by accident or on purpose, and may come from another player.
  Reading one never reads or writes outside an array, never follows a null, never
  gives Box2D a number that isn't finite, and never asks for much more memory than the
  file and the world's size warrant. A file that fails is refused, whole, with a
  message naming what is wrong, and the world is left as it was. A file that passes is
  trusted to be the world as it was written, strange or not.
- B: trusted from the player's own folder: the CRC catches accidents, and only the
  memory a count asks for is limited. Less to write, but a shared save, or a bug in a
  writer, still crashes the game, far from its cause.
- C: signed saves, refusing any file not written by this game (an HMAC with a key in
  the binary). It stops accidental edits, not deliberate ones, since the key ships with
  the game, and it stops the player and the maintainer from mending a save by hand,
  which debugging needs.

*Decided (2027-01-01):* A, as recommended.

### D2. Where the checks are made

- **A (recommended): once, in `read_saved`, before a world is made from the file.** A
  function checks every index and reference in a read `World::Saved::Data` against the
  rest of it: each chunk's rectangles within the chunk; each body's cells `width *
  height` long, its size at most `max_body_size`, its stamps within the grid and its
  cells, its slot named once; each cell's body slot naming a saved body, or none; each
  projectile's part present and its trail as long as its part's; each light's flicker
  and each backdrop's texel and count within what `add` allows; and the floats Box2D is
  given finite. `World::load` is then given only a checked world, and the tick's code
  keeps no checks of its own.
- B: check where each is used, in the tick: bounds checks in the sweep, `lift`, the
  wind and the triggers. It catches a bad index from any source, but costs every tick
  for what happens once at a read, and spreads the checks over a dozen places.
- C: don't keep what can be made again: rebuild the cells' body slots from the bodies'
  stamps, and wake every chunk rather than keep its rectangles. Fewer things to check,
  but the world after a read would differ from the world without one (a chunk asleep
  wakes), which design 0046 promised it wouldn't, and the format changes.

*Decided (2027-01-01):* A, as recommended.

### D3. The memory a file can ask for

- **A (recommended): each list's count is checked against the least bytes one of its
  items takes in the file, and a body's slot against the world's cells.** `In::list`
  passes each kind's least size to `ByteReader::count`, so a list can't ask for more
  items than the file could hold. A body's slot must be below the world's number of
  cells, as no world can hold more bodies at once than it has cells, and a slot is
  never above the most bodies there have been. What a read can ask for is then in
  proportion to the file's size and the world's.
- B: also refuse a slot far above the number of bodies in the file. A world that once
  had many bodies, of which one with a high slot is left, is a real file, and would be
  refused.
- C: give bodies new slots on a read, packed from 1. No slot to check, but the lowest
  free slot, which a new body takes, would differ from a run without the read, where
  slots are meant to depend only on the world (design 0005, D9).

*Decided (2027-01-01):* A, as recommended.

### D4. How the checks are tested

- **A (recommended): a test for each check, and a fuzz target whose corpus runs as a
  test.** Each check gets a unit test with a file broken in that one way, refused with
  its message. A fuzz target, `tests/fuzz/read_save.cpp`, defines
  `LLVMFuzzerTestOneInput` and reads its input as a save and as a world's file. Where
  the compiler has libFuzzer, a `fuzz` preset builds it with `-fsanitize=fuzzer,address`
  for fuzzing by hand; everywhere, a small driver runs the same function over the
  corpus in `tests/fuzz/corpus/`, the unit tests' files among them, as a ctest test,
  so each file a fuzz run found stays a test. The guide says how to fuzz.
- B: unit tests only. Each check is tested, but what nobody thought of isn't looked for.
- C: fuzz in CI, for a minute each run. It finds more, but CI's time goes up, and a
  run that finds a crash fails a pull request that didn't cause it.

*Decided (2027-01-01):* A, as recommended.

## Design

Assuming the recommendations:

- **The rule** (D1): a file is trusted for nothing that could harm the process. It is
  refused whole, with a message, or read as it was written.
- **The checks** (D2) are one function in `saved_file.cpp`, `check(const
  World::Saved::Data &, const World &)`, called at the end of `read_saved`, which
  throws `detail::BadBytes` naming the first problem: "a body whose cells aren't its
  size", "a cell naming body slot 7, which the file hasn't", and so on. The messages
  reach the player as today: `saves.read_world` returns `nil` and the message, and a
  save read fails with it.
- **The memory** (D3): `In::list` passes each kind's least size to `count`, and
  `check` refuses a body slot at or above the world's cells before `World::load` calls
  `take_slot`.
- **The tests** (D4): `tests/test_saves.cpp` gains a test for each check; `tests/fuzz/`
  holds the target, its driver and its corpus; a `fuzz` configure preset, for a clang
  with libFuzzer (Homebrew's LLVM on macOS, clang on Linux).
- **The guide**: `developing.md` says what reading a file checks and how to fuzz;
  `bytes.h`'s comment becomes true.

## Alternatives considered

- **Mending a bad file** (skip a bad body, clamp a rectangle), as the Powder Toy skips an
  unknown particle: the player gets a world the file didn't hold, silently. A refusal
  says what is wrong and leaves the file to be mended or dropped.
- **A checked build of the tick** (bounds checks under a flag): it finds bad indices
  from any source, in a build nobody plays.

## Implementation notes

"Implement design 0069: how far a save file is trusted" (2027-01-01):

- **Finite is not enough for Box2D.** D2 says the floats Box2D is given are checked
  to be finite. Fuzzing found that `b2CreateBody` also refuses a rotation whose length
  isn't 1, and asserts in a debug build: a file with a body's rotation of (3, 0) passed
  every check and stopped the game on load. A body's place, rotation and speed are now
  checked with Box2D's own `b2IsValidPos`, `b2IsValidRot` and `b2IsValidVec2`, and a
  character's mass and inertia must not be below 0, as `b2Body_SetMassData` requires.
  The file is in `tests/fuzz/corpus/`, and `mote-file-tests` has a test for it.
- **A body is made of air and solids, as `spawn_body` and `define_figure` require.** D2
  didn't list it. Fuzzing found a box with a cell of sand: once stamped, the grid moved
  it, and wrote its speed into the `vx` and `vy` bytes that hold a stamped cell's body
  slot, so after one tick the cell named slot 65,537 of a world of 3 bodies, and the
  light read past the bodies. A body's cells and a figure's frames must now be air or a
  solid, and no cell held outside the grid (a body's, a frame's, a particle's) may be
  marked as a body's, since the engine never clears that mark. This file is in the
  corpus too, with tests.
- **A character's mass is bounded by its capsule.** The file keeps a character's mass,
  since its cells are a frame's and not its capsule's (design 0043), and D2 only asked
  for it to be finite. Fuzzing found a mass of 2.4 × 10⁻⁴¹: Box2D's inverse of it was
  infinite, and so was the speed it gave the character in its first tick. Each cell
  weighs its material's density, so the mass must now be between one cell of the
  character's material and all of its body's cells of it, its centre within the body,
  and its inertia at most its mass times the body's width² + height². A body of air
  alone is refused too: `create_body` divides by its mass.
- **A fuzz build reads past a CRC that doesn't match.** libFuzzer changes bytes, and
  nearly every change breaks a section's CRC, so it never reached the checks: two
  minutes of fuzzing found nothing. With `FUZZING_BUILD_MODE_UNSAFE_FOR_PRODUCTION`,
  which the `fuzz` preset defines as libFuzzer's own convention, the CRC is not checked;
  in three minutes more it found the crash above. The replay driver, built without it,
  mends each section's CRC before reading, so a file a fuzz run found reaches the same
  checks in `ctest`.
- **The checks of a character's definition are `spawn_character`'s own,** moved into
  `World::Impl::check_character`, and those of a light and of the backdrops are moved
  out of `add_light` and `set_backdrops` into `detail::check_light` and
  `detail::check_backdrops`, so a file and a script are refused by the same rules and
  messages.
- **The corpus holds six files,** not every file the tests make: a whole world, a whole
  save, a world section asking for 500 bodies in 1,000 bytes, and the three crashes.
  Each broken file the unit tests make is one field away from the whole world, which
  libFuzzer reaches by itself; together they were 6 MB.

## Open questions

- Should the game see why a save was refused beyond the message, as a field in the
  listing of saves, so a screen can say "damaged" beside it? The roguelike already
  shows the message on its worlds screen ("Fix eight roguelike defects found in review",
  2027-01-01), which may be enough.

## References

- The whole-engine review's finding 1 on `src/world/` (2027-01-01).
- [0046](0046-saving-to-disk.md), D4 and D5; [0048](0048-places-in-the-engine.md), D2.
