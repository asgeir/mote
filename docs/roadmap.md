# Roadmap

What is being worked on, what comes next, and what is waiting. This is where the
project's plans live, not in anyone's notes or an agent's memory, so every contributor
and every session sees the same list. Keep it short: an entry is a line or two and a
link to its design document, issue or pull request. Done work leaves this file; the
changelog and the design documents keep it.

## Now

- **Water flows round bodies:** what a body moving through liquid displaces goes into
  the cells it left, and only the surface flies, as a bow wave ([design
  0015](design/0015-water-flows-round-bodies.md), accepted). Found by playing: a swimmer
  threw up a spout.
- The polish is done. Diving, drains and a budget for fountains, a cast that
  sees through the caster, and monsters that stop at drops are in ([design
  0014](design/0014-polish-diving-drains-and-sight.md)).
- Milestone 5, the dungeon, is done. Its floors ([design
  0011](design/0011-the-dungeon-floor.md)), items and identification ([design
  0012](design/0012-items-and-identification.md)) and monsters ([design
  0013](design/0013-monsters.md)) are in. Milestone 4, the player and their tools, is
  done too ([design 0008](design/0008-the-player.md), [design
  0009](design/0009-stains-weapons-and-potions.md)).

## Next

A choice between a game loop (a goal, floors that are kept, stairs
up) and richer minds for monsters and NPCs ("Later"), still to be made. The game loop
first would give the minds goals to plan for.

## Later

Each needs a design document of its own.

- **Threads for the tick:** run the checkerboard's four passes ([design
  0003](design/0003-the-pixel-grid.md), D5) on a pool, once the timing marks show the
  tick needs it, with ThreadSanitizer in CI. Consider
  [Taskflow](https://github.com/taskflow/taskflow) against a plain `std::jthread` pool.
- **A production renderer:** today the world is one texture, a colour per cell. A
  renderer for the game proper would add a material system (how each material looks:
  shading, glow, variation, transparency), visual particles (sparks, smoke, splashes
  that are only drawn, unlike the grid's particles of [design
  0005](design/0005-rigid-bodies.md), D7), and lighting and post-processing. Starts with
  a discussion of the requirements, before its design document.
- **Richer minds for monsters and NPCs:** hierarchical state machines, and very likely
  goal-oriented action planning, shared by monsters and NPCs, for emergent behaviour.
  [Design 0013](design/0013-monsters.md) (D2) starts with a flat state machine of
  plain data, made to be replaced.

## Waiting

Agreed, but blocked on something outside the project. Say on what.
