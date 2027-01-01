# 0073: A chaos test of the Lua API

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2027-01-01 |
| **Updated** | 2027-01-01 |
| **Implemented in** | "Implement design 0073: a chaos test of the Lua API" (2027-01-01) |
| **Related** | [0006](0006-scripting.md) (the scripts; its D7 decides that every argument is checked and every mistake is a Lua error), [0069](0069-how-far-a-save-file-is-trusted.md) (a fuzz target whose corpus runs as a test: the model here), [0059](0059-tools-for-checking-through-sonde.md) (agents running Lua through Sonde) |

## Summary

A test that calls the engine's Lua API the way nobody means to: every bound function and
method, in long seeded sequences, with arguments that are nearly right, plainly wrong,
or at the edges. After each call it checks that the engine raised a Lua error or
returned, never crashed, and that the world is still whole. A failing sequence is
printed as a Lua script that runs it again.

- **Arguments from a list of what each function takes** (D1), kept beside the test, with
  a check that fails when a binding has no entry (D2).
- **Sequences on one world** (D3), so a body made by one call is moved, broken and
  removed by the next ones, and wrong calls land on a world with things in it.
- **Invariants after every call** (D4): no crash; an error names the function; the world
  ticks; positions, light and the camera are finite; the cells add up; and at the end a
  save read back is the same world.
- **A ctest test of fixed seeds,** a few seconds long, with longer runs by hand (D5);
  every seed that ever failed is kept and run as a test.
- **The failing sequence printed as Lua,** cut down to the calls it needs (D6).
- **Every function, each in its own context** (D7): `ui` inside a Dear ImGui frame,
  `saves` in a folder of the test's own.

## Motivation

A method called with a dot, `sight.reveal()`, crashed the roguelike while it was being
checked through Sonde (docs/rough-edges.md, fixed in "Fix the crash on a method called
with a dot", 2027-01-01). The cause was not in the binding. sol2 had checked no
argument from Lua since design 0006, whose D7 decided that it would: with LuaJIT 2.1,
sol2 3.5 skips its checks when exceptions propagate, whatever `SOL_ALL_SAFETIES_ON`
says. No test had ever called a binding wrongly on purpose, so a whole class of crash
went unseen from design 0006 on. The maintainer asked for a seeded, randomised chaos test
with invariants, to find the rest (2027-01-01).

Scripts are where mistakes happen. A game's content is Lua, reloaded while it runs; an
agent drives the game through Sonde by writing Lua (design 0059); and a mod, one day,
would be Lua from someone else. Each is a mistake away from calling a function wrongly.
Design 0006 promised that every such mistake is a Lua error naming the function and
the argument. Nothing tests that promise across the whole API.

### What a first sweep found

A spike, not kept, called every engine function reachable from the roguelike's global
table, 154 of them (`world` 75, `camera` 28, `sight` 18, `input` 10, `saves` 10, `sound`
7, `ui` 5, and `mark`), 30 times each, with 0 to 4 arguments drawn from a pool of
awkward values: `nil`, booleans, 0, −1, 0.5, ±1e308, NaN, ±infinity, 2³¹, 2⁵³, `""`,
`"x"`, `"stone"`, tables empty and not, a function, `sight`, `camera` and a coroutine. It
ran through Sonde, one function per call, so that a crash would name its function; after
each function it stepped the world 2 ticks and checked that the camera's view, every
body's position and the ambient light were finite.

- **No crash and nothing left broken,** with the sol2 fix in.
- **But most calls never got past the door.** Of 3,810 calls, 590 went through; 76 of
  the 154 functions never took one call past their argument checks. Random values test
  the checks and nothing behind them: `world.spawn_box` never made a box, so nothing
  about boxes was tested.

So the test must know what each function takes, to reach the code behind the checks,
and then make the arguments wrong a little at a time (D1).

## Prior art

- **Hypothesis's stateful testing** ([Hypothesis: stateful
  testing](https://hypothesis.readthedocs.io/en/latest/stateful.html), read 2027-01-01):
  rules that Hypothesis combines into random sequences; *bundles* carry the values one
  rule makes (an id, say) to the rules that use them; preconditions skip a rule that
  can't apply; invariants are checked after every step; and a failure is printed as "a
  very short program that will demonstrate the problem". *Used* for D3 (sequences, with
  what earlier calls made fed to later ones), D4 (invariants after every step) and D6 (a
  failure printed as a program).
- **RapidCheck's state machine testing** ([RapidCheck:
  state.md](https://github.com/emil-e/rapidcheck/blob/master/doc/state.md), and its
  [README](https://github.com/emil-e/rapidcheck), read 2027-01-01): commands with
  preconditions, applied to a model and to the system, in generated sequences that are
  shrunk to a minimal counterexample; the seed is printed with the failure. *Used* for
  D6: shrinking by dropping calls, and the seed printed. *Not suitable* as a library:
  it is a C++ dependency for a test whose calls are Lua, and keeping a model of the
  world beside the world would be a second engine.
- **libFuzzer** ([LLVM: libFuzzer](https://llvm.org/docs/LibFuzzer.html), read
  2027-01-01), as design 0069 uses it: coverage-guided, with a `-seed`, crashes written
  as files that are passed back to run them again. *Not suitable now* for D1: it needs
  a clang with libFuzzer, which Apple's clang lacks (0069's notes), and its input is
  bytes, which would have to be turned into calls. *Watched:* the same generator, fed
  from libFuzzer's bytes in place of a seed, is a later step (Open questions).
- **Google's guide to splitting fuzz inputs** ([google/fuzzing:
  split-inputs.md](https://github.com/google/fuzzing/blob/master/docs/split-inputs.md),
  read 2027-01-01): `FuzzedDataProvider` takes values from the input as they are needed.
  *Watched,* for the same later step. The repository is archived.
- **luzer** ([ligurio/luzer](https://github.com/ligurio/luzer), read 2027-01-01): a
  coverage-guided fuzzer for Lua code and Lua's C extensions, on libFuzzer, with
  sanitizers. *Not suitable now,* for libFuzzer's reasons above; it is the tool to
  reach for if the later step happens.
- **lunapark** (reached from
  [ligurio/lua-c-api-tests](https://github.com/ligurio/lua-c-api-tests), which now
  shows lunapark's README, read 2027-01-01): fuzzing of Lua's and LuaJIT's own C
  implementations, with `ENABLE_LUA_APICHECK` and sanitizers. *Not suitable:* it tests
  the Lua runtime, not a host's bindings.
- **sol2's safety page** ([sol2: safety](https://sol2.readthedocs.io/en/latest/safety.html),
  read 2027-01-01): the defines that check arguments from Lua. It doesn't say that with
  exceptions propagating the checks are skipped; sol2's source does (design 0006's
  notes). *Used* as the reason for D4's first invariant: a safety setting is only as
  good as a test that breaks it.
- **Catch2's generators** ([Catch2:
  generators.md](https://github.com/catchorg/Catch2/blob/devel/docs/generators.md), read
  2027-01-01): random values in a test, reproducible for a seed on every platform. *Not
  suitable* for the calls, which are Lua; *used* as Catch2 is already used, to run each
  seed as a test case.
- **Netflix's Chaos Monkey** ([Chaos Monkey](https://netflix.github.io/chaosmonkey/),
  read 2027-01-01): terminates instances in production at random, to test a service's
  resilience. *Not suitable:* only the name is borrowed.

## Decisions

### D1. Where the arguments come from

- **A (recommended): a list of what each function takes, and mutations of it.** Each
  function has an entry: its arguments, each of a kind (a number in a range, a whole
  number, a cell, a material's name, a body's id, a light's id, a table with these
  fields, a colour, a string from a set) and whether it may be left out. A call is made
  right from the entry, then each argument is, with some chance, made wrong: the wrong
  type, `nil`, NaN, infinity, a huge or negative number, an id that is gone, an unknown
  name, a table missing a field or with one of the wrong type. So most calls get past
  the checks and reach the code behind them, and the checks are still hit, one wrong
  argument at a time, which is how a script goes wrong. It costs a list of about 154
  entries to write and keep.
- B: random values, as the spike did. Nothing to keep, but 76 of 154 functions never got
  past their checks in 30 calls: it tests the checks and little else.
- C: calls recorded from the roguelike, played and mutated, as a fuzz corpus is. Real
  arguments, no list to write; but the engine would need a hook that records every call,
  the recordings go stale as the game changes, and a function the game never calls is
  never tested.

*Decided (2027-01-01):* A, as recommended.

### D2. Where the list is kept, and how it keeps up

- **A (recommended): a Lua file beside the test, and a check that every bound function
  has an entry.** `tests/chaos/api.lua` holds the entries. Before it runs, the test lists
  every C function reachable from the scripts' global table, and every method in the
  metatables of `sight` and `camera`, as the spike did; a function with no entry, or an
  entry with no function, fails the test by name. A new binding can't be missed, and the
  list is in the language of the calls. It costs a second place to say what a function
  takes, beside the guide.
- B: the kinds written in the C++ bindings, as annotations read at run time. One place
  for both, but every binding changes, and the engine carries what only a test needs.
- C: parsed from the guide's tables in scripting.md. One place, and the guide would be
  checked too; but the guide is prose for people, its signatures aren't in one form,
  and a test that breaks on a reworded sentence is worse than a second list.

*Decided (2027-01-01):* A, as recommended.

### D3. Calls one at a time, or in sequences

- **A (recommended): sequences on one world, with what calls made fed to later calls.**
  A run is one world, set up with some terrain, a few bodies and a character, and a
  sequence of calls chosen at random from the list. An id a call returns, of a body, a
  light, a trigger or an effect, joins a pool the later calls draw ids from, as
  Hypothesis's bundles do; so a body made is moved, pushed, shattered and removed, and
  an id that is gone is tried again. The bugs that matter are in what one call leaves
  for the next. It costs runs that are harder to read, which D6 answers.
- B: each call on a fresh world. Simple to read, but it tests each function alone, and
  nothing about a body removed while a trigger watches it.

*Decided (2027-01-01):* A, as recommended.

### D4. What is checked after each call

- **A (recommended): the invariants below, after every call, and a save read back at the
  end.**
  1. The process didn't crash; under AddressSanitizer, no memory error (D5).
  2. The call returned, or raised a Lua error; the scripts' error count didn't change,
     as a call's error is returned, not reported.
  3. An error's message names the function, as design 0006's D7 asks. sol2's own
     messages, as for a missing `self`, name only a stack index and a C++ type: this
     invariant would fail on them, and the fix is in the bindings.
  4. The world steps one tick with no error.
  5. Every body's position, speed and angle, every light's position and colour, the
     ambient light, the wind and the camera's view are finite numbers.
  6. The grid's cells add up to its width times its height.
  7. At the end of the run, the world saved and read back is the same world, as design
     0048's files promise.

  It checks what a wrong call could leave behind without modelling the engine; it costs
  a few milliseconds a call for 4 to 6, and one save at the end.
- B: only 1 and 2. What the roadmap's note asked, "a Lua error rather than crashing", and
  cheaper; but a NaN stored by one call and read by the renderer three calls later is
  the kind of harm that crashes nothing here and something later.
- C: a model of the world, checked against the engine after each call, as RapidCheck's
  state machines do. It finds wrong answers as well as broken state, but the model is a
  second engine.

*Decided (2027-01-01):* A, as recommended, with all seven invariants: the third stays,
so the test drives `sight` and `camera` to check their own `self` and name the method.

### D5. Where it runs, and for how long

- **A (recommended): a ctest test of fixed seeds, and longer runs by hand.** The test runs
  20 seeds of 500 calls each, a few seconds, in `mote-tests`, on every build and in CI.
  A seed that ever failed is added to a list in the test, with the date and what it
  found, and runs with the others from then on, as design 0069's corpus does. By hand,
  an option runs any number of random seeds, printing each; and with the `fuzz`
  preset's AddressSanitizer build, on a clang that has it, a long run catches memory
  errors that don't crash. It costs a few seconds of every test run.
- B: a long random run in CI, a minute a build. Finds more over time, but a failure
  appears on an unrelated change, and CI's time goes up.
- C: only by hand. No cost to the suite, but it is run when someone remembers.

*Decided (2027-01-01):* A, as recommended.

### D6. What a failure gives

- **A (recommended): the seed, and the sequence printed as Lua, cut down.** On a failure
  the test prints the seed and the invariant that failed, then cuts the sequence down:
  it drops calls, halves first and then one at a time, while the same invariant still
  fails, as RapidCheck shrinks. What is left is printed as a Lua script, one line a
  call, that `lua.run` or a test can run as it is. For a crash, the process is gone, so
  the test writes each call to a file before making it, and the cutting down is done by
  re-running the test with the file (`--replay FILE`), in a new process each time.
- B: the seed only. Enough to reproduce, but a failure after 400 calls is read by hand.
- C: the whole sequence, uncut. Reproducible without the test, but long.

*Decided (2027-01-01):* A, as recommended.

### D7. Which functions, and in what context

- **A (recommended): every one, each where it is meant to run.** `ui` functions are
  called inside `on_ui`, in a Dear ImGui frame, as the existing `on_ui` test does; `saves`
  reads and writes in a folder of the test's, removed after; `sound` runs on SDL's dummy
  audio driver. `world.clear(chunks_x, chunks_y)` is given sizes of at most 16 chunks
  each way, and wrong ones that the engine refuses (0, −1, NaN): it accepts any size up
  to 2³¹ − 1 cells, gigabytes, so a test that chose sizes freely could exhaust the
  machine's memory (Open questions). Nothing else is left out, so nothing is assumed
  safe.
- B: leave out `ui`, `saves` and `sound`. Simpler, but those take strings and tables from
  scripts as much as any, and `saves` touches files.

*Decided (2027-01-01):* A, as recommended.

## Design

The recommendations, as one whole.

### The list

`tests/chaos/api.lua` returns a table, one entry a function, keyed by its name as a
script calls it (`world.spawn_box`, `camera:fit`, `mark`):

```lua
["world.spawn_box"] = { args = { "x", "y", "width", "height", "material" }, gives = "body" },
["world.move_body"] = { args = { "body", "x", "y" } },
["camera:fit"] = { args = { "size", "size" } },
```

Each kind (`x`, `width`, `material`, `body`, ...) says how to make a right value, from
the world as it is (a cell inside it, a material it has, an id from the pool), and the
wrong values that suit it. `gives` says which pool a returned id joins. An entry may say
`context = "ui"`.

### The run

`mote-tests` gains a test, "every function of the Lua API, called wrongly in seeded
sequences, is an error and leaves the world whole". For each seed it makes a
`mote::Simulation` with a folder holding `tests/chaos/chaos.lua` and the list, sets up a
world of 256 × 128 cells with terrain, three bodies, a character, a light and a
trigger, and runs 500 calls:

1. Pick an entry at random (seeded by the test's own generator, not `math.random`, so a
   change to the world's seed doesn't change the calls).
2. Make its arguments from the kinds, then make each wrong with a chance of 1 in 4.
3. Write the call to the replay file, then make it with `pcall`.
4. Check the invariants (D4); on a failure, stop and cut down (D6).

Before the seeds, the test compares the list with the functions it finds (D2), and
fails on any missing or extra.

### By hand

`mote-tests "[chaos]" --chaos-seeds 1000` runs a thousand random seeds; `--replay FILE`
runs one file's calls. The guide, developing.md, says how, and how to add a seed that
failed to the kept list.

### The guide

developing.md gains a section: what the chaos test checks, how to run it long, how to
read a failure, and that a new binding needs an entry in `tests/chaos/api.lua`.

## Alternatives considered

- **Property-based tests per function in C++,** with Catch2's generators: close to the
  code, but they'd call the C++ functions, not the bindings, and miss sol2's layer,
  where the crash was.
- **RapidCheck as a dependency:** its shrinking is better than D6's, but the calls are
  Lua, and AGENTS.md asks a design for each new dependency; D6's shrinking is a few
  dozen lines.
- **Running it inside the roguelike:** the game's own world, richer than a test's; but a
  test in `mote-tests` needs no game, runs in CI as it is, and the roguelike's scripts
  would make failures harder to pin on the engine.

## Open questions

- Whether a script should be able to ask for a world of 2³¹ − 1 cells. `world.clear`
  accepts it (`check_size` in world.cpp limits only what an int can index), and the
  memory is gigabytes. Design 0069 limits what a *file* can ask for; nothing limits what
  a script can. A limit, or a size the game sets for its scripts, would let the chaos
  test choose sizes freely.
- Whether to feed the generator from libFuzzer's bytes as well as from a seed, for
  coverage-guided runs on a clang that has it (luzer, `FuzzedDataProvider`).
- Whether the roguelike's own Lua modules deserve the same, with their own list.

## References

- [0006](0006-scripting.md), D7: errors, and the note on sol2's checks.
- [0069](0069-how-far-a-save-file-is-trusted.md), D4: the fuzz target and its corpus.
- `src/scripting/`: the bindings.
- `tests/test_scripts.cpp`: "a method called with a dot, or on the wrong object, is an
  error, not a crash", the first test of this kind.
- docs/guide/scripting.md: what each function takes, for people.

## Implementation notes

All in "Implement design 0073: a chaos test of the Lua API" (2027-01-01).

- **What it found,** each now a file of calls in `tests/chaos/kept/`, which fails on the
  engine before this commit and passes after:
  - two crashes of a debug build: `ui.window("")`, and `ui.button("")` in a window
    (`ui.tabs` with an empty id or label is the same). Dear ImGui asserts that a name
    isn't empty. They are errors now, as is a name with a NUL in it, which would cut it
    short;
  - sol2's message for a method of `sight` or `camera` called with a dot or on another
    object, which names no method, as D4's invariant 3 expected. A wrapper,
    `method<T>(name, f)` in `src/scripting/lua_method.h`, checks the object itself, and
    while the method runs its name is kept for the camera's messages, which now start
    "camera:pan: " where they said "camera: ";
  - `camera:new()` and `sight:new()`, which sol2's `no_constructor` leaves in the
    metatable, failing with "sol: cannot call this constructor". sol2 can't take it
    away, so each fails naming itself;
  - messages that didn't name their function: `camera.whole = "x"` (bound straight to
    the member, so sol2's words), a light's id in `world.move_light` and
    `world.remove_light`, the fields of `world.add_light`'s table, of `camera.shaking`
    and `camera.sway`, and `camera.follow`'s point.
- **Kept calls, not kept seeds** (D5). A seed's calls depend on `api.lua`: the runner
  picks entries from the sorted list of names, so a new entry changes every seed's
  calls, and a kept seed would quietly stop testing what it found. Each file holds the
  cut-down calls, the seed that sets the world up, and the date and what it found.
- **The runner is `tests/chaos/main.lua`,** not `chaos.lua` (the Design): the test's
  `Simulation` uses `tests/chaos` as its scripts folder, and a folder's scripts start at
  `main.lua`. An entry marks a ui function with `ui = true`, not `context = "ui"`; `fails`
  marks one no call gets through (the two `new`s), and `exact` one never given an
  argument more (`world.clear`). `world.clear`'s sizes are wrong only as 0, −1 or NaN,
  as D7 decided: a kind may name wrong values of its own.
- **A check the design didn't have:** that across the 20 seeds each entry is called
  rightly at least once. At first twelve never were: the standard materials have no
  coatings, three entries gave fractions to functions that take whole cells, and each ui
  call had a frame of its own with no window begun. The test now adds two coatings of
  its own, and a ui call begins a window first, nine times in ten, in its own line so a
  replay does too. Of the 10,000 calls, 6,527 return and 3,473 are errors.
- **Invariants 5 and 6:** a light's place can't be read from a script (a rough edge), so
  the check reads the light at three cells. The cells are added up every 50 calls and
  after the last, not after each: a count of each material, over the world, is the
  slow part.
- **A save read starts the runner afresh.** `saves.read` reads the save before the next
  tick, running `main.lua` again, and `script_status().reloads` doesn't count it (a
  rough edge). The runner sets `chaos.ready`, and after each tick the test looks for
  it; without it, `chaos.resume` picks the names up again and rebuilds the pools from
  the world's bodies.
- **The options are Catch2's,** in a `main` of the tests' own (`tests/main.cpp`), not
  `Catch2WithMain`: `--chaos-seeds N` runs seeds 21 to 20 + N (`--chaos-from` moves the
  start), not random ones, so a failure names a seed that runs again. `--replay FILE`
  replays and cuts down. A crash can't be cut down by the process it ended, so the
  test says where it wrote the calls, and `--cut FILE`, run by hand, cuts them down with
  a process for each try.
- **It takes longer than D5 said:** about 10 seconds in the `ci` build (9.3 and 10.4 s in
  two runs of the pre-push hook, on an M-series Mac, with the other tests), not a few,
  and a minute in `dev`'s, at `-O0`. Nearly all of it is the 10,000 ticks of the world,
  one after each call, as D4 decided. With the suite's tests eight at a time, the hook's
  `ctest` took 29 s with it. Fewer seeds, or a smaller world, would cut it, at the cost
  of what the test covers.
- **By hand, under AddressSanitizer,** in the `fuzz` preset's build: the 20 seeds, 20
  more and the kept calls passed, with no report. In `dev`'s build, 200 seeds more (21 to
  220) passed too.
- **A fix outside the test:** `tests/test_sound.cpp` used `std::ranges::find` without
  `<algorithm>`, which Homebrew's LLVM needs for the `fuzz` preset's build.
