# 0015: Water flows round bodies

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-27 |
| **Updated** | 2026-12-27 |
| **Implemented in** | "Implement design 0015: water flows round bodies" (2026-12-27) |
| **Updates** | [0005](0005-rigid-bodies.md) (D6, D7: what a body displaces) |
| **Related** | [0005](0005-rigid-bodies.md) (D6 and D7: what a body displaces, and particles), [0008](0008-the-player.md) (characters, which swim) |

## Summary

A body moving through water throws up a spout over its front, which rains down behind
it. Real water mostly flows round a body into the space it leaves, with a modest bow
wave in front. This design hands what a body displaces to the cells it has just left,
along the same line across its motion (D1), for liquids and gases (D2), and throws only
the cells at the surface, as a bow wave (D3).

## Motivation

The maintainer saw it while playing: a character swimming through water piles it into a
spout in front, and it rains down behind.

**Why.** Design 0005 made a moving body displace what it moves into (D6) as particles
(D7), and its implementation notes added that a displaced cell "goes up first": deep in
a pool there is no free cell beside it, so it rises through liquid, gases and bodies to
the first free cell above, and flies from there. Each displaced cell flies up and out,
with a vertical speed of `-0.4 × speed`. The cells the body has just left are air, which
the grid fills from above and beside. So the water in front goes up a column to the
surface, is thrown up, and falls back into the hole behind.

**Measured** on the roguelike's first level, through Sonde (seed 1), in its pool, whose
surface is at y 341 and bottom at 374:
- a stone block, 12 by 12, pushed at about 40 cells a second along the pool 15 cells
  under the surface, threw water up to 24 cells above it, over its front;
- the player, swimming across at about 22 cells a second, threw it up to 22 cells,
  over themselves.

**Goals:**
- A body moving under water leaves the surface nearly flat: water rises at most a few
  cells over it.
- A body moving along the surface pushes a small bow wave, a few cells high.
- A body falling into water still splashes.
- No water is lost or made, as now: the tests of design 0005 that count it pass as they
  are.

**Non-goals:**
- A fluid solver: pressure, velocity fields, vortices, a wake.
- Powders flowing round bodies (D2): sand piles in front of a body, as it should.
- Bodies pushing liquid that isn't in their way: currents, waves spreading out.

## Prior art

- **Rigid Fluid** (Carlson, Mucha and Turk, SIGGRAPH 2004,
  [PDF](https://faculty.cc.gatech.edu/~turk/my_papers/rigid_fluid.pdf)). A fluid solver
  treats a rigid body as fluid, then makes the velocity inside it rigid; the fluid moves
  round the body because the solver keeps it incompressible. It also describes Takahashi
  et al. (2002), who take any grid cell more than half filled by a body as a solid
  boundary. *Not suitable:* both need a velocity and pressure field, which a grid of
  cells moved by rules doesn't have. *Used:* the idea that, the fluid being
  incompressible, what the body pushes into flows into what it leaves: here, in one
  step, by moving the cells.
- **Noita** ([80 Level](https://80.lv/articles/noita-a-game-based-on-falling-sand-simulation/),
  [notes on the GDC talk](https://benlau6.github.io/notes/noita)). Noita's pixels form
  rigid bodies, triangulated and given to Box2D, and each pixel knows its body and its
  place in it, as Mote's do (design 0005). Neither page says what happens to the liquid
  a body moves into, and the talk itself (GDC 2019, "Exploring the Tech and Design of
  Noita") wasn't watched. *Watched:* nothing found to use.
- **The engine as it is** (`src/bodies.cpp`, `stamp`, `displace`, `place`). The tick
  lifts each body out of the grid before Box2D steps, and stamps it back after; nothing
  but particles moves between the two, so at the stamp the cells the body left are air,
  and known (its last stamp). *Used:* that list, which the lift has and now drops.

## Decisions

### D1. Where a displaced cell goes

- **A (recommended): into a cell the body has just left, on the same line across its
  motion.** At the lift, the body keeps the cells it covered. At the stamp, those it no
  longer covers, still air, are where it has been. The displaced cells and these are
  each sorted by where they are across the body's motion (by `y` for a body moving
  across, by `x` for one moving up or down) and paired in that order: water in front at
  a depth goes behind at the same depth, as if it had flowed round. What is left over,
  when the body turned, grew or came from above the water, goes up and flies, as now.
  Water is kept exactly; the pairing costs two sorts of a few dozen cells for each body
  that moved.
- B: into the nearest free cell, searched in rings, without going up first. Simpler, but
  under water the nearest free cell is still the hole behind only when nothing nearer is
  free, which near the surface is the air above: a lower spout, still a spout.
- C: keep where cells go, and throw them up more slowly. The column of water is still
  there, since cells still go up through the body to the surface; only the spout is
  lower.

*Decided (2026-12-27):* A, as recommended.

### D2. Which cells flow round

- **A (recommended): liquids and gases.** Both flow, and both are moved by the cell
  rules into the hole a body leaves anyway, a tick later. Powders keep design 0005's
  way: thrown up and out, so a body ploughing through sand piles it in front and flings
  it, and a character's legs go through it (design 0008).
- B: everything a body displaces, powders too. One rule; but sand would vanish from in
  front of a cart and appear behind it, which sand doesn't do.
- C: liquids only. Gases are displaced without drag, and smoke piling over a body is
  hard to see; but a body moving through smoke or poison gas would still lift it into a
  column.

*Decided (2026-12-27):* A, as recommended.

### D3. The bow wave

- **A (recommended): a displaced cell at the surface, with air within 2 cells above it,
  is thrown up and out as now; the cell behind that would have taken it is left to the
  grid.** Only the top cells of the liquid a body pushes into fly, and as fast as the
  body goes, so a swimmer pushes a low wave, and a fast one a higher one. A body falling
  into water still splashes: what it displaces as it comes in is all at the surface,
  and there is nothing behind it in the water to take it.
- B: none: every displaced cell that can goes behind. The surface stays flat; a body
  falling in still splashes, since nothing behind takes it, but a swimmer pushes no
  wave.
- C: a share of the displaced cells, growing with the body's speed, thrown wherever
  they are. Any depth, so a deep body throws water from below the surface again.

*Decided (2026-12-27):* A, as recommended.

## Design

**The lift** keeps the world indices of a body's last stamp, as `Body::was`, rather than
clearing them (`lift`, `src/bodies.cpp`).

**The stamp** (`stamp`) gathers the displaced cells, as now. Then, if the body has a
last stamp:
1. *Where it has been:* the cells of `was` that are air now and aren't in the new stamp.
2. *Across its motion:* the body's velocity at its centre, `v`. The key of a cell is
   its position across `v`: `-x·v.y + y·v.x`. For a body that hasn't moved, there is no
   way across, and nothing is paired.
3. *Which flow:* the displaced cells of a liquid or a gas (D2) that aren't at the surface
   (D3): no air in the 2 cells above.
4. Both lists are sorted by key, ties by the other coordinate, and paired in order, the
   shorter list's length: each displaced cell is put into its partner, still, with no
   particle.
5. The rest are displaced as now (`displace`): up, and thrown.

Drag is as now, a factor for each displaced cell of liquid or powder, so a swimmer slows
as much as before. Buoyancy is measured as now.

**Tests,** in `tests/test_bodies.cpp`:
- a stone block pushed along under water leaves the surface within 3 cells of flat, and
  keeps the water: as the measurement above, with a limit, before and after;
- a wooden block pushed along the surface makes a wave of at least 1 cell and at most 6;
- a stone block dropped into water still throws water up: a splash of at least 8 cells;
- sand in front of a pushed block is still thrown, not passed behind;
- design 0005's tests, water counted to the cell, as they are.

In the roguelike: the player swimming across the first pool raises the water at most 6
cells, through Sonde and in a test.

## Implementation notes

In "Implement design 0015: water flows round bodies" (2026-12-27):

- **What showed the spout.** A body pushing through water, not one floating on it. In
  `mote-tests`' world (`tests/test_bodies.cpp`), with the old code and then the new:
  - a stone block, 12 by 12, held 23 cells under the surface and pushed at 38 cells a
    second: the water rose 27 cells, 142 in flight at once; now 3, with 10;
  - the same block half out of the water: rose 6, 348 in flight; now 4, with 75;
  - a heavy character walking along the bottom of water 8, 12 and 24 cells deep: rose
    21, 26 and 21; now 10, 9 and 4.

  The roguelike's swimmer, floating, rose 1 cell either way once settled. The 22
  measured through Sonde for the design was mostly the splash as the player dropped in
  off the bank.
- **Which left cells take water.** D1 said those still air. That put water into cells
  that had been air: behind a swimmer, above the surface, and on top of a block falling
  in, which then didn't splash. A left cell now takes it only if, looking behind it
  against the motion, past the other cells the body left, the first cell is fluid.
- **The surface (D3)** looks up past the body's own cells, but counts what it displaced
  as liquid, which was there before it came. Looking at the cells just above, the body
  was in the way, and nothing was at the surface; looking past the body without counting
  what it displaced, everything under a body at the surface was.
- **The pairs.** Paired by rank, a cell went to a line far from its own when the two
  lists differed in length. Cells are paired on the same line first, then each left over
  to the nearest line.
- **Up through the body.** A displaced cell looked for the first free cell straight up,
  through bodies, so what a swimmer pushed flew from over their head, and what a falling
  block displaced from on top of it. It now stops at the body that displaced it, looks
  round about within 8, and only then goes up through it (`free_spot`). Cells displaced
  when a body breaks, which have no body, go as before.
- **A roguelike test changed what it does, not what it checks.** "The player
  pushes the crate into the oil" held D on, so the player followed the crate in and
  stood on it; wood (0.7) and flesh (0.9) together are nearly as dense as oil (0.8), and
  it sank. The test now lets go at the edge, and presses D again to go on. Before, the
  spout had happened to throw the player off.
- **Sand isn't tested.** Settled sand is terrain (design 0005, D5): a body runs into it
  rather than displacing it, so the test of sand thrown in front of a block couldn't be
  set up. Powders are left out of the pairing in the code, as D2 says.
- **What is left.** A character walking waist-deep at full speed still throws a wave 9
  or 10 cells high, more than the "few cells" the goals hoped for: the top 2 cells of
  each column are thrown at up to 0.4 of its speed. Gentler throwing at the surface is a
  tuning left for later.

In "Tune the bow wave" (2026-12-27):

- **Most of the 9 or 10 was the far wall.** The walk ran on into the pool's wall, and the
  water heaped up against it. Stopped in open water, a character wading 12 deep raised
  it 6 cells, and 8 deep, 7. The tests now push a body only across open water.
- **Thrown from in front.** A surface cell with no free cell above found the first free
  cell round about, often the trough behind the body, and was thrown forward from there,
  up over the body. It now starts in the free cell most in the way it is thrown. Wading
  12 deep: 6 → 4. 8 deep: still 7, the trough behind the character refilling from the
  sides; the block cases are unchanged (3 and 4).
- **Tried and dropped.** Throwing with the body's own velocity added made it worse (8
  deep: 13 to 22), and so did dropping the upward part of the push away from the
  centre (8 deep: 10 against the wall, and the surface block's test failed).

## Open questions

- A body much faster than the water, such as a thrown stone skimming the surface: does
  the pairing look right, or should a fast body throw more (D3, C, as well as A)?
- `was` adds a list of indices to each body, as long as its stamp: worth measuring on
  the sandbox's many bodies, against `stamp`'s mark.

## References

- `src/bodies.cpp`: `lift`, `stamp`, `displace`, `place`.
- [Design 0005](0005-rigid-bodies.md), D6, D7 and the implementation note "Displaced
  cells go up first".
