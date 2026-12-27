# Roadmap

What is being worked on, what comes next, and what is waiting. This is where the
project's plans live, not in anyone's notes or an agent's memory, so every contributor
and every session sees the same list. Keep it short: an entry is a line or two and a
link to its design document, issue or pull request. Done work leaves this file; the
changelog and the design documents keep it.

## Now

- **Milestone 1, the pixel grid in the sandbox:** a grid in 64×64 chunks with sand,
  water, oil, stone, wood, acid and fire on a fixed 60 Hz tick, a world texture on a
  quad, the sandbox's panel (material brush, pause and step), and the Sonde objects
  (`sim_stats`, `world_debug`) and frame marks: implement [design
  0003](design/0003-the-pixel-grid.md) (accepted).

## Next

- **Milestone 2, rigid bodies:** Box2D v3 pixel bodies (marching squares, simplification,
  triangulation), the lift, step, stamp-and-splash loop, island splitting, and a
  wireframe overlay: implement [design 0005](design/0005-rigid-bodies.md) (accepted).

## Later

Each needs a design document of its own.

- **Milestone 3, scripting:** LuaJIT with sol2, the `world` API (`spawn_circle`,
  `carve_circle`, `spawn_pixel_body`), and hot reloading from F5 and from Sonde.
- **Milestone 4, the player:** the example roguelike begins: a player controller with
  slope stepping and buoyancy, stains, weapon swings and throwable potions.
- **Threads for the tick:** run the checkerboard's four passes ([design
  0003](design/0003-the-pixel-grid.md), D5) on a pool, once the timing marks show the
  tick needs it, with ThreadSanitizer in CI. Consider
  [Taskflow](https://github.com/taskflow/taskflow) against a plain `std::jthread` pool.
- **Milestone 5, the dungeon:** procedural floors with doors, fountains and stairs,
  unidentified items, and monster AI in Lua.

## Waiting

Agreed, but blocked on something outside the project. Say on what.
