# 0056: Bodies made inside terrain

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-31 |
| **Updated** | 2026-12-31 |
| **Implemented in** | "Implement design 0056: bodies made inside terrain" (2026-12-31) |
| **Updates** | [0005](0005-rigid-bodies.md) (`spawn_body`, `spawn_box`), [0008](0008-the-player.md) (`spawn_character`) |
| **Related** | [0055](0055-equipment.md) (where it was found) |

## Summary

A body or a character made where solid terrain is sinks into it out of sight, and
nothing says so. Trying design 0055 through Sonde, the roguelike's goblin chief was made
inside a wall and sank through 24 cells of brick, and the dagger it dropped lay inside
the brick, out of reach (docs/rough-edges.md). This design makes the engine move what it
makes to the nearest place where it fits, and refuse it when there is none near.

- **Moved to the nearest place where it fits** (D1).
- **"In terrain" is any of its cells on a solid or powder cell** of the world (D2).
- **The nearest place within 32 cells, up first** among those as near (D3).
- **None within reach: it isn't made,** and the call returns none, as it does for a body
  with no cells (D4).

## Motivation

What happens now depends on luck, and none of it is what the game asked for:

- A body's cells aren't stamped where a solid already is (design 0005, D6), so a body
  inside rock isn't drawn, and `world.bodies_in` and `world.body_at`, which look at the
  grid, don't find it.
- The terrain's collision is Box2D chains, one-sided loops round the solid and powder
  cells (design 0005, D5). A shape inside a loop meets nothing. In the roguelike, the
  chief fell through the brick to the world's floor; in the sandbox, a box of wood made
  inside a disc of stone sank 5 cells and went to sleep there, and a push didn't move it.

The game can't easily avoid it. It places things by marks and by where a creature died,
and the ground there may be rough. A spawn that quietly loses what it made is the kind
of fault a reviewer can't see.

How it was shown, in the sandbox through Sonde:

```
world_debug.spawn_circle(300, 120, 24, "stone")
world_debug.spawn_box(297, 117, 6, 6, "wood")      -> 1
world.body_at(300, 120)                            -> 0, the cell is stone
after 120 ticks: body 1 at 300.0, 125.0, asleep; world.bodies_in finds nothing
```

### Goals

- What is made is where it can be seen, touched and found.
- A caller that asked for a place in rock learns where its body went, or that it wasn't
  made.

### Non-goals

- A body pushed into rock later, or rock made over a body (`fill_rect`, a reaction).
  Neither has been seen; each would need its own answer.
- A query for free space (Open questions).

## Prior art

- **Unreal Engine's `SpawnActorCollisionHandlingMethod`**
  ([Unreal Python API](https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/SpawnActorCollisionHandlingMethod)):
  a spawn names what to do when the new actor would be inside blocking collision.
  Always spawn there; find a nearby place where it fits but spawn anyway if none is
  found; find one but don't spawn without it; or don't spawn. The page doesn't say how
  it searches. *Used:* D1 and D4 are its third choice, as the engine's only behaviour.
  *Not used:* a choice per call, D1, C.
- **Box2D v3's chains** ([Box2D: Collision](https://box2d.org/documentation/md_collision.html)):
  a chain's segments collide on one side only, the right of each segment from its first
  point. The page says nothing of a shape that starts inside a loop. *Explains* the
  falling: a body inside the terrain's loops has nothing to meet.
- **Godot's `PhysicsDirectSpaceState2D`**
  ([Godot docs](https://docs.godotengine.org/en/stable/classes/class_physicsdirectspacestate2d.html)):
  `intersect_shape` lists the shapes a shape overlaps, and `get_rest_info` the nearest;
  the game asks before it places. *Not used now:* a query is an open question; the
  engine answering at the spawn covers every caller at once.

## Decisions

### D1. What a spawn in terrain does

- **A (recommended): moves what it makes to the nearest place where it fits.** The game
  asked for a body near there, and on rough ground "near" is what it means: an item on
  a bumpy floor, a creature by a wall. The body, or the character, is made there instead,
  and its id says where (`world.body(id)`, `world.character(id)`).
- B: refuses it, returning none. Simple and plain; but every caller then has to find a
  free place itself, and few will, so a drop on rough ground would just vanish.
- C: a choice per call, as Unreal's. The most flexible; four ways for each spawn, when no
  caller has wanted anything but A.
- D: makes it as now, and logs a warning. Says what happened, but the body is still lost.

*Decided (2026-12-31):* A, as recommended.

### D2. What counts as in terrain

- **A (recommended): any of its cells on a solid or powder cell of the world,** not
  another body's. Those are the cells the terrain's chains go round (design 0005, D5),
  and a cell on one isn't stamped, so the body shows with a hole. A character's cells are
  its capsule's and legs' (design 0008), not its figure's, which is drawn over them.
  Liquid and gas are pushed aside as now (design 0005, D6).
- B: more than half its cells. Lets a body sit a little in the ground; but it is drawn
  with holes, and half in rock can still be inside a loop.
- C: its centre. Cheapest; but a body's edge in rock is still lost to the grid.

*Decided (2026-12-31):* A, as recommended.

### D3. Where it looks, and how far

- **A (recommended): the nearest place, by distance in whole cells, up first among those
  as near, then left, right and down; within 32 cells.** Something made in a floor
  belongs on it, so up wins a tie; a chief in a wall belongs in the room beside it,
  which is nearer than the top of the wall. 32 cells is half a chunk: wider than any
  floor or wall the roguelike makes by a spawn point, small enough to check quickly (a
  body's cells, at about 3,300 offsets at most).
- B: straight up only, as far as it takes. Simple, and right for floors; but a body in a
  wall goes up through it to the top, wherever that is.
- C: anywhere, the nearest however far. Never refuses; but something made deep in rock
  could come out in another room, or on the surface.

*Decided (2026-12-31):* A, as recommended.

### D4. When there is no room near

- **A (recommended): it isn't made, and the call returns none,** as a body with no cells
  does: 0 in Lua, an empty `BodyId` in C++. The roguelike's item spawns check for it
  already; its character spawns, the player and creatures, are at marks it checked,
  and will check too.
- B: made where asked, as now. Never fails a caller; but the body is lost as before.
- C: throws. Loud; but a spawn's place often comes from the world, and a script error
  for rough ground is too much.

*Decided (2026-12-31):* A, as recommended.

## Design

As recommended.

`World::Impl::place(cells, box)`, used by `spawn_body`, `spawn_box`, `spawn_ball` and
`spawn_character`: given what the body's cells are, in its box at the place asked,

1. If none of its cells is on a solid or powder cell of the world, the place stands.
2. Otherwise, the offsets within 32 cells are tried in order of their distance, rounded
   to whole cells, up first among those as near, then left, right and down; the first
   where none is returns that offset.
3. If none does, the spawn returns none.

The world's cells outside it count as solid, as its walls are. For a character, the
cells are its capsule's and legs', which `capsule_cells` gives (design 0055). The check
reads the grid only, before Box2D has the body; the bodies already there aren't counted.

`world.h`'s `spawn_*` say so: "If its cells would be on solid or powder terrain, it is
made at the nearest place within 32 cells where they aren't, up first; with none, it
isn't made, and this returns none." The scripting guide says it once for all spawns.
The roguelike's `spawn_player` and `creatures.spawn` handle none: a creature not made is
skipped; the player, at a mark the floor's generator checked, is made where they are
asked, so a none there is an error worth seeing.

## Alternatives considered

- **Pushing bodies out after they are made,** by a step that finds bodies in rock each
  tick. Covers bodies pushed in later as well; but it costs a check of every body every
  tick, for a case seen only at the spawn.
- **Two-sided terrain,** polygons rather than one-sided chains, so a body inside is
  pushed out by Box2D. Design 0005, D5 chose chains to stop bodies catching on seams.

## Open questions

- A query, `world.fits(x, y, rows)`, for a game that wants to choose its own place.
- Bodies pushed into rock later, or rock made over them (Non-goals).

## References

- `src/bodies/bodies.cpp`: `World::Impl::stamp`, which skips a cell over a solid, and
  the terrain's chains.
- `src/bodies/characters.cpp`: `World::Impl::spawn_character` and `capsule_cells`.
- `include/mote/world.h`: `spawn_body`, `spawn_box`, `spawn_ball`, `spawn_character`.
- docs/rough-edges.md: the entry of 2026-12-31 this design answers.

## Implementation notes

All in "Implement design 0056: bodies made inside terrain" (2026-12-31).

- **Nearest by exact distance.** D3 said nearest "by distance in whole cells", up first
  among those as near. Rounded, a step 9 cells left and 1 up (9.06) tied with 9 left,
  and went first, as up: a box in a wall's face came out a cell higher than it needed.
  The offsets are sorted by exact distance, and among those exactly as near: up, then
  straight left, straight right, then down. A diagonal step down counts as down: sorted
  as left, it had put the player, made under a low ceiling on a kept floor, a cell to
  the side of where they stood. Within 32 cells is within a radius of 32.
- **A character's legs count,** as D2 says. Characters stand with their legs in bumps of
  the floor, up to their step. Made at such a place, one is lifted clear of the bump
  and drops onto it. The roguelike's test of a scroll of teleportation allows for that:
  the reader is at one of the floor's safe places, or up to a step above it.
- **Doors.** The roguelike's floors scatter small bumps of stone where rock meets the
  air, doorways included, and a door is 23 cells tall in a 24-cell doorway. A bump in
  one moved its door 4 cells out of it. The floor now clears a door's frame before
  making the door.
- **Kept floors.** An item lying on a bumpy floor can overlap it by a rounded cell. Made
  again where it lay when the floor is come back to, it is lifted that cell.
- **Callers that weren't ready for none.** The roguelike's `creatures.spawn` returns nil
  for a creature not made; monsters, the chief and the player's followers are skipped
  then. `spawn_player` asserts, since the player is always put at a place to stand.
- **Tests.** The engine's test of the world's edges made a box wholly outside the world
  to check that such a body is removed. That spawn is now refused, so the test checks
  the refusal; the removal itself stays, for a body Box2D carries out, but no test
  reaches it. The roguelike's torch test made the player on the lying torch while it
  still slid, and caught it by landing on it. It now waits for the torch to lie still,
  and makes the player beside it. Another test made a monster at a place in rock, and
  now clears a room for it first.
- **Tried** in the sandbox through Sonde: `world_debug` `spawn_circle(300, 120, 24,
  "stone")`, then `spawn_box(297, 117, 6, 6, "wood")`, made the box on top of the disc,
  at 296.5, 93.9; `world.body_at(296, 93)` gave its id, and it was still there 100
  ticks later. A box asked for 60 cells deep in a larger disc wasn't made: `spawn_box`
  returned 0.
