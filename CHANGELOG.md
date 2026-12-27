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

### Changed

### Fixed
