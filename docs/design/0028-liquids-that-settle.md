# 0028: Liquids that settle

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-28 |
| **Updated** | 2026-12-28 |
| **Implemented in** | "Implement design 0028: liquids that settle" (2026-12-28) |
| **Updated by** | [0034](0034-falling-and-spreading.md) (D4: a liquid flows past the nearest drop, before it slides) |
| **Updates** | [0003](0003-the-pixel-grid.md) (how a liquid moves sideways, and the cell's `vx` for a liquid) |
| **Related** | [0015](0015-water-flows-round-bodies.md) (liquid a body displaces), [0022](0022-how-gases-rise.md) (gases, which keep their rule) |

## Summary

A liquid that can't fall moves sideways every tick, as far as it can, on a side drawn at
random, so the top row of a pool that isn't full never rests, and a lone drop on a floor
skitters for ever. This document gives a liquid cell **restlessness**: a count of
sideways moves it has left, which a fall or a slide fills, and which it spends moving on
in one direction, kept from tick to tick. Once it has none, the cell moves sideways only
to a place where it can then fall. Both are kept in the cell's spare `vx` byte. A drop
then rests where it lands, a poured pool levels out and sleeps, and still water is
still. Gases keep the rule they have.

## Motivation

Measured on 2026-12-28, after "Implement design 0027: fire that holds together"
(2026-12-28):

- **The oil's surface flips every tick.** On the roguelike's first level, the oil pool's
  top row holds 47 cells of 80. Paused and stepped one tick at a time through Sonde
  (`sim_stats.paused`, `step_once`), the row flips between two states every tick, with
  all 47 cells moving. The pool of water beside it has a full top row, and is still.
- **It costs.** Taking the oil's partial row away dropped the cells updated a tick from
  about 480 to about 360.
- **A drop skitters.** One cell of water put on dry stone at (440, 340) went 440, 445,
  440, 445, 450, 445, 450, 445, 440, 435, 430, 435 over twelve ticks: water's `spread`
  of 5, to one side or the other at random.
- **Liquids never sleep.** In a test basin 256 × 192 cells (`basin()` in
  `tests/test_world.cpp`), 31 × 101 cells of water or oil, dropped and left, still had
  chunks awake after 6000 ticks, 100 s, with 44 and 66 cells updated a tick. A lone drop
  was still awake after 600 ticks. "A settled world sleeps" (design 0003) is tested only
  with sand.

The cause is `spread` (`src/world.cpp`): a liquid cell that can't fall or slide moves
sideways, as far as it can up to its `spread`, into any gas beside it, on a side drawn
from the cell's hash each tick. Nothing tells it to stop.

## Prior art

Read for this design on 2026-12-28, by a subagent, through `gh api` for the repositories
and by fetching the pages:

- **Sandspiel** (<https://github.com/MaxBittker/sandspiel>, `crate/src/species.rs`,
  `update_water`). Water keeps a direction in the parity of one byte, and a countdown in
  another: a blocked cell waits a few ticks before it turns, and turns only if the other
  side is free. A moving cell copies its direction to a water cell beside it, so a body
  of water flows one way. A lone drop runs to a wall, turns, and never stops.
  *Used:* the kept direction (D2). *Not suitable:* copying it to neighbours, which a
  spike found no better (D2).
- **The Powder Toy** (<https://github.com/The-Powder-Toy/The-Powder-Toy>,
  `src/simulation/Simulation.cpp`). Liquids are particles with float velocities, damped
  every frame, and water's are zeroed on a blocked move. A liquid moves sideways only
  when it falls and is blocked, searching up to 30 cells, through cells of its own
  liquid, for a hole to drop into: 10 if it was still last frame. An optional pass, at a
  chance of 1 in 200 a cell, flood-fills a body of water and moves the cell to its top,
  which levels communicating vessels. *Used:* moving only towards a place to fall (D4).
  *Not suitable:* float velocities, which a cell of 8 bytes doesn't have room for, and
  the flood fill, which moves a cell across a pool in one tick (D5, B).
- **Noita.** Only second-hand: 80.lv's summary of the GDC talk
  (<https://80.lv/articles/noita-a-game-based-on-falling-sand-simulation/>) says a liquid
  cell checks down, then left and right, comparing densities. Nothing on settling. No
  transcript of the talk was found. *Nothing to use* beyond what Mote does.
- **jgallant, LiquidSimulator** (<https://github.com/jongallant/LiquidSimulator>,
  `LiquidSimulator.cs`; the article answered 403). Each cell holds a float of liquid,
  and a quarter of the height difference flows sideways, so a level surface makes no
  flow. A cell unchanged for 10 ticks is settled, and any flow into it unsettles it; a
  cell with less than 0.005 is emptied, so drops soak away. *Not suitable:* liquid as
  mass rather than cells. W-Shadow's "Simple Fluid Simulation With Cellular Automata"
  (2009) is the same kind; both its pages answered 404.
- **FallingSandJava** (<https://github.com/DavidMcLaughlin208/FallingSandJava>,
  `elements/liquid/Liquid.java`), the code behind a well-known series of videos
  recreating Noita. A liquid's `vel.x` keeps its direction, set when it lands, and turns
  when blocked; it decays by a friction factor, which is 1 for water, so water never
  slows, and a drop bounces between walls for ever. *Used:* the direction set on
  landing (D2). Its water is what Mote has now.
- **Slow Rush Games, "Spraying Fluids"** (2024-11-08,
  <https://slowrush-com.pages.dev/news/sprayable-fluids>). A footnote names the oil's
  bug: remember the side a fluid spread to last time and keep it, or it flip-flops
  between two places. It warns that an 8-bit fixed-point speed is too coarse for a
  little drag to slow it. *Used:* the kept direction (D2); the warning is why
  restlessness counts moves, not a speed (D1, C).
- **winter.dev's falling-sand articles** answered 404 this time; design 0003 read them.

## Decisions

The decisions were tried in a spike, off the main branch: the basin of "Motivation",
filled with 31 × 101 cells of water or oil, run until no chunk was awake (at most 6000
ticks), and measured by how far apart the highest and lowest tops of the water are
across the basin's 248 columns.

| Rule | Water asleep after | Tops differ by | Oil asleep after | Drop asleep after |
|---|---|---|---|---|
| Today's | not in 6000 ticks | (still moving) | not in 6000 ticks | not in 600 ticks |
| Only towards a place to fall (D4 alone) | 549 ticks | 51, and 99 columns dry | 419 | 3 |
| Restlessness 30, random side | 1028 | 11 | 1052 | 3 |
| Restlessness 60, random side | 1049 | 10 | 1383 | 3 |
| Restlessness 120, random side | 1520 | 6 | 1661 | 3 |
| Restlessness 30, kept direction | 742 | 7 | 869 | 3 |
| Restlessness 60, kept direction | 895 | 5 | 1007 | 3 |
| **Restlessness 120, kept direction** | **1310** | **2** | **1516** | **3** |
| 120, kept, neighbours made restless | 1201 | 6 | 1051 | 3 |
| 120, kept, a wider wake | 1472 | 3 | 1291 | 3 |

With restlessness 120 and the kept direction, every other test passes, the swimming,
wave and floating ones included. "Water finds its level" fails: its tops differ by 2,
where it asks for 1 (D5).

### D1. How a liquid comes to rest

- **A (recommended): restlessness, a count of sideways moves left.** A fall or a slide
  fills it; each sideways move that isn't towards a place to fall spends one; at none,
  the cell moves sideways only towards a place to fall (D4). A pool levels while its
  cells are still landing, and rests once they have used it up. It is a whole number, so
  it runs out in a known number of moves, whatever the rounding.
- B: keep today's rule, and only keep the direction (D2). The oil stops flipping, since
  its cells all go one way, but the top row still moves for ever, never sleeps, and a
  drop runs from wall to wall.
- C: a sideways speed that decays each tick, as The Powder Toy's and FallingSandJava's
  do. It is A measured in cells a tick rather than moves; in an `int8`, a small decay
  rounds to none (Slow Rush), so it needs a decay of a whole cell, which is A.
- D: liquid as mass, a fraction a cell, as jgallant's: level by its maths, but a cell is
  a material, and bodies displace cells (design 0015). A different grid.

*Decided (2026-12-28):* A, as recommended.

### D2. Which way a moving liquid goes

- **A (recommended): the way it went last, kept in the sign of `vx`, turning only when
  that side is blocked.** A slide sets it to the slide's side. In the spike it levels
  water to within 2 rather than 6, and sleeps sooner (1310 ticks rather than 1520), since
  a cell that goes one way finds a place to fall 120 moves away rather than about 11. It
  also stops the oil's two-state flip at once.
- B: a side drawn from the cell's hash every tick, as today.
- C: A, and a moving cell sets the cells of its liquid beside it going the same way, as
  Sandspiel's does. In the spike, making the neighbours restless levelled worse (6).

*Decided (2026-12-28):* A, as recommended.

### D3. How much restlessness, and whether a material sets it

- **A (recommended): 120 moves, the same for every liquid, a constant in the engine.**
  It is the best of the spike, and fits in `vx` (up to 127). Water then travels up to
  600 cells from where it lands, oil 360. A material's `spread` already says how fast
  it flows.
- B: a field of `MaterialDef`, `restless`, 120 if not set, so honey could stop sooner.
  An API to keep for a material that needs it; none does yet.
- C: 60. Sleeps sooner (895 ticks), levels worse (5).

*Decided (2026-12-28):* A, as recommended.

### D4. What a resting liquid still does

- **A (recommended): it moves sideways, up to its `spread`, into the nearest place on
  either side where it can then fall, as The Powder Toy's search does.** So a hole
  opened beside a still pool, by a drain, a body or a dig, empties into it: the cell
  nearest moves, which wakes the next. A step of 2 or more in a surface within reach
  always runs down; a step of 1 can rest.
- B: nothing until something moves it. A pool beside a new hole would rest unless a cell
  happened to fall.

*Decided (2026-12-28):* A, as recommended.

### D5. How level is level

- **A (recommended): a pool rests with its tops within 2 of each other, across the test
  basin's 248 columns.** "Water finds its level" asks for 2, and for the world to sleep
  after it. The roguelike's pools are 80 wide, and fill rows whole.
- B: within 1, as now, by also flood-levelling now and then, as The Powder Toy's
  `flood_water`: a cell at the top of a body moves to the lowest place on its surface.
  It levels exactly, at the cost of a flood fill a pool, and a cell that jumps across a
  pool in one tick, which shows.
- C: within 1 by never resting, as now.

*Decided (2026-12-28):* A, as recommended.

### D6. A lone drop

- **A (recommended): it rests where it lands,** after the 3 ticks the spike took.
- B: it soaks away or dries after a while, as jgallant's thin cells vanish. Which
  materials soak up which liquids is the game's, as a reaction: water beside sand, say,
  could become wet sand. Not this document's.

*Decided (2026-12-28):* A, as recommended.

## Design

Assuming the recommendations.

**The cell.** For a liquid cell, `Cell::vx` is its restlessness: the number of sideways
moves it has left is `|vx|`, up to 120, and the sign is the side it last went, + to the
right. `vx` is unused for liquids today, and a body cell, which keeps its slot there,
is never a liquid cell. A saved world keeps it, with the cell. A cell made by
`fill_rect`, a spawn or a reaction starts at 0, still.

**A liquid's tick,** in `World::Impl::update`: fall, else slide, else spread, as now.
- A fall that moves it, or a slide, sets `|vx|` to 120; a slide also sets its sign to
  the slide's side. A fall keeps the sign.
- `spread` looks along each side, up to `spread` cells, through gases it may displace,
  as now, and also for the nearest of those cells below which it could fall (D4).
  - If there is such a place on either side, it moves there, looking first on the side of
    its sign, or the hash's side when it has none, as the spike did. Its restlessness
    isn't spent.
  - Else, if `vx` isn't 0, it moves as far as it can towards the side of its sign, or the
    other side if that one is blocked, and `|vx|` goes down by one, its sign the side it
    went.
  - Else it doesn't move, and its chunk doesn't wake for it.

**Gases** keep `spread` as it is: a gas rises, and has a lifetime, or is lit by fire, and
design 0022 tuned how it moves.

**Waking.** A change wakes the 3 × 3 cells round it, as now. The spike tried waking every
cell within a liquid's spread of where it left, and it levelled no better (3 rather than
2), so a resting surface relies on D4's cell nearest a change.

**The roguelike** is unchanged. Run with the spike (restlessness 60, random side, the
spike's defaults, since `sonde start` didn't pass the variables on), its oil's top row
rested as one run of 75 cells against the left wall, the chunks awake went from 5 to 3,
the cells updated a tick from about 480 to about 360, and a drop on the dry stone stayed
where it landed.

**Cost.** A liquid at rest is no longer updated, and its chunk sleeps. A spread that
finds nowhere to fall looks at its `spread` cells on each side and one below each, as now
plus the cell below.

### Testing

- "A settled world sleeps", again with water and with oil: the basin above sleeps within
  2400 ticks, with no cell updated.
- "Water finds its level": the tops within 2, and the world asleep, after 2400 ticks.
- A drop on a floor rests within 5 ticks, where it landed or within its `spread`.
- A pool beside a hole that is opened later runs into it: water dug out from under the
  pool's side wall at rest is followed by the pool.
- The two-state flip: a partial top row, stepped tick by tick, doesn't change once it has
  rested.
- The existing tests pass: oil under water ends above it, bodies float and sink, the
  player's wave, the fountain and the drain.
- In the roguelike, through Sonde: the oil's top row, paused and stepped, doesn't change;
  the awake chunks and cells updated a tick, before and after; a drop on the dry stone
  between the pools rests; a bottle of oil thrown on the floor spreads and stops.

## Alternatives considered

- **Settling a whole chunk** when it has done nothing but spread for a while. It would
  hide the jitter, not stop it: a chunk woken by anything would start its pool flipping
  again.
- **Changing liquids' `spread`** to 1. The flip and the skitter remain, slower, and a
  pool levels more slowly.

## Implementation notes

"Implement design 0028: liquids that settle" (2026-12-28). With the maintainer's
agreement, two corrections make the design do what D5 and D6 said; the decisions stand
as decided.

- **The spike's level was the lucky case.** Built as designed, water poured into the
  test basin rested with its tops within 6 for a pour at the basin's left, 2 in the
  middle and 1 at the right. The spike's 2 came from a pour at the left with two
  accidents in its favour: a cell with no direction went right, towards the open basin,
  and it walked on the first side that let it before looking for a place to fall on the
  other. With both put back, the left pour still rested within 4.
- **A surface rested on a gentle slope.** D4 looked `spread` cells for a place to fall,
  so a surface could rest with steps one cell high and `spread` or more wide: a pool on
  a ledge rested as a slope with its top 6 cells higher at one end. Now a liquid looks up
  to 64 cells (`liquid_search`), past its `spread` only along a surface of its own
  liquid, as The Powder Toy's search goes through its own liquid, and still moves at most
  its `spread` a tick towards what it found. The three pours then rest within 2, 1 and
  1.
- **A wider wake.** When a liquid leaves a cell, the cells within 64 of it in the row
  above are visited next tick (`left_by_liquid`). Without it, the ledge's pool rested as
  a slope of 45°: a cell given a place to fall by a move two columns off was never
  visited again, its chunk asleep. The spike tried a wake as wide as `spread` and found
  it no better, which hid this. It costs only while a liquid moves.
- **Restless only on landing on a liquid.** A fall or a slide made a cell restless
  wherever it landed, so a drop falling onto a floor wandered up to 120 moves, about
  2 s, before it rested; the spike's drop had been put on the floor, not dropped, so D6's
  "3 ticks" didn't apply to one that falls. Now a cell is made restless only when it lands
  on a liquid: a drop on stone rests at once, and a stream poured on a floor spreads over
  its own first cells.
- **The numbers, in the test basin,** as built: the pours at the left, middle and right
  sleep after 1156, 533 and 1331 ticks, with their tops within 2, 1 and 1.
- **A save test passed by luck.** With liquids settling differently, the floating box
  of "a loaded world has the cells, bodies and ids it was saved with" came to rest at x
  55.999996, and loaded at 56.0: Box2D works a body's centre out again from its saved
  origin. The test now allows 1e-4 of a cell (design 0016, implementation notes).
- **In the roguelike,** through Sonde: the oil's top row rests as one run of 56 cells
  against the pool's left wall, and, paused and stepped, doesn't change from tick to
  tick. The chunks awake went from 5 to 3, and the cells updated a tick from about 480 to
  about 360. A drop let fall from (440, 300) onto the dry stone came to rest at
  (440, 340), and 36 cells of oil poured beside it spread into a film one cell deep, in
  runs of 20 and 11 cells with a few lone cells beyond, and stayed so.
- **Found after: water under oil rested in heaps.** "Level water under oil" (2026-12-29).
  The showcase's Water and oil bay (design 0032) kept peaks of water in its oil 4,300
  ticks after it was built. Two causes, both older than this design's tests could show,
  which checked one liquid under air, and oil above water only column by column:
  - A liquid spread sideways only into gases. Design 0003 says "into air or a lighter
    liquid or gas", but the table, `spreads_into`, was built for gases only, so water
    under oil could only go down, and a heap of it rested at 45°, as sand does. It now
    spreads into lighter liquids too.
  - `left_by_liquid` woke the resting liquid near a place a liquid left only when no
    liquid took the place, as air does. Under oil, oil takes it, so the water resting on
    a low mound was never looked at again: with the first fix alone, a heap 20 cells high
    sank to a mound 5 high and stopped. It now wakes them too when the liquid that left
    could sink into what took its place.

  The test "A heap of water under oil levels out" builds a heap 20 cells high: it rested
  unchanged before, and is within 2 and asleep after 2400 ticks now. In the showcase at
  tick 601, the water's top across the bay is on rows 138 to 139.

## Open questions

- Smoke or steam held under a ceiling moves sideways for ever too, since gases keep
  today's `spread`. Fire's and smoke's lifetimes end it; steam's too. If a gas without a
  lifetime is wanted, it may want the same rule.

## References

- `src/world.cpp`: `World::Impl::update`, `fall`, `slide` and `spread`.
- `src/cell.h`: `Cell::vx`.
- `tests/test_world.cpp`: "Water finds its level", "Oil poured under water ends above
  it", "A settled world sleeps".
