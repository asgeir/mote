# 0060: Getting Sonde

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-31 |
| **Updated** | 2026-12-31 |
| **Implemented in** | "Implement design 0060: getting Sonde" (2026-12-31) |
| **Updates** | [0002](0002-layout-build-and-dependencies.md) (D4: where Sonde comes from) |
| **Related** | [0059](0059-tools-for-checking-through-sonde.md) (`sonde run`) |

## Summary

Every other tool and library Mote uses is pinned in the repository and fetched by a
command: mise installs the tools, vcpkg the libraries. Sonde is installed by hand, and
the guide says only "install it, and point CMake at the install". This design builds
Sonde as part of the `dev` build, at a pinned release, as Sonde's own guide recommends.

- **The `dev` build fetches Sonde's release and builds it** (D1), unless an install of
  that version is pointed at.
- **A release's archive, checked by its SHA-256** (D2), not a git clone.
- **`sonde` is on `PATH` through mise** (D3): `mise.toml` adds `build/dev`.
- **Only what Mote uses is built** (D4): the core, the command with `sonde run`, and the
  bridge.

## Motivation

- **A hand install drifts, and nothing notices.** The install in use was built from a
  checkout of Sonde's source, without `sonde run` (its build passed
  `-DSONDE_BUILD_SCRIPTING=OFF`). Design 0059 needs `sonde run`, and finding out why
  it was missing took reading Sonde's source. Nothing in the repository says how Sonde
  was built, or checks it.
- **Each upgrade is a by-hand rebuild on each machine.** "Upgrade to Sonde 1.31.0"
  (2026-12-30) changed the version `find_package` asks for; each developer then rebuilt and
  reinstalled Sonde themselves, with options they had to know.
- **The setup isn't one command.** After `mise install` and `mise run bootstrap`, a new
  developer builds Qt's Sonde by hand, exports `CMAKE_PREFIX_PATH`, and puts Sonde's
  `bin` on `PATH` in each shell.

## Prior art

- **Sonde's own guide, "Add Sonde to your build"**
  ([using.md](https://github.com/asgeir/sonde/blob/v1.31.0/docs/guide/using.md)): "Sonde
  is built as part of your own CMake project", by `add_subdirectory` or by
  `FetchContent_Declare(sonde GIT_REPOSITORY ... GIT_TAG v1.29.0)`; pin a release tag,
  never `master`. The `sonde` program is then at the top of the build directory,
  `build/sonde`, and "an install puts both in its `bin/`". *Used* for D1: what Sonde
  supports first. Its `SONDE_BUILD_*` options choose what is built (D4).
- **How Sonde gets QuickJS** (`cmake/SondeQuickJS.cmake`, v1.31.0): `FetchContent` of a
  release archive by URL, with `URL_HASH SHA256=...`, and `FIND_PACKAGE_ARGS` so that an
  installed copy of the same version is used instead. *Used* for D1 and D2: the same
  shape, one level up.
- **mise's GitHub backend**
  ([mise.jdx.dev/dev-tools/backends/github.html](https://mise.jdx.dev/dev-tools/backends/github.html),
  read 2026-12-31): it installs "from the files attached to a GitHub repository's
  releases", and "never builds"; "a release without assets has nothing to install".
  Sonde's releases have no assets (`gh release view v1.31.0 --repo asgeir/sonde`).
  *Not suitable* now: it would need Sonde to publish built programs and libraries for
  each platform, each tied to a Qt version. *Watched*, if Sonde ever does.
- **mise's `[env]` `_.path`**: `_.path = ["{{config_root}}/build/dev"]` put that
  directory on `PATH` in `mise env`, tried with mise 2026.11.0. *Used* for D3.
- **Mote's `mise run bootstrap`** (`tools/bootstrap_vcpkg.py`, design 0002): clones
  vcpkg at the pinned baseline into `.cache/vcpkg`. *Used* as option B of D1: a task
  that builds Sonde into `.cache`.
- **vcpkg**: has no Sonde port, and Sonde needs Qt, whose vcpkg ports build all of Qt's
  base from source. An overlay port for Sonde that took Qt from the system would go
  against vcpkg's way of building every dependency itself. *Not suitable*.

## Decisions

### D1. Where Sonde is built

- **A (recommended): in the `dev` build, by `FetchContent`, at the version
  `src/CMakeLists.txt` pins.** `cmake --preset dev` fetches the release and builds it
  with Mote; nothing else to run. With `FIND_PACKAGE_ARGS`, an install of the same
  version that `CMAKE_PREFIX_PATH` names is used instead, so someone working on Sonde
  can point Mote at their own build. A clean build of the parts Mote uses took 18 s on a
  12-core Mac; each build folder (each worktree's) builds its own.
- B: a mise task, `mise run sonde`, as `mise run bootstrap` is for vcpkg: it builds the
  pinned release into `.cache/sonde/<version>`, and `mise.toml`'s `[env]` sets
  `CMAKE_PREFIX_PATH` and `PATH` to it. Built once per checkout, but one more command to
  run after each upgrade, and a second place for the version.
- C: mise's GitHub backend. Needs Sonde to publish built releases; it doesn't.
- D: as now, installed by hand.

*Decided (2026-12-31):* A, as recommended.

### D2. How the release is fetched

- **A (recommended): the release's archive, by URL, with its SHA-256.**
  `https://github.com/asgeir/sonde/archive/refs/tags/v1.31.0.tar.gz` with `URL_HASH`,
  as Sonde fetches QuickJS. The hash checks that the bytes are those reviewed, even if a
  tag were moved, and an archive is smaller and faster than a clone.
- B: `GIT_REPOSITORY` and `GIT_TAG v1.31.0`, as Sonde's guide shows. Simpler to write;
  trusts the tag, and clones.

*Decided (2026-12-31):* A, as recommended.

### D3. How `sonde` is reached

- **A (recommended): through mise: `mise.toml` adds `build/dev` to `PATH`**, with
  `_.path = ["{{config_root}}/build/dev"]`. With mise active, `sonde` in the repository
  is the one the `dev` build made, so the guides' commands stay as they are, and each
  worktree gets its own. Nothing else at the top of `build/dev` is a program.
- B: the guides and the skills call it `build/dev/sonde`. Works without mise, as Sonde's
  own instructions do (`build/sonde`); every command in the guides changes, and is
  longer.
- C: a link in `~/.local/bin`. One `sonde` for every checkout, which is the wrong one
  for all but one.

*Decided (2026-12-31):* A, as recommended.

### D4. What of Sonde is built

- **A (recommended): what Mote uses.** `Sonde::Core` and `Sonde::Embedded`, the `sonde`
  command with `sonde run` (`SONDE_BUILD_SCRIPTING`), and `sonde-bridge`; not the Gui,
  Widgets and Quick libraries, the viewer, the injector, examples or tests. Mote's
  warnings as errors are off for Sonde's sources: its warnings are Sonde's to fix.
- B: Sonde's defaults. Everything, including `sonde view`, which needs Qt Quick: more
  Qt to install, and a longer build, for nothing Mote uses.

*Decided (2026-12-31):* A, as recommended.

## Design

`src/CMakeLists.txt`, in place of `find_package(Sonde ...)`:

```cmake
if(MOTE_WITH_SONDE)
    # Sonde, built with Mote at the release pinned here (design 0060): fetched, unless an
    # install of the same version is on CMAKE_PREFIX_PATH. It needs Qt 6.8 or later.
    set(SONDE_BUILD_GUI OFF)
    set(SONDE_BUILD_WIDGETS OFF)
    set(SONDE_BUILD_QUICK OFF)
    set(SONDE_BUILD_VIEWER OFF)
    set(SONDE_BUILD_INJECT OFF)
    set(SONDE_BUILD_SCRIPTING ON) # sonde run (design 0059)
    set(CMAKE_COMPILE_WARNING_AS_ERROR OFF) # Sonde's warnings are Sonde's
    include(FetchContent)
    FetchContent_Declare(sonde
        URL https://github.com/asgeir/sonde/archive/refs/tags/v1.31.0.tar.gz
        URL_HASH SHA256=<the archive's>
        FIND_PACKAGE_ARGS 1.31.0 EXACT COMPONENTS Embedded)
    FetchContent_MakeAvailable(sonde)
    ...
```

The settings are made inside a function, or a `block()`, so that they don't reach
Mote's own targets. Sonde's guide says building the application's own target doesn't
build its programs, so `mote_engine` depends on `sonde-cli` and `sonde-bridge`
(`add_dependencies`): any build of the `dev` preset, including the one `sonde start`
runs, makes `build/dev/sonde`.

`mise.toml`:

```toml
[env]
# The sonde command the dev build makes (design 0060).
_.path = ["{{config_root}}/build/dev"]
```

`.sonde/config.json` needs no change. The guide's set-up: Qt 6.8 or later from the
system (`brew install qt`, or Ubuntu's `qt6-base-dev`), and nothing else for Sonde; the
`export CMAKE_PREFIX_PATH` step goes. An upgrade changes the URL, the hash and the
version in one place, and the changelog says so, as now.

CI is unchanged: its `ci` preset builds without Sonde (design 0002, D4).

## Alternatives considered

- **Qt from mise or vcpkg too.** Qt is large, and every platform's package manager has
  it; it stays a system requirement, as the C++ compiler is.

## Open questions

- None.

## Implementation notes

In "Implement design 0060: getting Sonde" (2026-12-31):

- **An install is looked for only where `CMAKE_PREFIX_PATH` says.** With
  `FIND_PACKAGE_ARGS` as the Design shows, the first fresh configure found
  `~/.local/sonde`, which nothing named: for each `bin` directory on `PATH` CMake also
  searches the directory above it, and with `~/.local/bin` on `PATH` it matched
  `~/.local/sonde/lib/cmake/Sonde`. `cmake/MoteSonde.cmake` turns off those implicit
  places (`NO_SYSTEM_ENVIRONMENT_PATH`, `NO_CMAKE_SYSTEM_PATH`, `NO_CMAKE_INSTALL_PREFIX`
  and the package registries), so an install is used only when chosen, as D1 says.
- **`NAMES Sonde`.** `FetchContent_Declare(sonde ...)` asks `find_package(sonde)`, which
  looks for a file `sondeConfig.cmake`. Sonde installs `SondeConfig.cmake`, which macOS's
  disk matched because it ignores case; a case-sensitive disk, as Linux's usually are,
  would not.
- **Qt on Ubuntu.** The Design names Ubuntu's `qt6-base-dev`, but Ubuntu 24.04's is Qt
  6.4, older than the 6.8 Sonde needs. The guide says only that Qt must be 6.8 or later,
  and names Homebrew's for macOS. CI is unchanged: it builds the `ci` preset, without
  Sonde.
- **In a function.** The settings are in `mote_add_sonde`, in `cmake/MoteSonde.cmake`,
  so they stay out of Mote's scope: in the fresh build, all 42 of Mote's sources
  compiled with `-Werror`, and none of Sonde's 79.
- **The engine depends on `sonde-cli` and `sonde-bridge`**, so `sonde start`, which
  builds only the app it runs, makes `build/dev/sonde` too.
- **Measured** on a 12-core Mac, in a new build folder with vcpkg's packages already in
  its cache: the configure, which fetched the release, took 6.4 s, and the whole build,
  Sonde and Mote, 24.2 s. `build/dev` was configured again in place, so its saves stay;
  it fetched the release, and all 432 tests passed. With `CMAKE_PREFIX_PATH` naming
  `~/.local/sonde`, a new folder used that install and fetched nothing.
- **mise's `PATH` comes from its prompt hook.** In an agent's shell, which runs commands
  without a prompt, plain `sonde` wasn't found, and `mise x -- sonde` was
  `build/dev/sonde`. The guide and AGENTS.md say to use `mise x -- sonde` there. Through
  it, `sonde start` built and ran the roguelike, `app_info` named this checkout's
  `build/dev` program, and `sonde run` ran a script that stepped the world and read a
  Lua value three times.
- **GitHub's archive of a tag** is what is hashed: should its bytes ever change, the
  configure stops with a hash mismatch rather than building something else.

## References

- `src/CMakeLists.txt`: `find_package(Sonde 1.31.0 ...)`.
- `mise.toml`, `tools/bootstrap_vcpkg.py`: the pinned tools and vcpkg.
- `docs/guide/developing.md`: "Set up".
- `.sonde/config.json`: how `sonde start` builds and runs the apps.
