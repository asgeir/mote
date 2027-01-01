# 0008: The player

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-27 |
| **Updated** | 2026-12-28 |
| **Implemented in** | "Implement design 0008: the player" (2026-12-27) |
| **Updated by** | [0056](0056-bodies-made-inside-terrain.md) (a character made in terrain is moved to where it fits), [0062](0062-small-fixes-to-the-scripting-api.md) (a character's feet, to put it back), [0066](0066-settings-for-scripts-and-a-per-frame-hook.md) (D6: `Simulation::set_args`) |
| **Related** | [0005](0005-rigid-bodies.md) (bodies, buoyancy, units), [0006](0006-scripting.md) (Lua, and its open question on a game's own bindings), [0007](0007-input-from-sonde.md) (checking input through Sonde) |

## Summary

Milestone 4 starts the example roguelike, `examples/roguelike/`, with a player who
walks, jumps, climbs slopes and swims in a world of cells. This document covers the
player and what a game needs from the engine to have one. Stains, weapon swings and
thrown potions follow in a second document (D1). The player is a pixel body (design
0005) that doesn't turn, moved by Box2D's dynamic mover: a velocity joint for walking
and a spring under it for the ground. So it is drawn, floats, splashes and is pushed by
crates as any body is (D2). The engine owns the controller, so monsters can reuse it in
milestone 5 (D3). The game's logic is in Lua, which reaches the player through new
functions in the `world` table (D5). A new public class runs a world with its scripts
without a window, for tests (D6), and Sonde gets a `characters` table (D7).

## Motivation

The roadmap's milestone 4 asks for "a player controller with slope stepping and
buoyancy, stains, weapon swings and throwable potions". None of it exists, and the
engine lacks what it needs:

- **Nothing moves under control.** Bodies are pushed by impulses (`push_body`); nothing
  walks, stands on a slope, or jumps only from the ground.
- **A game can't add Lua functions** (design 0006's open question). The player's state
  must be reachable from the scripts that hold the game's rules.
- **A game can't run its scripts without a window** (rough-edges.md), so the roguelike
  couldn't test its own player.
- **Nothing is reported when bodies touch.** Thrown potions need an impact event, and
  weapon swings need a hit; that is the second document's subject.

**Goals:**
- A player who walks on the cells as they are: up slopes and over small steps, not up
  walls; on sand piles and on bodies.
- In liquid, the player floats or sinks by density, as bodies do, and can swim up.
- Crates can rest on the player, and the player can push them.
- The same controller can drive a monster in milestone 5.
- The game is tested headless: walking, climbing, swimming, pushing.

**Non-goals:**
- Stains, weapons, potions and impact events: the second document (D1).
- A camera that follows the player through a world bigger than the window. The test
  level fits the window, as the sandbox does.
- Sprites. The player is drawn as its cells, in a colour of its material.
- Health, an inventory, a HUD: the game's, in Lua, as milestone 4's second part and
  milestone 5 need them.

## Prior art

- **Box2D 3.2's character movers** (`docs/character.md` in Box2D's source, v3.2.0, and
  the samples `samples/dynamic_mover.cpp` and `samples/geometric_mover.cpp`).
  - A *geometric* mover isn't a body. A capsule is moved with `b2World_CastMover`,
    `b2World_CollideMover` and `b2SolvePlanes`. Box2D's docs recommend it for networked
    games, and "for games where physics interaction is not desired".
  - A *dynamic* mover is a rigid body. A mover joint takes a target velocity, with
    separate force limits for x and y, so gravity keeps the vertical. A "pogo" joint
    springs the body over the ground, recreated each step from a ray cast. Box2D's docs
    recommend it for single-player games that want "high fidelity physics
    interactions". The sample's defaults: a capsule 1.6 m tall and 0.6 m wide, ground
    walkable up to a normal of 0.7 in y (about 45°), jump speed and air steering as
    parameters.
  - *Used:* the dynamic mover, adapted to a pixel body (D2), with its parameters as the
    controller's, in Mote's units.
- **Box2D 3.2's motion locks** (`b2BodyDef::motionLocks`): a body that doesn't turn.
  *Used* (D2).
- **Design 0005's displacement and buoyancy** (D6 there): a body's stamped cells push
  liquids, gases and powders out as particles, liquids hold the body up by density, and
  drag slows it. *Used:* the player gets them by being a pixel body (D2, D4).
- **Maddy Thorson, "Celeste and TowerFall Physics".** Its integer, pixel-by-pixel
  movement of actors against solids is the usual model for D2's option D. *Not read:*
  Medium refused automated fetching (HTTP 403), so this document doesn't rely on what
  it says.
- **Noita's GDC talk** ("Exploring the Tech and Design of Noita", 2019), which design
  0003 used for the grid. *Not checked* for characters: it is a video, with no
  transcript at hand.

## Decisions

### D1. What this document covers

- **A (recommended): the player, and what a game needs from the engine for one.** That
  covers the controller, swimming, how Lua reaches the player, headless runs, Sonde and
  the roguelike's first level. A second document covers stains, weapon swings, thrown
  potions and the impact events they need. Each is reviewable in one sitting, and the
  second builds on a player that already moves.
- B: all of milestone 4 in this document: twice the decisions, and the potions' design
  would wait for the controller's to settle anyway.
- C: three documents: the player, stains, and weapons with potions. Stains and potions
  share the contact events, so splitting them repeats that design.

*Decided (2026-12-27):* A, as recommended.

### D2. What the player is

- **A (recommended): a pixel body that doesn't turn, moved by Box2D's dynamic mover.**
  - Its cells are a capsule's, 6 cells wide and 16 tall (0.6 m by 1.6 m, as Box2D's
    sample), of a material the game gives. Its collision shape is a capsule, not the
    outline of its cells, so it slides over bumps.
  - A mover joint drives its velocity toward the input, and a pogo joint, made each
    tick from a ray cast down, holds it at a height over the ground. A step lower than
    the pogo's reach, a few cells, is walked over; a wall isn't.
  - Being a pixel body, it is stamped into the grid each tick: it is drawn, it
    displaces water and sand as splashes, it floats by design 0005's buoyancy, sand
    can't fall into it, and crates rest on it or are pushed by it through Box2D.
  - Unlike other bodies, it isn't carved, burnt or split: weapons and fire hurt it
    through the game's rules (the second document), not by taking cells.
- B: a plain Box2D body with the dynamic mover, not in the grid. It interacts with
  bodies, but it needs its own renderer and its own buoyancy, sand falls into it, and
  water doesn't move out of its way.
- C: Box2D's geometric mover, not a body. Bodies don't rest on it or get pushed by it
  without extra work. It suits networked games, which Mote isn't.
- D: a box of cells moved one cell at a time against the grid, stepping up where the
  cell ahead is blocked and the one above it isn't. It matches the cells exactly, but
  bodies don't collide with it (Box2D doesn't know it), and buoyancy and splashes are
  extra work.

*Decided (2026-12-27):* A, as recommended.

### D3. Where the controller lives

- **A (recommended): in the engine, as "characters".** `World` spawns a character and
  takes its input each tick: a throttle from −1 to 1 and whether to jump. It runs the
  mover in the tick, after the grid and before Box2D. Monsters in milestone 5 are
  characters too, steered by Lua.
- B: in the game's Lua, through `push_body` each tick. Lua would redo the mover's work
  every tick, with neither the joints nor the ray casts it needs.
- C: in the game's C++. The engine would have to expose Box2D, against design 0002's
  rule that Box2D stays private.

*Decided (2026-12-27):* A, as recommended.

### D4. Swimming

- **A (recommended): buoyancy as for bodies, and jumping swims.** Design 0005's
  buoyancy holds the player up by the liquid's density against the player's material's,
  so the game picks floating or sinking with a density. While at least half the
  player's cells are in liquid, a jump is a swim stroke: an upward kick, repeatable
  every few ticks, weaker in thicker liquids. The throttle steers, with the liquid's
  drag.
- B: a separate swim mode: gravity off in liquid, and the input moves the player in
  four directions. It is easier to control, but the player stops floating or sinking
  by density, which design 0005 gave every body.

*Decided (2026-12-27):* A, as recommended.

### D5. How the game reaches the player

- **A (recommended): the game's logic is in Lua, and the engine binds characters in
  `world`.** `world.spawn_character`, `world.steer`, `world.character` (D3's input and
  state) are enough for milestone 4, so there is still no way for a game to add Lua
  functions of its own. Design 0006's open question waits until a game needs C++ that
  Lua must call.
- B: a registration API now, through which a game adds Lua functions without sol2 in
  its headers. It is the bigger design, and nothing in this milestone needs it.

*Decided (2026-12-27):* A, as recommended.

### D6. Running without a window

- **A (recommended): a public `mote::Simulation`:** a world and its scripts, stepped a
  tick at a time, given events, and able to run Lua and return the result as text, as
  Sonde's `lua.run` does. `run()` uses one inside, and the game's tests use one. It
  settles the rough edge "a game can't run its scripts without a window", and the
  internal tests of design 0006 move to it.
- B: no public class; the roguelike's tests reach into the engine as
  `mote-internal-tests` does. The example would no longer use Mote only through its
  public API ("Use Mote on Mote").

*Decided (2026-12-27):* A, as recommended.

### D7. What Sonde shows

- **A (recommended): a `characters` table.** It lists each character's id, position,
  velocity, input, whether it is on the ground, and how much of it is in liquid. The
  bodies stay in `pixel_bodies`, marked as characters. The game's own state (health,
  later) is read through `lua.run`.
- B: a `player` object, as the original plan has, with the game's state. The game would
  need a way to add Sonde objects of its own: another public API, for one object.
- C: nothing new: `pixel_bodies` and `lua.run` show enough. But checking the
  controller (on the ground or not, in liquid or not) then means reading it out of Lua
  each time.

*Decided (2026-12-27):* A, as recommended.

## Design

This section assumes the recommendations.

### Characters in the engine

```cpp
namespace mote {

struct CharacterDef
{
    MaterialId material = 0;     ///< A solid; its density decides floating (D4).
    int width = 6;               ///< Cells; the capsule's diameter.
    int height = 16;             ///< Cells, from the capsule's top to its bottom.
    float max_speed = 60;        ///< Cells a second, walking.
    float jump_speed = 70;       ///< Cells a second, up.
    float air_steer = 0.3f;      ///< The fraction of the ground's force in the air.
    float step = 4;              ///< Cells the pogo reaches below the capsule.
};

struct CharacterState
{
    float x = 0, y = 0, vx = 0, vy = 0;  ///< Cells, and cells a second.
    float throttle = 0;                  ///< The input, from -1 to 1.
    bool on_ground = false;              ///< The pogo's ray hit walkable ground.
    float submerged = 0;                 ///< The fraction of its cells in liquid.
};

class World
{
    // ...
    BodyId spawn_character(int x, int y, const CharacterDef &def);
    /// The input for the next tick: `throttle` from -1 to 1, and a jump (or, in liquid,
    /// a swim stroke). False if the id isn't a character.
    bool steer(BodyId id, float throttle, bool jump);
    std::optional<CharacterState> character(BodyId id) const;
    void for_each_character(const std::function<void(BodyId, const CharacterState &)> &f) const;
};

}
```

A character is a pixel body with:
- its rotation locked (`motionLocks.angularZ`);
- a capsule shape instead of its cells' outline;
- cells that `carve_circle` and reactions leave alone, and that never split;
- a mover joint to a static ground body, and a pogo joint made each tick.

The tick is design 0005's, with one step added:
1. Lift the bodies' cells.
2. Step the grid.
3. **Steer the characters:** a ray cast down from each, the pogo joint, the mover
   joint's target velocity from the throttle, and a jump or stroke.
4. Step Box2D.
5. Stamp the bodies, the characters among them, displacing what they move into.

Jumping needs the ground (`on_ground`), or, in liquid, the stroke's cooldown to have
passed. The parameters start at Box2D's sample's, in Mote's units (10 cells a metre),
and are tuned in the roguelike's level.

### In Lua

```lua
local player = world.spawn_character(60, 300, { material = "flesh" })
world.steer(player, 1, false)   -- walk right, this tick and until steered again
local p = world.character(player)   -- x, y, vx, vy, throttle, on_ground, submerged
```

The game keeps the keys held, from `on_event`, and steers in `on_tick`.

### `mote::Simulation`

```cpp
class Simulation
{
public:
    Simulation(const Materials &materials, int chunks_x, int chunks_y, std::uint64_t seed,
               std::filesystem::path scripts);
    World &world();
    void step();                       ///< The scripts' on_tick, after the world's tick.
    void event(const Event &event);    ///< To the scripts' on_event.
    std::string lua(std::string_view code);  ///< Throws with the error.
};
```

`run()` holds one, and adds the window, the panel and Sonde.

### The roguelike

`examples/roguelike/` has:
- `main.cpp`: the standard materials and "flesh", and a `RunConfig` naming its scripts.
- `scripts/main.lua`: a test level, the player, and the keys: A and D or the arrows to
  walk, Space or W to jump.

The test level has:
- a floor;
- slopes of 30° and 45°, and one too steep to walk;
- steps of 1, 3 and 6 cells;
- a pool of water and one of oil;
- a sand pile;
- a crate.

Its tests, through `Simulation`:
- the player walks right;
- climbs the 30° slope and the 3-cell step, but not the 6-cell step;
- floats in water at "flesh"'s density and sinks in oil;
- swims up;
- pushes the crate.

## Open questions

- **"flesh"'s density.** Just under water's floats; just over it sinks slowly. The
  level's tests decide.
- **Whether `steer` should take a vertical input too,** for climbing ladders or
  levitation (milestone 5's statuses).
- **Pogo jitter on a surface that changes every tick,** such as sand that is still
  falling. To be watched in the level.

## Implementation notes

In "Implement design 0008: the player" (2026-12-27):

- **Box2D's pogo joint assumes y grows upwards.** It measures its length along body B's
  frame's +y (`b2_pogoAxis` in `pogo_joint.c`). In Mote's world, where y grows
  downwards, the length came out negative, and the pogo's position correction threw
  the character upwards without giving it any velocity. The joint's frame on the
  character is turned half round (`localFrameB.q`), which makes its +y point up.
- **Locking the rotation recomputes the mass.** `b2Body_SetMotionLocks` calls
  `b2UpdateBodyMassData`, which takes the mass from the shapes: the capsule's area,
  about 64 cells, not the 82 cells of the character. Characters floated in oil, which
  is lighter than flesh. The mass from the cells (design 0005, D4) is set again after.
- **The cells reach the ground: a capsule over legs.** As designed, the pogo holds the
  capsule `step` cells over the ground, so a character of capsule cells alone would
  float there. Its cells are the capsule's, over two legs `step` cells long, which
  have no shape. `spawn_character` takes the middle of the feet, which suits standing
  a character on a floor, not the top left cell.
- **The legs go through powder without moving it.** At first they displaced sand as
  any body's cells do. Each displaced cell went to the first free cell above, over the
  character's head, fell in front of it, and piled into a wall it couldn't pass: the
  character stopped at the foot of a gentle sand pile. Liquids are still displaced, as
  splashes. The roguelike's test "the player walks up the slopes, the steps and the
  sand pile" checks it.
- **A swim stroke lets go of the ground, as a jump does.** A character standing on the
  bottom of a pool was held down by the pogo, which may pull it to the ground at 100
  times its weight, and the stroke did nothing.
- **The defaults.** `jump_speed` is 55 cells a second, not 70: about 15 cells high, which
  clears the level's 6-cell wall without clearing the whole room. The rest are the
  sample's, in cells.
- **`Simulation` has more than the sketch:** `start()` and `reload()`, so that a test
  sees whether the scripts loaded, and `script_status()`, for their errors. Its
  constructor doesn't start the scripts, as `run()` reports a failure to start and
  carries on. The script tests (design 0006) moved into `mote-tests`, through it, and
  `mote-internal-tests` is gone.
- **The level** has slopes of 30° and 45°, steps of 1 and 3 cells, a sand pile, a pool
  of water, a 6-cell wall, a crate and a pool of oil, in that order. It has no slope
  too steep to walk: the engine's test "a character walks up a low step but not a
  wall" covers that, and a 6-cell wall stops the player in the game. Testing it showed
  how the pieces interact: a stroke out of the water carries into a jump, so the wall
  stands 80 cells beyond the pool, and the crate sits clear of where a jump over the
  wall lands.
- **Found by using it: the game got no keys until the world was clicked.** Dear ImGui
  focuses the first panel it makes, and with keyboard navigation on, a focused panel
  takes every key. Driving the roguelike through Sonde, `input_keys` D did nothing
  until an `input_click` on the world. `run()` now clears ImGui's focus after the
  first frame. The sandbox's keys had the same problem, hidden because its tools are
  used with the mouse first.

In "Let characters' leading foot find the ground" (2026-12-28):

- **One ray down wasn't enough.** Box2D's sample, and so the controller, found the ground
  with one ray from the capsule's middle. On the roguelike's rough floors (design 0011)
  a goblin stuck in a notch narrower than itself: the ray went down to the notch's
  bottom, and the pogo pulled the capsule down onto its rims. A follower (design 0018)
  stayed on the player's shoulder, the ray missing them. A second ray, from the side it
  walks toward, finds the rim or the shoulder, and the higher walkable ground of the
  two holds it. Only the leading side, so that a character walking off a ledge drops
  when its middle is past it, as before; and only ground a step or less above its feet,
  or it walked up the first level's 6-cell wall. See [rough
  edges](../rough-edges.md#fixed).

## References

- `include/mote/world.h`, `src/bodies.cpp`: bodies and the tick.
- `src/scripts.cpp`, `src/lua_world.cpp`: the Lua state and the `world` table.
- `src/introspection.cpp`: Sonde's objects.
- Box2D 3.2.0's `docs/character.md` and `samples/dynamic_mover.cpp`.
