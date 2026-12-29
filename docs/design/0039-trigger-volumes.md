# 0039: Trigger volumes

| | |
|---|---|
| **Status** | Implemented |
| **Implemented in** | "Implement design 0039: trigger volumes" (2026-12-29) |
| **Created** | 2026-12-29 |
| **Updated** | 2026-12-29 |
| **Related** | [0005](0005-rigid-bodies.md) (bodies stamped into the grid), [0009](0009-stains-weapons-and-potions.md) (impacts reported to `on_hit`), [0010](0010-state-that-survives-a-reload.md) (what a reload keeps), [0014](0014-polish-diving-drains-and-sight.md) (categories), [0016](0016-the-game-loop.md) (saved worlds) |

## Summary

A trigger volume is an area of the world that tells the scripts when something comes
into it or leaves it. It is how a game makes traps and scripted events: a pressure plate
that opens a door, a room that wakes its monsters when the player walks in, a fuse that
lights when fire reaches it, a pit that fills with water.

In a falling-sand world, "something" is of two kinds:
- **bodies and characters,** which enter and leave;
- **cells of a material,** which fill the area or drain from it: water on a plate, gas at a
  vent, fire at a fuse.

This document adds triggers to the world, for both kinds. Each is a rectangle or a
circle of cells. After each tick, the engine compares what is in each trigger with what
was there the tick before, and calls a new hook, `on_trigger(e)`, for each change.

## Motivation

Nothing in Mote reports what is in an area. A script that wants to know polls every tick
and keeps the last answer itself:
- The roguelike asks "is the player at the stairs?" with its own `floor.at_stairs`, from
  `on_tick` and the key handler.
- Its followers take the stairs when within 24 cells of the player, by a distance test
  in `main.lua`.
- `world.count(x, y, radius, material)` counts a material in a circle, but says nothing
  about when the count changes.

Each such test is written again by each script, with its own idea of when something is
"in". Traps, which the maintainer wants next, would add many more of them. Effects
(spells, explosions), which come after, need them too: a mine that goes off when
something comes near is a trigger with an effect.

### Goals

- A script makes an area, and hears when a body or character enters it or leaves it, and
  when a material fills it or drains from it.
- What is "in" matches what the player sees: the cells.
- Triggers are part of the world: a reload keeps them, a saved world keeps them, and a
  cleared world has none.
- They are deterministic, and cheap enough for a few dozen on a level.
- Sonde and the engine's panel show them.

### Non-goals

- What a trigger does. It reports; the script acts. A trap's spikes, a door that opens
  and an effect that fires are the game's, in Lua.
- Areas that change the world inside them, as Godot's areas change gravity and damping
  there. Wind (design 0025) and buoyancy already have their own rules; this is for its
  own design if a game needs it.
- Placing triggers in a level editor. The roguelike builds its levels in Lua, and its
  triggers with them.

## Prior art

- **Box2D v3's sensors** ([simulation documentation](https://box2d.org/documentation/md_simulation.html)):
  a shape with `isSensor` reports overlaps, read after the step with
  `b2World_GetSensorEvents` as begin and end events. Both shapes need
  `enableSensorEvents`, which is off by default. Destroying a shape can give an end
  event, and the documentation warns to "be careful with end touch events". *Not
  suitable* for Mote's bodies (D1): a burning body is destroyed and made again almost
  every tick (design 0038), and each time it would leave and enter. Its overlap queries,
  `b2World_OverlapAABB` and `b2World_OverlapShape`, are an alternative for the bodies'
  shapes, but those are an approximation of the cells.
- **Godot's [Area2D](https://docs.godotengine.org/en/stable/classes/class_area2d.html)**:
  `body_entered` and `body_exited` signals, a collision mask to choose what it sees, and
  `get_overlapping_bodies()` for what is in it now, updated once per physics step.
  *Used*: enter and leave events with a query for the present state (D5), and a mask
  (D1). Its gravity and damping overrides are a non-goal.
- **Unity's [trigger colliders](https://docs.unity3d.com:443/Manual/collider-interactions-ontrigger.html)**:
  `OnTriggerEnter`, `OnTriggerStay` and `OnTriggerExit`. Destroying or disabling a
  collider while it overlaps a trigger calls no `OnTriggerExit`. *Used*, as a warning:
  in Mote a body that is removed, burnt away or cleared leaves its triggers with a
  "leave" event, so a script's count of who is inside never goes wrong (D1). Mote has no
  "stay" event: the query gives it.
- **Noita's [MaterialAreaCheckerComponent](https://noita.wiki.gg/wiki/Documentation:_MaterialAreaCheckerComponent)**:
  checks a box for a material, and sends a message when the box is full of it, or, with
  `count_min`, when the count of it passes a number. *Used*: the material test (D2),
  with a count rather than "full", and a message both ways. Noita's
  `CollisionTriggerComponent` fires a script when a tagged entity comes near; its
  fields are known only from mods' files, not from documentation, so it isn't relied
  on here.
- **Tiled's [objects](https://doc.mapeditor.org/en/stable/manual/objects/)**: areas are
  rectangles, ellipses and polygons, with custom properties. *Watched*: shapes beyond
  rectangles and circles are left until a level editor needs them (D3).

## Decisions

### D1. When a body is in a trigger

- **A (recommended): when at least one of its cells is.** Each cell already knows which
  body it belongs to, since bodies are stamped into the grid (design 0005). After the
  tick, the engine looks at the trigger's cells, and the bodies it finds there are in
  it. What is in matches what the player sees, for a character, a plank or a crate
  alike, and needs nothing from Box2D. A body that breaks keeps its id in its biggest
  piece, so it stays in; its other pieces are new bodies, and enter. A body that is
  gone (burnt, removed, cleared) leaves. A trigger may take a `mask` of categories
  (design 0014): bodies 2, characters 4, by default both. It costs a look at each cell of
  each trigger each tick: 1,600 cells for a room 40 by 40.
- B: Box2D sensor shapes, on a static body of their own, read with
  `b2World_GetSensorEvents`. Cheap for large areas, but a body's Box2D shapes are an
  approximation of its cells, every body needs sensor events turned on, and a body that
  is rebuilt, as a burning one is each tick, would leave and enter each time.
- C: when its centre of mass is. Cheapest, but a plank lying across a pressure plate,
  its middle off it, wouldn't press it.

*Decided (2026-12-29):* A, as recommended.

### D2. When a material is in a trigger

- **A (recommended): a count, crossing a threshold.** A trigger may name materials and a
  number, `at_least`. After each tick, the engine counts the cells of those materials in
  it, and reports "filled" when the count reaches `at_least` and "emptied" when it falls
  below. The count is in the query. Cells flying as particles aren't counted until they
  land. As Noita's checker, but both ways, and in cells rather than "full".
- B: an event for each cell of the material that comes in or goes out. Exact, but water
  moving in a pool changes hundreds of cells a tick, and the scripts want "is it
  flooded?", not each cell.
- C: none: scripts go on polling `world.count`. It works today, but each script writes its
  own edge test.

*Decided (2026-12-29):* A, as recommended.

### D3. A trigger's shape

- **A (recommended): a rectangle or a circle, in cells.** The shapes `fill_rect` and
  `spawn_circle` already use. A room, a doorway and a plate are rectangles; a mine's
  reach and a vent's are circles.
- B: also any set of cells, from a stencil of rows as `emit_stencil` takes. It fits an
  odd-shaped cave, at the cost of a mask per trigger. It can be added when a game needs
  it.
- C: rectangles only. A circle's reach would be a square.

*Decided (2026-12-29):* A, as recommended.

### D4. Whether a trigger moves

- **A (recommended): it stays where it is made, and a script may move it.** A
  `world.move_trigger(id, x, y)` puts it somewhere else from the next tick. A trigger
  that follows a body, as a thrown mine's reach does, is moved in `on_tick`. It is then
  a tick behind the body, by at most a few cells.
- B: a trigger may be fixed to a body, and moves with it. Exact for the mine, but a body
  that breaks or burns away takes its trigger with it, and that needs rules of its own.
- C: fixed. A moving reach would need a new trigger each tick.

*Decided (2026-12-29):* A, as recommended.

### D5. How scripts hear of it

- **A (recommended): a hook, `on_trigger(e)`, and a query.** After the tick, after
  `on_hit` and before `on_tick`, the engine calls `on_trigger(e)` for each change, in
  the order of the triggers' ids and then of the bodies' ids. `e.trigger` is the trigger,
  `e.type` is `"enter"`, `"leave"`, `"filled"` or `"emptied"`, and `e.body` is the body,
  or `e.count` the count. `world.trigger(id)` gives what is in it now: its bodies and its
  count. This is how `on_hit` works (design 0009), and a hook is looked up by name each
  time, so a reload's new function runs.
- B: a function for each trigger, given when it is made, as Godot's signals are. Neater
  to write, but the function belongs to the Lua state, which a reload replaces (design
  0010): every trigger would lose its function on reload, while the triggers themselves
  stay.
- C: the query only, polled. The scripts would keep the last state, as they do now.

*Decided (2026-12-29):* A, as recommended.

### D6. Where triggers belong

- **A (recommended): to the world, as bodies do.** A trigger has an id, as a body has. A
  reload leaves it, `world.save` and `world.load` keep it with the world (the roguelike
  keeps each floor so, design 0016), and `world.clear()` takes it away. A script keeps
  its triggers' ids in `keep` across a reload, as it does bodies'.
- B: to the scripts, made again on each reload. A reload would drop every trigger and
  its state, and a saved floor would come back without its traps.

*Decided (2026-12-29):* A, as recommended.

### D7. Seeing triggers

- **A (recommended): a Sonde object, `triggers`, and an outline in the engine's panel.**
  Its rows are the triggers: their ids, shapes, bodies and counts. The engine's panel
  gets "Show the triggers", beside "Show the bodies' shapes", which outlines each trigger
  and lights the outline while something is in it. An agent can check a trap through
  Sonde, and a person by looking.
- B: the Sonde object only.
- C: neither: `world.trigger(id)` from Lua through Sonde's `lua.run`.

*Decided (2026-12-29):* A, as recommended.

## Design

Assuming the recommendations.

**In the world.** `World::Impl` holds the triggers by id. A trigger is a rectangle or a
circle, a category mask, a list of materials with `at_least`, and what was in it at the
last tick: its bodies, sorted by id, and whether it was filled. After the bodies are
stamped at the end of `World::step`, each trigger looks at its cells: the bodies whose
category is in its mask, and the count of its materials. The differences are events, in
a list the world keeps for the tick, as it keeps `hits()`.

**The C++ API**, in `include/mote/world.h`:

```cpp
struct TriggerDef
{
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0; ///< A rectangle, corners included; or
    int radius = 0;                     ///< a circle round (x0, y0), if above 0.
    std::uint32_t mask = category::body | category::character;
    std::vector<MaterialId> materials;  ///< None: no material test.
    std::uint32_t at_least = 1;
};
struct TriggerEvent
{
    TriggerId trigger;
    enum class Type { enter, leave, filled, emptied } type;
    BodyId body;          ///< For enter and leave.
    std::uint32_t count;  ///< For filled and emptied.
};
TriggerId add_trigger(const TriggerDef &def);
bool move_trigger(TriggerId id, int x, int y); ///< Its first corner, or its centre.
bool remove_trigger(TriggerId id);
std::optional<TriggerState> trigger(TriggerId id) const; ///< Its bodies and count.
std::span<const TriggerEvent> trigger_events() const noexcept;
```

**The Lua API.** `world.add_trigger(def)` takes a table with `x0, y0, x1, y1` or
`x, y, radius`, and may set `mask`, `materials` (names) and `at_least`.
`world.move_trigger`, `world.remove_trigger` and `world.trigger(id)` follow the C++. The
hook:

```lua
local plate = world.add_trigger({ x0 = 200, y0 = 300, x1 = 215, y1 = 301, mask = 6 })
local pit = world.add_trigger({ x0 = 400, y0 = 320, x1 = 440, y1 = 340,
                                materials = { "water" }, at_least = 200 })
function on_trigger(e)
    if e.trigger == plate and e.type == "enter" then open_door() end
    if e.trigger == pit and e.type == "filled" then drown_the_pit() end
end
```

**In the tick.** `Simulation::step` calls `on_hit` for each hit, then `on_trigger` for
each trigger event, then `on_tick`. As with hits, it copies the events first, since a
hook may clear the world.

**Saving.** `World::Saved` keeps the triggers with what was in them, so a loaded world
reports no changes on its first tick that hadn't happened.

**Sonde and the panel** as D7.

**The roguelike** uses it for its stairs and its way up: a trigger on each, so "at the
stairs" is `world.trigger(stairs)` holding the player. That is Mote used on Mote, and
the test of the API.

**Tests:**
- A box dropped through a trigger enters it, then leaves it, once each.
- A plank lying across a trigger, its centre outside, is in it.
- A trigger with mask 4 sees a character and not a box.
- A body burnt away inside a trigger leaves it; one cut in two stays in it, and its other
  piece enters.
- Water poured into a trigger reports "filled" once, when the count reaches `at_least`,
  and "emptied" when it drains.
- A saved and loaded world reports no events on its first tick.
- Events come in the same order in two runs.

## Implementation notes

"Implement design 0039: trigger volumes" (2026-12-29):

- **The count leaves out the cells of bodies.** D2 counts "the cells of those materials";
  a wooden crate in a trigger that counts wood would fill it, which no game wants. A
  body is seen by D1, its cells aren't counted by D2.
- **Within one trigger, the bodies that left come before those that entered,** each in
  the order of their ids, then "filled" or "emptied". D5 gave only the order of the
  triggers.
- **`world.trigger(id)` also gives the trigger's shape,** so a script that moved one can
  read where it is.
- **`sim_stats` counts `trigger_events`, and turns on `show_triggers`,** as it does the
  other overlays.
- **The roguelike's stairs.** Each is a rectangle 7 cells wide over the 7 rows above the
  stairs' foot, for characters only (`floor.stairs_area`), in place of
  `floor.at_stairs`, which tested the player's middle and feet. A trigger's contents are
  those of the last tick, so a player just put on a floor stands in its way up from the
  next tick. A run from before this change gets its triggers on reload. The roguelike's
  tests had brought the stairs to the player by setting `game.stairs`; they now call
  `Game::stairs_to_player()`, which moves the trigger too and runs a tick.
- **Checked in the roguelike, through Sonde:** with the player put at the stairs of the
  first level, `model_read` of `triggers` showed trigger 1, `rect 623,337 to 629,343`, with
  the player, body 13, in it, and the panel said "Stairs down: press Down or S.". Down
  took the player to floor 1, which made triggers 2 and 3, the player in the way up. Up
  brought back the first level, its trigger 1 with it, from the saved world, and F5 kept
  it. "Show the triggers" outlined the stairs' trigger, lit while the player stood in it.

## Alternatives considered

- **Triggers in Lua alone,** as a library over `world.body_at` and `world.count`. No
  engine change, but a scan of a room's cells in Lua each tick is slow, and a library
  every game copies is the engine's job.
- **Only bodies, as Box2D's sensors give.** It leaves out what a falling-sand world is for:
  water, fire and gas reaching a place.

## Open questions

- **A count that hovers at its threshold.** Water sloshing in a pit at exactly
  `at_least` cells would report "filled" and "emptied" by turns. A script can wait a few
  ticks before acting. If that proves common, a second number, below which it empties,
  is a small change.
- **The cost of many large triggers.** A trigger over a whole level is a scan of every
  cell each tick. If a game needs that, a trigger can skip the chunks that are asleep,
  as the grid's tick does.

## References

- [Design 0005: Rigid bodies made of pixels](0005-rigid-bodies.md)
- [Design 0009: Stains, weapons and potions](0009-stains-weapons-and-potions.md)
- [Design 0010: State that survives a reload](0010-state-that-survives-a-reload.md)
- [Design 0014: Polish: diving, drains and sight](0014-polish-diving-drains-and-sight.md)
- [Design 0016: The game loop](0016-the-game-loop.md)
- [Box2D: Simulation](https://box2d.org/documentation/md_simulation.html)
- [Godot: Area2D](https://docs.godotengine.org/en/stable/classes/class_area2d.html)
- [Unity: Interaction between collider types: OnTrigger](https://docs.unity3d.com:443/Manual/collider-interactions-ontrigger.html)
- [Noita wiki: MaterialAreaCheckerComponent](https://noita.wiki.gg/wiki/Documentation:_MaterialAreaCheckerComponent)
- [Tiled: Working with objects](https://doc.mapeditor.org/en/stable/manual/objects/)
