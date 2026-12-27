# Changelog

What changed in each release of Mote. The design documents in
[docs/design/](docs/design/README.md) say why.

## Unreleased

### Added

- The engine library, `mote::engine`, and the first example, `mote-sandbox` ([design
  0002](docs/design/0002-layout-build-and-dependencies.md)).
- The build: CMake presets (`dev`, `ci`, `release`), dependencies from vcpkg pinned by
  its baseline, `mise run bootstrap` to get vcpkg, and Catch2 unit tests.
- Sonde, optional (`MOTE_WITH_SONDE`, on in the `dev` preset), and the `MOTE_MARK`
  timing marks.
- The pixel grid ([design 0003](docs/design/0003-the-pixel-grid.md)): `mote::World`, a
  grid of cells in 64×64 chunks that sleep when settled, stepped deterministically at
  60 ticks a second; `mote::Materials`, a table of materials and the reactions between
  them, and `standard_materials()`: sand, water, oil, stone, wood, acid, fire, embers,
  smoke and steam.
- `mote::run()` and `mote::Game`: the engine owns the loop, with pause and single step,
  and draws the world as a texture.
- The material sandbox: paint and carve the materials with the mouse.
- Sonde objects `sim_stats` and `world_debug`, and marks on each tick.
- CI on Linux and macOS.
- Rigid bodies made of cells ([design 0005](docs/design/0005-rigid-bodies.md)), with Box2D
  3.2: `World::spawn_body`, `spawn_box` and `spawn_ball`, `body`, `body_at`,
  `push_body` and `for_each_body`. Bodies fall, tumble, float or sink, push sand and
  water aside with a splash, burn and dissolve, and break in two when cut. Cells they
  push aside fly as particles and land back in the grid.
- The sandbox's Box, Ball and Push tools, and a wireframe of the bodies' shapes and the
  terrain's chains in the engine's panel.
- Sonde: `pixel_bodies`, a table of the bodies; `world_debug`'s `spawn_box`,
  `spawn_ball` and `push_body`; body, shape and particle counts in `sim_stats`, and its
  overlays writable; marks `tick.lift_done`, `tick.box2d_done` and `tick.stamp_done`.

### Changed

- `mote::World` refuses a world of more than 2^31 − 1 cells, whose cells an `int` can't
  index.
- clang-tidy runs in the pre-push hook and in CI, with the checks `.clang-tidy` lists.
- The pre-commit hook formats the staged C++ files that need it, and stages the result,
  unless a file also has unstaged changes. `check.py run STEP` names the untracked files
  it leaves out, and takes them with `--untracked` (project-workflow 0.4.0).

### Fixed
