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

**The production renderer,** in five design documents, in this order, each usable on its
own. The requirements below were settled in discussion with the maintainer
(2026-12-28); each document takes its part of them as given.

1. **The GPU renderer and the camera** ([design
   0019](design/0019-the-gpu-renderer-and-the-camera.md)): SDL3's GPU API in place of
   OpenGL, an image of the visible cells and a composite to the window, the camera, and
   Sonde screenshots. Done: "Implement design 0019: the GPU renderer and the camera"
   (2026-12-28).
2. **Light, sight and memory** ([design 0020](design/0020-light-sight-and-memory.md)):
   light in the tick from lights and glowing materials, with flicker; the player's field
   of view, darkvision and memory; `world.sees` for creatures; a light image in the
   composite. Done: "Implement design 0020: light, sight and memory" (2026-12-28).
   Then **firelight and the edges of sight** ([design
   0021](design/0021-firelight-and-the-edges-of-sight.md)): glows that add up, fall off
   softly and flicker as a whole flame; a tone curve and a glow in the air; walls seen
   a few cells deep, and a lit floor dimmed out of view. Done: "Implement design 0021:
   firelight and the edges of sight" (2026-12-28).
   Then **how gases rise** ([design 0022](design/0022-how-gases-rise.md)): fire, smoke
   and steam rising unevenly and swaying, gases updated top row first, and the brazier
   fed by coals, so that rising gas no longer forms bands. Done: "Implement design 0022:
   how gases rise" (2026-12-28).
3. **How materials look,** with coatings. First **surfaces** ([design
   0023](design/0023-how-materials-look.md)): patterns anchored to the world, rims along
   exposed faces, and relief lit by the light's direction. Done: "Implement design 0023:
   how materials look" (2026-12-28). Then **coatings** ([design
   0024](design/0024-coatings.md)): moss and fungi as a layer on a cell, in its spare
   flags, that grow on random picks over open faces, burn by reactions, go with the
   cell, and are drawn patchy over its colour. Done: "Implement design 0024: coatings"
   (2026-12-28).
4. **Visual particles and wind** ([design 0025](design/0025-visual-particles-and-wind.md)):
   specks only looked at, emitted by materials in view and from Lua, touching the grid,
   moved by a coarse wind round the view, hidden by sight unless they glow, and lighting
   the look only. Done: "Implement design 0025: visual particles and wind" (2026-12-28).
5. **Post-processing** ([design 0026](design/0026-post-processing.md)): glow from what
   gives off light and is seen, a tone curve that takes the brightest to white, an
   exposure the game sets, grading and a vignette, memory's edge smooth at any zoom, and
   heat shimmer by whole cells. Done: "Implement design 0026: post-processing"
   (2026-12-28).

| | Requirement |
|---|---|
| Light | Part of the game. Light, sight and memory are separate. The player sees what is in line of sight and lit, plus a darkvision radius, and remembers the rest, dimmed, as last seen. Monsters and people see the same way, each with a darkvision radius. Effects (potions, items, spells) change anyone's darkvision. The player's sight takes extra viewpoints (farvision, clairvoyance). Light is computed on the CPU, per cell, in colour, with the direction it comes from. |
| Camera | Zoom by scale or by a reference size; following with an offset, a dead zone, smoothing, a lead and limits; scripted pans; shake and sway; fades and flashes. Driven from Lua and Sonde. Moves by sub-cell amounts over a crisp image at one pixel a cell. |
| Materials | Colour, light (how much it gives off and how much it blocks), motion and surfaces. Patterns anchored to the world that bodies take with them, auto-tiling from neighbours, normal maps at cell resolution. Coatings in the simulation (moss, fungus) that grow, burn and glow, drawn by splatting. See-through materials and a background layer are later. |
| Particles | Visual only, cell-sized, touching the grid, emitted by materials and from Lua. Spawned from a stencil or from existing cells, moved by a wind field. Hidden by sight unless they glow. They light the look only; light that matters for play rides on bodies (a thrown torch or glowstick). |
| Post-processing | Cells and distortions crisp on the grid. Glow, tone mapping and exposure, grading, vignette and the look of memory smooth, at the screen's resolution. |
| API | SDL3's GPU API, shaders compiled when building, ImGui's SDL GPU backend. Sonde screenshots through its readback. |

## Later

Each needs a design document of its own.

- **Threads for the tick:** run the checkerboard's four passes ([design
  0003](design/0003-the-pixel-grid.md), D5) on a pool, once the timing marks show the
  tick needs it, with ThreadSanitizer in CI. Consider
  [Taskflow](https://github.com/taskflow/taskflow) against a plain `std::jthread` pool.
- **Liquids that settle:** water at rest jitters, flickering between states that are the
  same but for which cell holds which colour, and a lone droplet skitters over a floor
  as if on a hot skillet. Both come from `spread` (`src/world.cpp`): a liquid cell that
  can't fall moves sideways each tick, as far as it can, into any lighter cell beside it,
  on a side drawn at random, so the top row of a pool that isn't full, and a lone cell
  on a floor, never rest, and keep their chunks awake. Wanted: a settled state, or at
  least a slow slosh, so still water is still and a droplet comes to rest or soaks away.
  Look first at how Noita, The Powder Toy and Sandspiel keep liquids still; the cell's
  `vx` byte is free for a liquid's sideways speed.
- **Fire that holds together and burns bright** ([design
  0027](design/0027-fire-that-holds-together.md), accepted): in Noita's release trailer, fire is one
  bright, solid body that glows well past its cells, and its smoke is plainly apart from
  it. Ours is a speckled column of separate cells, and its smoke is close to its
  flame's colours. Part of the difference is a glow at the screen's resolution, which
  post-processing will add. The rest is how fire moves and looks in the simulation
  ([design 0022](design/0022-how-gases-rise.md)): flames that stay together as a body
  rather than scattering, colours from hot white to red by age, smoke darker and apart,
  and fire that gives off more light. It needs a design that updates 0022, after
  post-processing, so the glow is there to judge it by.
- **Faster CI:** a pull request's Linux job takes 5 to 6 minutes, nearly all in
  `check.py pre-push`: on 2026-12-28 the unit tests took 103–135 s, clang-tidy 87–123 s
  and the build 29–36 s. Installing the apt packages took 14 s once and 556 s once, when
  the mirror was slow. Sonde's CI has what to borrow: ccache
  (`hendrikmuhs/ccache-action`), a cache of the files clang-tidy last found clean, by a
  hash of their input (`tools/tidy_cache.py`), lint alone for a change to documentation
  only (`tools/ci_changes.py`), and a report of where a build's time went
  (`tools/ci_build_report.py`). The apt packages could come from a cache or a prebuilt
  image, which would also remove the slow mirror. The slow debug tests, such as the
  fountain's minute, are worth a look too.
- **A structure for the source files:** `src/` is 44 files in one directory (grid, bodies,
  characters, light and sight, surfaces, the renderer and the GPU, the window and loop,
  Lua's bindings, saving, Sonde's objects), with `include/mote/` and `tests/` flat
  beside it, and the roguelike's scripts 16 files in one. They should be grouped by
  module or role, such as `grid/`, `bodies/`, `light/`, `render/`, `scripting/` and
  `introspection/`, with the tests grouped to match. Design 0002 laid out `src/`, so
  this is a design document of its own, updating it: which modules there are, what each
  may include, whether the public headers are grouped the same way, and how the move is
  made without losing each file's history.
- **Animated characters:** a character is a still block of one material, its kind's,
  stamped into the cells as a body, so it slides over the floor like a mannequin on
  ice. Wanted: sprite animation, frames for standing, walking,
  jumping, falling and climbing, picked by the character's state and speed, and timed
  by its stride, so its feet keep pace with the ground. A design of its own: how frames
  are drawn and stored (images from files need a new dependency, as design 0023 noted),
  how they become cells, and the Lua API. Look first at how Aseprite's tags and Godot's AnimatedSprite2D name and time
  frames, and at how Noita animates its characters over the grid.
- **Sound:** sound as part of the game, as light is: noise that spreads through the grid
  and round corners, which monsters hear (footsteps, a breaking potion, an explosion),
  and the sound the player hears. Starts with a discussion of the requirements, after
  the renderer's documents.

## Waiting

Agreed, but blocked on something outside the project. Say on what.
