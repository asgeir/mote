# Roadmap

What is being worked on, what comes next, and what is waiting. This is where the
project's plans live, not in anyone's notes or an agent's memory, so every contributor
and every session sees the same list. Keep it short: an entry is a line or two and a
link to its design document, issue or pull request. Done work leaves this file; the
changelog and the design documents keep it.

## Now

- **Milestone 3, scripting:** LuaJIT with sol2, the `world` API (`spawn_circle`,
  `carve_circle`, `spawn_pixel_body`), and hot reloading from F5 and from Sonde: [design
  0006](design/0006-scripting.md), implemented, in review.

## Next

- **Milestone 4, the player:** the example roguelike begins: a player controller with
  slope stepping and buoyancy, stains, weapon swings and throwable potions. Needs a
  design document.

## Later

Each needs a design document of its own.

- **Threads for the tick:** run the checkerboard's four passes ([design
  0003](design/0003-the-pixel-grid.md), D5) on a pool, once the timing marks show the
  tick needs it, with ThreadSanitizer in CI. Consider
  [Taskflow](https://github.com/taskflow/taskflow) against a plain `std::jthread` pool.
- **Milestone 5, the dungeon:** procedural floors with doors, fountains and stairs,
  unidentified items, and monster AI in Lua.
- **A production renderer:** today the world is one texture, a colour per cell. A
  renderer for the game proper would add a material system (how each material looks:
  shading, glow, variation, transparency), visual particles (sparks, smoke, splashes
  that are only drawn, unlike the grid's particles of [design
  0005](design/0005-rigid-bodies.md), D7), and lighting and post-processing. Starts with
  a discussion of the requirements, before its design document.

## Waiting

Agreed, but blocked on something outside the project. Say on what.
