# 0002: Repository layout, build and dependencies

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-27 |
| **Updated** | 2026-12-27 |
| **Updated by** | [0004](0004-macos-checks-from-the-developers-mac.md) (macOS checks on pull requests), [0019](0019-the-gpu-renderer-and-the-camera.md) (SDL3's GPU API in place of OpenGL and glad), [0029](0029-faster-ci.md) (the `ci` preset's build, and CI's caches), [0030](0030-a-structure-for-the-source-files.md) (the layout of `src/`), [0060](0060-getting-sonde.md) (D4: where Sonde comes from) |
| **Implemented in** | "Implement design 0002: the engine library, the sandbox and the build" (2026-12-27) |
| **Related** | [0001](0001-design-documents.md) (design documents) |

## Summary

Mote is an engine first. Games built on it are examples in the same repository. This
document settles how the repository is laid out, which platforms and compilers it
supports, how it gets its third-party libraries, how Sonde is attached, and which GL
loader and test framework it uses. Together, these are what milestone 1 needs before
any engine code is written. Box2D, LuaJIT and sol2 come in later milestones, each with
its own design document, but the way dependencies are obtained has to suit them too.

## Motivation

The initial design describes a single game, a NetHack-style roguelike in a simulated
pixel world. The project's aim is wider: an engine that the roguelike is one user of.
So the boundary between the engine and a game has to be set from the first commit. If
it isn't, game code ends up in the engine, and the engine's API grows to fit one game.

The stack is SDL3, OpenGL 3.3, Dear ImGui, Box2D v3, LuaJIT with sol2, and Sonde. These
libraries come in four different shapes:
- SDL3 and Box2D are CMake projects.
- Dear ImGui and GLAD have no CMake build of their own.
- sol2 is header-only.
- LuaJIT builds with its own Makefile.
- Sonde is built against Qt and installed.

One way of obtaining dependencies has to cover all four shapes, both locally and in CI.

**Goals:**
- An engine library with a public API, and games that use only that API. AGENTS.md
  makes "only that API" a rule.
- A clean checkout builds with one configure command on each supported platform, and CI
  builds the same way.
- Dependency versions are pinned in the repository, so a build today and a build in a
  year's time use the same code.
- Sonde is available while developing, and costs nothing when it's off.

**Non-goals:**
- Packaging the engine for others to install (`find_package(Mote)`). Revisit once a game
  outside this repository wants it.
- Shipping builds of the games.
- Choosing the libraries themselves. The initial design chose them; their own design
  documents can still challenge a choice.

## Prior art

- **vcpkg, manifest mode** (<https://learn.microsoft.com/vcpkg/concepts/manifest-mode>),
  with its ports checked in the registry on 2026-12-27:
  - `sdl3` 3.5.2
  - `box2d` 3.2.0
  - `luajit` (a 2026-11-28 snapshot)
  - `sol2` 3.5.0
  - `imgui` 1.93.1, with the `sdl3-binding` and `opengl3-binding` features
  - `glad` 0.1.36
  - `catch2` 3.16.1

  Every dependency except Sonde has a port, and LuaJIT's Makefile build is already
  wrapped. *Used* (D3).
- **CMake FetchContent with `FIND_PACKAGE_ARGS`** (CMake 3.24 or later): it uses an
  installed package if there is one, and builds from source otherwise. It works well
  for CMake projects. Dear ImGui, GLAD and LuaJIT would each need a build of our own.
  *Not suitable* as the main mechanism; see D3.
- **CPM.cmake:** a wrapper around FetchContent with a download cache. It has the same gap
  for projects that aren't CMake. *Not suitable*, for the same reason.
- **Conan 2:** covers every dependency, but it is a Python tool with its own profiles,
  and its CMake integration is heavier than vcpkg's toolchain file. *Not suitable*:
  nothing it offers here is missing from vcpkg.
- **Homebrew / apt:** Homebrew has `sdl3`, `box2d` 3.2.0, `luajit` and `sol2`, but not
  Dear ImGui with its backends or GLAD. Versions differ by machine and distribution, so
  builds aren't reproducible. *Not suitable* as the source of truth; fine for tools
  (CMake, Ninja, clang-format).
- **Sonde design 0068, "Sonde in code that isn't Qt"**
  (<https://github.com/asgeir/sonde/blob/main/docs/design/0068-sonde-in-code-that-isnt-qt.md>):
  - `Sonde::Embedded`'s headers contain no Qt types, so the application builds without
    Qt's headers.
  - It links QtCore and QtNetwork dynamically, and runs Qt's event loop on a hidden
    thread of its own.
  - On Windows it requires `BUILD_SHARED_LIBS`.

  Sonde isn't in vcpkg. *Used* (D4). It means the initial design's "no Qt headers
  required" holds, but the game still needs Qt at link and run time.
- **Dear ImGui's `example_sdl3_opengl3`** (in the imgui repository): the reference
  integration of the two backends Mote uses, including the GL loader that the OpenGL3
  backend bundles. *Used* for D5.
- **Sonde's own repository layout:** library in `src/`, examples in `examples/`, tests
  in `tests/`. *Used* for D1, so the two projects look alike.

## Decisions

### D1. Where the engine and the games live

- **A (recommended): one repository, with the engine as a static library and each game
  as an example that links it.**
  - `include/mote/` holds the public API and `src/` the implementation, both built as
    the target `mote::engine`.
  - `examples/sandbox/` is the first program, used for milestones 1 to 3 (material
    brush, pause and step). `examples/roguelike/` begins at milestone 4.
  - An example includes only `<mote/...>`. The build enforces this: `src/` is a
    PRIVATE include directory, so an example that reaches into it doesn't compile.

  The engine and its first users change together, in the same pull request.
- B: the engine and the roguelike in separate repositories. This gives a real package
  boundary from the start. It costs two pull requests for every API change, and
  packaging work (a non-goal) before there is anything to package.
- C: one executable with engine and game code in the same target, split later. Fastest
  to start, but the boundary is then left to discipline, which is exactly what goes
  first.

*Decided (2026-12-27):* A, as recommended.

### D2. Platforms and compilers

- **A (recommended): macOS (Apple Clang) and Linux (GCC 13 or later, and Clang 17 or
  later), both built in CI. Windows is not supported for now.**
  - Those are the two platforms you work on, and both meet the C++20 baseline.
  - On macOS, OpenGL is deprecated but still provides a 4.1 core context, which covers
    3.3. That is enough for this renderer.
  - On Windows, Sonde::Embedded only works with `BUILD_SHARED_LIBS`. Supporting it would
    need its own CI runner and its own handling of Sonde.
- B: all three from the start. That is more CI and more platform code before there is
  a game.
- C: Linux only. Cheaper CI, but it leaves out the machine development happens on.

*Decided (2026-12-27):* A, as recommended.

### D3. How dependencies are obtained

- **A (recommended): vcpkg in manifest mode.**
  - A `vcpkg.json` lists the dependencies with a pinned `builtin-baseline`.
  - `CMakePresets.json` sets the vcpkg toolchain file, so a configure is
    `cmake --preset dev`.
  - CI caches vcpkg's binary packages.

  It covers every dependency except Sonde (see Prior art), including LuaJIT and ImGui
  with its backends. The baseline pins every version in one commit.

  The costs:
  - vcpkg must be installed: a checkout of it, with `VCPKG_ROOT` set.
  - A first build compiles every dependency, which takes several minutes. Later builds
    take them from the binary cache.
  - A port that lags upstream needs an overlay port.
- B: FetchContent, with an installed package used when one exists. There is nothing
  extra to install. In exchange, we write and maintain CMake builds for Dear ImGui (and
  its backends), GLAD and LuaJIT; LuaJIT's is the hard one, especially for
  cross-compiling. Versions are pinned per dependency in CMake files.
- C: system packages (Homebrew, apt). Simplest to start, but not reproducible, and
  Dear ImGui and GLAD would still need option B.

*Decided (2026-12-27):* A, as recommended.

### D4. How Sonde is attached

- **A (recommended): optional, behind a seam in the engine.**
  - The option `MOTE_WITH_SONDE` is ON in the `dev` preset and OFF in CI and in the
    default build.
  - The engine reports its state through an internal interface, `mote/introspection.h`,
    with a Sonde implementation and an empty one. Timing marks are a `MOTE_MARK(name, id)`
    macro that compiles to nothing when the option is off.
  - The game's `main()` owns the `Sonde::EmbeddedServer` and the thread port, as in the
    initial design. The engine registers `sim_stats`, `world_debug` and the other
    objects on a port that the game passes in.
  - Sonde comes from `find_package(Sonde COMPONENTS Embedded)`, pointed at a local
    install with `CMAKE_PREFIX_PATH`.

  Sonde brings QtCore and QtNetwork into the process, and Qt isn't in CI. This option
  keeps both out of every build that doesn't need them, and nothing in the engine
  hard-depends on a library outside vcpkg.
- B: always required, as the initial design has it. Every build, CI included, then
  needs Qt 6.8 or later and an installed Sonde, and the engine can never be built
  without Qt in the process.
- C: required, but built in CI from the public Sonde repository. CI stays complete, at
  the cost of installing Qt and building Sonde in every CI run. Worth revisiting if a
  CI job is ever meant to drive the game through Sonde.

*Decided (2026-12-27):* A, as recommended.

### D5. The OpenGL loader

- **A (recommended): GLAD, from vcpkg, with the 3.3 core profile.** It is the loader the
  initial design named, and the vcpkg port generates it for exactly the API version and
  profile we ask for, so nothing generated is checked in. Dear ImGui's OpenGL3 backend
  uses its own bundled loader and doesn't conflict.
- B: Dear ImGui's bundled `imgui_impl_opengl3_loader.h`. It covers only the functions
  ImGui needs, not the world renderer's.
- C: glbinding or GLEW. Heavier, with nothing extra that a 3.3 core renderer needs.

*Decided (2026-12-27):* A, as recommended. The port is GLAD 0.1.36 (v1); whether it can
limit the header to the core profile is to be checked when `vcpkg.json` is written.

### D6. The test framework

- **A (recommended): Catch2 v3.** It has a vcpkg port, integrates with CTest through
  `catch_discover_tests`, and its sections and generators suit simulation tests (one
  setup, many inputs). Its `BENCHMARK` blocks cover quick micro-benchmarks, with Sonde
  timing marks for the running game.
- B: doctest. Faster to compile, with a similar style, but without generators or
  benchmarks; the compile time won't matter at this size.
- C: GoogleTest. Widely used, but its parameterised tests are more awkward than Catch2's
  generators, and it is heavier to build.

*Decided (2026-12-27):* A, as recommended.

## Design

The whole picture, as decided:

```
CMakeLists.txt          project, options (MOTE_WITH_SONDE), add_subdirectory below
CMakePresets.json       dev (Debug, Sonde on), ci (Debug, Sonde off), release; vcpkg toolchain
vcpkg.json              dependencies and builtin-baseline
cmake/                  warnings (-Wall -Wextra -Wpedantic, as errors), sanitizer presets
include/mote/           public engine API
src/                    engine implementation (PRIVATE include directory)
tests/                  Catch2 unit tests of the engine, run by CTest
examples/sandbox/       milestones 1-3: the material sandbox
examples/roguelike/     from milestone 4: the NetHack-style game, C++ entry point and Lua content
```

- **Targets:** `mote::engine`, a static library. It links SDL3, GLAD and Dear ImGui with
  the SDL3 and OpenGL3 backends; Box2D, LuaJIT and sol2 join in later milestones. With
  `MOTE_WITH_SONDE`, it also links `Sonde::Embedded` and defines `MOTE_WITH_SONDE=1`.
  Each example is an executable that links `mote::engine`.
- **Language:** C++20, with no compiler extensions. Warnings are errors, as AGENTS.md
  requires.
- **CI** builds the `ci` preset on `ubuntu-24.04` (GCC) and `macos-latest` (Apple Clang),
  and caches vcpkg's binary packages with the GitHub Actions cache. Then it runs
  `tools/check.py pre-push`. The guard in `tools/checks.toml` that skips the build steps
  goes in the same change that adds `CMakeLists.txt`.
- **Developing.md** says how to get vcpkg (a checkout, with `VCPKG_ROOT` set), and how to point `CMAKE_PREFIX_PATH` at a Sonde install for the `dev`
  preset.

## Implementation notes

All in "Implement design 0002: the engine library, the sandbox and the build"
(2026-12-27).

- **Getting vcpkg (D3).** The design asked for a vcpkg checkout with `VCPKG_ROOT` set.
  Instead, `tools/bootstrap_vcpkg.py` (and `mise run bootstrap`) clones vcpkg at
  `vcpkg.json`'s baseline into `.cache/vcpkg`, and CI runs the same script. CMakeLists.txt
  sets the toolchain itself, from `VCPKG_ROOT` or else `.cache/vcpkg`, so the presets
  need no environment variable. A `VCPKG_ROOT` that a developer set is only checked for
  the baseline, never checked out: it may serve other projects. That leaves one place that pins vcpkg (the baseline),
  and a clean checkout builds with two commands.
- **Host tools.** vcpkg needs `pkg-config` on the host (catch2's port fails without it).
  CMake, Ninja, clang-format and gitleaks are pinned in `mise.toml`. Without a pinned
  version, mise's shims fail, and vcpkg doesn't find Ninja.
- **GLAD's profile (D5).** The `glad` port generates the compatibility profile unless a
  triplet sets `GLAD_PROFILE`. Overlay triplets in `cmake/triplets/` (vcpkg's own, plus
  that setting for the glad port) give the core profile.
- **SDL3's features on Linux.** SDL3's default features on Linux bring PipeWire,
  PulseAudio, JACK, D-Bus, libsystemd and liburing, about 30 more ports. Turning them off
  in `vcpkg.json` alone has no effect: Dear ImGui's `sdl3-binding` feature depends on
  plain `sdl3`, and vcpkg installs a port's default features when any dependent asks for
  them. Taking the defaults ("Build SDL3's default features on Linux, with libltdl for
  them", 2026-12-27) failed too: `gitlab.freedesktop.org` serves bzip2 data for
  PipeWire's `.tar.gz` archive, so its checksum fails. So `cmake/ports/imgui` is an
  overlay of the imgui port whose SDL3 bindings ask for `sdl3` without default features,
  and `vcpkg.json` asks for X11, Wayland and ALSA only. The overlay has to be copied
  again when the baseline moves ([cmake/ports/README.md](../../cmake/ports/README.md)).
  Found in the first Linux CI runs.
- **Who owns the Sonde server (D4).** The design has the game's `main()` own
  `Sonde::EmbeddedServer` and the thread port. They are wrapped in
  `mote::Introspection`, which `main()` owns, so a game needs no `#if MOTE_WITH_SONDE`:
  without Sonde, every member does nothing. The objects (`sim_stats`, `world_debug`)
  come with milestone 1, which has state to show.
- **Build directories.** Each preset builds in `build/<preset>`. The git hooks and CI
  build `ci`, so a hook's build doesn't reconfigure the `dev` build (Sonde on) that a
  developer uses.
- **The window is a placeholder.** `mote::Window` (SDL3, a 3.3 core context and Dear
  ImGui) exists so the sandbox uses every dependency. Milestone 1's design settles the
  loop and the renderer, and may replace it.
- **Checked by using it.** Both presets build on macOS with no warnings, and their tests
  pass. `mote-sandbox --frames 120` shows its panel and exits. With Sonde, `sonde --local
  <socket> marks --legs frame.start,render.done` timed 240 frames: p50 8.3 ms, p99
  9.6 ms, the swap waiting for vsync on a 120 Hz display. `.sonde/config.json` lets
  `sonde start` build and run the sandbox. Its readiness check reports the sandbox as
  not answering, while `sonde --local` and `--url` reach it; that is the `sonde`
  command's problem, not Mote's.

## Open questions

- Is a macOS runner fast enough for a first vcpkg build, or does the binary cache need to
  be warmed by a scheduled job? Find out in the first CI run.

## References

- The initial design document (not in the repository), sections 1, 3 and 7.
- [AGENTS.md](../../AGENTS.md#rules): the rule that the example game uses only the
  public API.
- [tools/checks.toml](../../tools/checks.toml): the build steps and the guard to remove.
