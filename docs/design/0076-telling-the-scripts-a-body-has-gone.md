# 0076: Telling the scripts a body has gone

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2027-01-01 |
| **Updated** | 2027-01-01 |
| **Implemented in** | "Implement design 0076: telling the scripts a body has gone" (2027-01-01) |
| **Related** | [0009](0009-stains-weapons-and-potions.md) (D3: `on_hit`, the first event handed to the scripts after the tick), [0039](0039-trigger-volumes.md) (events handed to the scripts after the tick), [0068](0068-a-clock-that-lasts-across-sessions.md) (ids not handed out again), [0018](0018-people-in-the-dungeon.md) (D9: grudges cleared when a creature dies) |

## Summary

A body can go from the world without the scripts asking: its cells burn or dissolve
until no piece is big enough to be a body, or it leaves the world. The scripts learn of
it only by finding `world.body(id)` nil, so the roguelike checks every creature and
every lying item each tick. This design adds a hook, `on_body_gone(e)`, called after
the tick for each body that went, with why it went and where it was. It reports the
scripts' own `world.remove_body` and `world.shatter_body` too, so a game can forget a
body in one place however it went, but not the bodies a clear or a load takes, which
the scripts asked for as a whole.

## Motivation

"Fix the ids creatures keep of one that has gone" (2027-01-01) made the roguelike forget
a creature on every path that takes one away. Four of those paths are the game's own
(a death, a follower taking the stairs, the guild and the settlement), and call `creatures.forget` as they remove the creature. The others are the engine's,
and the game finds them by polling: `creatures.tick` asks `world.character(id)` of every
creature, every tick, and `items.tidy` asks `world.body(id)` of every lying scroll, amulet,
coin, torch and piece of gear. The rough edge "A creature that goes without dying stays
in the ids other creatures keep" asks the engine for the other half: an `on_body_gone`
hook, so a game need not poll.

Polling works, but it has two costs. Every list of ids a game keeps needs its own poll,
and one that is forgotten keeps a stale id with nothing to say so. And a poll only
learns that a body has gone, not why or where: a bottle that leaves the world and one
that dissolves look the same.

Goals:

- The scripts hear, once, of each body that goes, however it went, with why and where.
- The hook follows the pattern of `on_hit`, `on_trigger`, `on_effect` and
  `on_animation`: a list the world fills during the tick, handed to a hook after it.
- The roguelike's polls for gone bodies go.

Non-goals:

- **The pieces of a body that breaks.** A body that breaks in two keeps its id in the
  bigger piece, and the smaller is a new body the scripts don't hear of. Telling them of
  new bodies is a question of its own (see "Open questions").
- **Cells a body loses.** The roguelike's `items.tidy` breaks a bottle that lost cells
  to a sword; that is a body changing, not going, and stays as it is.
- **Saving the hook's list.** Events are handed to the scripts in the tick they happen,
  and no other event list is saved.

## Prior art

- **Mote's own events** (`World::hits()`, `trigger_events()`, `effect_events()`,
  `animation_events()`, and `Simulation::step` in `src/loop/simulation.cpp`): the world
  fills each list during its step, and the simulation hands each event to a hook after
  it, before `on_tick`, from a copy, since a hook may clear the world. *Used:* the same
  shape for the bodies that went.
- **Box2D v3** (`types.h`, as vcpkg installs it, v3.2.0): it has no event for a
  destroyed body. Destroying a shape does end its contacts and sensor overlaps, and the
  end events name it after the fact: "this shape may have been destroyed", and a game
  should check the id is still valid. *Used:* a body reported after it has gone, by its
  id, which names nothing by then.
- **Godot** ([Node](https://docs.godotengine.org/en/stable/classes/class_node.html),
  [Object](https://docs.godotengine.org/en/stable/classes/class_object.html)): a node's
  `tree_exiting` signal comes just before it leaves the tree, while "the node is still
  valid", and `NOTIFICATION_PREDELETE` before an object is freed. Neither says why.
  *Not suitable:* a call while the body still exists would run scripts in the middle of
  the simulation's step, which none of Mote's hooks do. The reason's
  absence is what polling gives today, and what this design adds.
- **Unity** ([OnDestroy](https://docs.unity.com/en-us/engine/current/script-reference/unityengine/monobehaviour/ondestroy),
  [Object.Destroy](https://docs.unity.com/en-us/engine/current/script-reference/unityengine/object/destroy)):
  `OnDestroy` takes no arguments; `Object.Destroy` is put off until after the current
  update. It is called for an object destroyed by a script, and for one a scene unload
  takes. *Used:* a script's own removal is reported as the engine's are, once the
  update is over. *Not suitable:* reporting everything a scene change takes; a clear in
  Mote is the same, and is left out (D2).
- **Noita** ([LuaComponent](https://noita.wiki.gg/wiki/Documentation:_LuaComponent)): an
  entity's `script_death` calls `death(damage_type_bit_field, damage_message,
  entity_thats_responsible, drop_items)` when it dies. The wiki doesn't say whether
  `EntityKill` sends it. *Used:* a reason with the report. *Not suitable:* a damage type
  and a killer; Mote's world knows only how a body went, not what did it.

## Decisions

### D1. How the scripts are told

- **A (recommended): a hook, `on_body_gone(e)`, one call for each body that went.** The
  world fills a list, `World::bodies_gone()` in C++, and the simulation hands each to the
  hook after the tick, as it does hits, trigger changes, effects and animations. A game
  that doesn't define the hook pays nothing but the list.
- B: a reader, `world.bodies_gone()`, that a script calls in `on_tick`. No new hook, but
  every other event comes to a hook, and a reader can be forgotten as a poll can.
- C: a callback for each body, `world.on_gone(id, fn)`. Only the bodies a game cares
  about; but a function can't be kept across a reload or in a save (design 0046), so each
  would have to be made again after one.

*Decided (2027-01-01):* A, as recommended.

### D2. Which endings are reported

- **A (recommended): every body that goes while the world goes on: those the engine
  takes, and those the scripts take one at a time; not those a clear or a load takes.**
  The engine takes a body whose pieces are all too small to be bodies, once it has lost
  cells, and one that leaves the world. The scripts take one with `world.remove_body` or
  `world.shatter_body`. Reporting those too is what lets a game forget in one place: the
  roguelike has four paths that remove a creature and call `creatures.forget` as they
  do, and more modules keep ids than remove bodies. A clear or a load takes every body at
  once, at the scripts' own asking, and the ids then belong to a world that is gone; a
  game starts its lists anew with the world, as the roguelike does.
- B: only the engine's. What the scripts remove, they know of; but then a module that
  keeps ids must be told by the module that removes, which is the coupling the hook is
  for.
- C: every body, clears and loads too. Complete, but a new floor would call the hook for
  every body of the last, hundreds at once, naming ids that no list should still hold.

*Decided (2027-01-01):* A, as recommended.

### D3. When in the tick a body is reported

- **A (recommended): after the step it went in, after `on_animation` and before
  `on_tick`; one the scripts removed, after the next step.** The list a step gives
  starts with the bodies the scripts removed since the last step, then those that went
  during it. So each body is reported once, in the order it went, and a hook never runs
  inside another: a body removed in `on_hit` or `on_tick` is reported in the next tick.
  Last of the events, so the earlier hooks may still name it (an `on_hit` of a bottle
  that then left the world), and `on_tick` sees the lists already tidied.
- B: at once, inside `world.remove_body`, for the scripts' own. A hook would run inside
  a script's call, and a body removed in `on_body_gone` would call it again, nested.
- C: first of the events, before `on_hit`. The lists are tidied before the hits are
  handled; but an `on_hit` or `on_trigger` naming the body would then find nothing in
  the game's lists for it, and `on_trigger`'s "leave" for a gone body already comes
  before it would.

*Decided (2027-01-01):* A, as recommended.

### D4. What the report says

- **A (recommended): `e.body`, `e.why`, and `e.x` and `e.y`.** `e.why` is `"lost"` (its
  cells lost until nothing was left big enough to be a body: burnt, dissolved or eaten
  away), `"left"` (it left the world), `"removed"` (`world.remove_body`) or
  `"shattered"` (`world.shatter_body`). `e.x` and `e.y` are where it was last, as
  `world.body(id)` gave them, so a game can drop what it carried or make a mark there;
  by the time of the hook, `world.body(id)` is nil.
- B: `e.body` alone. What polling gives now, without the poll; but a game that wants to
  tell a bottle that dissolved from one that fell out of the world can't.
- C: the body's whole last state, as `world.body` gave it (mass, cells, velocity,
  category, character). More than any use so far, and the list would copy each body's
  state as it goes.

*Decided (2027-01-01):* A, as recommended.

### D5. The roguelike

- **A (recommended): its polls for gone bodies become `on_body_gone`.**
  `creatures.tick`'s "gone" branch and the gone half of `items.tidy` go; `on_body_gone`
  calls `creatures.forget` for a creature and takes an item out of the lists it is in.
  The game's own removals still call `creatures.forget` as they remove, since the
  others should not hold the id for the rest of the tick. `items.tidy` keeps breaking a
  bottle that lost cells.
- B: leave the game as it is. The polls work, but "Use Mote on Mote" asks the game to
  use what the engine offers, and nothing would check the hook in play.

*Decided (2027-01-01):* A, as recommended.

## Design

### The hook

| Hook | When |
|---|---|
| `on_body_gone(e)` | For each body that went since the last tick's hooks, after `on_animation` and before `on_tick` (D3). `e.body` is its id, `e.why` is `"lost"`, `"left"`, `"removed"` or `"shattered"`, and `e.x` and `e.y` are where it was last (D4) |

A body that goes with a world cleared or loaded is not reported (D2). A body the scripts
removed is reported after the next step. A character goes the same way as a body: the
engine takes one only when it leaves the world, since a character's cells don't change.

### In C++

```cpp
struct BodyGone
{
    enum class Why : std::uint8_t { lost, left, removed, shattered };
    BodyId body;
    Why why;
    float x = 0; ///< Where it was last, as body() gave it.
    float y = 0;
};

/// The bodies that went in the last step, after those the scripts removed since the
/// step before (design 0076): not those a clear or a load took.
std::span<const BodyGone> World::bodies_gone() const noexcept;
```

The world keeps two lists. `destroy_body` takes a reason. One that happens between
steps (`remove_body`, `shatter_body`) goes on a waiting list; `step()` starts its list
with the waiting one, then adds those `rebuild` and `stamp_bodies` take. `clear()` and
`load()` empty both, and `destroy_all_bodies` adds nothing. `Simulation::step` copies
the list after `on_animation` and calls `Scripts::on_body_gone` for each.

### Sonde

`sim_stats` gains `bodies_gone`, the list's length, beside `hits` and `trigger_events`.

### The roguelike

`on_body_gone` in `main.lua` calls `creatures.forget(game, e.body)` if it is a creature,
and takes `e.body` out of `game.scrolls`, `game.amulets`, `game.coins`, `game.torches`,
`game.gear` and `game.bottles`. `creatures.tick`'s gone branch and the gone half of
`items.tidy` go.

### Tests

- A body burnt away until nothing is left, one pushed out of the world, one removed and
  one shattered are each reported once, with its reason and where it was; one removed
  between steps is reported after the next step, not before.
- A clear and a load report nothing, and empty what was waiting.
- The hook is called in order, after `on_animation` and before `on_tick`, and a body
  removed inside it is reported in the next tick, not nested.
- In the roguelike: a creature pushed out of the world is forgotten by the others.

### The guide

`docs/guide/scripting.md` gains the hook in its table of hooks, and a line in
"Impacts, breaking and cutting" on finding out that a body has gone.

## Alternatives considered

- **A Box2D destruction listener.** Box2D v3 has none, and the engine destroys Box2D
  bodies itself, so it knows without one.
- **Keeping the poll and documenting it.** The guide could say "check `world.body(id)`
  each tick". It is what the roguelike does, and the rough edge is that it must.

## Open questions

- Should the scripts hear of the new bodies a break makes? The smaller piece of a broken
  body is a new id that no list holds. A game that wanted to follow the pieces (a
  broken bottle whose pieces each spill) would need an `on_body_made` or a `from` in
  the report. Nothing needs it yet.

## References

- `src/bodies/bodies.cpp`: `destroy_body`, `rebuild`, `stamp_bodies`,
  `World::remove_body`, `World::shatter_body`, `destroy_all_bodies`.
- `src/loop/simulation.cpp`: `Simulation::step`, where events go to the hooks.
- `src/scripting/scripts.cpp`: the hooks, `Scripts::on_hit` as a model.
- `examples/roguelike/scripts/creatures.lua` (`creatures.tick`, `creatures.forget`) and
  `items.lua` (`items.tidy`): the polls.
- `docs/rough-edges.md`: "A creature that goes without dying stays in the ids other
  creatures keep".

## Implementation notes

- "Implement design 0076: telling the scripts a body has gone" (2027-01-01): as designed. The world's list is
  `gone_now` in `World::Impl`, not `gone`, which local variables in `bodies.cpp`
  already use.
- A body that leaves the world (`"left"`) is rare: the world's edges are a chain of
  walls, and Box2D sweeps a moving body against static ones. A box flung at a wall at up
  to a million cells a second stayed in, so no test makes one leave. The path is the
  one `stamp_bodies` already had for a body wholly outside, and it reports as the others
  do.
- Every removal the roguelike makes itself already tidied its own lists as it removed,
  so `on_body_gone` changes nothing for those; it catches what the engine takes. A
  creature whose body went in the tick, before the hook has run, is skipped by
  `creatures.tick` rather than forgotten there.
- Two of the roguelike's tests already covered the polls: "a creature whose body goes
  without dying is forgotten: grudges, foe and leader" and "a scroll in fire burns, and
  is gone from the floor's items". With the polls gone, they pass only through the hook,
  and fail without it.
