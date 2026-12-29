# 0034: Falling and spreading

| | |
|---|---|
| **Status** | Implemented |
| **Implemented in** | "Implement design 0034: falling and spreading" (2026-12-29) |
| **Created** | 2026-12-29 |
| **Updated** | 2026-12-29 |
| **Updates** | [0003](0003-the-pixel-grid.md) (D2: how powders and liquids move), [0028](0028-liquids-that-settle.md) (D4: where a liquid goes sideways), [0033](0033-the-order-of-the-chunks.md) (D1 and D3: the order within a chunk row, and what it leaves threads) |
| **Related** | [0022](0022-how-gases-rise.md) (how gases rise, unchanged), [0032](0032-a-showcase-scene.md) (the showcase) |

## Summary

With design 0033's chunk order built (on the branch `implement-0033`, not yet merged),
the maintainer looked again in the sandbox, on 2026-12-29, and found four things still
wrong with how things fall and spread:
- water and oil still pile up at a chunk's edge;
- what falls makes a ladder of U shapes;
- sand on a heap shows sharp, stepped bars;
- liquids pile up almost like a solid, because they move much faster down than sideways.

Spikes found a cause and a fix for each:
- sweep each row of cells across its whole chunk row, not chunk by chunk;
- vary a falling cell's speed a little each tick;
- let a liquid flow before it slides, as far as its spread takes it, with more spread;
- give a powder a chance to hold where it could slide.

## Motivation

What the maintainer saw, and what was measured (a 10 × 6-chunk basin, pours by Lua
through Sonde in the sandbox, and scratch tests):

- **The pileup at chunk edges.** Design 0033 orders the chunk rows, but within a chunk
  row it still visits the cells one chunk at a time: the left chunk's every row, then
  the right's, or the other way round. Inside a chunk, a row is swept in one direction,
  alternating by row (design 0003, D3); at the edge between two chunks, in half the rows,
  the order runs against that direction, so a cell flowing across finds its neighbour
  not yet moved. Water poured at x 160 for 400 ticks: 100 ticks after the pour stops it
  is a flat mesa 37 to 43 cells high on the chunk from x 128 to 191, with a drop of 10
  at x 192; at 200 ticks, steps at both edges. Swept row by row across the chunk row, it
  is a smooth hill at 100 ticks and level at 200.
- **The ladder of U shapes.** Every falling cell gains a cell a tick of speed, up to 8,
  and all in step. A steady source sends out one layer a tick; at full speed the layers
  are exactly 8 rows apart, with nothing between. The brush's layers are the lower arc
  of its disc: U shapes. A stream poured every tick for 120 ticks: 97 of the 260 rows it
  falls through are empty, in 64 gaps. A waterfall off a ledge does the same.
- **Sand's sharp laddering.** A powder slides one cell diagonally, so a heap is 45°, in
  stairs of one cell. Each U layer lands on the heap and slides off it as a row, leaving
  bars sticking out of its sides: of the 44 rows of a heap's side, poured for 300 ticks,
  none steps out by exactly one cell, and 22 jump by 3 or more.
- **Liquids pile up like a solid.** A liquid that lands on a slope slides, as sand does,
  before it flows (design 0003, D2), and when it flows it goes to the *nearest* place it
  can fall (design 0028, D4), which on a slope is the next cell. So on a heap it moves a
  cell a tick, whatever its `spread`, while it falls 8. Water poured at x 160 for 300
  ticks stands 31 cells higher 8 cells from the stream than 40 cells from it: a slope of
  44°, as steep as sand's.

**Goals.** No chunk edge shows. A falling stream reads as a stream. A heap of sand looks
loose. A poured liquid runs out flat as it lands. All without changing the cell's
layout (design 0003, D1), and deterministic as before (design 0003, D6).

**Non-goals.** Velocities in fractions of a cell, or pressure: either is a bigger
change, and the spikes didn't need them. Gases, which design 0022 shaped and the
showcase shows behaving. The material fixes found with these (fire on water, oil, wood,
steam's look), which are their own change.

## Prior art

Read on 2026-12-29:

- **Noita**, through [80.lv's
  summary](https://80.lv/articles/noita-a-game-based-on-falling-sand-simulation/) of the
  GDC 2019 talk ([GDC Vault](https://gdcvault.com/play/1025695/Exploring-the-Tech-and-Design),
  for members only, not read): the world is updated bottom up, in 64×64 chunks, in a
  checkerboard. *Used* for D1: bottom up, which a sweep of whole rows keeps. How Noita
  orders cells within a chunk row is not known.
- **[UnityFallingSandSimulationTemplate](https://github.com/PiotrekUnityDeveloper/UnityFallingSandSimulationTemplate)**:
  its README lists a velocity, a "dispersion rate" (how fast fluids go sideways),
  gravity, air drag and an "inertia" by which an impact turns velocity sideways. Its
  code was not read. *Used* as the idea behind D3 and the splash tried there.
- **"Probabilistic toppling" in cellular sand models**, from [a paper in the
  International Journal of Computer Games
  Technology](https://link.springer.com/content/pdf/10.1007/s40869-020-00122-4.pdf)
  (read only as a search summary): each move happens by a probability that can be tuned
  to stand for friction between grains, and the lower it is, the steeper and slower the
  heap. *Used* for D4.
- **The Powder Toy and FallingSandJava** (design 0028's prior art): float velocities,
  and a liquid that keeps its direction. *Not suitable* beyond what 0028 took: a cell of
  8 bytes has no room for floats.
- **Zhu and Bridson, ["Animating Sand as a
  Fluid"](https://www.cs.ubc.ca/~rbridson/docs/zhu-siggraph05-sandfluid.pdf)**
  (SIGGRAPH 2005): sand as a fluid with friction. *Not suitable:* a continuum solver,
  not cells.

## Decisions

### D1. The order within a chunk row

- **A (recommended): sweep each row of cells across the whole chunk row.** Design
  0033's two sweeps stay: what falls from the bottom chunk row up, then gases from the
  top down. But within a chunk row, the tick goes row by row, bottom row first for what
  falls and top first for gases, and each row from one side of the world to the other,
  in the direction that alternates by row and tick, visiting the cells inside each
  chunk's dirty rectangle. So the whole world is swept as one chunk is now. Measured: the
  steepest step 200 ticks after the pour is 2 (5 with 0033 as built); the mesa is gone.
  It costs threads: the grid's moves are then one sequence, with nothing to run
  alongside (D2 of 0033 already allowed only half a chunk row). Mote has no threads,
  and the timing marks show no need; a threaded tick would need a scheme of its own (a
  wavefront along the sweep, or bands), in the threads design.
- B: keep 0033's order. The pileup stays.
- C: sweep rows across the chunk row only for liquids, and chunk by chunk for the rest.
  Keeps a little parallelism for powders, but the U ladder and sand's bars cross chunk
  edges too, and two orders are harder to reason about.

*Decided (2026-12-29):* A, as recommended.

### D2. Varied falling speeds

- **A (recommended): a falling cell falls up to 0 to 2 cells short of its speed, by a
  draw each tick.** Its speed grows as now, up to 8; how far it goes this tick is its
  speed less 0, 1 or 2, at random from the world's draw, once it is past 2. Cells that
  start together drift apart as they fall, so layers smear into a stream. Measured: 33
  of the 260 rows empty, against 97. No change to the cell.
- B: gain speed by chance, a tick at a time. Measured: 41 empty. Cells still all reach
  8, so a long fall ladders again lower down.
- C: speeds in fractions of a cell. Truest, but `vy` is a byte of whole cells (design
  0003, D1); it needs a layout change.

*Decided (2026-12-29):* A, as recommended.

### D3. How a liquid spreads

Three changes together, each measured with D1:

- **A (recommended): a liquid flows before it slides, past the nearest place it can
  fall up to its spread, and the standard liquids' spread is three times what it is.**
  - *Flow before slide:* a liquid that can't fall tries to go sideways first; it slides
    diagonally only when it can't. So on a slope it runs, rather than stepping down.
  - *Past the nearest drop:* where design 0028, D4, moves it to the nearest place it can
    fall, it goes on along its way, over that place, as far as its spread or a wall, and
    falls from there. Over a slope that is a run of several cells a tick.
  - *More spread:* water 15, oil 9, acid 12 (5, 3 and 4 now). A game's own liquids keep
    theirs: the roguelike's elixir is 4.
  - Measured, the water poured for 300 ticks: its slope from 8 to 40 cells off the
    stream, 31 cells now; each change alone, 31 to 36 (flow first), 27 (past the drop),
    26 (spread × 3); flow first and spread × 3, 18; all three, 0. It runs out flat as it
    lands.
- B: only more spread. Measured 26: still a heap.
- C: a splash, turning a landing cell's speed into a run sideways (as the Unity
  template's "inertia"). Measured 33: no better. The heap is fed by cells sliding, not
  by cells landing.

*Decided (2026-12-29):* A, as recommended.

### D4. A powder's friction

- **A (recommended): a new `MaterialDef::friction`, the chance a tick that a powder
  that could slide holds instead, and a slide of two cells when there is room.**
  - A grain that holds stays awake, so it slides a tick or two later: a heap's grains
    don't slide off it in step, so no bars.
  - Where the cell beside it and the one two over and down are free, a grain may slide
    two cells instead of one, at even odds, which loosens the heap's face.
  - Sand's `friction` is 0.1; 0 by default, so a game's own powders keep how they move
    unless they set it.
  - Measured, sand poured for 300 ticks: rows of its side that jump by 3 or more, 8 of
    55 (22 of 44 now). It stands steeper while poured, about 57° to 47°; once it rests,
    a heap is 45° as before. By eye, in the sandbox: a loose, ragged heap, where the
    same pour now has bars down one side.
- B: the same, as fixed numbers in the engine, with no field. Simpler, but every
  powder alike: ash and gravel can't differ.
- C: friction alone, without the two-cell slide. Measured: 3 jumps at 0.2, but the heap
  stands at about 64°.

*Decided (2026-12-29):* A, as recommended.

### D5. How it is checked, and how it lands

- **A (recommended): tests for each, the showcase by eye, and one pull request with
  0033's implementation.**
  - Tests: water poured at a chunk's middle levels with no step over 2 at its edges
    within 200 ticks of the pour stopping; a stream poured every tick has at most 50 of
    260 rows empty; water poured for 300 ticks rises at most 6 cells over 32 columns;
    a poured heap of sand has at most 12 rows that jump by 3 or more. 0033's two tests
    stay, the sand stream one measured as empty runs rather than empty rows, since a
    varied fall leaves single empty rows that are not a ladder.
  - The showcase's bays and the sandbox, looked at before and after, with shots in the
    pull request.
  - `implement-0033` is built on, not merged first: 0033 alone leaves the pileup the
    maintainer found. 0033's implementation notes say which of its decisions this one
    replaces.
- B: merge 0033's implementation first, then this. Two pull requests, the first known
  to be incomplete.

*Decided (2026-12-29):* A, as recommended.

## Design

The tick (`World::Impl::step_grid`):

1. **What falls**, for each chunk row from the bottom up, each row of cells from the
   bottom up, each row across the world in the direction that alternates by row and
   tick; a cell is visited if it is in its chunk's dirty rectangle.
2. **Gases**, for each chunk row from the top down, each row of cells from the top
   down, likewise.

A powder or liquid cell, as now: lifetime, reactions, then:

- **Fall** (both): as now, but past a speed of 2 it falls up to 0 to 2 cells short, by
  a draw (D2).
- **A liquid**, if it can't fall: **flow**, then **slide**. Flow goes towards the
  nearest place it can fall on either side, as now, but on past it along the same way,
  as far as its spread allows, and moves there (D3); else, while restless, as now.
- **A powder**, if it can't fall: by its `friction`, it may hold this tick (and stays
  awake); else, at even odds, it slides two cells sideways and one down, if those cells
  and the one beside it are free; else one diagonal, as now (D4).

`MaterialDef::friction` (float, 0 to 1, default 0) is new, and a column of its own in
Sonde's table of the materials, beside `spread`. Standard
materials: sand's `friction` 0.1; water's `spread` 15, oil's 9, acid's 12.

The new draws use new `Purpose`s, so they don't correlate with the others.

## Alternatives considered

- **Fractional velocities, or pressure.** Each would do more, at the cost of the cell's
  layout or a pass of its own; the spikes reached the goals without either.
- **Fixing it in the brush:** spawning a sparse spray rather than a disc. It would hide
  the U shapes in the sandbox and nowhere else.

## Implementation notes

"Implement design 0034: falling and spreading" (2026-12-29):

- `sweep` goes over the rows of cells, and a new `sweep_row` across a row's chunks,
  visiting the cells of each that are in its dirty rectangle. `visit`, and the
  checkerboard's passes with it, are gone.
- D3 as first built, on past the drop as far as the spread allows, kept a level pool
  awake: a cell would cross a dip and land beyond it, and come back. `reach` now goes on
  past the place it can fall only while it still could fall from each cell, as down a
  slope, and stops at the first cell it couldn't. The water under oil test and two
  others that check a pool sleeps found it.
- The roguelike's test of the crate in oil checked that its middle was above the floor
  of the oil's room, which held only because oil heaped. With oil spreading three times
  as far the pool is lower, and the crate floats in it, its middle a cell under the old
  line. The test now checks what it means: that the crate's top is above the oil's
  surface.
- 0033's sand stream test counted empty rows. A varied fall leaves gaps between the
  brush's discs, which are its rhythm, not a ladder; the test now counts bars, a row of
  grains with empty rows above and below it. There are none.
- The tests of D5, before (with 0033) and after: a stream poured every tick had 97
  empty rows in 260 and has 34; poured water is 5 cells deeper 8 cells from the stream
  than 40 from it, where it was 31; the steepest step of water poured in a chunk is 1,
  where it was 10; 8 of a heap's 56 rows step out by 3 or more, where 22 of 44 did. All
  250 tests pass.
- Checked by use, through Sonde:
  - In the sandbox, water, sand and oil poured for 250 ticks: the water and oil fall as
    sprays and run out flat as they land; the sand's heap is ragged while it is poured,
    and settles at 45°. At tick 800 the water and oil are level and every chunk sleeps.
  - In the showcase, after 600 ticks, the Water and oil, Burning and Bodies bays look as
    they did.
  - In the roguelike, the open question: water filling a box with a drain for a floor,
    as the drain test does, drains from 392 cells to 12 in 300 ticks, and a fountain over
    the first floor's pool falls as a stream. Neither runs too fast.

## Open questions

- None left: the drains and fountains are answered in the implementation notes.

## References

- `src/world/world.cpp`: `step_grid`, `sweep`, `sweep_row`, `update`, `fall`, `slide`,
  `reach`, `flow`.
- `include/mote/materials.h`: `MaterialDef`; `src/world/materials.cpp`: the standard
  materials.
- `tests/test_world.cpp`.
- [Design 0003](0003-the-pixel-grid.md), D1 to D3 and D6; [design
  0028](0028-liquids-that-settle.md), D4; [design 0033](0033-the-order-of-the-chunks.md).
