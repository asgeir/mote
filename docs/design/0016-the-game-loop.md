# 0016: The game loop

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-27 |
| **Updated** | 2026-12-27 |
| **Implemented in** | "Implement design 0016: the game loop" (2026-12-27) |
| **Updated by** | [0054](0054-risk-reward-and-retiring.md) (D2: carrying the amulet up is a deed, and the run goes on) |
| **Updates** | [0011](0011-the-dungeon-floor.md) (D4: going down clears the world; floors are now kept) |
| **Related** | [0005](0005-rigid-bodies.md) (bodies and their ids), [0010](0010-state-that-survives-a-reload.md) (`keep`), [0012](0012-items-and-identification.md) (items), [0013](0013-monsters.md) (monsters) |

## Summary

The roguelike has floors, items and monsters, but nothing to play for: the player goes
down until they die. This gives it a run with an end:

- An amulet lies on the deepest floor, floor 5. Carried up to the first level, it wins
  the run (D1).
- The floors the player leaves are kept, as they were, and the stairs go up as well as
  down (D2, D3). Keeping a floor is an engine feature: the world saves its cells, bodies
  and particles under a name, and loads them again (D2). It is a new C++ and Lua API.
- A floor the player has left stands still until they come back (D4).
- Each run is a new dungeon (D6).

## Motivation

The roadmap's "Next" is a choice between a game loop and richer minds for monsters. The
game loop comes first: goal-oriented planning (design 0013, D2) needs goals to plan
for, and a run with an end gives them: the amulet, the way back up, a floor to guard.

Today:
- Going down clears the world (design 0011, D4). What the player did to a floor (a
  door cut, a pool drained, a monster left wounded, a potion spilt) is gone, and there
  is no way back to it.
- There are stairs down, never up. Floors go on for ever, each a little harder.
- Death shows "Press R to start again", and R makes the same dungeon again: the floors'
  random numbers come from the world's seed and the depth only.

A world simulated cell by cell is the point of Mote. A floor made again from its seed
would forget all of it, so a floor the player comes back to should be the floor they
left.

**Goals:**
- A run that can be won: down to the amulet, and back up with it.
- Going back up a floor finds it as it was left, to the cell: liquids, stains, bodies,
  monsters and items.
- The engine can save a world and load it again, by name, for any game, not only for
  the roguelike's floors.
- A new run makes a new dungeon; a test can still ask for a given one.
- The tests of designs 0008 to 0015 pass as they are, or change only where these
  decisions change what they check.

**Non-goals:**
- Saving a game to disk, and loading it in another process. Saved worlds live in
  memory, in this process.
- A score, a high-score table, or "bones" (NetHack's ghosts of dead players).
- A guardian for the amulet, or harder floors on the way back up.
- Monsters that follow the player up or down the stairs.
- Floors that go on while the player is away (D4 explains).

## Prior art

- **Rogue** ([Persistent level](https://nethackwiki.com/wiki/Persistent_level),
  [Rogue](https://nethackwiki.com/wiki/Rogue_(game)), NetHack Wiki). Rogue kept no
  levels. It needed none, because there were only stairs down until the player had the
  Amulet of Yendor, and only stairs up after. *Used:* the amulet, deep down, carried
  back up (D1). *Not used:* floors made afresh on the way up, which would lose what the
  player did to them.
- **NetHack** ([Persistent level](https://nethackwiki.com/wiki/Persistent_level),
  NetHack Wiki). Leaving a level writes it to a file; saving the game puts every level
  in the save. The page says the older Hack made monsters again on return, as if time
  had passed. *Used:* every floor kept, whole (D2). *Not used:* files: Mote keeps them in
  memory, a floor being about 2 MB (D2).
- **Brogue** ([Brogue](https://en.wikipedia.org/wiki/Brogue_(video_game)), Wikipedia).
  Down to floor 26 for the Amulet of Yendor, and back to the surface with it; deeper
  floors hold lumenstones, for a higher score. *Used:* the shape of the run (D1).
  *Not used, here:* the score (a non-goal), and its depth: five floors are enough to
  try the loop, and are the depths design 0011 checks.
- **Spelunky** ([Spelunky](https://en.wikipedia.org/wiki/Spelunky), Wikipedia). Levels
  are made at random, in four areas, each harder; dying sends the player back to the
  start. Design 0011 took its rooms from it. *Not used:* a descent with no way back,
  option C of D1.
- **Box2D's replay** ([Determinism](https://box2d.org/posts/2024/08/determinism/),
  [Replay](https://box2d.org/posts/2026/06/replay/), box2d.org). Box2D v3 is
  deterministic, and its data is joined by index rather than pointer, so it can be
  copied whole. Its replay records a snapshot of all its data, then the calls made
  after it; a part of the world can't be snapshotted. *Watched:* it is newer than the
  Box2D 3.2 that Mote uses, and doesn't offer a snapshot to load into a live world. Mote
  rebuilds its bodies from its own state instead (D2), as it already does when a body
  breaks.
- **Noita** ([Mirror World](https://noita.wiki.gg/wiki/Mirror_World), Noita Wiki).
  Noita streams chunks of its world in and out round the player. *Not used:* one floor
  is in play at a time here; the others are kept whole.

## Decisions

### D1. What the player plays for

- **A (recommended): an amulet on floor 5, carried up to the first level.** Floor 5 has
  no stairs down; the amulet lies where they would be. Back on the first level with it
  in the pack, the player has won. The way back up is half the run, through floors the
  player has already changed, which is where a world kept cell by cell shows.
- B: reach floor 5. Shorter, and needs no stairs up, but floors needn't be kept, and
  the way down is the whole game.
- C: no end: as deep as the player can get, the depth as their score. What the game
  does now, with a number on it.

*Decided (2026-12-27):* A, as recommended.

### D2. How a floor is kept

- **A (recommended): the engine saves the world and loads it, by name.** `World::save`
  copies the grid, the bodies (cells, position, angle, velocities, their ids, what kind
  of body: a character, its category), and the particles in flight, into a
  `World::Saved`, a value the caller owns. `World::load` clears the world and puts it
  all back. Bodies keep their ids, so the game's tables keyed by them (monsters,
  bottles) still match; the next new id is never one a saved body has. Box2D's bodies
  are made again from Mote's state, as when a body breaks, so contacts start afresh.
  In Lua, the saves are kept by name for the script, outside its state, so they last
  through a reload: `world.save(name)`, `world.load(name)` (false if there is none) and
  `world.forget(name)`. A floor of 640 × 384 cells is about 2 MB; five floors, 10 MB.
- B: made again from the seed, as Rogue did, with Lua recording what changed: items
  taken, monsters killed. No engine change, but the cells (a pool drained, a door cut,
  oil spilt, a stain on the wall) come back as they were.
- C: each floor a `World` of its own, kept by the game. The loop owns one world, and
  scripts can't make one (design 0011, D4, option C); the HUD, Sonde's objects and the
  scripts would all need to learn which is in play.

*Decided (2026-12-27):* A, as recommended.

### D3. The stairs up

- **A (recommended): an archway where the player comes in, and Up or W climbs it.** Each
  floor's start gets an archway like the stairs down. Standing in it, Up or W goes up,
  where elsewhere they jump; Space still jumps. Going up, the player comes out at the
  floor's stairs down; going down, at its archway up. The first level's stairs down
  are where they come out on it. This is how Down at the stairs down already works:
  there it goes down, where elsewhere it dives (design 0014, D2).
- B: a key of its own, NetHack's `<`. Nothing to share, but one more key, and Shift
  with another key isn't something Sonde's `input_keys` can hold (design 0014's
  non-goal).
- C: up through a hole in the ceiling, jumping into it. Natural in a side view, but the
  player would go up by accident, and the room above has to be over the hole.

*Decided (2026-12-27):* A, as recommended.

### D4. Time on a floor the player has left

- **A (recommended): it stands still.** A floor is saved as the player leaves it and
  loaded as it was: a bottle in the air is still in the air, and a fire still burning.
  Nothing runs while it is saved; it costs nothing, and the same run plays the same way.
- B: run it on for the time the player was away, up to some limit, when it is loaded.
  Fires burn out and liquids settle, as they would have; but a long time away would
  stall the game, and monsters would move with no one to see.
- C: run only the liquids and fires on, not the monsters. Halfway to B's cost, with a
  line drawn through the simulation that a player can't see.

*Decided (2026-12-27):* A, as recommended.

### D5. The amulet

- **A (recommended): an item, a class of its own.** `{ class = "amulet" }`, a small gold
  body lying where floor 5's stairs would be, picked up with G like any item. Using it
  (E) says what it is; throwing it (Q) throws it, as any item, and it can be picked up
  again. It is always known: there is one, and its name is its kind.
- B: worn, not carried: picked up into a slot of its own, and never in the pack. Safer
  for the player, but a rule no other item has.
- C: not an item, a place: reaching floor 5's last room wins. That is D1's B again.

*Decided (2026-12-27):* A, as recommended.

### D6. A new run

- **A (recommended): each run a new dungeon.** The run's number is kept in `keep.game`,
  starting at 1, and goes into the floors' random numbers with the world's seed and the
  depth. R, after death or a win, forgets every saved floor and starts run n + 1. The
  first run of a seed is the same each time, so the tests can play it.
- B: the same dungeon each run, as now, until the game is started with another seed. A
  player who dies on floor 3 knows floor 3 the next time.
- C: a seed of the time of day. Every run new, but not one a test or a bug report can
  ask for again.

*Decided (2026-12-27):* A, as recommended.

## Design

The run, with the recommendations:

1. The game starts on the first level, floor 0, run 1.
2. At the stairs down, Down or S saves the floor as `floor <n>` and goes down. If
   `floor <n + 1>` is saved, it is loaded, and the player comes out at its archway up;
   if not, it is made, with the run's random numbers, as design 0011 makes it.
3. At an archway up, Up or W saves the floor and loads `floor <n − 1>`; the player
   comes out at its stairs down.
4. Floor 5 has no stairs down. The amulet lies where they would be.
5. On the first level, with the amulet in the pack, the HUD says the run is won, and
   how many ticks it took. R starts the next run.
6. Dead, R starts the next run too. Either way, every saved floor is forgotten.

**The player across a load.** The player is a body in the world, so they are saved with
the floor they leave. Going between floors, the game takes the player's state (health,
stains, pack: all in `keep.game` already), removes their body before saving, and spawns
it again on the floor it comes to. So a saved floor never holds the player.

**The engine.**

```cpp
class World {
public:
    /// The whole world, as it is: its grid, its bodies and their ids, and its particles.
    class Saved;
    Saved save() const;
    /// Clears the world and puts back what `saved` holds. The tick count goes on.
    void load(const Saved &saved);
};
```

`Saved` is movable and copyable, and opaque. A body's id is never given again: the next
id isn't saved or loaded. In Lua, `world.save(name)`, `world.load(name)`, and
`world.forget(name)`; the saves belong to the scripts' host, so a reload keeps them, as
it keeps `keep`.

**Sonde.** `world_debug` gains the names of the saved worlds, and their sizes.

## Implementation notes

In "Implement design 0016: the game loop" (2026-12-27):

- **The saved world.** `World::Saved` holds a shared pointer to data that never
  changes, so a copy is cheap. It holds the grid as it is, bodies' cells in it
  included, and each chunk's awake rectangles. A body is made again in its own slot,
  which its cells in the grid name: `create_body` takes the slot it wants, and
  `spawn_character`'s capsule and mover joint became `make_character`, which the load
  calls too. A character's pogo joint isn't saved: the character makes it afresh each
  tick anyway.
- **Box2D's contacts start afresh.** Back on the first level, its crate, at rest when
  it was saved, had moved 0.0002 cells. The test checks it is within half a cell.
- **How big, and how fast.** Through Sonde, `world_debug`'s `saved` showed "floor 0
  (1974248 bytes, 2 bodies), floor 1 (1978868 bytes, 7 bodies)". A save of a world of
  that size took 0.78 ms, and a load 0.42 ms, in the `ci` preset's Debug build.
- **Only the scripts' saves are listed.** `world_debug` reads the saves the scripts'
  host keeps; a `World::Saved` that C++ code keeps isn't one of them.
- **What of a floor lives in Lua.** Its `floor` table, stairs, way up, door, and its
  bottles, scrolls, amulet and monsters by id, kept in `game.floors` by depth, in
  `keep`. The player's body is removed before the floor is saved, and made again where
  they come out.
- **The run's seed** is the world's seed plus (run − 1) × 1000003, so run 1 is the
  dungeon each seed always made, and the tests of designs 0011 to 0015 play it as
  before. The items' appearances and a scroll of teleportation's places use it too.
- **The amulet** is "the amulet", of gold (density 19.3), which nothing eats or
  burns: acid eats stone and wood only. It sinks, and lies at a pool's bottom, where a
  diving player can reach it (design 0014).
- **The tests put the player at the stairs** with Lua, as design 0011's tests moved the
  stairs to the player: walking a floor is the monsters' and the floor checks' work.

In "Implement design 0028: liquids that settle" (2026-12-28):

- **A load gives a body back to within a rounding step, not exactly.** Box2D 3.2 moves a
  body's centre of mass and derives its origin from it (`solver.c`); the save keeps the
  origin, and a body made there works its centre out again (`body.c`), which can come
  out a rounding step away: a floating box saved at x 55.999996 loaded at 56.0. Box2D has
  no public call to set a centre, so a loaded world can drift, by that much, from one
  that wasn't saved. The test "a loaded world has the cells, bodies and ids it was saved
  with" had compared the centres exactly and passed by luck; it now allows 1e-4 of a
  cell, and still checks the cells, angle and mass exactly.

## Open questions

- Should monsters near the stairs follow the player, as in NetHack? A later design,
  with richer minds.
- Should the way up be harder, with more monsters or a guardian, as many roguelikes
  have? Worth trying once the loop is played.
- Saving to disk, and a game that can be closed and opened again: the `Saved` value is
  the start of it, but files, versions and a format are a design of their own.
- A body that leaves the world is destroyed (design 0005). The floors are walled, so
  the amulet can't leave one; a floor that wasn't would need the amulet kept another
  way.

## References

- `examples/roguelike/scripts/main.lua`: `descend`, `on_start`, `fresh`, and R.
- `examples/roguelike/scripts/floor.lua`: `floor.make`, the stairs and the start.
- `examples/roguelike/scripts/items.lua`: the classes of item.
- `src/world.cpp`, `src/bodies.cpp`: `World::clear`, bodies and their ids.
- `src/keep.cpp`, `src/scripts.cpp`: `keep`, and what a reload keeps.
- `src/lua_world.cpp`: the `world` table in Lua.
