# 0062: Small fixes to the scripting API

| | |
|---|---|
| **Status** | Implemented |
| **Implemented in** | "Implement design 0062: small fixes to the scripting API" (2026-12-31) |
| **Created** | 2026-12-31 |
| **Updated** | 2026-12-31 |
| **Updates** | [0040](0040-effects.md) (D1: effect events), [0042](0042-a-background-layer.md) and [0048](0048-places-in-the-engine.md) (D2: what `world.clear` keeps), [0008](0008-the-player.md) (D3: a character's place) |
| **Related** | [0057](0057-magic.md) (who cast a spell), [0050](0050-settlements.md) (the settlements' skies), [0049](0049-the-world-map-and-travel.md) (the player put back where they stood) |

## Summary

Three rough edges, each a small change to the API, and each one the roguelike works
around today:

- **An effect's events say who played it** (D1): `e.by` in `on_effect`, so the roguelike
  no longer keeps its own map from each spell's effect to its caster.
- **A new place starts with no backdrops** (D2): `world.clear(chunks_x, chunks_y)` clears
  them, and `world.clear()`, a new level of the same place, keeps them.
- **A character says where to put it back** (D3): `world.character(id)` gives the cell
  under the middle of its feet, which `world.spawn_character` takes as it is.

## Motivation

From `docs/rough-edges.md`, each checked against `main` on 2026-12-31:

- **"An effect's events don't say who played it."** `world.play(name, x, y, { by = id
  })` takes the caster, and the engine keeps it with the effect (`Effect::by`) and with
  each projectile, but `EffectEvent` has no `by`. The roguelike keeps `keep.casts`, from
  an effect's id to its caster, filled in `main.lua` and `creatures.lua` when a spell is
  cast, read on each hit and emptied on the effect's `"end"`.
- **"A new place keeps the last place's backdrops."** `world.clear(chunks_x,
  chunks_y)` makes "a new place of its own size", but keeps the backdrops, so a dungeon
  floor made after a settlement had the settlement's sky. `main.lua` calls
  `world.set_backdrops({})` in three places to clear them.
- **"`world.spawn_character` refuses a character's own position."** `world.character`
  gives `x` and `y`, the centre of mass, as fractions; `spawn_character` takes whole
  numbers, the middle of the feet, and threw `x must be a whole number`. The roguelike's
  `spawn_player` rounds. Looking closer, rounding hides a second mismatch: when an
  adventurer's run ends, `spawn_player(me.x, me.y)` puts the new one's feet where the
  last one's centre was, about 8 cells into the ground, and it stands up only because a
  character made in terrain is moved to where it fits (design 0056).

## Prior art

- **Mote's own events**: `on_trigger`'s `e.body`, and `on_animation`'s `e.body`, name
  the body concerned; Box2D's contact events name both shapes. *Used* for D1: an event
  names who is involved, rather than the game remembering it.
- **Design 0042, D9**: the backdrops are the world's, "so a saved level brings its sky
  back"; `World::clear()` keeps them, with a comment naming D9. **Design 0048, D1**:
  `world.clear(chunks_x, chunks_y)` clears the world to a place's new size, and
  "everything the scripts defined stays", the settings among them. Neither says which
  the backdrops are: a setting, kept, or part of the place, cleared. *Used* for D2: the
  guide calls `world.clear()` "for a new level" and the sized one "for a new place of
  its own size", and the backdrops follow that meaning.
- **A saved world keeps its backdrops** (`src/world/saved.cpp`): reading a place back
  brings its own. *Used* for D2: only a place made anew is affected.
- **`CharacterState`'s capsule box** (design 0059): `left`, `top`, `width` and `height`
  in C++. *Used* for D3: the feet's cell comes from it.
- **Godot's and Unity's character controllers** give a position and leave the feet to
  the game. *Not suitable*: Mote's characters are made by their feet, so the feet are
  what a game needs back.

## Decisions

### D1. Who played an effect

- **A (recommended): `by` on every effect event.** `EffectEvent` gains `BodyId by`, and
  `on_effect`'s table `e.by`: the body `world.play` was given as `by`, or 0. On hits,
  signals and the end alike, as the effect has one player. The roguelike drops
  `keep.casts`.
- B: `by` on hits only. The case that needs it now, but a signal's effect is played by
  someone too, and a game would ask again.
- C: as now: a game keeps its own map. Works, but each game writes it, and must empty it
  on `"end"` or leak.

*Decided (2026-12-31):* A, as recommended.

### D2. What `world.clear` keeps

- **A (recommended): `world.clear(chunks_x, chunks_y)` clears the backdrops; `world.clear()`
  keeps them.** A new place starts bare, as its cells do; a new level of the same place
  keeps its sky. The C++ `World::clear(int, int)` does the same. The roguelike drops its
  three `world.set_backdrops({})`.
- B: both clear them. Simpler to say, but a game that makes levels of one place sets its
  backdrops again each time, as the roguelike does now the other way round.
- C: as now, and the guide says so more loudly. The rough edge's case would happen to
  the next game too.

*Decided (2026-12-31):* A, as recommended.

### D3. Putting a character back where it stood

- **A (recommended): `world.character(id)` gives `feet_x` and `feet_y`,** the cell
  `world.spawn_character` would take to put it there: the middle of its feet, rounded to
  the nearest cell. `spawn_character` stays as it is, taking whole cells. The
  roguelike's `spawn_player` takes the feet and no longer rounds.
- B: `spawn_character` rounds any number it is given. Settles the error, but not the
  mismatch: given `x` and `y`, the centre, it still puts the feet there.
- C: both. Rounding then only hides a fraction a game meant, and the feet are what it
  should give.

*Decided (2026-12-31):* A, as recommended.

## Design

**Effect events.** `EffectEvent` (`include/mote/effects.h`) gains:

```cpp
BodyId by = BodyId::none; ///< Who played the effect: world.play's `by`, or none.
```

`World::Impl` fills it where it makes each event (`src/world/effects.cpp`), from the
effect's `by`. `Scripts::on_effect` sets `e.by` on every event, 0 for none.

**Clearing.** `World::clear(int chunks_x, int chunks_y)` (`src/world/world.cpp`) clears
the backdrops, as `set_backdrops({})` does; `World::clear()` keeps them, as now. A world
read from a save still brings its own.

**A character's feet.** `CharacterState` gains `feet_x` and `feet_y`, whole numbers:
the cell under the middle of its feet, from its box, `left + width / 2` and `top +
height`, each rounded. `world.character(id)`'s table gives both. `spawn_character(x, y,
def)` with them makes the character with its box where it was.

**The roguelike** uses each: `on_effect` reads `e.by` in place of `keep.casts`, which
goes; the three `world.set_backdrops({})` go; `spawn_player` is given `me.feet_x,
me.feet_y`, and its rounding goes.

**Tests:** an effect played with `by` gives it on its hit and end, and one without gives
0; a world cleared to a new size has no backdrops, and one cleared at its size keeps
them; a character made, stepped to rest, read and made again at its feet has its box
where the first one's was.

**Docs:** `scripting.md`'s `on_effect`, `world.clear` and `world.character` rows; the
changelog; the three rough edges move to "Fixed".

## Alternatives considered

- **One design each.** Each is a few lines; their decisions don't depend on each other,
  and together they are one review.

## Implementation notes

From "Implement design 0062: small fixes to the scripting API" (2026-12-31):

- **The roguelike's own tests made the same mistake.** Three of them put a spot at the
  player's centre: `game.up = { x = me.x, y = me.y }` in two, and `game.stairs = { x =
  me.x, y = me.y + 8 }` in the test helper `stairs_to_player`. Without the rounding in
  `spawn_player` these failed with `x must be a whole number`; they now use `feet_x`
  and `feet_y`.
- **A saved party's place is rounded once.** Quitting writes where the player is; it now
  writes the feet, but a world saved before this change kept the centre, so reading the
  party's place rounds it, with a comment saying why.
- **The tests.** The design's test "one cleared at its size keeps them" is read as
  `world.clear()`: by D2, `world.clear(chunks_x, chunks_y)` clears them at any size,
  the same size included, and the test checks both.
- **Effects played by an effect** take on its `by` (design 0040's plays already passed
  it on), so the roguelike's "hit" effect, played where a bolt hits, says the caster too.
- **Checked in the roguelike through Sonde:** a bolt of fire cast by the player (id 75)
  gave `hit spell:bolt:fire: by 75; end spell:bolt:fire: by 75; end
  spell:bolt:fire::hit by 75`. A level given the settlement's two backdrops, then left
  down the stairs, gave a floor 1 with a `backdrops` count of 0, drawn with no sky. An
  adventurer killed at feet (38, 341), standing on gold, was made again with its centre
  at y 332.66 against 332.86 before, and the same feet.

## References

- `docs/rough-edges.md`: the three entries.
- `src/world/effects.cpp`, `src/scripting/scripts.cpp`: effect events.
- `src/world/world.cpp`: `World::clear`.
- `src/bodies/characters.cpp`, `src/scripting/lua_world.cpp`: characters.
- `examples/roguelike/scripts/main.lua`, `creatures.lua`: the workarounds.
