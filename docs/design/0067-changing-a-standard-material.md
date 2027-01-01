# 0067: Changing a standard material

| | |
|---|---|
| **Status** | Implemented |
| **Implemented in** | "Implement design 0067: changing a standard material" (2027-01-01) |
| **Created** | 2027-01-01 |
| **Updated** | 2027-01-01 |
| **Updates** | [0003](0003-the-pixel-grid.md) (D2: the material table gains `replace`), [0025](0025-visual-particles-and-wind.md) (D10: the roguelike's water mists) |
| **Related** | [0031](0031-liquids-and-gases-drawn-as-a-medium.md) (the coverings in the standard table) |

## Summary

A game starts from `standard_materials()` and can add to it, but it can't change what
is already there. `Materials::replace(MaterialDef)` puts a new definition in place of the
material of the same name, keeping its id, and checks it as `add` does;
`Materials::replace_particle(ParticleDef)` does the same for a kind of visual particle.
The roguelike is the first user: its water mists, as design 0025 asked.

## Motivation

The open rough edge "A game can't change a standard material" (2026-12-28), checked
against `main` on 2027-01-01:

- `Materials` has `add`, `add_coating`, `add_particle` and the two reactions' `add`, each
  refusing a name already there, and `operator[]`, which gives a `const MaterialDef &`.
  Nothing gives a game a definition it can change.
- **Design 0025, D10** asked for water to mist over the roguelike's pools. Water is a
  standard material, so it doesn't: the design's implementation notes say it "waits on
  that rough edge".
- **Design 0025's sparks** are in the standard table, and fire and embers throw them, for
  every game, because fire is standard and the roguelike, which wanted them, couldn't
  give them to it.
- **Design 0031's coverings** were meant for the roguelike's `materials.cpp`, but water,
  oil, smoke and steam are standard, so they went into `standard_materials()`, for every
  game.

The sparks and coverings are good defaults, and the sandbox looks right with them, so
this design doesn't move them. What it fixes is that a game which wants otherwise has no
way to say so.

Non-goals:

- **Changing a reaction.** Reactions have no name to replace them by; a game that needs
  to change a standard one is a rough edge of its own, when one does.
- **Materials from Lua.** The material table is C++ (design 0003, D2; design 0031 left Lua
  unchanged), and stays so.
- **Changing a material while the world runs.** A `World` resolves the table's names
  when it is made; `replace` is for before then, as `add` is.

## Prior art

- **Noita** ([Modding: Making a custom
  material](https://noita.wiki.gg/wiki/Modding:_Making_a_custom_material), read
  2027-01-01): a mod adds a materials file with `ModMaterialsFileAdd`. `<CellDataChild
  _parent="sand" …>` makes a material from another, and a material "with an already
  existing name … will overwrite the previously defined material". So a change to a
  standard material is a new definition under its name. *Used* for D1: replace by name,
  with a whole definition, started from the old one as `_parent` does. *Not used*: the
  overwrite by an add of the same name, which would make a misspelt new material, or a
  second one of a name, silently replace another, where Mote's `add` refuses it today.
- **The Powder Toy**'s Lua API for elements (`elements.property`, `elements.element`):
  *not read*. Its wiki ([Lua API:
  Elements](https://powdertoy.co.uk/Wiki/W/Lua_API:Elements.html)) refused an automated
  fetch, and I don't want to rely on memory.
- **Sandspiel** ([species.rs](https://github.com/MaxBittker/sandspiel/blob/master/crate/src/species.rs)):
  its elements are a fixed Rust `enum Species`, each behaviour a `match` arm, with no way
  to override one; its README names editing elements as a goal. *Not suitable*: there
  is nothing to change from outside.
- **Mote's own `Materials::add`** (`src/world/materials.cpp`): every field is checked
  when it is added, with a message naming the material. *Used* for D1: `replace` runs the
  same checks.

## Decisions

### D1. How a game changes a material

- **A (recommended): `Materials::replace(MaterialDef)`, by name.** The new definition
  takes the place of the material of the same name, which keeps its id, and is checked
  as `add` checks it. It throws `std::out_of_range` for a name that isn't there, and
  refuses `air`, id 0, which the engine treats as the empty cell. A game copies the old
  definition, changes it and puts it back:

  ```cpp
  mote::MaterialDef water = m[m.id("water")];
  water.emits = mote::Emits{ .particle = "mist", .chance = 0.002f, .vy = -2 };
  m.replace(std::move(water));
  ```

  Nothing in the table can be left invalid, and a misspelt name fails at once.
- B: `MaterialDef &Materials::edit(std::string_view name)`, as the rough edge proposed.
  One line shorter, but the reference skips `add`'s checks: a bad value would be found,
  if at all, when a `World` is made, with no name to it; and the reference is good only
  until the next `add`.
- C: `add` replaces a material of the same name, as Noita's files do. No new function,
  but a second material of a name, or a typo, silently replaces another.

*Decided (2027-01-01):* A, as recommended.

### D2. Which tables have it

- **A (recommended): materials and visual particles,** `replace` and
  `replace_particle`. The standard table has both (`spark` is a standard particle), so a
  game could want to change either.
- B: materials only. `spark` couldn't be changed; a game could still add a particle of
  its own and point its materials at it.
- C: materials, particles and coatings, and a way to remove reactions. The standard
  table has no coatings, and reactions have no name to be replaced by; each would be
  API for no case yet.

*Decided (2027-01-01):* A, as recommended.

### D3. The first user

- **A (recommended): the roguelike's water mists,** design 0025's D10. Its
  `materials.cpp` adds a `mist` particle (pale, rising slowly, carried by the wind,
  short-lived) and replaces `water` with one that emits it from its open face, rarely
  enough that a pool mists and a flood doesn't fog the screen. The values are tuned by
  eye in the game.
- B: the roguelike takes the sparks or coverings back from the standard table to its
  own. That changes what the sandbox and every other game get, to undo what 0025 and
  0031 settled.
- C: no user yet. The rough edge would be fixed in name only.

*Decided (2027-01-01):* A, as recommended.

## Design

```cpp
class Materials
{
public:
    // ...
    /// Puts `material` in place of the material of the same name, which keeps its id
    /// (design 0067, D1), checked as add() checks it. Throws std::out_of_range for a name
    /// that isn't there, and std::invalid_argument for air or a value add() refuses.
    void replace(MaterialDef material);
    /// The same for a kind of visual particle (D2).
    void replace_particle(ParticleDef particle);
};
```

`add`'s checks move into a function of their own that `add` and `replace` both call, as
do `add_particle`'s for `replace_particle`. What another material names it by (a
reaction, `becomes`) is by name and is resolved when the `World` is made, so it follows
the new definition.

In the roguelike's `materials()`, after `standard_materials()`:

```cpp
m.add_particle({ .name = "mist", /* pale, rising slowly, short-lived */ });
mote::MaterialDef water = m[m.id("water")];
water.emits = mote::Emits{ .particle = "mist", .chance = 0.002f, .vy = -2, .spread = 1 };
m.replace(std::move(water));
```

The scripting guide's section on visual particles, which says where a material's
`emits` is set, says that a standard material is changed with `replace`.

## Alternatives considered

- **A `MaterialDef` with a parent** (Noita's `_parent`): an `add` with `.parent =
  "water"` that takes every field not set from water. Designated initialisers can't tell
  a field left out from one set to its default, so the engine couldn't know which to
  take; copying the definition does the same, plainly.
- **A game builds its own table without `standard_materials()`.** It can today, but
  then copies the engine's materials and reactions and falls behind their changes, and
  what the engine tunes (design 0035's fire, 0037's steam) it would have to copy again.

## Implementation notes

From "Implement design 0067: changing a standard material" (2027-01-01):

- **`add`'s checks are functions of their own,** `check_material` and `check_particle`
  in `src/world/materials.cpp`, which `add`, `replace`, `add_particle` and
  `replace_particle` call. A refused replacement leaves the table as it was.
- **The mist, tuned through Sonde.** In the roguelike, started with `--start dungeon`, a
  pool of water 61 cells wide was made beside the player (`world.fill_rect` through
  `lua.run`), and `tools/sonde/watch.js` counted the `mist` specks over it. With the
  first values (gravity −0.03, drag 0.08, chance 0.05) 2 to 4 specks sat on the surface,
  at −0.2 cells a second. The values kept are gravity −0.2, drag 0.04, a life of 90 to
  180 ticks, and an emit chance of 0.1 at −3 cells a second: 6 to 9 specks at once,
  rising about 5 cells over the water. A screenshot of the window showed them as pale
  wisps over the pool.

## Open questions

- Whether a game will want to change air: its colour is the empty world's. D1 refuses it,
  since the engine treats air, id 0, as the empty cell; a later design could let its
  colours change and nothing else.

## References

- `include/mote/materials.h`, `src/world/materials.cpp`: `Materials`,
  `standard_materials()`
- `examples/roguelike/materials.cpp`: the roguelike's table
- `docs/rough-edges.md`: "A game can't change a standard material" (2026-12-28)
- Design 0025's implementation notes: the sparks in the standard table, and water that
  doesn't mist
- Design 0031's implementation notes: the coverings in the standard table
