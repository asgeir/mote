# 0014: Polish: diving, drains and sight

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-27 |
| **Updated** | 2026-12-27 |
| **Implemented in** | "Implement design 0014: polish" (2026-12-27) |
| **Related** | [0008](0008-the-player.md) (characters, and swimming), [0011](0011-the-dungeon-floor.md) (the floors, and their fountains), [0013](0013-monsters.md) (monsters, and `world.cast`) |

## Summary

A short milestone to make the game as it is sound, before a larger one. It mends four
things found by playing it:

- A character can swim up but not down: the player floats in water, and nothing pushes
  them under. `world.steer` gets a dive, a stroke down (D1), which Down or S gives in
  liquid (D2).
- A fountain floods its floor, given time. Each fountain gets a budget of liquid, and
  the floors get drains: a solid that liquid touching it drains into (D3, D4).
- `world.cast` stops at the caster's own cells, so a monster casts again and again to
  see out of its own body. It gets a filter, as other engines' queries have: categories
  of what blocks it, and a body to see through (D5).
- Monsters walk off ledges into shafts and pools they can't climb out of. They stop at
  a drop deeper than they could climb, unless what they are after is down there (D6).

## Motivation

Each is small, and each makes something already built behave as it should.

**Diving.** Design 0008 made swimming a jump in liquid: a stroke up. The player's flesh
(0.9) floats in water (1.0), so a pool's bottom, and anything at it, can't be reached.

**Fountains.** `floor.tick` tops a fountain up while there are fewer than 120 cells of
its liquid within 14 cells of the spot below its spout. Liquid that flows out of that
circle no longer counts, so a fountain whose basin overflows pours forever, and in time
fills the rooms below it. A floor of poison gas fills from the top instead.

**Sight.** Design 0013's rough edge: `world.cast` stops at the first solid cell, and a
monster's eye is inside its own body, so `monsters.lua` casts once for each of its own
cells on the line.

**Ledges.** Design 0013, D4, chose a monster with no map, which walks straight at what
it wants. Through Sonde, a rat searching and a goblin knocked back by the sword both
ended in a fountain's shaft. A monster that walks into a pit it can't leave is no longer
a danger, and looks foolish.

**Goals:**
- The player can dive to a pool's bottom, and monsters can follow.
- No floor floods, however long the player stays.
- A cast can skip the caster's body, and pass or stop at chosen kinds of thing.
- Monsters don't walk off a drop they can't climb back up, unless they mean to.
- The tests of designs 0008 to 0013 pass as they are, or change only where these
  decisions change what they check.

**Non-goals:**
- Breath and drowning: a later design, with a reason to stay under.
- Pumps, pipes, and liquid moved from place to place.
- Monsters that plan a way round a drop (design 0013's "Later": richer minds).
- Sonde's `input_keys` holding one key while pressing another, which is Sonde's to fix.

## Prior art

- **Terraria's water** ([Water](https://terraria.wiki.gg/wiki/Water), Terraria Wiki).
  A player without items can't swim and sinks to the bottom; the Flipper lets them swim
  up by jumping again and again. Full submersion starts a breath meter. *Used:* strokes,
  as design 0008 has, now in both directions. *Not used, here:* breath (a non-goal).
- **Terraria's liquids and pumps** ([Liquids](https://terraria.wiki.gg/wiki/Liquids),
  [Pumps](https://terraria.wiki.gg/wiki/Pumps), Terraria Wiki). Liquid spread too thin
  disappears; water evaporates in the Underworld; sponges remove it. An Inlet Pump takes
  liquid over its 2×2 tiles and an Outlet Pump gives it out, up to four tiles each
  time. *Used:* a fixed place that takes liquid away, the drain (D3, D4). *Not used:*
  thin liquid vanishing, which would make any spill disappear; and pumps, which move
  liquid rather than limit it.
- **The Powder Toy's VOID**
  ([VOID.cpp](https://github.com/The-Powder-Toy/The-Powder-Toy/blob/master/src/simulation/elements/VOID.cpp)).
  Its description is "Hole, will drain away any particles." Its update code, and whether
  its `ctype` limits it to one kind, wasn't read; the wiki refused automated reading.
  *Used:* a solid that removes what touches it. *Not used:* one that takes anything:
  a drain takes liquids only, so that it can be stood on and fired at.
- **Noita** ([How to play](https://noita.wiki.gg/wiki/Guide:_How_to_Play),
  [Materials](https://noita.wiki.gg/wiki/Materials), Noita Wiki). The controls page lists
  A, S and D for movement and W or Space to levitate, but says nothing of swimming down,
  and the materials page nothing of liquids going away. *Not used:* nothing found to use.
- **Box2D v3.2's filters** ([Shape](https://box2d.org/documentation/group__shape.html),
  Box2D documentation). A shape's `b2Filter` has `categoryBits` and `maskBits`, both 64
  bits, and a `groupIndex` that overrides them; a query's `b2QueryFilter` has only
  `categoryBits` and `maskBits`, "for example a ray that hits players and terrain but
  not debris". The defaults are category 1 and every bit of the mask. *Used:* categories
  and a mask for `world.cast` (D5). *Not used:* 64 bits, since LuaJIT's `bit` library
  works on 32; and `groupIndex`.
- **Godot's ray queries**
  ([PhysicsRayQueryParameters2D](https://docs.godotengine.org/en/stable/classes/class_physicsrayqueryparameters2d.html),
  Godot documentation). A ray query has `collision_mask`, the layers it detects, all by
  default, and `exclude`, a list of objects it skips, empty by default. *Used:* both
  together: a mask for kinds of thing, and an exclusion for the caster, which a mask
  can't express when the caster is one of many of its kind (D5).
- **The engine as it is.** A swim stroke (`src/characters.cpp`, `jump`): an impulse up to
  `0.6 × jump_speed / max(1, liquid density)`, once every 15 ticks. Reactions
  (`mote::Reaction`): a cell and its neighbour become other materials with a probability
  each tick, which is all a drain needs. *Used:* both, for D1 and D3.

## Decisions

### D1. How a character dives

- **A (recommended): a fourth argument to `world.steer`, `dive`.** In liquid, with half
  its cells or more beside it, a dive is a stroke down: the same impulse as a stroke up,
  the other way, sharing its cooldown. Held, it strokes every quarter second, and the
  character floats up between strokes if it is lighter than the liquid, as a swimmer
  would. Out of liquid it does nothing. `World::steer(id, throttle, jump, dive = false)`
  in C++; in Lua the argument is needed, as the others are, so every call says it (the
  game's two and the tests'). Up and down are the same kind of input, kept by the
  engine, with the same rules.
- B: a vertical throttle in place of `jump`, from −1 (up) to 1 (down): a steady push in
  liquid, and a jump on the ground when it is −1. One number for both, and room for
  ladders later; but a jump is an event, taken once, and a throttle is held, so the one
  number would mean two things.
- C: no engine change: Lua pushes the character down with `world.push_body` while Down
  is held in liquid. It works, since the mover only steers across; but up would be the
  engine's stroke and down a script's push, with different strengths and rules, and
  every game would write it again.

*Decided (2026-12-27):* A, as recommended.

### D2. Which key dives

- **A (recommended): Down or S, which already go down the stairs.** At the stairs they
  go down, as now; elsewhere, in liquid, they dive. Down means down, in both places, and
  stairs under water still work. Up, W and Space already swim up.
- B: a key of its own, such as C or Ctrl. No clash with the stairs; but one more key to
  learn, for the one direction that has an obvious key.

*Decided (2026-12-27):* A, as recommended.

### D3. What stops a fountain flooding

- **A (recommended): drains, and a budget for each fountain.** Drains (D4) take liquid
  away where it gathers, so a floor finds a level rather than filling. The budget makes
  sure of it: a fountain gives at most 1,200 cells of liquid in all, about a room's
  basin twice over, and then runs dry. The budget is kept in `keep`, so a reload doesn't
  refill it. A floor of gas, which drains at the bottom don't catch, is held by the
  budget alone.
- B: a budget alone. Certain, simple, no new material; but a basin the player empties,
  by digging under it, stays empty, and a spilled potion's liquid stays for good.
- C: drains alone. Liquid comes and goes; but nothing makes sure that drains keep up
  with a fountain, and a drain the player blocks with a body or stone floods the floor
  again.
- D: a fountain stops while the whole world holds more than so much of its liquid
  (`world.count` over the world). Bounded, but it counts the player's spilled potions as
  the fountain's, and scans the world every few ticks.

*Decided (2026-12-27):* A, as recommended.

### D4. What a drain is, and where

- **A (recommended): a new solid material, "drain", that liquid beside it turns to air,
  with a probability of 0.05 a tick for each neighbour.** It is dark iron-grey, takes
  no harm from acid or fire, and is drawn by a new template letter, `_`: the tile's top
  row of cells is drain, over stone. The fountain rooms get drains in their floors, a
  little way from their basins, so a basin fills before it drains and its overflow
  doesn't reach the exits. `floor.lint()` requires a drain in a room with a fountain.
  Gases and powders don't drain.
- B: a drain in Lua: every few ticks, `floor.tick` carves the liquid in a small circle
  at each drain's place. The same result, with no material; but the world wouldn't show
  where the drains are, and other liquid (a spilled potion) would drain only there.
- C: drains under every room's low points, found by the generator. More drains, and
  nothing floods anywhere; but water in a room's pool, which design 0011 put there on
  purpose, would drain away too.

*Decided (2026-12-27):* A, as recommended.

### D5. A cast that sees through a body

- **A′ (recommended, from the maintainer's review): a filter, as Box2D's and Godot's
  queries have.** `world.cast(x0, y0, x1, y1, { mask = bits, through = id })`, the table
  optional and each field too. Every body has `category` bits, 32 of them: by default 1
  for the terrain, 2 for a body and 4 for a character; `world.set_category(id, bits)`
  changes a body's. A cell blocks if it is solid, its category shares a bit with `mask`
  (all, by default), and it isn't a cell of `through`. A mask says which kinds of thing
  stop a cast (a monster that sees through other monsters); `through` is the one thing
  a mask can't say: not me, when "me" is one of many of a kind (Godot's `exclude`).
  The categories are for queries alone for now: whether Box2D's collisions use them too
  is an open question. `world.bodies_in` can take the same filter later.
- A: a fifth argument, a body to see through, alone. The least to build, and the rough
  edge is fixed; a mask could join it later, but would change the argument into a table.
- B: a list of bodies to see through. More general, but nothing needs it yet, and a list
  is a table built on every cast.
- C: as it is: cast again past the caster's cells, in Lua. Works, and costs a few casts
  each time; the rough edge stays.

*Decided (2026-12-27):* A′. The maintainer raised category masks, which many engines'
queries have; `through` stays, since a mask can't leave out the caster alone.

### D6. Monsters and drops

- **A (recommended): a monster stops at a drop deeper than it could climb back up, unless
  what it is after is below.** Before it walks on, it casts down (D5) from the cell ahead
  of its feet; if there is no solid cell within its kind's `drop`, it stands, and in
  *searching* turns round. A kind's `drop` is the most it could climb back up in one
  jump: 14 cells for a goblin, which jumps as the player does (one tile up, not two:
  design 0011), 10 for a rat and 6 for a slime. If its
  target is lower than the drop's top, it goes. Liquid isn't ground, so a pool deeper
  than its drop counts as one.
- B: a monster may drop, but only if it can swim, or the drop ends in liquid. Closer to
  what a creature would do; more rules for each kind, for little more play.
- C: as it is. Monsters keep falling into shafts.

*Decided (2026-12-27):* A, as recommended.

## Design

**Diving** (D1, D2). `World::steer(BodyId, float throttle, bool jump, bool dive =
false)`; `Character` keeps `dive` as it keeps `jump`. In the tick, a dive while
submerged (half or more) is `stroke` the other way: an impulse down, up to the same
speed, with the shared cooldown. `world.steer(id, throttle, jump, dive)` takes four
arguments. The roguelike: Down or S at the stairs go down; elsewhere, held, they dive,
as Up, W and Space swim up. Monsters (design 0013, D4) dive to a target below them in
liquid, and swim up to one above.

**Fountains and drains** (D3, D4).
- `examples/roguelike/materials.cpp`: `drain`, solid, dense, grey (about 70, 74, 80),
  with a reaction for each liquid: `{ material = "drain", neighbour = "water",
  neighbour_becomes = "air", probability = 0.05 }`, and the same for oil and acid. Acid
  has no reaction with it.
- `rooms.lua`: the letter `_`, and drains in the two fountain rooms. `floor.lua`: a `_`
  tile is drawn as stone with a top row of drain; `floor.lint()` requires one in a room
  with an `F`.
- Each fountain in `game.floor.fountains` gets `given`, the cells it has given; it
  stops at `floor.fountain_budget`, 1,200.

**Sight** (D5).
- `struct CastFilter { std::uint32_t mask = ~0U; BodyId through = BodyId::none; };` and
  `World::cast(int x0, int y0, int x1, int y1, const CastFilter &filter = {}) const`.
- `World::set_category(BodyId, std::uint32_t)` and `category(BodyId)`; `BodyState` gets
  `category`. The defaults are constants: `category::terrain` 1, `category::body` 2,
  `category::character` 4. A body that breaks keeps its category in each piece.
- `world.cast(x0, y0, x1, y1 [, filter])`, four or five arguments; `world.set_category(id,
  bits)`; `world.body(id).category`.
- `monsters.sees` and the wall check pass `{ through = id }`; `first()` goes. The wall
  check passes `{ mask = 3 }` too: the terrain and bodies, not characters, which
  replaces its test of `world.body(hit).character`.

**Drops** (D6). Each kind gets `drop` (goblin 14, rat 10, slime 6). In `go()`, before
steering ahead: a cast from the cell ahead of its feet straight down `drop + 1` cells,
through itself; with no hit, and the target not below that cell, it doesn't go, and a
searching monster turns round.

**Tests.**
- `tests/test_characters.cpp`: a character dives to the bottom of a pool and floats up
  when it stops; diving does nothing on dry ground.
- `tests/test_scripts.cpp`: `world.steer`'s fourth argument; `world.cast` through a body
  and with a mask; `world.set_category`, and a broken body's pieces keeping it.
- The roguelike: Down dives in the first level's pool and still goes down the stairs;
  a drain takes water away and leaves stone; a fountain stops at its budget, and the
  budget survives a reload; a floor run for a long time (a few minutes of ticks) doesn't
  fill; a monster stops at a ledge, and goes down it when the player is below.

## Implementation notes

In "Implement design 0014: polish" (2026-12-27):

- **The legs held a swimmer to the bottom.** A character dived well, but didn't float
  up again: the spring of its legs, which holds it over the ground, pulled it down onto
  the pool's floor. The spring now pulls only while the character is out of liquid
  (less than half its cells beside it), as it already didn't while jumping. Flesh, 0.9
  in water, takes about 1,000 ticks to rise from a 30-cell pool's bottom.
- **The monsters' wall check had never run.** Design 0013's `go()` tested `if
  me.submerged`, a number, and in Lua 0 is true: every monster took itself to be
  swimming, so it never looked for a wall to jump. Found by writing the drop check
  beside it. It now compares the number with `monsters.swimming`, 0.5.
- **Heights are compared at the feet.** `go()` took how far the target was above it
  from the bodies' middles, so a rat, 6 cells tall, took the player, 16, as 5 cells
  above it, and jumped toward them as soon as it was near: over a pit, which is how the
  drop test first failed. `go()` now takes where the target's feet are, `m.seen` keeps
  the player's feet, and a monster jumps toward a target more than its step above it.
- **The drop check looks as far as the monster goes before it thinks again.** One
  column ahead wasn't enough: a rat, at 70 cells a second, goes about 5 cells between
  thoughts. `drop_ahead()` casts down in each column from its front to that far, and 2
  more. It runs on the ground or coming down, not rising in a jump, so that a jump onto
  a ledge isn't cut short. A stopped character's `vy` can be -0.0001, so the ground
  counts too, not only `vy >= 0`.
- **D6's "lower than the drop's top"** became: the target's feet more than the kind's
  `drop` below the monster's. A monster dives after a target whose feet are more than 4
  cells below its own.
- **The cast's filter**: `through` is a body's id, 0 for none; `mask` takes the signed
  numbers LuaJIT's `bit` library gives as well as unsigned ones. `world.cast` checks for
  4 or 5 arguments with a new helper, `bound_between`.
- **A fountain's `given`** counts the cells its spout actually added, not a circle's
  size, so a spout half in liquid doesn't use up its budget.
- **What Sonde showed.** On floor 5 (seed 1), five fountains of water reached their
  budget, 1,200 (one 1,203), within four minutes, while the floor's water held between
  3,150 and 3,275 cells; floors 1 to 5 had 24 to 104 cells of drain. The player dived
  from 341 to the pool's bottom with Down, and rose again. Four monsters set to wander
  for a minute each kept to their level. The slime didn't move: by its numbers, it is
  between drops deeper than its 6 cells, which wasn't looked into.

## Open questions

- Should Box2D's collisions use the categories too (D5), as Box2D's own filters do: a
  ghost that walks through walls, debris that doesn't hit characters?
- Breath: once a player can stay under, should they drown? A later design, with
  something worth diving for.
- A drain's 0.05: right for the two fountain rooms by reasoning, to be tuned by the
  long run in the tests.

## References

- `src/characters.cpp`: `jump` and `steer`, and the swim stroke.
- `src/bodies.cpp`: `World::cast`.
- `examples/roguelike/scripts/floor.lua`: `floor.tick`, the fountains.
- `examples/roguelike/scripts/monsters.lua`: `go`, `first`, `sees`.
- `examples/roguelike/scripts/rooms.lua`: the fountain rooms.
