# 0022: How gases rise

| | |
|---|---|
| **Status** | Accepted |
| **Created** | 2026-12-28 |
| **Updated** | 2026-12-28 |
| **Updates** | [0003](0003-the-pixel-grid.md) (D2, how a gas moves; D3, the update order) |
| **Related** | [0021](0021-firelight-and-the-edges-of-sight.md) (firelight), the [roadmap](../roadmap.md#next)'s wind field |

## Summary

Fire, smoke and steam rise in rigid bands, like the rungs of a ladder. Two things in the
grid cause it: a gas rises exactly one cell every tick, so nothing it starts with ever
breaks up; and the rows are updated bottom first, so a mass of gas peels apart into
stripes as it rises. This document makes a gas rise unevenly and sway, updates gases
top row first, and feeds the roguelike's brazier from glowing coals rather than by
whole rows.

## Motivation

Measured through Sonde in "Implement design 0021: firelight and the edges of sight"
(2026-12-28), on the roguelike's first level:

- **The brazier's column** of fire, counted row by row from the bottom, read
  `500500500500…`: five fire cells, then two empty rows, all the way up. The smoke above
  it keeps the same bands.
- **A block of steam,** 6 × 6, put in open air, read `6 2 6 4 6 5 5 1 1` after 17 ticks:
  the block had stretched to 9 rows of full and sparse rows in turn.

The causes, in `src/world.cpp`:

- **`rise` moves a gas up one cell whenever there is room.** Only when straight up is
  blocked does it go diagonally, and it spreads sideways only when it can't rise. Every
  cell of a gas rises at the same speed, so whatever pattern it starts with, it keeps
  until it fades.
- **The brazier adds whole rows.** `level.tick` fills the five cells above its block
  every third tick: rows three cells apart, which then rise in step.
- **Rows are updated bottom first** (design 0003, D3), which suits what falls: a falling
  cell moves into space already settled this tick. For what rises it is the wrong way
  round. In a block of gas, a cell can't rise while the cell above it hasn't moved yet,
  so only the top row rises; the next tick the row below follows, a row behind. The
  block draws out into stripes.

Goals:

- a flame flickers and sways as it rises, and its smoke billows;
- a mass of gas rises together, without striping;
- each material can be tuned: fire licks upwards fast, smoke drifts;
- the grid stays deterministic: the same seed gives the same world.

Non-goals:

- **A wind field.** Gases carried by moving air, which Powder Toy has, are the roadmap's
  "visual particles and wind". This document's sway is a stand-in for it.
- **Faster gases.** A cell moves at most one row a tick when it rises, as now.
- **Liquids and powders,** which fall and are unchanged.

## Prior art

- **Sandspiel** ([`species.rs`](https://github.com/MaxBittker/sandspiel/blob/master/crate/src/species.rs)):
  *used* for the idea that a gas moves at random. `update_gas` moves a gas cell to a
  random neighbour each tick if it is empty, with no pull upwards at all; fire moves the
  same way, and pushes its fluid simulation upwards (`update_fire` writes a wind of
  `dy: 150`), so it rises only by that field. *Not suitable as it is:* with no pull
  upwards, Mote's smoke would wander rather than rise. It has nothing against banding,
  and needs none: random moves don't keep a pattern.
- **The Powder Toy**
  ([`Simulation.cpp`](https://github.com/The-Powder-Toy/The-Powder-Toy/blob/master/src/simulation/Simulation.cpp)):
  *used* for the shape of the numbers. A particle has a velocity; each tick a gas gets a
  random kick on each axis, scaled by its element's `Diffusion`, and the air's velocity
  carries it, by its `Advection` and `AirDrag`. So how much a gas wanders is a property
  of the material, as D4 makes it here. *Not suitable now:* velocities and an air field
  are the wind field this document leaves for later. Only part of the file could be
  read, and its element values weren't.
- **Noita** ([GDC 2019 talk](https://gdcvault.com/play/1025695/Exploring-the-Tech-and-Design)):
  *not found.* No written source on how its fire or gases move was found; the talk is a
  video.

## Decisions

### D1. How a gas rises

- **A (recommended): with a chance a tick, its material's `rise`.** Each tick, a gas
  cell rises with that chance, and otherwise stays or drifts (D2). Cells of one gas then
  rise at different speeds, so a pattern breaks up as it rises: two rows three cells
  apart meet, on average, within a few rows when `rise` is well below 1. A cell still rises at most a row a tick, so a gas's speed is
  `rise` rows a tick on average. The draw is the cell's own (as `side` and `spread_side`
  are now), so the grid stays deterministic.
- B: a random walk with a pull upwards: each tick a gas moves to a random neighbour,
  upwards more often. As Sandspiel, with a bias. It breaks patterns up most, and
  rising and wandering can't be tuned apart.
- C: keep it, and feed the brazier unevenly (D5). The brazier's bands would go; a block
  of steam or smoke from a fire would still rise in lockstep.

*Decided (2026-12-28):* A, as recommended.

### D2. How a gas sways

- **A (recommended): sideways by a breeze, a smooth noise in space and time, as much
  as its material's `drift`.** When a gas cell rises, it goes diagonally, left or right
  as the breeze at its place leans, with a chance of `drift` times how strongly it
  leans. The breeze is the same smooth noise as flicker's (design 0021, D5), in patches
  of 16 cells changing about once a second, so neighbouring cells sway together: a flame
  bends, then bends back. It is a function of the tick, the place and the seed, so it
  is deterministic. The wind field, later, replaces the breeze.
- B: sideways at random, each cell on its own, with a chance of `drift`. Simple; a flame
  would fizz rather than sway, as each cell jitters alone.
- C: no sway: gases rise straight, and only D1 breaks them up. A column stays a column.

*Decided (2026-12-28):* A, as recommended.

### D3. The update order for gases

- **A (recommended): gases top row first, after the rest bottom row first.** A chunk's
  visit sweeps its rows bottom first for powders and liquids, as now, then top first for
  gases. A gas cell then finds the cell above already moved out of the way, and a block
  rises as a block. The direction along each row alternates in both sweeps, as now.
  Cost: a second sweep over the chunk's awake rows, reading each cell's state.
- B: keep bottom first, and rely on D1 to hide the striping. The stripes would be
  irregular rather than gone: a block would still draw out, row by row.
- C: alternate the sweep's direction by tick, for everything. Gases would stripe every
  other tick rather than every tick, and so would sand falling as a block.

*Decided (2026-12-28):* A, as recommended.

### D4. The new numbers

- **A (recommended): two optional fields in `MaterialDef`, `rise` and `drift`, from 0
  to 1, with defaults from the density.** With no `rise`, a gas rises more readily the
  lighter it is than air: 1 − its density ÷ air's, at least 0.2. Fire (0.0004) gets 0.6,
  steam (0.0005) 0.5, smoke (0.0006) 0.4. With no `drift`, 0.3. The standard materials
  set their own: fire 0.85 and 0.5, which licks up fast and sways; smoke 0.5 and 0.6,
  which billows; steam 0.6 and 0.4. Liquids and powders ignore both.
- B: no new fields: both from the density alone. Nothing to tune, and nothing to set
  apart: fire would rise at 0.6, little faster than steam, and sway no more than
  smoke.
- C: one field, `turbulence`, for both, rising less readily the more it sways. Fewer
  numbers, and the two can't be set apart: fast and steady, or slow and swaying.

*Decided (2026-12-28):* A, as recommended.

### D5. The roguelike's brazier

- **A (recommended): a bed of coals, a material that glows and gives off fire into the
  air above it, by a reaction, as embers do.** `coals`: a solid that never burns away,
  glowing as embers do, with the reaction "coals next to air: the air becomes fire,
  with probability 0.3". The brazier is a stone block topped with a row of coals;
  `level.tick` no longer spawns fire. Fire then starts at random cells and ticks, as
  burning wood's does, and the coals light the brazier by their glow.
- B: keep the script, and spawn each cell's fire with a chance each tick. It does what A
  does, by script, and the brazier has no coals to see.
- C: keep the rows. With D1 to D3 they would break up a few cells above the brazier.

*Decided (2026-12-28):* A, as recommended.

## Design

### Rising

`World::Impl::rise(x, y)`, for a gas cell, each tick:

1. With probability 1 − `rise` (the cell's own draw, `Purpose::rise`), it doesn't rise
   this tick, and spreads sideways as now if its material spreads.
2. Otherwise the breeze at (x, y) this tick, b from −1 to 1, gives the side, left for
   b < 0. With probability `drift` × |b| (`Purpose::drift`), it tries that diagonal
   first; then straight up; then the other diagonal. Without the drift: straight up,
   then the diagonals, as now.
3. It moves into the first of those it may displace (lighter gases rise through heavier
   ones, as now).

The breeze: smooth noise in [−1, 1] over patches of 16 cells, changing once a second,
from the lattice the flicker uses, with its own seed. It is in `src/hash.h` or a new
`src/noise.h`, shared by the flicker and the breeze.

### The update order

`World::Impl::visit(chunk)` sweeps the chunk's awake rows twice:

1. bottom row first, updating every cell that isn't a gas;
2. top row first, updating the gases.

The `moved` flag still keeps a cell from moving twice in a tick. A gas cell's lifetime
and reactions run in the second sweep, with its move; a cell that a reaction turns into
a gas in the first sweep waits for the next tick.

### Materials

`MaterialDef` gains `std::optional<float> rise` and `std::optional<float> drift`, from 0
to 1, checked when added. `CompiledMaterials` gains `rise(id)` and `drift(id)`, with the
defaults of D4. The standard materials set fire's, smoke's and steam's.

### The roguelike

- A material `coals`: solid, glowing as embers do (the same glow and flicker), never
  burning away, with the reaction "coals next to air: the air becomes fire, with
  probability 0.3". Water puts coals out, as it does embers: they become stone.
- `level.build` tops the brazier with a row of coals; `level.tick` goes.

### Testing

- A block of steam in still air rises as a block: after 20 ticks, no two rows within it
  differ by more than half its width, where today they alternate full and sparse.
- A row source of gas, as the brazier was, gives no bands: the counts of gas a row, 20
  rows above it, show no period of 3.
- Rising at `rise` 0.5 averages half a row a tick, within a margin.
- The same seed gives the same world, as the tick's determinism tests check now.
- A gas of `drift` 0 rises straight up in still air.

### Cost

Two draws a gas cell a tick where there was one, a breeze sample where it rises, and a
second sweep over each awake chunk's rows. Measured, debug and release, in the
implementation notes: the fountain test on the first level, and a room full of smoke.

## Alternatives considered

- **A velocity for each gas cell,** as Powder Toy has, with random kicks and drag. It
  gives momentum and real wind, and needs a velocity a cell, two floats added to the
  cell, which design 0003's cell layout keeps small. It belongs with the wind field.
- **Fixing the brazier alone** (D1, C): the cheapest change, and it leaves every other
  gas banded.

## Open questions

- Should the breeze be the start of the wind field, settable from Lua (a gust from an
  open door), or stay a stand-in until then?
- Could fire rise faster than a row a tick, as flames do, without breaking the
  checkerboard's 32-cell bound?

## References

- `src/world.cpp`: `rise`, `spread`, `visit`, `update`.
- `src/hash.h`: the draws and their purposes.
- `src/materials.cpp`, `include/mote/materials.h`: the material table.
- `examples/roguelike/scripts/level.lua`, `examples/roguelike/materials.cpp`: the
  brazier.
- [Design 0003](0003-the-pixel-grid.md), D2 and D3.
