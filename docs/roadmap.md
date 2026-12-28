# Roadmap

What is being worked on, what comes next, and what is waiting. This is where the
project's plans live, not in anyone's notes or an agent's memory, so every contributor
and every session sees the same list. Keep it short: an entry is a line or two and a
link to its design document, issue or pull request. Done work leaves this file; the
changelog and the design documents keep it.

## Now

- People are done: a lost adventurer who follows, and shops, with sides, grudges and
  gold, on the minds of design 0017 ([design 0018](design/0018-people-in-the-dungeon.md)).
- Minds are done: goals, a planner and hierarchical states for monsters, shared with
  people later; goblins that gather and throw ([design
  0017](design/0017-minds-goals-and-plans.md)).
- The game loop is done: an amulet on floor 5 to carry back up, floors that are kept,
  and stairs up ([design 0016](design/0016-the-game-loop.md)).
- Water flows round bodies: what a body moving through liquid displaces goes into the
  cells it left, and only the surface flies, as a bow wave ([design
  0015](design/0015-water-flows-round-bodies.md)).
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

The character controller's ground probe: a character can wedge in a notch of rough floor
or stay on another's head (docs/rough-edges.md, 2026-12-28). Then a choice, still to be
made: the production renderer's discussion ("Later"), or more of the dungeon's life.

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

## Waiting

Agreed, but blocked on something outside the project. Say on what.
