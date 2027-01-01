# 0074: What the scripts can read back

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2027-01-01 |
| **Updated** | 2027-01-01 |
| **Implemented in** | "Implement design 0074: what the scripts can read back" (2027-01-01) |
| **Related** | [0020](0020-light-sight-and-memory.md) (lights), [0040](0040-effects.md) (effects and their projectiles), [0005](0005-rigid-bodies.md) (a body's cells in the grid), [0046](0046-saving-to-disk.md) (reading a save), [0072](0072-the-necromancers-tower.md) and [0073](0073-a-chaos-test-of-the-lua-api.md) (where two of these were hit) |

## Summary

Four things a script makes, or that happen to it, that it can't read back: where a
light is, where an effect's projectiles are, how many cells of a material are loose
rather than part of a body, and whether a save read has started the scripts afresh.
Each has cost a workaround in the project's own work. This design adds a reader for
each, in the shape the API already has for bodies and triggers: `world.light(id)` and
`world.lights()`, `world.projectiles(effect)`, a `loose` option on `world.count`, and a
count of save reads beside the count of reloads. Sonde's `light` and `effects` objects
show the lights and projectiles too.

## Motivation

Four open rough edges (docs/rough-edges.md, all 2027-01-01) are one kind of gap:

- **A light can't be read.** `world.add_light` gives an id, and `world.move_light` and
  `world.remove_light` take it, but nothing gives a light's place, colour or radius. The
  chaos test (design 0073) had to check lights by reading `world.light_at` at three
  cells. The C++ API has had `World::light(id)` all along; the binding doesn't offer it.
- **A projectile can't be read.** `world.effect(id)` gives a count of its projectiles,
  and Sonde's `effects` object where each effect was played. Checking design 0070 in the
  roguelike, where a fire bolt went had to be judged from screenshots.
- **A count can't leave bodies out.** `world.count` and `world.material_at` read a body's
  cells as any other: they are in the grid, stamped there (design 0005). The
  necromancer raises skeletons from loose bone (design 0072, D4), and a skeleton is made
  of bone, so his count took in the skeletons he had raised. The game now subtracts each
  skeleton's cells, a loop over every creature near. The guide doesn't say that bodies
  count.
- **A save read can't be told from the outside.** `saves.read` runs `main.lua` afresh,
  with `on_load` in place of `on_start`, but `script_status().reloads` counts only
  reloads. The chaos test's runner lost its tables after one, and could tell only by a
  mark of its own; Sonde's `lua` object shows the same count, so an agent can't tell
  either.

**Goals:** a reader for each, costing the tick nothing; the same shapes as the readers
there are; the chaos test's list (design 0073) given each new function.

**Non-goals:**
- Changing what the world does: no new behaviour, only what can be read.
- Keeping effects' definitions in a saved world, the fifth rough edge of that day. It is
  about what a save holds, not what a script reads, and wants a design of its own.
- Setting a light's colour or radius after it is made (`World::set_light` exists): see
  Open questions.

## Prior art

- **Mote's own readers:** `world.body(id)` and `world.trigger(id)` give a table of the
  thing, or nil once it is gone; `world.bodies_in(x, y, radius)` gives ids, smallest
  first; `world.specks(x0, y0, x1, y1)` gives a list of tables. *Used:* each new reader
  takes one of these shapes.
- **Box2D v3** ([box2d.h](https://github.com/erincatto/box2d/blob/main/include/box2d/box2d.h),
  as vcpkg installs it): every object is read back by its id, `b2Body_GetPosition`,
  with `b2Body_IsValid` for an id whose object is gone. *Used:* by id, with nil for
  gone, as `world.body` already does.
- **The Powder Toy** ([LuaSimulation.cpp](https://github.com/The-Powder-Toy/The-Powder-Toy/blob/master/src/lua/LuaSimulation.cpp);
  its wiki refuses automated readers, so this is from the source):
  `sim.partProperty(id, field)` reads a particle back, nil when its slot is empty;
  `sim.parts()` iterates the live ones; `sim.elementCount(type)` counts a type. It has
  no rigid bodies, so no count to tell them apart, and nothing a host reads to see that
  scripts restarted. *Used:* read by id, nil when gone; a list of live ids.
- **Noita** ([Lua API](https://noita.wiki.gg/wiki/Modding:_Lua_API),
  [LightComponent](https://noita.wiki.gg/wiki/Documentation:_LightComponent),
  [VelocityComponent](https://noita.wiki.gg/wiki/Documentation:_VelocityComponent)):
  a projectile is an entity, found by tag near a point
  (`EntityGetInRadiusWithTag`), its place from `EntityGetTransform` and its velocity from
  its `VelocityComponent`; a light is a component whose fields (`radius`, `r`, `g`, `b`,
  offsets) are read as any component's. The wiki shows no function that counts materials
  in an area. *Used:* a projectile's place and velocity, in the world's units. *Not
  suitable:* entities and components, a model Mote doesn't have.

## Decisions

### D1. How a light is read

- **A (recommended): `world.light(id)`, and `world.lights()` for the ids.**
  `world.light(id)` gives a table as `world.add_light` takes it (`x`, `y`, `body`,
  `colour`, `radius`, `flicker`), or nil once the light is gone, as `world.body` does.
  `world.lights()` gives every light's id, smallest first, as `world.bodies_in` does,
  so a check can go over all of them. Both read what the world keeps; the tick doesn't
  change.
- B: `world.light(id)` alone. Enough for a script that keeps its ids; but nothing can
  find the lights an effect or another script made, and the chaos test's check would
  still miss them.
- C: leave it to `world.light_at`. No new API, but it gives light at a cell, not the
  light, and is what the chaos test had to settle for.

*Decided (2027-01-01):* A, as recommended.

### D2. How a projectile is read

- **A (recommended): `world.projectiles(effect)`, a list of tables.** Each gives `x`,
  `y`, `vx` and `vy` (cells a second, as `world.body` gives) and `age` (ticks), in the
  order they were loosed; an empty list for an effect with none, and nil for an effect
  that has ended. `world.effect(id).projectiles` stays a count. In C++,
  `World::projectiles(EffectId)` gives the same, from the list the world keeps.
- B: `world.effect(id).projectiles` becomes that list. One place to look, but the field
  changes from a number to a table under every script that reads it.
- C: `world.projectiles_in(x0, y0, x1, y1)`, by place, as `world.specks` is. Finds
  projectiles nobody has an effect's id for, but a game asks about its own spell far
  more often than about a rectangle.

*Decided (2027-01-01):* A, as recommended.

### D3. How loose cells are counted

- **A (recommended): a `loose` option on `world.count`, and the guide says bodies
  count.** `world.count(x, y, radius, material, { loose = true })`, and
  `world.count(material, { loose = true })`, leave out the cells of bodies and
  characters: a body's cell is marked in the grid (design 0005, D1), so the count reads
  the mark as it goes, with no loop over bodies. Without the option, counts stay as they
  are. `world.material_at` stays as it is; `world.body_at` already says whether a cell is
  a body's.
- B: a function of its own, `world.count_loose`. As cheap, but a second name for one
  question, and a third when the next option comes.
- C: counts leave bodies out always. What the necromancer wanted, but a game that counts
  the wood of its crates, or the gold a player carries, would count less without
  warning.

*Decided (2027-01-01):* A, as recommended.

### D4. How a save read is told

- **A (recommended): a count of its own, `ScriptStatus::reads`,** beside `reloads`, and
  shown by Sonde's `lua` object as `reads`. A read differs from a reload: it puts in the
  save's world and `keep`, and calls `on_load`; a reload keeps the world. Something that
  must know the scripts started afresh watches both.
- B: count a read as a reload. One count to watch; but the loop reads `reloads` to read
  the backdrops' pictures again (design 0042, D5), which a read needn't, and a reader
  can't tell which happened.
- C: one count of every fresh state (start, reload, read), `ScriptStatus::states`. The
  simplest for a watcher, but says less than A, and A's two counts add up to it.

*Decided (2027-01-01):* A, as recommended.

### D5. What Sonde shows

- **A (recommended): the lights and the projectiles as tables.** Sonde's `light` object
  gains a `lights` table, a row a light (`id`, `x`, `y`, `body`, `r`, `g`, `b`,
  `radius`), and `effects` a `projectiles` table (`effect`, `x`, `y`, `vx`, `vy`,
  `age`), read with `model_read` as `characters` and `pixel_bodies` are. An agent sees
  where a bolt is without a screenshot, and without writing the same Lua each time
  (AGENTS.md, "A probe written a third time").
- B: nothing in Sonde; `lua.run` with the new functions. No change to the objects, but
  the probe is written by hand each time.

*Decided (2027-01-01):* A, as recommended.

## Design

The recommendations, as one whole.

### The functions

| Function | Gives |
|---|---|
| `world.light(id)` | `{ x, y, body, colour = { r, g, b }, radius, flicker = { amount, colour, rate, size } }`, as `world.add_light` takes it; nil once the light is gone |
| `world.lights()` | Every light's id, smallest first |
| `world.projectiles(effect)` | A list of `{ x, y, vx, vy, age }`, in the order they were loosed; nil once the effect has ended |
| `world.count(x, y, radius, material[, options])`, `world.count(material[, options])` | As now; `options.loose` leaves out the cells of bodies and characters |

A light that rides on a body gives its `x` and `y` from the body's centre, as it was
given, and `body` its id; a light that rides on nothing gives `body` 0.

### In C++

- `World::light(LightId)` and `World::light_count()` exist; `World::lights()` gives the
  ids.
- `World::projectiles(EffectId)` gives `std::optional<std::vector<ProjectileState>>`,
  `ProjectileState` being `x`, `y`, `vx`, `vy` and `age`.
- `World::count(..., Count which = Count::all)`, with `Count::loose` reading the grid's
  body mark.
- `ScriptStatus::reads`, counted when a save read succeeds.

### Sonde

`light` gains the table `lights`, `effects` the table `projectiles`, and `lua` the
property `reads`, each with a description, as design 0059 asks.

### Tests and the chaos test

Each function gets unit tests: a light read back as made, moved and after it is
removed; a bolt's projectiles as they fly and once it ends; loose counts beside a body
of the material; `reads` after `saves.read`. `tests/chaos/api.lua` gains an entry for
each new function and the option, and the chaos test's runner drops its own mark for
a save read in favour of `reads`, and its light check in favour of `world.lights()`.

### The guide

scripting.md's tables gain the functions, and say that `world.count` and
`world.material_at` read bodies' cells; developing.md's Sonde section, the new tables.

## Alternatives considered

- **One general reader,** `world.get(kind, id)`: fewer names, but every other reader in
  the API is named for what it reads, and a table's fields would differ by kind anyway.
- **Events in place of readers:** `on_light`, `on_projectile` each tick. A script that
  wants to know where a bolt is now would keep its own copy, which is what a reader
  saves it from.

## Open questions

- Whether `world.set_light(id, def)` should come with `world.light`: the C++ API has
  `World::set_light`, and a torch that dims as it burns down would use it. It changes
  the world, so it is left out of a design about reading.
- Whether `world.material_at` should take the same option. `world.body_at` answers the
  same question for one cell, so it is left as it is until a game needs it.

## References

- docs/rough-edges.md: the four entries of 2027-01-01 this answers.
- `include/mote/world.h`: `light`, `light_count`, `effect`, `for_each_effect`, `count`.
- `src/world/world_impl.h`: `Projectile`; `src/world/cell.h`: `body_flag`.
- `src/scripting/lua_light.cpp`, `lua_world.cpp`: the bindings.
- `src/scripting/scripts.cpp`: `Scripts::read_save`, `Scripts::reload`.
- `src/introspection/introspection.cpp`: the `light`, `effects` and `lua` objects.
- `tests/chaos/`: the chaos test's list and runner.
- `examples/roguelike/scripts/creatures.lua`: the necromancer's `bone_count` and `loose_bone`.

## Implementation notes

From "Implement design 0074: what the scripts can read back" (2027-01-01):

- **D5: the projectiles are an object of their own, `projectiles`,** not a second table
  of `effects`. A Sonde object has one table, and `effects`' is the effects. Its count
  is `projectile_count()`; its rows are in the order of the effects' ids, then as the
  projectiles were loosed.
- **The necromancer's count was wrong both ways.** The game took off each skeleton near
  him whole, which could count too few; and it counted the 11 cells of bone he carries
  himself, as they aren't a skeleton's, which counted too many. After raising one from
  a pile of 75, he still saw 46 and kept trying to raise another, where now he casts at
  the player: his first acid bolt in the tower's test came at tick 76, not 104. Acid
  eats bone in its path, so the test, which read the pile after 120 ticks, now reads it
  at the raise.
- **A read is counted where the scripts start with the save's world,** in both of
  `Scripts::read_save`'s ways of succeeding; a read that fails puts back the world as it
  was and isn't counted.
- **Checked in the roguelike through Sonde,** at the tower's foot: 2,234 cells of bone,
  1,450 of them loose; a light added on the player read back with its body, at 0, −4,
  and as a row of `light`; a bolt played at 40 cells a second read back at `vx` 40 and
  as a row of `projectiles`; `lua`'s `reads` went from 0 to 1 on `saves.read`, and
  `reloads` stayed 0.
