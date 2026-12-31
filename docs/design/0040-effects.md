# 0040: Effects

| | |
|---|---|
| **Status** | Implemented |
| **Implemented in** | "Implement design 0040: effects" (2026-12-29) |
| **Created** | 2026-12-29 |
| **Updated** | 2026-12-29 |
| **Updated by** | [0062](0062-small-fixes-to-the-scripting-api.md) (who played an effect, on its events) |
| **Related** | [0005](0005-rigid-bodies.md) (cells in flight), [0006](0006-scripting.md) (scripting), [0010](0010-state-that-survives-a-reload.md) (what a reload keeps), [0016](0016-the-game-loop.md) (saved worlds), [0020](0020-light-sight-and-memory.md) (lights), [0025](0025-visual-particles-and-wind.md) (visual particles), [0039](0039-trigger-volumes.md) (trigger volumes) |

## Summary

An effect is a spell, an explosion, or anything like them: a fire bolt that flies and
leaves flames behind it, a bomb that blows a hole in the rock and throws the rubble, a
cloud of poison that spreads for a few seconds. Noita is the model.

This document makes an effect **data, run by the engine**. It is a Lua table, kept in a
file of the game's scripts, of a few kinds of **parts**:
- **acts** on the world: an explosion, material spawned, light, visual particles, a push;
- **a projectile**: a point that flies, with acts along its way and when it hits or ends;
- **timing**: a part may wait, or repeat.

A part may start another effect by name, so effects chain: a bolt that explodes into
five smaller bolts. The engine runs effects each tick, deterministically, as part of the
world: a saved world keeps them in flight, and the scripts hear of what they hit.

Explosions need one thing the world doesn't have: how hard a material is. Each material
gets a `hardness`, which an explosion's strength is measured against.

An editor in the engine's panel, which saves this format, is for a design of its own,
after this one.

## Motivation

The maintainer wants spells, explosions and other effects of the kind Noita's trailer
shows. Today, each is hand-written Lua that calls the world's functions one by one:

- The roguelike's scroll of fire puts 48 small circles of fire round the player, in a
  loop in `scrolls.lua`, and shakes the camera.
- Its potions break with `world.emit` for the shards and `world.spawn_circle` for what
  they spill.
- Nothing can carve a hole by strength: `carve_circle` cuts everything, the rock round a level included.
- Nothing can throw loose cells: only a body's own cells fly when it breaks.
- Anything that lasts over time, as a projectile does, has to be stepped from `on_tick`
  by the game, and is lost from the game's variables on a reload, unless the game keeps
  it in `keep` by hand.

Each new effect means more of that code, with no way to edit it while the game runs, and
no format an editor could write.

### Goals

What effects must be able to express (D1 asks the maintainer to confirm or change this
list, which is drawn from Noita, not from the trailer itself):

1. **An explosion** that carves the terrain and bodies by its strength against each
   material's hardness, sheltered by what is harder; throws some of what it carves as
   cells in flight; leaves some as another material, such as fire or smoke; flashes
   light; pushes bodies and characters away; and throws sparks.
2. **A projectile** that flies at a speed, with gravity, drag and a lifetime, and may
   bounce. It hits the terrain, a body or a character, or passes through materials it is
   told to, and when it hits or ends it starts another effect.
3. **A trail**: what a projectile leaves along its way, every few cells or ticks:
   material (a fire bolt's flames, a water bolt's water), visual particles, or carving (a
   digging bolt).
4. **Effects over time**: a part that repeats, every few ticks for a while: a cloud of
   gas that keeps coming, a rain of acid, a fountain of sparks.
5. **Chains**: a part that starts other effects, at once or after a wait, so a bomb
   breaks into bomblets, or a spell into five.
6. **Any material** as what an effect spawns or leaves, so the world's own rules do the
   rest: oil that burns, water that puts it out, acid that eats.
7. **Light** that moves with a projectile, and fades.
8. **Visual particles** for the look: sparks, embers, glints, smoke puffs.
9. **The game hears of it**: what a projectile hit, and an effect's own named signals,
   such as "shake the camera", so the game applies damage and the camera without the
   engine knowing about either.

And of the system:
- Effects are data a script loads from a file, and a reload with a changed file uses the
  change.
- They are deterministic, and belong to the world: a saved world keeps those in flight.
- Sonde lists the effects defined and those in flight, and can play one.

### Non-goals

- **Damage, health and status.** The engine reports what an effect hit; the game decides
  what that does to a creature.
- **Wands and spell-building**, as Noita's wands put spells together. That is a game's,
  in Lua, from these effects.
- **The editor.** A design of its own, which saves this format.
- **Sound.** The roadmap's sound design will add a sound act.
- **Images.** Effects are drawn as cells, specks and light. Sprites need images from
  files, a new dependency, as the animated characters on the roadmap do.

## Prior art

- **Noita** (component documentation on the
  [Noita wiki](https://noita.wiki.gg/wiki/Documentation:_ConfigExplosion)): an
  explosion (`ConfigExplosion`) has a radius; destroys cells whose durability is at most
  `max_durability_to_destroy`, along rays with a `ray_energy` that harder cells use up;
  turns some of what it destroys into `create_cell_material` (fire, by default) with
  `create_cell_probability`; throws physics bodies (`physics_explosion_power`); flashes a
  light; throws sparks; shakes the camera; and may load another entity
  (`load_this_entity`). A projectile
  ([ProjectileComponent](https://noita.wiki.gg/wiki/Documentation:_ProjectileComponent))
  has a speed, a lifetime, bounces, `on_collision_die`, `on_death_explode` with an
  explosion, `penetrate_world` and `go_through_this_material`, and spawns an entity on
  collision. Its
  [ParticleEmitterComponent](https://noita.wiki.gg/wiki/Documentation:_ParticleEmitterComponent)
  emits real particles, which become cells, or cosmetic ones, drawn only; with
  `is_trail` it fills the line between the last place and this one, `trail_gap` apart.
  *Used*: hardness against strength along rays (D4), material left behind, projectiles
  that start effects, trails along a line, the split between cells and looks. Noita builds
  all this from components on entities, in XML; Mote has no entities, so an effect is a
  table of parts instead (D2).
- **Godot's [ParticleProcessMaterial](https://docs.godotengine.org/en/stable/classes/class_particleprocessmaterial.html)**:
  emission shapes, velocity, gravity, damping, colour over life, collision, and
  sub-emitters, which start `at_start`, `at_end`, `at_collision` or constantly. *Used*:
  starting effects at a projectile's hit and end (D3), as sub-emitters do. Its curves over
  a particle's life are for the specks' own design, if they need them.
- **Unreal's [Niagara](https://dev.epicgames.com/documentation/en-us/unreal-engine/overview-of-niagara-effects-for-unreal-engine)**:
  a system of emitters, each a stack of modules run top to bottom at spawn and at update,
  with events one emitter sends and another handles. *Watched*: a graph of modules is
  more than Mote needs, but its events are the model for signals (D6).
- **The Powder Toy** and **Sandspiel**: explosions are materials that react, as fire does
  here. *Not suitable* alone: Mote already has fire and reactions (design 0035); an
  explosion needs a strength, a shape and a push that no reaction gives.

## Decisions

### D1. What effects must express

- **A (recommended): the nine goals above.** They cover what Noita's spells and
  explosions do with the world, and leave damage, wands, sound and images to the game or
  to later designs. The maintainer, who has the trailer in mind, may add to or strike
  from the list; the rest of this design follows it.
- B: explosions and projectiles only (goals 1, 2, 7, 9), and the rest later. Smaller,
  but a fire bolt without its trail of flames, or a bomb that can't break into bomblets,
  falls short of the trailer.
- C: more: status effects, damage and wand building in the engine. That makes the engine
  a particular game.

*Decided (2026-12-29):* A, as recommended.

### D2. What an effect is

- **A (recommended): data, run by the engine.** An effect is a Lua table of parts. The
  engine reads it once into its own form, and runs the effects in flight each tick, in
  C++. Data can be saved with a world, edited by an editor, and checked when it is
  loaded; it runs at the speed of the engine, the same way every time.
- B: a Lua function, run each tick as a coroutine. Anything is possible, but a coroutine
  can't be saved with the world or kept over a reload (design 0010 refuses functions in
  `keep`), and an editor can't edit code.
- C: a graph of nodes, as Niagara's. More general than A, but much more to build and to
  edit, for effects that a list of parts expresses.

*Decided (2026-12-29):* A, as recommended.

### D3. How a projectile moves

- **A (recommended): a point the engine moves, not a body.** It has a position, a
  velocity, gravity, drag, a lifetime and bounces. Each tick it follows the line from where
  it was to where it is, cell by cell, as `world.cast` does, and stops at the first cell
  that blocks it: a solid, a powder, a liquid if told to, a body's cell, or a character's.
  It isn't in the grid, so it displaces nothing, and Box2D doesn't know of it.
- B: a small Box2D body, a bullet. Box2D gives it contacts, but it would be stamped into
  the grid, rebuilt when it burns, and a body of one cell is below the smallest a body may
  be (4 cells, design 0005).
- C: a cell in flight, as a thrown cell is. They exist, but carry no behaviour, and land
  as a cell.

*Decided (2026-12-29):* A, as recommended.

### D4. How an explosion carves

- **A (recommended): rays, each with the explosion's strength, which harder cells use
  up.** From the centre, a ray goes out to the radius in each direction, a cell apart at
  the edge. Each cell it meets costs it that material's `hardness`; the ray carves the
  cell if it has strength left, and stops when it hasn't. So a wall shelters what is
  behind it, and a hard rock stops a weak blast. Each material gets a `hardness`, from 0
  (air, gases and liquids aren't carved) up, with a value that no strength reaches for
  the rock round a level. A body's cells are carved too, as `carve_circle` carves them; a character's
  aren't. As Noita's `ray_energy`.
- B: every cell within the radius whose hardness is at most the strength. Simpler, but
  nothing shelters: a blast reaches round a wall.
- C: every cell within the radius, as `carve_circle` does now. No hardness, so a bomb
  digs out of the level.

*Decided (2026-12-29):* A, as recommended.

### D5. Where a carved cell goes

- **A (recommended): some fly, some become another material, the rest are gone.** An
  explosion says what fraction of what it carves is thrown, as cells in flight away
  from the centre, faster nearer it, which land and go on as the world's cells do (design
  0005); and what fraction becomes another material, such as fire or smoke, in place.
  The rest becomes air. Thrown cells use the world's existing cells in flight, and their
  cap.
- B: all are thrown. A big blast would throw thousands of cells at once, past the cap of
  cells in flight.
- C: none are thrown: a hole, and the material left. Cheap, but the rubble of Noita's
  explosions is much of their look.

*Decided (2026-12-29):* A, as recommended.

### D6. How the scripts hear of effects

- **A (recommended): a hook, `on_effect(e)`, after `on_trigger` and before `on_tick`.**
  `e.type` is `"hit"` when a projectile hits, with what it hit (a body, a character, or
  the terrain's material) and where; `"signal"` when a part names a signal, such as
  `"shake"`, with its name and where; and `"end"` when an effect in flight ends. The game
  shakes the camera and applies damage there. As `on_hit` and `on_trigger` work.
- B: a function given with each effect played, called back. As with triggers (design
  0039, D5), a function doesn't survive a reload, while the effect in flight does.
- C: none: effects only act on the world. The game couldn't damage what a bolt hit.

*Decided (2026-12-29):* A, as recommended.

### D7. Where effects are kept

- **A (recommended): definitions by name, and effects in flight, both in the world.**
  `world.define_effect(name, table)` reads a definition and keeps it by name; defining
  the name again replaces it, so a reload that runs the changed file uses the change,
  and effects in flight go on as the new definition says. `world.play(name, x, y, opts)`
  starts one, and returns its id. Effects in flight are saved with the world, kept over a
  reload, and cleared with it, as bodies and triggers are.
- B: definitions in the scripts, made again on each reload, and effects in flight in the
  world. An effect in flight would name a definition that, between a reload and the
  scripts' defining it again, doesn't exist.
- C: neither in the world: the scripts step effects themselves. That is today, and what
  this design is for.

*Decided (2026-12-29):* A, as recommended.

### D8. How visual particles are named

- **A (recommended): by name, from the particles the materials already define.** An
  effect's sparks are `"spark"`, a kind of `ParticleDef` (design 0025) a game defines with
  its materials. The world's particle kinds are fixed when it is made, so an effect file
  can't add one.
- B: an effect file may define its own kinds of particle. Neater for an editor, but the
  world's table of particle kinds would have to grow while it runs, which design 0025
  didn't allow for.

*Decided (2026-12-29):* A, as recommended.

### D9. Seeing effects

- **A (recommended): a Sonde object, `effects`, and a method to play one.** Its rows are
  the effects in flight: their ids, names, where they are, and their ages; its values
  are the definitions' names. `play(name, x, y, vx, vy)` starts one, so an agent can try
  an effect without a script.
- B: through `lua.run` only.

*Decided (2026-12-29):* A, as recommended.

## Design

Assuming the recommendations.

**An effect** is a table of parts. Each part is one act, a projectile or an effect by
name, with optional timing:

```lua
-- effects/fire_bolt.lua
return {
    { projectile = {
        speed = 160, gravity = 0.15, drag = 0, lifetime = 90, bounces = 0,
        light = { colour = { r = 1, g = 0.6, b = 0.25 }, radius = 28 },
        trail = {
            { every = 2, spawn = { material = "fire", radius = 0, chance = 0.6 } },
            { emit = { particle = "spark", n = 1, spread = 20 } },
        },
        on_hit = "small_blast",
        on_end = "small_blast",
    } },
}
```

```lua
-- effects/small_blast.lua
return {
    { explode = {
        radius = 10, strength = 30, push = 4000,
        throw = 0.25, leave = { material = "fire", chance = 0.08 },
    } },
    { emit = { particle = "spark", n = 30, spread = 120 } },
    { light = { colour = { r = 1, g = 0.8, b = 0.5 }, radius = 60, ticks = 12 } },
    { signal = "shake" },
}
```

The parts:

| Part | What it does |
|------|--------------|
| `explode` | Carves along rays (D4): `radius`, `strength`; throws `throw` of it and leaves `leave` (D5); pushes bodies and characters within the radius away, `push` at the centre, less towards the edge |
| `spawn` | Fills a circle with a material, as `spawn_circle`, each cell with `chance`; only where there is air, unless `over` names what it may fill |
| `carve` | Carves a circle by `strength`, as `explode` without the push |
| `emit` | Visual particles, as `world.emit`: `particle`, `n`, `vx`, `vy`, `spread` |
| `light` | A light, as `world.add_light`, for `ticks`, fading if `fade`; on a projectile, it moves with it |
| `push` | An impulse to the bodies and characters within `radius` |
| `projectile` | A point that flies (D3), with its own `trail` of parts, run along its path, and `on_hit` and `on_end`, effects by name |
| `effect` | Another effect by name, here, with `count` of them and a `spread` of directions, so a bomb breaks into bomblets |
| `signal` | Calls `on_effect` with this name (D6) |

Any part may have `at`, the tick after the effect starts that it runs at (0 by default);
`every` and `times`, to repeat; and `chance`. A part of a `trail` runs at each point of the
projectile's path, `every` that many cells along it.

Directions are relative to the effect's own: `world.play` gives it a velocity, or an
angle, and a projectile takes its direction from it, so the same fire bolt flies wherever
it is thrown.

**In the tick.** Effects run after the bodies are stamped and before the triggers look
(design 0039), so a trigger sees what an effect did in the same tick. A projectile moves
and casts against the grid as stamped; an explosion carves cells and bodies' cells, and the
bodies it carved are rebuilt at the next tick, as any carved body is. Randomness is
keyed on the world's seed, the tick and the effect's id, as the grid's is.

**Hardness.** `MaterialDef` gets `float hardness`, 0 if not set. In the standard
materials: 0 for air, the gases, the liquids and fire; sand 2; embers and wood 5; stone
20. A game's own materials set theirs: the roguelike's brick and glass, say, and its
floors' outer rock past any strength, so a blast can't open the edge of a level. The
world's edge stops a ray, as it stops everything.

**The C++ API**, in `include/mote/world.h`: `define_effect(name, EffectDef)`, with
`EffectDef` the parts as C++ structs; `play(name, PlayAt)`, giving an `EffectId`;
`stop_effect(id)`; `effect(id)`, what it is now; `for_each_effect`; and
`effect_events()`, for the hook. The Lua functions read a table into an `EffectDef`, and
name what is wrong in it, as `world.add_trigger` does.

**The Lua API.** `world.define_effect(name, table)`, `world.play(name, x, y [, opts])`
with `opts` `{ vx, vy }` or `{ angle, speed }` and `by`, the body that made it, which its
projectiles don't hit at first; `world.stop_effect(id)`; `world.effect(id)`. A game loads
its effects at the start:

```lua
for _, name in ipairs({ "fire_bolt", "small_blast" }) do
    world.define_effect(name, require("effects." .. name))
end
```

`require` keeps what it loaded, so a reload, which makes a new Lua state, reads the files
again.

**Saving and Sonde** as D7 and D9.

**The roguelike** uses it for its scroll of fire, which becomes an effect file, and a
scroll of fire bolts, which fires one toward the pointer: Mote used on Mote, and the test
of the format.

**The showcase** gets a bay of effects: a wall of stone with softer rock behind, to show
the shelter of D4, and the effects in turn.

**Tests:**
- A blast in sand carves a hole of about its radius; in stone, less; behind a wall of a
  material harder than its strength, nothing.
- What a blast throws lands, and the cells it carved, thrown and left add up.
- A projectile flies as far as its speed and lifetime say, bounces off stone, passes
  through what it is told to, and starts its `on_hit` effect where it hit.
- A trail leaves its material every `every` cells.
- A part with `every` and `times` runs that many times.
- `on_effect` hears a hit, a signal and an end, in that order.
- A saved world keeps an effect in flight, and goes on the same.
- A redefinition takes effect for the effects in flight.
- The same plays give the same world.
- A bad table is refused, with the field named.

## Implementation notes

"Implement design 0040: effects" (2026-12-29):

- **Every ray of a blast reads the world as it was before the blast.** The first version
  carved as each ray went, so a ray found the cells an earlier one had carved near the
  centre already air, and went on through them for nothing: a blast of strength 100 in
  stone carved more than twice the 5 cells deep it should, and went through a wall that
  should have sheltered what was behind it. The rays now mark what they carve, and the
  cells are carved after, each once, in the order of the grid.
- **A carved cell is thrown as a body throws what it pushes aside** (design 0005, D7): a
  powder thrown slower than 4 cells a second is put back at once rather than flown.
- **A cell in flight could be lost.** One that landed where the grid had filled its cell,
  buried in a heap that had fallen over it, found no free cell within 8, and went. A
  blast in sand lost 13 of the 249 grains it threw. It now goes to the first air above it
  through powders and liquids, or failing that the nearest air within 64 cells; this
  helps the cells bodies throw too.
- **Hardness.** `MaterialDef::hardness` is 0 unless set, which carves freely; infinity,
  `math.huge` in Lua, never carves. Whether a cell is carved at all goes by its state:
  liquids and gases aren't, whatever their hardness. The standard materials' values are
  as the design gave them; the roguelike's brick is 30, so a fire bolt's blast of
  strength 60 bites 2 cells into a wall, and its gold 40 and drains 60. The roguelike's
  map fills its world, and the world's edge stops a ray, so no material needs a hardness
  past any strength.
- **Directions.** Only a `projectile` and an `effect` part take their effect's
  direction. The others are as written, so a blast's sparks rise whichever way the bolt
  that set it off was flying.
- **Units.** `push` is a speed, in cells a second at the centre, not the impulse the
  design's example had (4000); `throw_speed` is the speed of a thrown cell at the centre,
  120 by default.
- **A projectile already fired keeps the part that fired it,** when its definition is
  given again: it holds the old definition, which isn't copied. Effects in flight run
  their parts from the new one, as D7 says.
- **What an effect starts starts at the next tick,** whether from `world.play`, a part, a
  hit or an end, so a chain can't run away within one. `times = 0` repeats a part until
  its effect is stopped, and a part that runs more than once needs an `every`. At most
  4096 effects and 4096 projectiles are in flight; past that, a play or a shot does
  nothing.
- **A projectile isn't drawn.** It is seen by its trail and its light; the showcase's
  bomblets had neither at first, and couldn't be seen.
- **`world.play`'s `angle`** takes a `speed` of 1 if none is given, as the effect's
  direction is kept as its velocity.
- **The showcase's third storey.** Its eight bays filled its world, so it is 9 chunks
  high, not 6, and the Effects bay is the first of a third storey; the others stay where
  they were.
- **The roguelike.** The scroll of fire is `effects/fire_burst.lua`: sixteen flames that
  fly out about twelve cells, leaving fire, which misses the reader but whose fire
  doesn't. A new scroll of fire bolts fires `effects/fire_bolt.lua` toward the pointer;
  its hits hurt a creature by 4 in the game's `on_effect`. A sixth kind of scroll
  changes which items a floor is dealt.
- **Not measured:** the cost of a big blast, the first open question.

## Alternatives considered

- **Effects as Lua code that calls the world,** with a helper library. What the
  roguelike does now; see D2.
- **Explosions as a material,** as The Powder Toy's: a cell that reacts into fire and
  pressure. Mote has no pressure, and a reaction has no radius or strength.
- **A third kind of particle,** with its own behaviour. The world already has cells in
  flight, which are simulated, and specks, which are looked at; an effect is put
  together from those.

## Open questions

- **The cost of a big blast.** A blast of radius 40 casts about 250 rays of 40 cells: some
  10,000 cells, and as many thrown as its `throw` says, up to the cap of cells in flight.
  To be measured in the showcase; if it is too slow, the rays can share their first
  cells.
- **Hardness values.** The numbers above are a start, to be tuned in the showcase's bay.
- **A projectile that is a body,** such as a thrown bomb that rolls. It is a body the
  game throws, as the roguelike's potions are, with an effect played when it hits:
  `world.watch_hits` and `world.play` already do it.

## References

- [Design 0005: Rigid bodies made of pixels](0005-rigid-bodies.md)
- [Design 0006: Scripting in Lua](0006-scripting.md)
- [Design 0010: State that survives a reload](0010-state-that-survives-a-reload.md)
- [Design 0016: The game loop](0016-the-game-loop.md)
- [Design 0020: Light, sight and memory](0020-light-sight-and-memory.md)
- [Design 0025: Visual particles and wind](0025-visual-particles-and-wind.md)
- [Design 0039: Trigger volumes](0039-trigger-volumes.md)
- [Noita wiki: ConfigExplosion](https://noita.wiki.gg/wiki/Documentation:_ConfigExplosion)
- [Noita wiki: ProjectileComponent](https://noita.wiki.gg/wiki/Documentation:_ProjectileComponent)
- [Noita wiki: ParticleEmitterComponent](https://noita.wiki.gg/wiki/Documentation:_ParticleEmitterComponent)
- [Godot: ParticleProcessMaterial](https://docs.godotengine.org/en/stable/classes/class_particleprocessmaterial.html)
- [Unreal Engine: Overview of Niagara effects](https://dev.epicgames.com/documentation/en-us/unreal-engine/overview-of-niagara-effects-for-unreal-engine)
