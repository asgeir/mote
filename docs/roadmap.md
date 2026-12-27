# Roadmap

What is being worked on, what comes next, and what is waiting. This is where the
project's plans live, not in anyone's notes or an agent's memory, so every contributor
and every session sees the same list. Keep it short: an entry is a line or two and a
link to its design document, issue or pull request. Done work leaves this file; the
changelog and the design documents keep it.

## Now

- **Repository layout, build and dependencies:** implement [design
  0002](design/0002-layout-build-and-dependencies.md) (accepted): CMake with presets,
  vcpkg, the engine library and an empty sandbox, Catch2, and CI on Linux and macOS.

## Next

- **Milestone 1, the pixel grid in a sandbox:** CMake, an SDL3 window, an OpenGL 3.3
  quad renderer, a Dear ImGui panel (material brush, pause and step), Sonde with a
  thread port and timing marks, and a grid in 64×64 chunks with sand, water, oil, stone,
  wood, acid and fire at 60 Hz. Needs a design document for the cell layout and the
  update order.

## Later

Each needs a design document of its own.

- **Milestone 2, rigid bodies:** Box2D v3 pixel bodies (marching squares, simplification,
  triangulation), the lift, step, stamp-and-splash loop, island splitting, and a
  wireframe overlay.
- **Milestone 3, scripting:** LuaJIT with sol2, the `world` API (`spawn_circle`,
  `carve_circle`, `spawn_pixel_body`), and hot reloading from F5 and from Sonde.
- **Milestone 4, the player:** the example roguelike begins: a player controller with
  slope stepping and buoyancy, stains, weapon swings and throwable potions.
- **Milestone 5, the dungeon:** procedural floors with doors, fountains and stairs,
  unidentified items, and monster AI in Lua.

## Waiting

Agreed, but blocked on something outside the project. Say on what.
