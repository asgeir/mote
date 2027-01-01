# 0070: Maths that is the same on every platform

| | |
|---|---|
| **Status** | Implemented |
| **Implemented in** | "Implement design 0070: maths that is the same on every platform" (2027-01-01) |
| **Created** | 2027-01-01 |
| **Updated** | 2027-01-01 |
| **Updates** | [0005](0005-rigid-bodies.md) (D9: what is made the same on every platform) |
| **Related** | [0006](0006-scripting.md) (D5: the scripts' determinism, and `math.random`) |

## Summary

Design 0005 decided that a world ticks the same on every platform: the same seed and the
same input give the same world on a Mac and on Linux. It built the engine with
`-ffp-contract=off`, as Box2D is built, and left it there. But the engine and its
scripts call the C library's `sin`, `cos`, `atan2`, `log` and `pow`, and those give
different answers on different platforms, and on different versions of the same C
library: on a million inputs, `atan2f` differs between macOS and Linux 170,614 times,
and even `x ^ 2` in Lua differs 1,549 times. One bit of difference in a projectile's
direction is a different world a few ticks later.

This design gives Mote its own maths, the same everywhere. The engine calls Mote's
functions instead of the C library's, and a check keeps it so. The scripts' `math`
functions, and Lua's `^`, use them too. A test with an expected result, run in CI on
Linux and on macOS, fails when the platforms part.

## Motivation

The whole-engine review's item on maths across platforms (2027-01-01), checked again on
`main` at "Implement design 0069: how far a save file is trusted" (2027-01-01):

- **The promise.** Design 0005, D9 says a replay recorded on a Mac should replay on
  Linux. The scripting guide says "the same seed and the same input give the same
  world", with no platform named. The roadmap's shared world, played at once by every
  machine running it alike, needs it too. So does a world made from a seed that two
  players share, and a bug reported with its seed and input from another machine.
- **What the engine calls.** In the simulation (`src/world`, `src/bodies`, `src/light`,
  `src/scripting`):
  - `std::sin` and `std::cos`: projectiles' and rays' directions
    (`src/world/effects.cpp`), a character's capsule outline (`src/bodies/bodies.cpp`),
    the flicker of churning light (`src/light/light.cpp`), and the `angle` of
    `world.play` (`src/scripting/lua_world.cpp`);
  - `std::atan2`: an effect's direction (`effects.cpp`);
  - `std::hypot`: distances and speeds in effects and light;
  - `std::log` and `std::pow`: how far a glow reaches, the bucket it waits in, and what a
    diagonal step keeps (`light.cpp`). Scripts read the light (`world.light_at`,
    `world.sees`), and the roguelike's creatures see by it.
- **What the scripts call.** LuaJIT's `math.sin`, `math.cos`, `math.atan2` and the rest
  call the C library's functions, in the interpreter and in the JIT. Its `^` operator
  calls the C library's `pow`, for every exponent (`lj_vmmath.c`, and `extern pow` in
  `vm_arm64.dasc`). The roguelike uses `math.sin`, `math.cos` and `math.atan2` to aim,
  throw and swing, and `^` in a dozen places: distances squared, and the shop's
  weights, `price ^ (level / 5)`.
- **What is already safe.** LuaJIT fuses no multiply-adds unless asked: its `fma`
  optimisation is off by default (`lj_jit.h`). `sqrt` is exactly rounded by IEEE 754.
  Box2D computes its own rotations (`b2ComputeCosSin`, `b2Atan2`).

**How far the C libraries differ.** A program evaluated each function on the same
million inputs (angles from −20 to 20, places from −200 to 200), built with
`-ffp-contract=off`, on macOS 26 on arm64, on Ubuntu 24.04 on arm64 (GCC 13, glibc
2.39), and on Fedora on x86-64 (GCC 16, glibc 2.43), under Docker. The counts of results
whose bits differ:

```
function  mac/linux-arm64  mac/linux-x64  linux arm64/x64   (of 1,000,000)
sinf               13,174         13,174                0
cosf               12,505         12,505                0
atan2f            170,614         58,029          161,618
hypotf                  0              0                0
logf                  743            743                0
powf                6,391          6,391                0
sqrtf                   0              0                0
sin                42,049         42,049                0
cos                40,267         40,267                0
atan2              17,184         17,184                0
exp                 1,784          1,784                0
log                   298            298                0
pow                 1,611          1,611                0
sqrt                    0              0                0
```

The two Linux columns differ only in `atan2f`, between two versions of glibc, not two
processors: glibc took a correctly rounded `atan2f` from CORE-MATH in release 2.42,
according to CORE-MATH's page. So a game can change its results when its player's
Linux is upgraded. `hypotf` agreed here, but C doesn't require it to.

Whole-number powers, as Lua's `^` computes them, with `pow`:

```
x^2      mac/linux-arm64   1,549  mac/linux-x64   1,549
x^3      mac/linux-arm64   1,510  mac/linux-x64   1,510
x^4      mac/linux-arm64   1,522  mac/linux-x64   1,522
x^5      mac/linux-arm64   1,591  mac/linux-x64   1,591
|x|^0.5  mac/linux-arm64   1,592  mac/linux-x64   1,592
```

Neither is exact: `pow(x, 2)` isn't `x * x` 1,259 times in a million on macOS and 822
times on Linux.

**Also found.** Two sorts in `bodies.cpp` (where a body's displaced cells land) order
cells by a key that two cells can share. `std::sort` isn't stable, and libc++ and
libstdc++ order equal elements differently. That is a bug to fix, not a decision: see
Design.

## Prior art

- **Box2D v3's determinism** ([Erin Catto, "Determinism", 2024](https://box2d.org/posts/2024/08/determinism/);
  `test/test_determinism.c` in Box2D 3.2). *Used.* Box2D builds with
  `-ffp-contract=off`, avoids fast-math, and has its own `b2ComputeCosSin` and
  `b2Atan2`, because `atan2f` differed between platforms in its testing. It keeps
  `sqrtf`. It tests one scene on every pull request, on x64 and ARM with MSVC, GCC and
  Clang, against one expected hash and sleep step. Its author calls determinism brittle:
  only that scene is tested. Measured here, `b2ComputeCosSin` is within 0.0016 of the
  true sine and cosine, and `b2Atan2` within 0.000028 radians (0.0016°), from −20 to 20.
- **Glenn Fiedler, ["Floating Point Determinism"](https://gafferongames.com/post/floating_point_determinism/)
  (2010).** *Used, as confirmation.* The same build on the same machine replays.
  Across compilers and platforms, what breaks it is contracted operations and the C
  library's transcendental functions. Games that need it either compute those
  themselves or send state rather than inputs.
- **[CORE-MATH](https://core-math.gitlabpages.inria.fr/).** *Used, for D2.*
  Correctly rounded versions of the C library's functions, under the MIT licence, with
  binary64 `sin`, `cos`, `atan2`, `exp`, `log` and `pow`. A correctly rounded result is
  the one exact answer, so any compiler, processor or flag gives the same bits, barring
  a bug. Univariate binary32 functions are checked exhaustively; `atan2` and `pow` only
  on known hard cases. glibc, LLVM's libc and others take its functions in, one at a
  time.
- **glibc taking CORE-MATH's functions.** *Watched.* CORE-MATH's page lists binary32
  functions in glibc 2.42, `atan2f` among them, and some binary64 ones in 2.44. glibc's
  own NEWS couldn't be read (its server refused the fetch). If every C library were
  correctly rounded this design would not be needed; none is yet for `sin`, `cos` or
  `pow`.
- **LuaJIT 2.1's source** (the revision vcpkg builds). *Used.* `math.sin` and the rest
  call the C library (`lj_ircall.h`, `lib_math.c`); `^` calls `pow` in the interpreter
  and the JIT; multiply-add fusion is off unless `-O+fma`. A program that defines its
  own `pow` and `sin` gets them from LuaJIT, with the JIT on and off, on macOS: `x^y`,
  `math.pow` and `math.sin` all returned the program's values.
- **The falling-sand sources** (Noita's talk, The Powder Toy, Sandspiel). *Not
  consulted:* the question is the C library and the compilers, not the simulation.

## Decisions

### D1. What is the same on every platform

- **A (recommended): the whole tick, scripts included.** The same world, seed, scripts
  and input give the same world, bit for bit, on every platform Mote builds for (macOS
  on arm64 with Apple's Clang; Linux on x86-64 and arm64 with GCC or Clang) and with
  any version of their C library. It keeps design 0005's promise and the guide's, and
  makes replays, shared seeds and lockstep possible. It costs the rest of this design:
  about twenty call sites in the engine, a dozen script functions, a vendored library,
  a check and a test.
- B: the engine only. The scripts' `math` and `^` stay the C library's, and the
  scripting guide warns. Cheaper, but the roguelike itself aims and throws with
  `math.sin` and `math.atan2`, so its worlds would still part.
- C: one platform only, which is what holds today. The claim comes out of design 0005
  and the guide. Saves still move between platforms, since they hold the state, not the
  inputs. Nothing a player sees today breaks, but replays, shared seeds and lockstep are
  off the table.

*Decided (2027-01-01):* A, as recommended.

### D2. Where Mote's maths comes from

- **A (recommended): CORE-MATH's correctly rounded functions, vendored.** The binary64
  `sin`, `cos`, `atan2`, `exp`, `log` and `pow`, copied into `third_party/core-math/`
  with their licence, and wrapped in `src/base/maths.h` as `mote::maths::sin` and so on.
  Correct rounding means the same bits from any compiler, processor or flag, so nothing
  rests on how they are built. Scripts keep full-precision maths. The engine's float
  code calls the double functions and rounds the result, which is as deterministic.
  Costs: new code to carry (its size is an open question), and a correctly rounded
  function is slower on its rare hard cases. The engine calls them per projectile,
  effect or glowing cell, not per cell of the grid.
- B: Box2D's approximations, `b2ComputeCosSin` and `b2Atan2`, already linked and tested
  by Box2D on every platform. No new code for those, but they are float, and 0.0016 off:
  a script's `math.sin` would lose its precision. `pow`, `exp` and `log` would still
  need a source, so this is A for those.
- C: replace the C library's functions for the whole process, by defining `sin`, `pow`
  and the rest under their own names. No call site changes. But it is hidden, changes
  SDL's, ImGui's and Sonde's maths too, depends on link order on Linux, and compilers
  still fold calls with constant arguments at compile time their own way (GCC with
  MPFR).

Whichever is chosen, the engine calls only Mote's functions: `hypot` becomes
`std::sqrt(x * x + y * y)`, which IEEE 754 makes exact, and a check (below) refuses the
C library's functions in the simulation.

*Decided (2027-01-01):* A, as recommended.

### D3. What the scripts' `math` library holds

- **A (recommended): Mote's functions in place of LuaJIT's, and the rest removed.**
  `math.sin`, `math.cos`, `math.atan2`, `math.exp`, `math.log` and `math.pow` become
  Mote's. `math.atan(x)` is `atan2(x, 1)` and `math.tan(x)` is `sin(x) / cos(x)`, the
  same everywhere too. `math.asin`, `math.acos`, `math.log10`, `math.sinh`, `math.cosh`
  and `math.tanh` are removed: calling one fails with a message that says why, as
  `math.randomseed` does now. `math.sqrt`, `floor`, `ceil`, `abs`, `fmod`, `modf`,
  `frexp`, `ldexp`, `min` and `max` stay: they are exact. A game that needs a removed
  one asks for it, and it is added from CORE-MATH.
- B: all of LuaJIT's functions replaced, vendoring each from CORE-MATH. Nothing is
  missing, but it is twice the vendored code, for functions no script uses yet.
- C: LuaJIT's left as they are, and the guide says which differ. A script author would
  have to know, and the roguelike would still part.

*Decided (2027-01-01):* A, as recommended.

### D4. Lua's `^`

LuaJIT compiles `^` to a call of the C library's `pow`, which no Lua code can replace.

- **A (recommended): Mote's `pow` under the C name, for LuaJIT.** Mote defines `pow`
  itself, CORE-MATH's, so LuaJIT's `^` and `math.pow` resolve to it. Tried on macOS with
  the LuaJIT vcpkg builds, JIT on and off. On Linux the linker takes the first
  definition it meets, so the engine links it where LuaJIT's reference finds it: to be
  verified there, and a test asserts it (D5). It replaces `pow` for the rest of the
  process too, with a correctly rounded one.
- B: a patch to LuaJIT, in an overlay port as ImGui has, that makes its `pow` calls
  Mote's. Narrower, but the calls are in each processor's `.dasc` file as well as in
  C, and the patch is carried on every LuaJIT update.
- C: a rule instead: scripts write `x * x`, not `x ^ 2`, and no `^` with other
  exponents. The roguelike's dozen uses change. Nothing enforces it; review would have
  to.

*Decided (2027-01-01):* A, as recommended.

### D5. How it is kept

- **A (recommended): a check on the source, and a test with an expected result on each
  platform in CI.**
  - A check in `tools/checks.toml`, beside "simulation includes", refuses the C
    library's maths (`std::sin`, `sinf`, `std::pow`, `std::hypot`, `std::log` and the
    rest) in `src/world`, `src/bodies`, `src/light` and `src/scripting`.
  - A test runs one scene of everything: sand, water, fire and acid in the grid, boxes
    and balls, a character, effects with projectiles and rays, lights, and a script that
    aims with `math.sin`, `math.atan2` and `^`. After 600 ticks it hashes the cells, the
    bodies' places and the light, and compares the hash with one written in the test,
    as Box2D's does. CI runs it on Linux (x86-64, GCC) and on macOS (arm64, Apple's
    Clang), so a difference fails one of them. A change to the simulation that changes
    the hash on purpose writes the new one into the test, which prints it on failure.
  - A test that `^` in Lua uses Mote's `pow`: inputs where the spike found the C
    libraries wrong give the correctly rounded result.
- B: the same, but CI compares the two platforms' hashes with each other, not with a
  written value. No value to update, but CI has to bring both results together; today
  the macOS result is reported from a machine of the maintainer's.
- C: the check only. Cheapest, but it sees only the engine's calls, not a new source of
  difference such as a sort or a library.

*Decided (2027-01-01):* A, as recommended.

## Design

Assuming the recommendations.

- **`third_party/core-math/`** holds CORE-MATH's binary64 `sin`, `cos`, `atan2`, `exp`,
  `log` and `pow`, with its licence and the revision they came from, built with the
  engine's flags into `mote_engine`.
- **`src/base/maths.h`** declares `mote::maths::sin`, `cos`, `atan2`, `exp`, `log` and
  `pow`, on doubles, over CORE-MATH's. The float call sites cast.
- **The engine's calls** go to them: effects' directions, the capsule outline, the
  churn's flicker, `world.play`'s angle, the glow's reach, bucket and diagonal. `hypot` is
  `std::sqrt(x * x + y * y)`.
- **`pow` by its C name** is defined once, in the engine, as CORE-MATH's (D4); how it
  is kept in the link on Linux is settled in the implementation.
- **The scripts' `math`** is set up where `math.random` is replaced now
  (`src/scripting`), as D3 says.
- **The sorts in `bodies.cpp`** that place displaced cells break ties by the cell's
  index, so the order is total and any standard library gives the same.
- **The check and the tests** as D5 says.
- **Docs:** the scripting guide's "Keeping the world deterministic" says the world is
  the same on every platform, lists the `math` functions, and says `^` is safe; the
  developing guide says what the check refuses and how to update the expected hash.
  Design 0005's D9 gets an "Updated by" link here.

## Alternatives considered

- **Fixed-point arithmetic.** Exact everywhere, but the grid's liquids, the bodies,
  Box2D and the light are all float, and Box2D already gives the same floats
  everywhere. Rewriting the simulation for it is far out of proportion.
- **Sending state instead of inputs,** for a shared world. It suits play at once across
  machines, and the roadmap's entry may still choose it, but replays, shared seeds and
  the guide's promise need the tick itself to agree.
- **Rounding each result to fewer bits,** so small differences vanish. It only moves
  the edge: two platforms still disagree wherever a result falls near a rounding
  boundary.

## Implementation notes

"Implement design 0070: maths that is the same on every platform" (2027-01-01):

- **CORE-MATH** came from commit `441f0ee772d5643ff21b223ebdaf320505302694`
  (2026-12-22): 12 files, 11,062 lines, a 290 KB library in the `dev` build.
  `third_party/core-math/README.md` lists them. They need GCC's or Clang's
  `__int128`, which both have on arm64 and x86-64, and nothing beyond C11 with GNU
  extensions. They are built with `-ffp-contract=off`, and no warnings.
- **`pow.c` can end the process.** Its last resort, for an input none of its three
  passes could round, prints "Unexpected worst-case" and calls `exit(1)`. The code
  calls that case unexpected and asks for it to be reported if it is ever reached; its
  third pass works to about 240 bits. It is kept as it came, not patched, so an update
  is a copy.
- **`pow` by its C name (D4)** is in `c_pow.c`, which includes `pow.c`, so `pow` and
  `cr_pow` are one object file: the engine's own calls to `cr_pow` pull that object
  into the link before LuaJIT's reference to `pow` is resolved, with either linker.
  `nm` shows both defined in the roguelike on macOS and in `mote-tests` on arm64 Linux.
- **The float call sites** cast the double result, through float overloads in
  `maths.h`: one rounding from the right double, the same everywhere.
- **The sorts.** The two in `pair_round` break ties by the cell, then by its index.
  The other sorts with a comparator, of saves' listings and of a table's keys, tie only
  on equal names, so they were total already.
- **The check** `simulation maths` is a grep of `src/world`, `src/bodies`, `src/light`
  and `src/scripting` for `std::` maths functions and their `f` and `l` forms. It
  refused a `std::sin` put into `light.cpp` to try it.
- **The scene's hash** first saw nothing: a maths result one bit off, in any of the
  engine's float functions, left the same hash, as everything the scene hashed was
  rounded to cells by tick 600. It now hashes the world's file too, past its header,
  with a volley still in flight and a fire still burning at the end, and every result
  of the script's maths, as text (a sum rounded a one-bit change away). A result made
  one bit larger now changes the hash for each of the float `sin`, `cos`, `atan2` and
  `pow` and the double `sin`, `cos`, `atan2`, `exp` and `log`. It still doesn't for the
  float `log`, whose results the glow rounds to buckets, nor for `world.play`'s angle,
  where a one-bit change in a double is lost in the float it becomes.
- **It catches the old engine.** Before this change, the scene's hash was
  `0xebab7ff6712ed6e6` on macOS and `0xf8cadd3346eedaf6` on arm64 Linux (GCC 13, glibc
  2.39, in Docker). After it, `0x37d068edd1378004` on both. x86-64 Linux was not tried
  locally: CI's Ubuntu runs it.
- **Open questions.** The first is answered above. LuaJIT's `string.format("%a")` gave
  the same text on both platforms for every number the scene's script formats.

## Open questions

- How large the six CORE-MATH files are, and whether they need anything beyond C99 and
  a 128-bit integer type on the platforms Mote builds for.
- Whether Windows with MSVC joins the platforms: `-ffp-contract=off` is GCC's and
  Clang's flag, and MSVC's contraction is `/fp:contract`, off by default in recent
  releases. No Windows build exists yet.
- Whether LuaJIT's number formatting (`tostring`, `string.format`) is its own on every
  platform, as it appears to be (`lj_strfmt_num.c`): a script that writes numbers into
  strings and back would need it.

## References

- [0005](0005-rigid-bodies.md), D9; [0006](0006-scripting.md), D5 on determinism and `math.random`.
- The scripting guide's
  [Keeping the world deterministic](../guide/scripting.md#keeping-the-world-deterministic).
- The roadmap's "A dungeon master, and a shared world".
