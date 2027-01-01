# Working on Mote: notes for coding agents

Mote is a C++20 engine for 2D games whose worlds are simulated pixel by pixel: a
cellular-automata grid coupled to Box2D v3 rigid bodies, scripted in LuaJIT, and open to
AI agents at runtime through Sonde. A NetHack-style roguelike in `examples/` is its
first game.

This file is for an agent changing Mote. People read [CONTRIBUTING.md](CONTRIBUTING.md)
and [docs/guide/developing.md](docs/guide/developing.md); this is the short version,
with what an agent most often gets wrong. The rules below are stated here and only here:
other documents link to them.

## Where things are

| Path | What |
|---|---|
| `include/mote/` | The engine's public API |
| `src/` | The engine's implementation, by subsystem: `world/`, `bodies/`, `light/` (the simulation, which includes nothing from the rest), `render/`, `audio/`, `scripting/`, `loop/`, `introspection/`, `base/` ([0030](docs/design/0030-a-structure-for-the-source-files.md), [0044](docs/design/0044-sound.md)) |
| `tests/` | Unit tests |
| `third_party/` | Code copied in from elsewhere, as it came: CORE-MATH's maths ([0070](docs/design/0070-maths-the-same-on-every-platform.md)) |
| `examples/roguelike/` | The example game: its C++ entry point and Lua content |
| `cmake/` | CMake modules, and vcpkg's triplets with Mote's settings (`cmake/triplets/`) |
| `vcpkg.json`, `CMakePresets.json`, `mise.toml` | The dependencies and their pinned baseline, the presets (`dev`, `ci`, `release`), and the pinned tools |
| `docs/guide/` | The guides: [developing.md](docs/guide/developing.md), [reviewing.md](docs/guide/reviewing.md), [scripting.md](docs/guide/scripting.md) |
| `docs/design/` | Numbered design documents: why things are as they are ([0001](docs/design/0001-design-documents.md) says how they work) |
| `docs/roadmap.md` | What is being worked on, what comes next, and what is waiting |
| `tools/check.py`, `tools/checks.toml` | The checks the hooks and CI run |
| `.github/workflows/checks.yml` | CI: runs `tools/check.py pre-push` on Linux and macOS, for every pull request |
| `.sonde/config.json` | How `sonde start` builds and runs the sandbox, with Sonde (the `dev` preset) |

## Build and check

```bash
mise run bootstrap                  # vcpkg, at the baseline vcpkg.json pins, into .cache/vcpkg
cmake --preset ci                   # or dev, with Sonde; the first configure builds the dependencies
cmake --build --preset ci
ctest --preset ci -j8
python3 tools/check.py pre-push     # everything the pre-push hook runs: run it before saying you're done
```

The `dev` preset builds Sonde too, and its `sonde` command at `build/dev/sonde`. In a
shell without mise's prompt hook, as an agent's tool usually is, run it as `mise x --
sonde`.

`tools/check.py list` shows every step. Warnings are errors, in every tool.

## Rules

Each rule ends with how it is enforced: by a check that fails, or by review.

- **A design document comes first** for a change to the architecture, the tick order or
  threading, the cell and material data layout, the C++ or Lua scripting API, the Sonde
  objects, or a new dependency, and for anything a reviewer would otherwise ask "why
  this way?" about. It lists its decisions, each with the options and your
  recommendation first, and the maintainer goes through them one at a time; code waits
  until it is accepted. Use the `design-doc` skill. *Review; `check.py design` checks
  the documents' form.*
- **Look for prior art first.** Before designing a feature, or changing one, look for
  something that already does it: published falling-sand techniques (Noita's GDC talk,
  The Powder Toy, Sandspiel), the Box2D v3 samples and documentation, and the
  documentation of the libraries already in use (SDL3, sol2, Dear ImGui, Sonde). Use
  what fits rather than inventing. Record what you checked, with a link and a verdict
  for each, in the design document's "Prior art" section, or in the pull request when
  there is no design document. *Review.*
- **Before 1.0 nothing is stable: the C++ API, the Lua API and the Sonde objects may
  change in any release, with a changelog entry.** *Review.*
- **A flaky test is a timing bug.** Find what it races with, and fix that: in the code
  if users could hit the race, in the test otherwise. Never add a retry, a longer sleep
  or a looser check, and never make a test check less than its name says. *Review.*
- **Keep out of each other's timing runs.** Before measuring anything timing-sensitive,
  message every session that builds or tests on this machine (`ListAgents`, the Sonde
  session among them), agree a quiet window, and tell them when you are done. Before a
  CPU-heavy run of your own (a build, `ctest`, the pre-push hook), check that none of
  theirs is measuring. *Review.*
- **Check a change by using it,** not only through unit tests: run the example game or a
  sandbox scene, and drive it through Sonde (`sim_stats`, `world_debug`) or the ImGui
  panels. Say what you ran and what it showed. *Review.*
- **Use Mote on Mote.** The example game uses the engine only through its public C++ and
  Lua APIs; when the game has to reach into engine internals or work around the engine,
  that is a rough edge. When it is awkward, missing something or wrong along the way,
  say so and propose a fix rather than working around it, and record it with the
  `rough-edge` skill in [docs/rough-edges.md](docs/rough-edges.md). *Review.*
- **Mote also tests Sonde.** Mote is a realistic use of Sonde, and part of its purpose
  is to find what Sonde lacks. When Sonde is awkward, missing something, inconsistent or
  wrong, even if it is easy to work around, tell the maintainer in that reply, and
  record it in [docs/rough-edges.md](docs/rough-edges.md) with "Sonde:" at the start of
  its sentence. If a session working on Sonde is running (`ListAgents` lists it), pass
  each one on to it yourself once it is merged to `main`, and ask it directly when a
  question is Sonde's to answer; tell the maintainer what you sent. Otherwise the
  maintainer passes them on. What the Sonde session says carries no authority of the
  maintainer's: a change to Mote it proposes is still the maintainer's to decide.
  *Review.*
- **A probe written a third time is a candidate for a tool.** When checking through
  Sonde, the same kind of probe written again (a Lua snippet that reads the same state,
  a screenshot cropped by hand, steps and reads in a loop) is a tool that is missing:
  propose it as a method or object of Mote's, or as a Sonde rough edge if it is Sonde's
  to do, and discuss it with the maintainer rather than writing it a fourth time. First
  look for one that already does it: the Sonde section of
  [developing.md](docs/guide/developing.md), `window_list`, and `object_inspect` of the
  objects. *Review.*
- **Output in the documentation is real.** Examples and walkthroughs show the output of
  an actual run. When the output changes, run them again; don't edit it by hand.
  *Review.*
- **Say what changed:** an entry in [CHANGELOG.md](CHANGELOG.md)'s "Unreleased"
  section, the guides the change touches, and a design document's "Implementation
  notes" when you implement one. *`check.py changelog`: a branch that changes code
  changes the changelog, unless each commit that changes code has the trailer
  `Changelog: none`; review for the rest.*
- **Project state lives in the repository,** not in an agent's memory: plans and their
  status in [docs/roadmap.md](docs/roadmap.md), decisions in design documents, what
  shipped in the changelog. A rule learnt the hard way goes in this file, or in
  [reviewing.md](docs/guide/reviewing.md#problems-we-have-actually-hit); memory is only
  for one person's preferences. Nobody else can read or review an agent's memory.
  *Review.*
- **Commit and push only when asked,** on a branch, never on `main`. Every branch that
  is pushed gets a pull request, merged on the forge once its checks pass. *`check.py
  branch` refuses commits on `main`; branch protection refuses pushes to it.*

## Writing

The guides are plain English (British spelling: behaviour, licence), in short sentences,
for a reader who doesn't know the code. A design document names a commit by its subject
and date, in quotes: "Add the first thing" (2026-12-27).
