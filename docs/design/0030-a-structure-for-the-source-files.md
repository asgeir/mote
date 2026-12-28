# 0030: A structure for the source files

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-28 |
| **Updated** | 2026-12-28 |
| **Implemented in** | "Implement design 0030: a structure for the source files" (2026-12-28) |
| **Updates** | [0002](0002-layout-build-and-dependencies.md) (the layout of `src/`) |

## Summary

`src/` is 45 files in one directory, plus the shaders. This document groups them into
eight directories by what they do: `world/`, `bodies/`, `light/`, `render/`,
`scripting/`, `loop/`, `introspection/` and `base/`. One rule about what may include
what is checked: the simulation (`world/`, `bodies/`, `light/`, `base/`) includes
nothing from the rest, so it stays headless. The public headers, the tests and the
roguelike's scripts stay as they are: they are few, and grouping them would change the
names that games, tests and scripts use. The move is one commit that only moves files and
fixes their includes, so each file keeps its history.

## Motivation

Design 0002 gave `src/` no structure because there was little in it. It now has 24
`.cpp` files and 21 headers, 13,100 lines, for at least eight things: the grid and its
materials, rigid bodies and characters, light and sight, the GPU renderer and the
window, Lua's bindings, the game loop, Sonde's objects, and shared helpers. A reader
looking for the light has to know that it is `light.cpp`, `fov.h`, `noise.h`, part of
`world_impl.h`, and `lua_light.cpp`, and that `gpu.cpp` uploads it.

Nothing is in flight: the moves disturb every open branch, so now is the cheapest time.

### Goals

- A reader can find a subsystem's files by its directory.
- The simulation stays free of the renderer, Lua and the loop, checked by a program,
  so that tests and, later, threads can rely on it.
- Each file keeps its history: `git log --follow` and `git blame` see through the move.
- No change to what games and scripts write: `<mote/world.h>` and `require("floor")`
  stay as they are.

### Non-goals

- Splitting the engine into several libraries.
- Changing any code beyond the include lines and the build's lists of files.

## Prior art

- **Sonde** ([its source tree](https://github.com/asgeir/sonde/tree/master/src)): one
  directory per library (`core/`, `embedded/`, `gui/`, `inject/`, `quick/`,
  `widgets/`), each with its own `CMakeLists.txt`, private headers named `*_p.h`, and
  its public headers beside them in `src/<module>/sonde/`. `tests/` has a directory per
  module too. *Used in part:* a directory per module. *Not used:* a library per module,
  since Mote's modules share one class (D2), and public headers moved under `src/` (D3).
- **The Powder Toy** ([`src/`](https://github.com/The-Powder-Toy/The-Powder-Toy/tree/master/src)):
  by subsystem, `simulation/` (with `elements/`, `gravity/`, `simtools/` below it),
  `graphics/`, `gui/`, `lua/`, `client/`, `common/`. *Used:* the closest to Mote's
  subjects, a falling-sand engine with Lua; Mote's names follow its split of
  simulation, graphics and Lua.
- **Box2D v3** ([`src/`](https://github.com/erincatto/box2d/tree/main/src)): 79 files in
  one flat directory, with nine public headers in `include/box2d/`. *Not used for
  `src/`*: it is one subject, physics, where Mote's `src/` is eight. *Used for the
  public headers:* a flat `include/<name>/` that users include by one short path (D3).
- **git's rename detection** (`git log --follow`, `git blame`, the `-M` similarity of
  50% by default): a file moved in a commit that changes little else in it is followed.
  *Used* (D6).

## Decisions

### D1. The directories of `src/`

- **A (recommended): eight, by subsystem.**

  | Directory | Files | What |
  |---|---|---|
  | `world/` | `world.cpp`, `world_impl.h`, `world_access.h`, `cell.h`, `materials.cpp`, `compiled_materials.h`, `coatings.cpp`, `surface.cpp`, `specks.cpp`, `wind.cpp`, `saved.cpp` | The grid, its materials and its tick, coatings, terrain, specks, wind, saving |
  | `bodies/` | `bodies.cpp`, `characters.cpp`, `outline.cpp`, `outline.h` | Rigid bodies, characters, outlines for their shapes |
  | `light/` | `light.cpp`, `light.h`, `fov.h` | Light, sight and memory |
  | `render/` | `renderer.cpp`, `renderer.h`, `gpu.cpp`, `gpu.h`, `camera.cpp`, `window.cpp`, `window.h`, `shaders/` | The GPU renderer, the camera, the window |
  | `scripting/` | `scripts.cpp`, `scripts.h`, `lua_world.*`, `lua_light.*`, `lua_camera.*`, `keep.cpp`, `keep.h` | Lua, its bindings and what survives a reload |
  | `loop/` | `run.cpp`, `simulation.cpp`, `simulation_impl.h`, `loop_state.h`, `point_to_cell.h` | The game loop and `mote::Simulation` |
  | `introspection/` | `introspection.cpp`, `introspection.h` | Sonde's objects |
  | `base/` | `hash.h`, `noise.h`, `version.cpp` | What everything may use |

  Each has 1 to 11 files. `world/` is the largest because the grid's rules are its
  largest subject.
- B: four, by layer: `sim/` (world, bodies, light), `render/`, `scripting/`, `app/`
  (loop, window, introspection). Fewer directories, but `sim/` would hold 18 files, and
  light, a subject of its own, would be hidden in it.
- C: stay flat, with a table in `src/README.md` saying which file is what. No moves,
  but nothing keeps the table true.

*Decided (2026-12-28):* A, as recommended.

### D2. What may include what

- **A (recommended): one rule, checked.** The simulation (`world/`, `bodies/`, `light/`,
  `base/`) includes nothing from `render/`, `scripting/`, `loop/` or `introspection/`.
  Inside the simulation there is no rule: `world_impl.h` declares one class,
  `World::Impl`, whose members are defined in `world/`, `bodies/` and `light/` alike,
  and it includes `light.h` and `outline.h`. A new built-in-style step in `checks.toml`
  greps the `#include` lines and fails on a breach. This holds today.
- B: a full order of layers, `base` → simulation → `render`, `scripting` → `loop` →
  `introspection`, checked. Today `run.cpp` includes `introspection.h` and
  `introspection.h` includes `loop_state.h`, so the order needs exceptions, or code
  moved, for a rule nobody has needed.
- C: a static library per module, with only its own directory private, so the compiler
  enforces it. The simulation's three modules share `World::Impl`, so they would be
  one library anyway, and the build gets more complex for one rule a grep can check.
- D: no rule. The directories are a map only.

*Decided (2026-12-28):* A, as recommended.

### D3. The public headers

- **A (recommended): stay in `include/mote/`, flat.** Eleven headers, included as
  `<mote/world.h>`. Grouping them would change every include in the game and the tests
  for no gain to a user, who reads one API.
- B: grouped to match `src/`: `<mote/render/camera.h>`.
- C: beside their modules, as Sonde does: `src/render/mote/camera.h`.

*Decided (2026-12-28):* A, as recommended.

### D4. The tests

- **A (recommended): stay flat.** `tests/` has 14 files and the roguelike's 10, each
  already named for what it tests (`test_light.cpp`). They test the public API, which
  is flat (D3). `tests/gpu/` stays, since its tests reach into `render/`.
- B: grouped to match `src/`: `tests/world/test_world.cpp`. One or two files in most
  directories.

*Decided (2026-12-28):* A, as recommended.

### D5. The roguelike's scripts

- **A (recommended): stay flat.** 16 files, 3,750 lines, required by name:
  `require("floor")`. `require` already takes dotted names (`"items.potions"` is
  `items/potions.lua`), so grouping them would cost only the 76 `require` calls in the
  scripts and tests. But at 16 files a reader finds a script by its name already, and
  the obvious groups clash with modules of the same name: `items.lua` beside an
  `items/` holding `potions.lua` and `scrolls.lua`.
- B: grouped, with dotted names: `dungeon/` (`floor`, `rooms`, `level`, `random`),
  `creatures/` (`creatures`, `mind`, `monsters`, `people`, `stains`) and `things/`
  (`items`, `potions`, `scrolls`, `sword`, `torches`, `amulet`), with `main.lua` at the
  top. Worth it at about 30 scripts.

*Decided (2026-12-28):* A, as recommended.

### D6. How the move is made

- **A (recommended): one commit that only moves.** `git mv` each file; change only the
  include lines and the lists of files in `src/CMakeLists.txt`, `tests/CMakeLists.txt`
  and the tools that name paths. Its own pull request, with nothing else in it, merged
  when nothing else is open. Each file changes by a line or a few, well within git's
  50% for a rename, so `git log --follow` and `git blame` follow it. Includes inside
  `src/` name the directory from `src/`: `#include "world/world_impl.h"`, in every
  file, so a line says where its header is.
- B: module by module, over several pull requests. Each is smaller, but the layout is
  half done for a while, and every open branch is disturbed several times.
- C: includes relative to the including file (`"../light/light.h"`). Shorter within a
  directory, harder to read across them.

*Decided (2026-12-28):* A, as recommended.

## Design

Assuming the recommendations:

```
src/
  CMakeLists.txt     the one library, mote::engine, listing every file by its directory
  base/              hash.h, noise.h, version.cpp
  world/             the grid, materials, coatings, terrain, specks, wind, saving
  bodies/            rigid bodies, characters, outlines
  light/             light, sight, memory
  render/            renderer, GPU, camera, window, shaders/
  scripting/         Lua, the bindings, what survives a reload
  loop/              the game loop, mote::Simulation
  introspection/     Sonde's objects
include/mote/        the public API, as now
tests/               as now; tests/gpu/ includes "render/renderer.h"
examples/roguelike/  as now
```

**The rule** is a step in `tools/checks.toml`, at pre-commit and pre-push, on the files
under `src/world/`, `src/bodies/`, `src/light/` and `src/base/`: it fails on an
`#include "render/`, `"scripting/`, `"loop/` or `"introspection/`, and names the line.

**The documents:** design 0002's layout gains `src/`'s directories, through this one.
`AGENTS.md`'s table of where things are, and the developing guide, name them.
Implementation notes in other design documents keep the old paths: they describe what
was true then.

## Alternatives considered

- **A directory per class** (`world/`, `world_impl/`): too fine for files that share one
  class.
- **Moving the GPU tests into `src/`** beside the renderer: they are a program of their
  own, which `tests/` already builds.

## Implementation notes

"Implement design 0030: a structure for the source files" (2026-12-28).

- **The move,** as D6 said: `git mv` for each file, then the include lines of 30 files
  and `src/CMakeLists.txt`'s lists, sorted by directory. The shaders' generated headers
  keep their names (`composite_frag.h`), since `mote_add_shaders` names them by the
  file alone. `tests/gpu/test_renderer.cpp` includes `"render/renderer.h"`. No other
  tool named a path under `src/`; `reviewing.md` named `src/scripts.cpp`, and does now
  `src/scripting/scripts.cpp`.
- **The rule's check** is `simulation includes` in `tools/checks.toml`, at a commit that
  stages a file under `src/` and at every push. Tried with `#include "render/gpu.h"`
  added to `light/fov.h`: it named the line and failed.
- **A fix to CI in the same pull request.** The push of "Design 0029: Faster CI" (#64)
  to `main` was cancelled when the merge of #65 followed it, since every run on a ref
  shared one concurrency group that cancelled what was in progress, and the merge commit
  was left marked cancelled. Not cancelling isn't enough: GitHub keeps one run waiting
  in a group and cancels an older waiting one. Now only pull requests share a group, by
  their ref, and cancel; every other run is a group of its own.
- **History is kept.** git sees each of the 51 files moved (the 45 sources and 6
  shaders) as a rename, at 95% to 100% similarity, so `git log --follow
  src/world/world.cpp` reaches back past the move to "Implement design 0003: the pixel
  grid, its tick and the sandbox" (2026-12-27).

## Open questions

- **When `world/` grows past about 15 files,** split the grid's rules from the rest
  (`world/grid/`), or move coatings and specks out.

## References

- Design [0002](0002-layout-build-and-dependencies.md), the layout this updates.
- git, [`git log --follow`](https://git-scm.com/docs/git-log#Documentation/git-log.txt---follow)
  and [`diff.renames`](https://git-scm.com/docs/git-config#Documentation/git-config.txt-diffrenames).
