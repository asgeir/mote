# 0013: Monsters

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-27 |
| **Updated** | 2026-12-27 |
| **Implemented in** | "Implement design 0013: monsters" (2026-12-27) |
| **Updated by** | [0017](0017-minds-goals-and-plans.md) (goals, plans and hierarchical states replace the flat machine), [0018](0018-people-in-the-dungeon.md) (monsters as one kind of creature), [0020](0020-light-sight-and-memory.md) (D3: what a monster sees, by light and darkvision) |
| **Related** | [0008](0008-the-player.md) (characters), [0009](0009-stains-weapons-and-potions.md) (stains and the sword), [0010](0010-state-that-survives-a-reload.md) (`keep`), [0011](0011-the-dungeon-floor.md) (the floors, and their marks for monsters), [0012](0012-items-and-identification.md) (items) |

## Summary

The last of milestone 5's three designs (design 0011, D1). The floors have items but
nothing lives there. With this design, monsters stand at the places the floor's
templates mark (D7). Each is a character, as the player is, steered from Lua (D1).

A monster's mind is a small state machine of plain data, kept across a reload: asleep,
hunting, fighting, searching, fleeing (D2). It sees the player along a line through the
cells, which a new engine query, `world.cast`, walks (D3). It walks and jumps toward what
it wants, with no map of the floor (D4). It is hurt by the sword, and by what it
touches, through the same stains as the player; it bites what is beside it; and when it
dies its body breaks into its cells (D5). Three kinds come first: a rat, a goblin and an
acid slime (D6).

## Motivation

Milestone 5 asks for "monster AI in Lua". In a world of cells, a monster is more than a
hit-point counter: it can be set alight on a floor of oil, drowned, shut behind a door,
or seen and lost behind a wall. The player's tools (designs 0009 and 0012) have nothing
to be used on yet.

**Goals:**
- Monsters on the floors that notice the player, come after them, fight, and can be
  escaped.
- Monsters take part in the simulation as the player does: fire, acid, poison and water
  act on them through their stains.
- A monster's state is plain data, so a reload keeps it (design 0010).
- The tests of designs 0008 to 0012 pass as they are.

**Non-goals:**
- Monsters that carry, pick up or use items; monsters that throw or cast.
- Hearing, smell, light and darkness.
- Monsters on the first level.
- Experience, levels, loot tables.

## Prior art

- **Game Programming Patterns, "State"** (Robert Nystrom,
  [State](https://gameprogrammingpatterns.com/state.html)). A finite state machine has
  a fixed set of states, one current state, and transitions on inputs. The chapter calls
  it limited for complex AI, and points to hierarchical machines, pushdown automata,
  behaviour trees and planners. *Used:* a flat machine, which is enough for three kinds
  with five states. *Not suitable, for now:* the richer forms.
- **Line drawing on a grid** (Amit Patel, Red Blob Games,
  [Line drawing](https://www.redblobgames.com/grids/line-drawing/)). It recommends
  linear interpolation and rounding, with N = max(|dx|, |dy|) steps, over Bresenham, as
  simpler and as fast. It warns that a line from A to B may not pass the same cells as
  one from B to A, and that a diagonal step can slip between two wall cells. *Used:*
  interpolation for `world.cast`, refusing a diagonal step where both of its sides
  block. *Accepted:* sight that isn't always symmetric, since only monsters look.
- **Bresenham's line algorithm**
  ([Wikipedia](https://en.wikipedia.org/wiki/Bresenham%27s_line_algorithm)). The cells
  that best approximate a line, in integer arithmetic. *Not suitable:* no faster than
  interpolation on today's machines, by the page above, and harder to read.
- **Box2D v3's ray casts** (`b2World_CastRay`, which the engine's characters already
  use to find the ground, `src/characters.cpp`). It hits shapes: the terrain's outlines
  and the bodies. *Not suitable for sight:* the outlines follow the cells only roughly
  (`src/outline.cpp`), so a ray would see through a thin wall or be stopped by air, and
  it needs no physics to answer a question about cells. (D3, option B.)
- **The roguelike as it is.** The player is a character steered by keys
  (design 0008); stains turn what a character touches into harm (design 0009);
  `sword.update` already returns the characters a swing hits; the floors already mark
  places for monsters (`m`, design 0011). *Used:* all of it, for monsters too.

## Decisions

### D1. What a monster is in the world

- **A (recommended): a character, as the player is.** `world.spawn_character` with the
  kind's material and size, steered with `world.steer`. It walks, steps, jumps, swims,
  floats or sinks, is stamped into the cells and is touched by them, with no new engine
  code. The engine's characters were made for this (the scripting guide says so: "the
  player, and later the monsters").
- B: a rigid body pushed by impulses. Free to tumble and roll, as a slime might; but
  walking, stepping and swimming would be written again in Lua, and worse.
- C: no body: a creature drawn over the cells. Nothing in the world could touch it.

*Decided (2026-12-27):* A, as recommended.

### D2. How a monster decides

- **A (recommended): a state machine of plain data.** Each monster is a table in
  `keep.game.monsters`, by its character's id: `{ kind, state, health, stains, seen,
  timer }`. States: *asleep*, *hunting*, *fighting*, *searching*, *fleeing*. Each kind's
  rules move it between them (the "Design" section). A monster thinks every 4 ticks,
  staggered by id; in between, `world.steer` holds its last input. It survives a reload,
  as design 0010 asks of the game's state, and a test can set its state directly.
- B: a coroutine for each monster, which `yield`s between ticks. Each can be written
  as a story ("walk to the door, wait, open it"). But a coroutine is not plain data:
  `keep` can't hold it (design 0010), so every reload would wake every monster afresh,
  and a hot-reloaded script would leave old coroutines running old code.
- C: behaviour trees. More than three kinds of five states need, now; a flat machine
  can grow into one later (Nystrom, above).

*Decided (2026-12-27):* A, for now. The maintainer will want hierarchical state machines
later, and very likely goal-oriented action planning, which NPCs could use too, for
emergent behaviour. Both are later designs (the roadmap's "Later"). So the flat machine
is kept easy to replace: each kind's states and their rules are data in its table, the
mind is one function, `monsters.think`, and a monster's record holds only plain data,
which a hierarchy of states or a plan of actions can be too.

### D3. How a monster sees

- **A (recommended): a new engine query, `world.cast(x0, y0, x1, y1)`,** that walks the
  cells from one point to the other (Red Blob's interpolation) and returns the first
  that blocks sight: a solid cell of the terrain or of a body. It returns nil if the
  line is clear, or `x, y, material, body`, where `body` is the id of the body there,
  or 0 for the terrain. Liquids, powders and gases don't block it. A monster sees the
  player when the cast from its eye to the player's middle first hits the player's own
  body, within its kind's range. It is C++, so a cast of 200 cells is cheap; and Lua
  can't tell from a name whether a material is solid, so it couldn't do this itself.
- B: the same, over Box2D's `b2World_CastRay`. Already in the engine for characters,
  but it hits the terrain's outlines, which only roughly follow the cells (Prior art).
- C: in Lua, over `world.material_at` and `world.body_at`, with the roguelike's own list
  of the materials that don't block sight. No engine change; but about 400 calls into
  C++ for a long line, and a list that is wrong as soon as a material is added. If
  chosen, a `world.material(name)` query (its state and density) would fix the list.
- D: no sight: a monster knows where the player is within its range. Walls would mean
  nothing, and hiding would be impossible.

*Decided (2026-12-27):* A, as recommended.

### D4. How a monster moves

- **A (recommended): straight at what it wants, jumping what is in the way.** It steers
  toward its target's x. It jumps when the cell ahead of its feet is solid above its
  `step`, when the target is above it and near, or, in liquid, to swim up. A target it
  can't reach, it gives up on after a few seconds (D2's *searching*). No map: the floor
  changes as it is cut, burnt and dissolved, and a map would go stale.
- B: a path over the floor's tile graph, from `floor.lua`'s search (design 0011). It
  knows the way round, but it is made from the templates, not from the cells: a door cut
  open or a floor burnt through is not in it.
- C: a distance map over the cells from the player, rebuilt each second. Right whatever
  the floor is, but a flood over 245,000 cells a second, in Lua, and more than three
  simple kinds need.

*Decided (2026-12-27):* A, as recommended.

### D5. How monsters fight, and are hurt

- **A (recommended): as the player is.** A monster has health, and its own stains,
  updated by `stains.update` from what it touches, so fire, acid, poison and water act
  on it as on the player. The sword's hits, which `sword.update` already returns, take
  20 health and push it away. It attacks by biting: when the player is within its reach
  it does its kind's harm, once a second, and pushes them. At no health it dies: its
  body breaks into its cells (`world.shatter_body`), so a goblin leaves a heap of flesh,
  and its record goes.
- B: as A, but a dead monster's body is removed, leaving nothing. Simpler, and nothing
  piles up; but the world shows nothing of the fight.
- C: no stains for monsters; only the sword hurts them. Simpler, but the floor's oil,
  acid and fire, and the potions thrown, would do nothing to them: the reason to have a
  world of cells.

*Decided (2026-12-27):* A, as recommended.

### D6. Which monsters come first

- **A (recommended): three kinds, each to try a different part of the engine.**
  - *Rat:* small (4 by 6 cells), fast, weak; bites for 3; flees when hurt. Many of them.
  - *Goblin:* the player's size, jumps, hits for 8; hunts, and searches where the player
    was last seen.
  - *Acid slime:* a block (8 by 8) of a new solid material, slime; slow; burns with acid
    for its bite (the player's acid stain, not a fixed harm); acid doesn't hurt it; when
    it dies, it spills acid where it was.
  The kinds are data in `monsters.lua`: size, material, speed, health, reach, harm,
  sight, and what stains don't hurt it.
- B: one kind, the goblin, to start. Less to build; but one kind tries little: nothing
  small, nothing immune, nothing that changes the world when it dies.
- C: more kinds, flying or swimming ones. They need movement that characters don't have
  (a flyer isn't held down), so not yet.

*Decided (2026-12-27):* A, as recommended.

### D7. Where they are, and how many

- **A (recommended): at the templates' `m` marks, by the floor's random numbers.** Each
  mark gets a monster with a chance that grows with depth (half on floor 1, all from
  floor 6); the kind is drawn by depth: rats and goblins from floor 1, slimes from
  floor 2. The same seed and depth give the same monsters (as design 0012 does for
  items). None are on the first level, so its tests are as they are. All start asleep.
- B: a fixed number for each floor, placed anywhere the player could stand. More even,
  but it ignores the templates, which already say where a monster makes sense.
- C: monsters that arrive over time, from the stairs. A clock pushing the player on;
  but it is a second design, best tried once the first monsters are.

*Decided (2026-12-27):* A, as recommended.

## Design

**`world.cast(x0, y0, x1, y1)`** (D3), in `src/lua_world.cpp`, over a new
`World::cast(int x0, int y0, int x1, int y1) const` returning
`std::optional<CastHit>`, `{ int x, y; MaterialId material; BodyId body; }`. The line
takes N = max(|x1 − x0|, |y1 − y0|) steps, rounding each point to its cell, and skips
its first cell (the eye). A cell blocks if its material is solid; a diagonal step
blocks if the cells on both of its sides do. A point outside the world blocks, as the
edge of the world. The scripting guide gets a row for it.

**`examples/roguelike/scripts/monsters.lua`**: the kinds (D6), and:
- `monsters.place(game, marks, seed, depth)`: spawns the floor's monsters (D7), asleep.
- `monsters.tick(game)`: every tick, for each monster, its stains and health; every 4
  ticks, staggered, its mind (`monsters.think`, below); then its steering.
- `monsters.sees(m, me, player)`: the cast of D3, from its eye (a cell below its top)
  to the player's middle, within the kind's sight.
- `monsters.hurt(game, id, harm)`: called by the sword; at no health, `die`.
- `monsters.die(game, id)`: `world.shatter_body`, the slime's acid, the record gone,
  and a message: "You kill the goblin."

**The mind** (D2), each kind's numbers from its table:

| State | Does | Goes to |
|---|---|---|
| asleep | nothing | *hunting*, when it sees the player within half its sight, or is hurt |
| hunting | goes to the player; `seen` is where they were | *fighting*, within its reach; *searching*, when it can't see them; *fleeing*, below its kind's flee health |
| fighting | bites once a second, facing the player | *hunting*, out of reach |
| searching | goes to `seen`, for 5 seconds | *hunting*, when it sees them; then wanders, still *searching*, but never back to *asleep* |
| fleeing | goes away from the player | *hunting*, after 5 seconds out of sight |

**Moving** (D4): a throttle of −1, 0 or 1 toward the target's x, slower for a slime;
jump when the cell ahead, at `step` + 1 above its feet, is solid, or when the target is
higher by more than half its height and within 24 cells across; in liquid, jump to swim
up.

**In `main.lua`:** `game.monsters` is cleared and filled in `descend()`; `on_tick` calls
`monsters.tick`; the sword's hits call `monsters.hurt`; the player's harm from a bite
goes through `game.health`, and a slime's through the acid stain. The messages say what
happened: "The rat bites you.", "The goblin dies in the fire."

**A new material, slime** (`examples/roguelike/materials.cpp`): solid, light green, of
a density between water and flesh, which acid doesn't react with.

**Tests** (`examples/roguelike/tests/test_monsters.cpp`): `world.cast` (clear, blocked by
stone and by a body, through water, the diagonal rule, the world's edge) in
`tests/test_scripts.cpp`; and, in the roguelike, a monster that wakes on seeing the
player, doesn't see them through a wall, comes after them, bites, is killed by the
sword and leaves its cells, burns in fire, a slime that spills acid, the same monsters
for the same seed, and a reload that keeps a monster's state.

## Implementation notes

"Implement design 0013: monsters" (2026-12-27):
- **Short characters walked through walls: an engine bug, fixed.** The rat is 4 by 6
  cells with legs of 2, so its capsule is as long as it is wide: a circle. Box2D 3.2's
  `b2CreateCapsuleShape` returns a null shape for a capsule shorter than its linear
  slop, and the engine didn't check, so the rat had no shape. Held up by its ground ray
  alone, it walked through the floor's walls and out of the world. A run of 2,400
  ticks of fighting on floor 2 found it, as a rat that went with no message. Such a
  character now gets a circle (`src/characters.cpp`), with a test; the problem is in
  the review guide's table.
- **The slime is 6 by 8, not 8 by 8 (D6).** A character's capsule must fit above its
  legs: height − step ≥ width. 8 by 8 with legs of 2 doesn't.
- **`world.cast` stops at the caster's own cells.** A monster looks from its eye,
  inside its own body. `monsters.lua` casts again from each of its own cells until the
  line is out; a cast that can skip a body would be simpler (a new
  [rough edge](../rough-edges.md)).
- **A character in the way is no wall to jump (D4).** The first goblin jumped at the
  player again and again: its check for a wall ahead met the player's body. It now
  jumps only for the terrain or a body that isn't a character, a door or a crate.
- **No monster near the floor's start (D7).** Through Sonde, floor 1 of seed 1 had a
  goblin beside where the player arrives; it bit them from 100 to 60 health before
  they could move. Marks within 96 cells of the start stay empty, and a test checks it.
- **The states are functions, named by data (D2).** Each state is a function in
  `monsters.states`, and a record's `state` is its name; each kind's numbers (sight,
  reach, harm, flee health) are in its table. `monsters.think` is the one way in, for
  the richer minds to come.
- **A swing hurts a monster once.** The sword's arc can meet the same character on
  several of its 8 ticks; the swing keeps the ids it has hurt.
- **Death messages:** "You kill the goblin." by the sword, "The rat dies." by anything
  else, rather than one for each cause.
- **A monster's cells fly as it dies.** `world.shatter_body` throws them up and out,
  and they land within a few seconds; the test counts the loose flesh once nothing is
  in flight, not the flesh near where it died.
- **Checked through Sonde 1.28.0,** with `sonde start --app roguelike`. `lua.run` put
  the player by floor 0's stairs and, on floor 2, by its rat (see design 0012's notes
  on `input_keys`); the rest was the game's own keys and minds:
  - floor 2 held two rats, asleep; set 50 cells from one, the player was seen, chased
    and bitten ("The rat bites you.", health 100 to 97);
  - a goblin spawned beside them hunted and bit twice (100 to 84); F hit it, 30 to 10
    health, and knocked it into the fountain's shaft, where it lost sight of the player
    and searched;
  - `errors` stayed 0.

## Open questions

- Should smoke block sight? It would let the player hide in it, but sight would then
  depend on gases, which move every tick. Not in D3; easy to add to `world.cast` later.
- Hierarchical state machines and goal-oriented action planning (D2): which comes first,
  and whether a plan's actions are the same for monsters and for NPCs.
- Monsters on a floor the player has left: today a floor is made again from its seed
  (design 0011), so killed monsters come back. Keeping the floors is a later design.

## References

- `src/characters.cpp`: characters, and their ray cast for the ground.
- `src/lua_world.cpp`: the `world` table.
- `examples/roguelike/scripts/stains.lua`: stains and harm.
- `examples/roguelike/scripts/sword.lua`: the sword, and the characters it hits.
- `examples/roguelike/scripts/floor.lua`: the floors' marks for monsters.
