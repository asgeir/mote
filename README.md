# Mote

Mote is a C++20 engine for 2D games whose worlds are simulated pixel by pixel. A grid of
cells of sand, water, fire, acid and other materials is coupled to rigid bodies made of
cells, through Box2D v3, with light, sight, sound and effects. Games are scripted in
LuaJIT, and AI agents can see into a running game and drive it through
[Sonde](https://github.com/asgeir/sonde).

The same seed and the same input give the same world, on macOS and on Linux.

It comes with two example games: a roguelike, with a world map, three dungeons, shops and
followers, and a sandbox to paint materials and drop bodies in.

**Status:** 0.1.0, the first release. Before 1.0 nothing is stable: the C++ API, the Lua
API and Sonde's objects may change in any release, and the [changelog](CHANGELOG.md)
says how. It builds on macOS and on Linux.

## Build and run

You need a C++20 compiler (Apple Clang, or GCC 13 or Clang 17 or later on Linux),
Python 3, `pkg-config` and [mise](https://mise.jdx.dev).
[developing.md](docs/guide/developing.md#set-up) lists the rest, such as Qt for Sonde.

```bash
mise install
mise run bootstrap                  # vcpkg, at the version vcpkg.json pins
cmake --preset dev                  # the first configure builds the libraries
cmake --build --preset dev
ctest --preset dev -j8
```

Without Qt, use the `ci` preset in place of `dev`: the same, without Sonde.

Then run the example games:

```bash
build/dev/examples/roguelike/mote-roguelike
build/dev/examples/sandbox/mote-sandbox
build/dev/examples/sandbox/mote-sandbox --scene showcase
```

The showcase is the sandbox's second scene: nine bays, each showing one thing the engine
does. [developing.md](docs/guide/developing.md#build-and-test) says what the keys do in
each.

## Read next

- [scripting.md](docs/guide/scripting.md): making a game in Lua.
- [developing.md](docs/guide/developing.md): building, the checks, Sonde, and making a
  release.
- [docs/design/](docs/design/README.md): numbered design documents, which say why Mote
  is as it is.
- [roadmap.md](docs/roadmap.md): what is being worked on, and what comes next.
- [CONTRIBUTING.md](CONTRIBUTING.md), and [AGENTS.md](AGENTS.md) for the rules a change
  follows.

## Licence

Mote is under the MIT licence ([LICENSE](LICENSE)). The maths in
[third_party/core-math/](third_party/core-math/README.md) is CORE-MATH's, also under the
MIT licence.
