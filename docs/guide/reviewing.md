# Reviewing changes to Mote

This guide is for anyone reviewing a change, person or agent. It says what to run, what
to read, and what to look for.

- [The goal of a review](#the-goal-of-a-review)
- [Step 1: run the checks](#step-1-run-the-checks)
- [Step 2: understand the change](#step-2-understand-the-change)
- [Step 3: go through the checklist](#step-3-go-through-the-checklist)
- [Problems we have actually hit](#problems-we-have-actually-hit)
- [Writing review comments](#writing-review-comments)
- [Notes for AI reviewers](#notes-for-ai-reviewers)

## The goal of a review

A review answers three questions:

1. **Does it work?** Does the change do what it says, in the error cases too, and when
   things happen in an unexpected order?
2. **Is it safe?** Can input it didn't expect crash it, make it allocate without limit,
   wait forever, or reach what it shouldn't?
3. **Can the next person maintain it?** Is it tested, documented, consistent with the
   rest of the code, and in the right place?

Style matters much less than these. Raise it as a nit, if at all.

## Step 1: run the checks

Check out the change and run `python3 tools/check.py pre-push`. Then the checks the
change calls for:

- for the grid, the chunk worker pool or the Box2D bridge: the sanitizers (ASan and
  UBSan, and TSan for threading)
- for the simulation's hot loop: Sonde timing marks before and after the change (p50/p99
  per stage)

**Passing checks are necessary, not sufficient.** They say the code builds cleanly and
the existing tests pass. They don't say the new behaviour is tested, the comments are
true, or the design is right. That is what the rest of the review is for.

## Step 2: understand the change

- **Read the description.** What problem does it solve? Is there a test that shows the
  problem, and fails without the change?
- **Read the design document,** if the change implements one. Does the code do what was
  decided? Are the differences in its implementation notes?
- **Follow one request, or one input, through it,** including when it is wrong.
- **Try it:** run the example game or a sandbox scene, and drive it through Sonde
  (`sim_stats`, `world_debug`) or the ImGui panels. Five minutes of use often finds what
  reading misses.

## Step 3: go through the checklist

Not every item applies to every change.

### Behaviour

- [ ] Every path ends as it should: success, each error, early returns, and
      asynchronous completion. Nothing is left waiting for an answer that never comes.
- [ ] Errors say what went wrong and what to do about it.
- [ ] Failure modes of system resources (files, ports, processes) are handled and
      tested, not only success.

### The game's rules

For a change to the example game's rules, or a design for one.

- [ ] A rule that takes something from the player (health, gear, deeds, a way out) is
      friction, not a wall. Friction is a cost the player can see coming, weigh, and
      recover from. A wall leaves the run lost but still going, so that all that
      follows only shows the player their loss. Every loss leaves a way back: wear eats
      gear's enchantment, never the gear, and a guild mends it ([design
      0055](../design/0055-equipment.md), D7); a player who has dug themselves into a
      hole can rise out of it ([design 0053](../design/0053-levitation.md)).

### Lifetimes and concurrency

- [ ] Everything a callback, timer or task uses later is still alive by then.
- [ ] Data shared between threads is owned by one, or guarded; the change was run under
      a race detector where the language has one.
- [ ] Nothing blocks a thread that must stay responsive.

### Input and security

- [ ] Sizes, counts and timeouts from outside are bounded.
- [ ] Numbers from outside are range-checked before they are converted.
- [ ] Nothing reaches further than before (listening addresses, permissions, paths).

### Tests

- [ ] The new behaviour is tested, and the test fails without the change.
- [ ] Each test checks what its name says, no less.
- [ ] No sleeps that guess at timing, no retries.

### Documentation and compatibility

- [ ] The changelog's "Unreleased" section says what changed, for a user.
- [ ] The guides the change touches are updated in the same change.
- [ ] The change keeps [the stability rule](../../AGENTS.md#rules).
- [ ] New code that looks odd says why, in a comment or a design document.
- [ ] A change to how something looks or moves adds or changes its bay in the sandbox's
      showcase, and the pull request shows the bay before and after, taken as
      [developing.md](developing.md) says ([design 0032](../design/0032-a-showcase-scene.md)).

## Problems we have actually hit

Real bugs found in this project, each the kind of thing to look for. When a review or a
bug report finds one that a reviewer could have caught, add a row.

| Problem | Why it slipped through | What to check |
|---------|------------------------|---------------|
| A body resting on a floor that was carved away hung in the air (design 0005) | Box2D v3.2's `b2DestroyBody` destroys the contacts without waking the bodies on them; its documentation doesn't say so | Code that destroys or replaces static Box2D bodies or shapes wakes the bodies near them |
| A character as short as it was wide walked through walls (design 0013) | Box2D 3.2's `b2CreateCapsuleShape` returns a null shape for a capsule shorter than its linear slop, through `B2_CHECK_INPUT_RETURN`, with no assertion in a release build; the engine didn't look at what it returned | A Box2D `b2Create...` call's id is checked with `B2_IS_NULL`, and a shape's size is checked against Box2D's limits |
| A Lua error raised in a call from C++ vanished, and the C++ code went on (design 0006, the spike) | sol2's `lua["f"]()` returns a result that holds the error; nothing reads it, and nothing fails | Every call into Lua goes through `protected_call` in `src/scripting/scripts.cpp`, and its result is checked |
| A box fell out of the world and on for ever (design 0005) | The grid can't move a cell out of the world, and every body test had a floor | Whatever moves outside the grid (bodies, particles) is held in at the world's edges, or removed there |
| A loop over an initializer list of pairs, `for (const auto [dx, dy] : { std::pair{ 0, -1 }, … })`, failed CI on Linux (design 0023) | GCC's `-Wrange-loop-construct` warns that it copies each pair; Clang on macOS doesn't, so `check.py pre-push` passed there | A structured binding in a range loop binds by reference, `const auto &[a, b]` |
| A save test compared a loaded body's centre exactly, and passed by luck until a change moved the body (design 0028) | Box2D 3.2 keeps a body's centre and derives its origin; a body made at a saved origin works its centre out again, a rounding step away | A check of a value that goes through a round trip in a library (Box2D's transforms, a float written as text) allows that library's rounding, and the comment says why |
| A part that holds a vector of parts, `ProjectilePart::trail` in a `std::vector<EffectPart>` declared before `EffectPart` was complete, failed clang-tidy on Linux in every file that included it (design 0040) | Clang with libstdc++ 14 in C++20 defines a vector's constexpr constructor and destructor where a default member initializer or an implicit destructor first needs them, which here was before the element type was complete; libc++ on macOS waits, so `check.py pre-push` passed there | A container of a type not yet complete has no default member initializer, and the struct that holds it declares its special members and defaults them after the type is complete |
| A test that used `NAN` failed to build on Linux (design 0027) | `NAN` is a macro from `<cmath>`; libc++ on macOS brings it in through other headers and libstdc++ doesn't, so `check.py pre-push` passed there | A file includes the header of each name it uses, `<cmath>` for `NAN`, `INFINITY` and `std::` maths, `<limits>` for `numeric_limits`, and doesn't rely on another header to bring it in |
| Water under oil rested in heaps at 45° for good, and no test saw it (design 0028; found by the showcase, design 0032) | "Oil poured under water ends above it" checked only that oil was above water in each column, not that the water under it was level; the level tests had one liquid under air | A test of liquids that settle checks the level of each layer, not only their order, with two liquids as well as one |
| Water poured in one place built a tower whose walls were its chunk's edges, and falling sand broke into steps below a chunk row's edge (design 0033; found in the sandbox) | Every test of how cells move put its material in the middle of one chunk, where the order of the chunks can't show | A test of how cells move puts them across a chunk's edge (every 64 cells, both ways) as well as inside one, and compares the two |
| The crate in the roguelike's oil was checked against a fixed height, the floor of its room, which held only because oil heaped; when oil spread out, the pool was lower and the test failed though the crate floated (design 0034) | The test checked a number that happened to separate floating from sinking, not floating itself | A test of where something rests compares it with what it rests on or in (the surface it floats at, the floor it stands on), measured in the same run, not with a fixed number |
| On Linux, every test that ran scripts crashed when its Lua state closed (`munmap_chunk(): invalid pointer`), after `sound`'s functions captured a `std::filesystem::path` by value (design 0044) | macOS ran them all cleanly; only Linux CI saw it. Why the capture breaks there isn't known: capturing a reference to the folder, which outlives the state, fixed it | A function given to Lua (`set_function`) captures only references or pointers to what outlives the state, or plain values: nothing with a destructor |
| Two of the roguelike's tests failed at once, one with `remove_all: Directory not empty` (design 0055) | ctest runs each test case in a process of its own, several at once; the tests' temporary saves folder was named by a count and an object's address, which were the same in every process, so two tests shared it | A temporary file or folder a test makes is named by something that differs between processes (the process id, a random number), not by a count or an address alone |
| The minimap's picture gave every open block alpha 127, not 254 or 128, after `255 & ~open_bit` with a file-scope `open_bit` of 1 (design 0079) | `World::Impl` has its own `open_bit`, 0x80, and inside its member functions C++ finds a class member before a name at file scope; nothing warns, `-Wshadow` included, and the line reads correctly. `World::Impl` is 855 lines, and 14 files define its functions | In a file that defines `World::Impl`'s functions, a new constant or helper at file scope has a name `Impl` doesn't declare: grep `src/world/world_impl.h` for it. A new bit or mask is tested by the values it gives, not by how it reads |

## Writing review comments

- Label each comment: **blocking** (must change before merging), **should fix** (fix
  now or record why not), or **nit** (take it or leave it).
- Lead with blocking issues.
- Give a concrete scenario: the input, the order of events, and what goes wrong.
- Say what you could not verify.

## Notes for AI reviewers

If you are an agent reviewing a change:

- Read [AGENTS.md](../../AGENTS.md) and the table above before the diff.
- Run the checks in [Step 1](#step-1-run-the-checks) yourself, and quote their actual
  output. Don't assume a check passes.
- For each changed function, read the whole function and its callers, not just the
  changed lines.
- Report only problems you can explain with a concrete scenario. Mark anything you could
  not verify as unverified.
