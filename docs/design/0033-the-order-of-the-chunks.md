# 0033: The order of the chunks

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-29 |
| **Updated** | 2026-12-29 |
| **Implemented in** | "Implement design 0033: the order of the chunks" (2026-12-29) |
| **Updated by** | [0034](0034-falling-and-spreading.md) (D1 and D3: the order within a chunk row, and what it leaves threads) |
| **Updates** | [0003](0003-the-pixel-grid.md) (D5: the order of the checkerboard's passes), [0022](0022-how-gases-rise.md) (D3: gases go top row first, now across chunks too) |
| **Related** | [0028](0028-liquids-that-settle.md) (liquids that settle), [0032](0032-a-showcase-scene.md) (the showcase) |

## Summary

The tick visits the world's 64×64 chunks in four checkerboard passes, always in the same
order: the even columns of chunks before the odd ones, and the even rows before the odd
ones. So at a chunk's edge, one side has always moved before the other, and cells can't
cross it the way they cross a row inside a chunk. Water poured in one place is boxed in
by its chunk's edges, and a falling stream of sand breaks into stepped bars below a
chunk row's edge. This document changes the order: what falls is moved for the whole
world first, from the bottom chunk row up, then what rises, from the top chunk row down;
and which column of chunks goes first alternates by tick.

## Motivation

In the sandbox, on 2026-12-29, the maintainer found two things:

- **Water poured in one spot builds a tower with steep, vertical sides.**
- **Falling sand makes a stepladder:** short horizontal bars, stepped down.

Both come from the order of the chunks. Scratch tests on "Level water under oil (#72)"
(2026-12-29) showed it:

- **Across columns of chunks.** A block of water 20 wide and 60 high, collapsing for 60
  ticks, in a 4 × 3-chunk basin: in the middle of a chunk (x 80 to 99) its steepest step
  between neighbouring columns is 4 cells; against a chunk's edge (x 108 to 127) it is
  20, a cliff at x 128. Water poured at x 100 with a brush of radius 12 for 300 ticks
  stays inside the chunk from x 64 to 127, with faces up to 47 cells high at both
  edges, which take about 600 ticks to level after the pour stops.
- **Across rows of chunks.** Sand spawned as a disc of radius 6 every 4 ticks, the
  sandbox's brush at the dev build's 17 frames a second, falls as a disc to y 64, the
  edge between the first and second chunk rows. There it bunches and widens, and below
  it falls as one-row bars, alternately left and right of the stream: in 130 rows of the
  stream, 80 are empty.

Why: within a chunk, the tick goes bottom row first (design 0003, D3), so a falling cell
moves into space the cells below it have just left. Between chunks, the order is the
pass's. The second chunk row is visited after the first, so the first row's bottom
cells find the second row's top cells not yet moved, and stop. The same holds sideways:
a liquid flowing out of a chunk, or a face of water sliding off it, meets a neighbour
that has either already moved this tick or not yet, the same one every tick.

Two experiments confirmed it, on scratch changes since reverted:

- alternating the column order by tick took the block's cliff from 20 to 5;
- swapping which chunk row goes first moved the sand's bars from y 64 to y 128.

**Goals.** A chunk's edge is invisible: what crosses it moves as it would inside a
chunk, for falling, flowing and rising alike. The checkerboard stays safe to run on
threads later (design 0003, D5).

**Non-goals.** Threads themselves. The cost of the tick, beyond not making it worse.
How a material behaves inside a chunk: the other findings from the same session (fire on
water, oil, wood, steam's look) are material and renderer changes, for their own
changes.

## Prior art

- **Noita, Petri Purho's GDC 2019 talk, "Exploring the Tech and Design of Noita"**
  ([GDC Vault](https://gdcvault.com/play/1025695/Exploring-the-Tech-and-Design), for
  members only; read through [80.lv's
  write-up](https://80.lv/articles/noita-a-game-based-on-falling-sand-simulation/)).
  The world is 64×64 chunks with dirty rectangles, updated in a checkerboard so a chunk
  may write 32 cells into its neighbours, and a falling-sand world has to be updated
  bottom up for falling rows to behave. *Used:* Mote's chunks already follow it
  (design 0003, D4 and D5); this document adds the bottom-up order across chunks. The
  talk itself was not available to read, so how Noita orders its passes is not known.
- **[BeefSand](https://github.com/BradFitz66/BeefSand)** and the **[Falling Sand
  Prototype](https://ducktor-cid.itch.io/falling-sand-prototype)**: hobby engines with
  chunks that report particles stuck on chunk borders, and piling up at chunks out of
  the update's range. *Not suitable* as a fix, since neither says one, but evidence
  that this is the usual failure of chunked falling sand.
- **[project-sandbox](https://github.com/jakemcleman/project-sandbox)**: runs chunks in
  parallel, with Rayon, so that no two adjacent chunks run at once. *Used* as a check on
  D3: the rule Mote keeps.
- **Margolus neighbourhoods**, raised in [a Hacker News
  thread](https://news.ycombinator.com/item?id=31309616): order-free updates in 2×2
  blocks. *Not suitable:* design 0003, D3 rejected them for their artefacts and slower
  spreading, and nothing here changes that.

## Decisions

### D1. Which column of chunks goes first

- **A (recommended): alternate by tick.** On even ticks the even columns of chunks go
  first, on odd ticks the odd ones, as the direction along a row already alternates
  (design 0003, D3). Measured: the block against a chunk's edge has a steepest step of
  5, against 4 in the middle of a chunk; the pour's steepest step outside the stream
  drops from 47 to 16. It is the same in every world, and costs nothing.
- B: chosen at random each tick, from the world's seed and the tick (design 0003, D6).
  The same on average, but an edge could favour one side for several ticks running,
  and there is no gain over A.
- C: keep the fixed order. The tower stays.

*Decided (2026-12-29):* A, as recommended.

### D2. Which row of chunks goes first

- **A (recommended): two sweeps a tick.** First what falls (powders and liquids), for
  the whole world, from the bottom chunk row up; then what rises (gases), from the top
  chunk row down. Within a chunk, rows go as now: bottom first for what falls, top first
  for gases. So the order across the whole world is the order within a chunk, as if
  there were no chunks. Measured: the sand poured every 4 ticks falls as one disc to the
  pile, with 15 empty rows in 130 (80 now); poured every tick, 44 (63 now). Steam rising
  through two chunk rows is unchanged.
- B: alternate the row order by tick, as D1 does for columns. Each edge between chunk
  rows is right on alternate ticks. Measured: it helps less, 77 empty rows in 130 for
  the sand poured every 4 ticks, and a gas meets the opposite fault every other tick.
- C: keep the order. The stepladder stays.

*Decided (2026-12-29):* A, as recommended.

### D3. What A costs threads later

D2's A runs one chunk row at a time: in each sweep, each chunk row in two passes, its
even then its odd chunks (D1 deciding which first). That is 2 × chunk rows passes a
sweep, and two sweeps: 24 passes a tick in the sandbox's 6 chunk rows, against 4 now.
The tick is on one thread, so this costs nothing now: 400 busy ticks in the dev build
took 30.6 s against 33.2 s with today's order. But a thread pool could run only one
chunk row's half at a time: 5 chunks in the sandbox's 10, not 15 of 60.

- **A (recommended): accept it, and leave threads to their own design.** The rules
  that make a pass safe hold unchanged: no two chunks of a pass are adjacent, and a
  chunk writes at most 32 cells outside itself (design 0003, D3 and D5). A wavefront
  (chunk row *r* starting when the row below is half done) can win the parallelism
  back, and belongs in the threads design, with a measurement saying the tick needs it.
- B: design the wavefront now. More code and more ways to be wrong, for threads that
  aren't there.
- C: keep the checkerboard's four passes and take D2's B for the parallelism. It
  leaves most of the stepladder.

*Decided (2026-12-29):* A, as recommended.

### D4. How it stays fixed

- **A (recommended): two tests, at chunk edges, and a row in the review guide.**
  - "Water against a chunk's edge spreads as it does inside a chunk": the block of
    D1's measurement, at x 80 and at x 108, with the steepest steps within 2 of each
    other.
  - "Sand falls through a chunk row's edge as one stream": the disc every 4 ticks of
    D2's measurement, with no more than 20 of the 130 rows empty.
  - In [reviewing.md](../guide/reviewing.md#problems-we-have-actually-hit), "Problems
    we have actually hit": a behaviour tested in the middle of one chunk says nothing
    about its edges. Put a test's material across a chunk's edge.
- B: run every world test twice, shifted by half a chunk. Catches more, but doubles
  the slowest tests, and a failure says less about what broke.
- C: the tests alone, without the guide's row.

*Decided (2026-12-29):* A, as recommended.

## Design

`World::Impl::step_grid` runs two sweeps a tick:

1. **What falls.** For each chunk row from the bottom up: the chunks of one column
   parity, then the other, the even ones first on even ticks (D1). Each visits its
   dirty rectangle bottom row first, moving powders and liquids, as `visit` does now
   for them.
2. **What rises.** For each chunk row from the top down, likewise, visiting gases top
   row first.

Each awake chunk is counted once. The moved flags are still cleared at the end of the
tick, so a cell moved in the first sweep is not moved again in the second, as now. A
cell's lifetime and reactions are handled in the sweep of its state, as now within a
chunk.

What doesn't change: the chunks, their dirty rectangles, the moved flag, the 32-cell
bound, the rows' alternating direction, and how any one cell moves. A world plays out
differently from the same seed, so a replay recorded before this change doesn't match,
as with any change to a rule; nothing saved holds the order.

Tests and the guide's row as D4. A CHANGELOG entry under Fixed: water no longer piles up
at chunk edges, and falling sand no longer breaks into steps.

## Alternatives considered

- **Margolus neighbourhoods,** or two buffers: order-free, but rejected by design 0003,
  D3, for reasons that still hold.
- **One sweep over the whole world, no chunks in the order at all:** the same result as
  D2's A on one thread, but it gives up the checkerboard that threads need.
- **Overlapping or shifting the chunk grid by tick:** moves the edges about rather than
  making them invisible, and complicates the dirty rectangles.

## Implementation notes

"Implement design 0033: the order of the chunks" (2026-12-29):

- `step_grid` calls a new `sweep` twice, for what falls and then for gases; `sweep`
  goes over the chunk rows and their two passes. It is a function of its own because
  clang-tidy found `step_grid` too complex with the loops inside it. `visit` takes which
  sweep it is in: it moves what falls bottom row first, or gases top row first, where it
  did both in turn.
- The tests of D4, against the code before the change and after: the block's steepest
  step at a chunk's edge was 20 and is 5, against 4 inside a chunk; the sand stream had
  80 empty rows in 130 and has 15. All 245 tests pass.
- Checked by use, through Sonde:
  - In the sandbox, sand poured for 40 frames at x 320, itself a chunk's edge, falls as
    one column through the chunk rows' edges at y 64, 128, 192 and 256, where it broke
    into bars before.
  - In the showcase, after 600 ticks, the Water and oil, Fire, Burning and Acid bays
    look as they did. Nothing was tuned to the old order, which settles this
    document's open question.

"Implement design 0034: falling and spreading" (2026-12-29) replaces D1 and D3: each row
of cells is swept across the whole world, so there are no passes left. `visit` is gone.
The sand stream test counts bars rather than empty rows ([design
0034](0034-falling-and-spreading.md), implementation notes).

## Open questions

- None left: whether any behaviour was tuned to the old order is answered in the
  implementation notes.

## References

- `src/world/world.cpp`: `step_grid`, `visit`, `update`.
- `src/world/world_impl.h`: `Chunk`, `Rect`.
- `tests/test_world.cpp`.
- [Design 0003](0003-the-pixel-grid.md), D3 to D6; [design
  0022](0022-how-gases-rise.md), D3.
