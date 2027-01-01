# 0068: A clock that lasts across sessions

| | |
|---|---|
| **Status** | Implemented |
| **Implemented in** | "Implement design 0068: a clock that lasts across sessions" (2027-01-01) |
| **Created** | 2027-01-01 |
| **Updated** | 2027-01-01 |
| **Updates** | [0048](0048-places-in-the-engine.md) (D1: the tick and the next body's id go on across sessions, not only within one), [0046](0046-saving-to-disk.md) (D4: a world's file gains a section) |
| **Related** | [0049](0049-the-world-map-and-travel.md) (the roguelike's places) |

## Summary

A world's tick, and the id its next body gets, go on within a session but start again in
a new one, because a world's file keeps neither as something to go on from. So a game
that keeps a tick or a body's id in its data finds, after a restart, ticks in the future
and ids handed out again. This design makes both go on across sessions: reading a
world's file moves the tick forward to the file's, never back, and the next body's id
likewise, from a new section of the file. Games go on using `world.tick()` and body ids
as they do.

## Motivation

The whole-engine review found this in the roguelike (2027-01-01). Traced in the code on
`main` at "Fix eight roguelike defects found in review" (2027-01-01):

- **The tick.** A new process starts its tick at 0 (`src/world/world_impl.h`, `tick =
  0`). `saves.read_world` loads a world's file and leaves the tick as it is
  (`Scripts::read_world_file`: "the seed and the tick go on", design 0048, D1), though
  the file holds the tick it was written at (`encode_world` writes `m_world.tick()`, and
  `decode_save` reads it into `SaveData::tick`). Within a session that is right: the
  tick only grows. Across sessions it goes back to 0.
- **What that breaks.** The roguelike's creatures keep absolute ticks: `bite_at`,
  `aim_at`, `calm_at`, `wander_until`, `wait_until` and `deadline` in `creatures.lua`,
  and `mana_tick` in `monsters.lua`; `main.lua` keeps `game.started` and `game.fought`.
  They are saved with each place. After a restart every one is in the future:
  - A rat that bit at tick 108 000 (30 minutes of play) waits until the new session
    reaches about 108 060 to bite again, and `biting` returns nothing until then, so it
    stands beside the player for half an hour.
  - A shaman's mana is `(now - mana_tick) * fill`, so it is about -9000, and it can't
    cast for as long.
  - Wanders, waits and searches last as long too.
- **Body ids.** `World::load` sets the next body's id to one past the highest id it
  loads (`src/world/saved.cpp`: `next_id = max(next_id, saved_body.id + 1)`), and the
  next id itself is not saved. Design 0048, D1 decided that "an id is never given twice,
  in any place", and within a session it isn't, as `World::clear` and `World::load` keep
  it. In a new session the ids of bodies removed before the save are given again. The
  roguelike keeps ids in its data: a creature's grudges are keyed by id, and a
  follower's `leader`. A grudge against a shaman that died, added after it died, would
  fall on whatever new creature gets its id after a restart. The review found this
  plausible, not seen.
- **What the engine already does for the others.** A world's file keeps the next
  light's, trigger's and effect's ids, and `World::load` takes the larger of each
  (`next_light`, `next_trigger`, `next_effect` in `saved.cpp`). Bodies are the one kind
  left out.

This is also a rough edge by the rule "Use Mote on Mote": a game that saves its world in
files can't carry the tick across sessions.

Non-goals:

- **Whole saves** (`saves.write`, `saves.read`: design 0046) already restore the tick and
  the seed with the world. They are unchanged.
- **The game's own clock of minutes and days** (`index.clock` in the roguelike). It is
  the game's, and already saved with its index.
- **Platform-independent maths and how far a save is trusted** are the review's other
  two items for designs, and separate.

## Prior art

- **Factorio** ([LuaGameScript](https://lua-api.factorio.com/latest/classes/LuaGameScript.html),
  read 2027-01-01): `game.tick` is the "current map tick", and `ticks_played` counts the
  ticks "since this game was created". A map's tick is the map's, not the process's.
  *Used*: the tick belongs to the world, and goes on with it. The page doesn't say in
  so many words that the tick is kept in a save.
- **Minecraft** ([Java Edition level
  format](https://minecraft.wiki/w/Java_Edition_level_format), [Entity
  format](https://minecraft.wiki/w/Entity_format), read 2027-01-01): `level.dat` keeps
  `Time`, "the number of ticks since the start of the level". An entity's timers are
  counts of ticks left: `PortalCooldown`, `HurtTime` and `Fire` are each a "remaining
  tick count". *Used* for D1: a level's tick goes on across sessions. *Not used* as the
  answer: timers counted down, option C of D1, which would ask every game to keep its
  timers that way.
- **Godot** ([Time](https://docs.godotengine.org/en/stable/classes/class_time.html),
  read 2027-01-01): `Time.get_ticks_msec()` is the time "since the engine started": a
  process's clock, which a game that saves keeps its own time beside. *Not suitable*:
  it is what Mote's tick is across sessions today, and the cause.
- **Mote's own next ids** for lights, triggers and effects, saved with a world and taken
  as the larger on a load (design 0039, D6; design 0040, D7). *Used* for D2.

## Decisions

### D1. How the tick goes on across sessions

- **A (recommended): reading a world's file moves the tick forward to the file's, never
  back.** `saves.read_world` sets the tick to the larger of the tick now and the tick the
  file was written at. Within a session nothing changes, since every file was written
  at a tick no later than now. In a new session, the first file a game reads brings the
  tick back to where it was. Games go on using `world.tick()`, and the roguelike needs no
  change: its `on_quit` writes the place the party is in, with the index, and that is
  the place it reads first at the next start. The cost: a game that keeps ticks in its
  own data files (`saves.write_data`) and reads a world's file older than them finds
  them in the future, as today. The guide says so.
- B: the game keeps a clock of its own, a count of ticks saved with its data. The
  roguelike would count ticks in `on_tick` into its index and stamp its records with
  that. It works with no engine change, but each game has to find the problem and do
  the same, and `world.tick()` stays a trap for any timer that is saved.
- C: timers counted down, as Minecraft's are: each record keeps the ticks left, and
  each tick takes one off. Nothing absolute is saved, so nothing goes stale. But every
  timer in every game has to be written that way, and counting down a creature's
  timers each tick costs what comparing with `world.tick()` doesn't.
- D: `world.set_tick(t)`, forward only, for the game to call with a tick it kept. The
  most general, but every game that saves in files has to remember to call it, and to
  keep the tick, which A does for it.

*Decided (2027-01-01):* A, as recommended.

### D2. How body ids go on across sessions

- **A (recommended): a world's file keeps the next body's id, and reading it takes the
  larger,** as it does for lights, triggers and effects. Within a session nothing
  changes. In a new session, reading a file brings the next id past every id given
  before that file was written, removed bodies' included. The same limit as D1, A: a
  game that reads an older file first may hand out ids its data still names.
- B: leave the engine, and have the game forget every id when its body goes: clear
  grudges and leaders in `creatures.die`, and refuse a grudge against a dead creature.
  The roguelike should do that anyway, but each game has to find every place it keeps
  an id, and one missed is a bug that shows only after a restart.
- C: ids from a wider space, such as a session number in the high bits. Never reused,
  with nothing saved, but ids grow large, and every id a game shows or logs gets
  harder to read.

*Decided (2027-01-01):* A, as recommended.

### D3. Where the next body's id goes in the file

Only if D2 is A. Design 0046, D5 refuses a file of another format version, and nothing
is migrated before 1.0.

- **A (recommended): a new section, `NEXT`, after `WRLD`, in format 1.** It holds the
  next body's id. A file without it, every file written before this, is read as today:
  the next id one past the highest loaded. No saves are lost. An older engine refuses a
  file with it, naming the section ("a section NEXT this Mote doesn't know"), which is
  right: that engine would reuse ids. A sectioned format was chosen for this (design
  0046, D4).
- B: add it to `WRLD` and make the format 2. Every save written so far, the
  maintainer's roguelike worlds among them, is refused.
- C: add it to `WRLD`, make the format 2, and read format 1 too, with today's rule.
  No saves lost, but it is a migration, which design 0046, D5 put off until after 1.0,
  and C++ for two formats.

*Decided (2027-01-01):* A, as recommended.

## Design

Assuming the recommendations:

- **The tick.** `Scripts::read_world_file` sets the clock to the world's seed (unchanged)
  and to `max(tick now, the file's tick)`. `saves.read_world`'s entry in the scripting
  guide says so: the tick goes on, and comes back to where it was when a file from
  before a restart is read.
- **Body ids.** `WorldAccess` gains the next body's id, as it has the next trigger's. A
  world's file gains a `NEXT` section after `WRLD`, holding it. `decode_save` reads it
  when there is one; `Scripts::read_world_file` then takes the larger of it and the
  next id `World::load` left. A whole save (`WRLD` with `SAVD`s) writes it too, for its
  main world.
- **The roguelike** needs no change for the tick. Separately from this design, its
  creatures should forget the ids of the dead (D2, B) as good practice, since an id
  reused within a session is impossible but a grudge against the dead is still
  wrong.
- **Tests**:
  - A world's file written at tick 500, read by a fresh `Simulation` whose tick is 0:
    the tick is 500. Read again when the tick is 900: it stays 900.
  - A body made and removed before a write: in a fresh `Simulation`, the next body made
    after the read has a new id.
  - A file without `NEXT` is read as before.
  - In the roguelike, a rat's `bite_at` after a quit and a start is within
    `creatures.bite_every` of the tick.

## Alternatives considered

- **Saving the tick in the index** (the roguelike's `.data` file): it is D1, B by
  another name.
- **Making the engine keep one tick for a saves folder**, in a file of its own: it would
  need no game to read a world first, but a folder isn't a world, and whole saves
  already carry their own tick.

## Implementation notes

"Implement design 0068: a clock that lasts across sessions" (2027-01-01):

- `NEXT` follows `WRLD` in a whole save too, before the `SAVD` sections, for the main
  world; a saved world in memory (`world.save`) has no id of its own to keep, since the
  world's next id only grows within a session. `decode_save` refuses a `NEXT` before
  `WRLD`.
- The test of a damaged world's file flipped a byte 10 from the file's end, which is now
  in `NEXT`'s length, and read as "the bytes end early". It flips one 17 bytes earlier,
  in the world, as before.
- The roguelike's test sets a rat's `bite_at` by hand, 60 ticks ahead, rather than
  having it bite, which would need the player beside it at the quit.

## Open questions

- Should `saves.read_world` return the tick it read, or the file's tick be in its info,
  for a game that wants to know how long a place was left? Nothing needs it yet.

## References

- The whole-engine review's roguelike findings 1 and 4 (2027-01-01).
- [0046](0046-saving-to-disk.md), D4 and D5; [0048](0048-places-in-the-engine.md), D1.
