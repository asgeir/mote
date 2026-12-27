# Changelog

What changed in each release of Mote. The design documents in
[docs/design/](docs/design/README.md) say why.

## Unreleased

### Added

- The engine library, `mote::engine`, and the first example, `mote-sandbox`: a window
  with an OpenGL 3.3 core context and a Dear ImGui panel ([design
  0002](docs/design/0002-layout-build-and-dependencies.md)).
- The build: CMake presets (`dev`, `ci`, `release`), dependencies from vcpkg pinned by
  its baseline, `mise run bootstrap` to get vcpkg, and Catch2 unit tests.
- Sonde, optional (`MOTE_WITH_SONDE`, on in the `dev` preset): `mote::Introspection`
  and the `MOTE_MARK` timing marks.
- CI on Linux and macOS.

### Changed

### Fixed
