# 0036: Gases drawn as clouds

| | |
|---|---|
| **Status** | Implemented |
| **Implemented in** | "Implement design 0036: gases drawn as clouds" (2026-12-29) |
| **Created** | 2026-12-29 |
| **Updated** | 2026-12-29 |
| **Updated by** | [0037](0037-steam-and-smoke-in-a-room.md) (a cloud churns; smoke is lighter) |
| **Updates** | [0031](0031-liquids-and-gases-drawn-as-a-medium.md) (D4: how a gas's covering is drawn) |
| **Related** | [0022](0022-how-gases-rise.md) (how gases move), [0026](0026-post-processing.md) (the composite and its passes), [0027](0027-fire-that-holds-together.md) (fire drawn as one body, its cells as air), [0035](0035-fire-water-oil-and-steam.md) (steam kept together; "steam still specks") |

## Summary

Steam and smoke are still drawn as specks: a cloud of separate grey and white dots, with
dark gaps between them. The maintainer described steam as "a cloud of butterflies trying
to escape". Design 0035 made steam keep together as it rises, but a gas's cells are still
far apart. Its covering (design 0031, D4) is drawn cell by cell, so it is specks too.

This document draws a gas as a cloud. Each gas cell's covering is spread over the cells
round it, on the GPU, and the result is shaped into a body with a soft edge. The gas's own
cells are drawn as air under it, as a flame's are. The simulation is unchanged.

## Motivation

- **What the maintainer saw.** In the sandbox, on 2026-12-29, steam looked like "a
  cloud of butterflies trying to escape". Design 0035 fixed how steam moves (D5); its
  implementation notes say that steam still draws as specks, and the roadmap gives that
  a design of its own.
- **Why it is specks.** A gas spreads out as it rises. A puff of steam 10 cells across,
  two seconds later, covers about three times as many cells as it holds: most of the
  cells inside its outline are air. Design 0031 gives each gas cell a covering, smoothed
  by a B-spline over 4 × 4 cells. A lone cell's B-spline covers less than half its own
  cell, so a sparse cloud is drawn as soft dots, not one body.
- **Measured** in the sandbox through Sonde, on today's code: a puff of steam of radius
  14 and one of smoke, 120 ticks after they were painted. Steam is a cluster of bright
  dots; smoke a faint grey speckle, hard to see against the dark background.

### Goals

- A cloud of steam or smoke reads as one soft body with an edge, not dots.
- A thin trail of smoke, such as from a small fire, stays thin and faint, not a solid
  column.
- Gases that meet blend, as liquids do (design 0031, D5).
- The cost is small on the GPU and next to nothing on the CPU, however many gases are in
  view.

### Non-goals

- How gases move. Design 0035 settled steam's and smoke's numbers.
- Liquids. Their cells touch, so design 0031's covering already reads as one body.
- Fire. Design 0027 draws it as one body already.
- Light through a cloud. A cloud is lit by the light at its cells, as a medium is today;
  it doesn't cast a shadow or scatter light.

## Prior art

- **The Powder Toy** ([Renderer.cpp](https://github.com/The-Powder-Toy/The-Powder-Toy/blob/master/src/graphics/Renderer.cpp)):
  it has no image for gases. A particle drawn with `PMODE_BLUR`, in its "fancy" display
  only, is splatted over the 7 × 7 pixels round it, fading outward. Its fire buffer, a
  separate image at a texel a cell, is blurred over 3 × 3 cells and faded each frame,
  and kept from frame to frame. *Not suitable* as it is: a splat for each particle costs
  more the more gas is in view, as B in D1 does, and overlapping splats add up unevenly.
  The fire buffer, an image at a texel a cell that is blurred, is what D1's A does for
  gases. Whether to keep it over frames, as the fire buffer is, is an open question
  below.
- **Sandspiel** ([fluid.js](https://github.com/MaxBittker/sandspiel/blob/master/js/fluid.js)):
  its smoke and wind are a separate fluid simulation on the GPU, drawn as a soft field.
  *Not suitable*: Mote's gases are cells in the grid, and a second simulation for how
  they look would disagree with where they are.
- **Ken Perlin, ["Applying Noise to Particle Clouds"](https://cs.nyu.edu/~perlin/experiments/puff/)**:
  sparse particles are blurred, then passed through a steep gain, so the blurred field
  gets an edge; it looks like a cloud with far fewer particles. *Used*: D3 is this, a
  blur followed by a smoothstep.
- **Ben Kenwright, ["Smoke, gases and fluids"](https://www.xbdev.net/misc_demos/demos/smoke_gases_and_fluids/paper.pdf)**:
  blurring a density grid is the simplest way to draw a gas, and it needs the total kept
  the same. *Used* for the blur. Mote blurs only what is drawn, so nothing needs to be
  kept the same.
- **Noita** ([GDC talk](https://gdcvault.com/play/1025695/Exploring-the-Tech-and-Design),
  [80.lv interview](https://80.lv/articles/noita-a-game-based-on-falling-sand-simulation/)):
  says how its gases move, as liquid upside down, but not how they are drawn. *Not
  found*.

## Decisions

### D1. Where the gas's covering is spread

- **A (recommended): on the GPU, as an image of its own.** `World::shown` writes the cells
  of a gas with a covering into a new image, a cloud image, at a texel a cell: the gas's
  colour, lit, times its covering, and in alpha whether a gas is there. Today these go
  into the medium image instead. Two passes blur the cloud image, across then down, as
  the glow is blurred (design 0026, D2). The composite reads the blurred image as it
  reads the medium. The CPU does what it does today, and the GPU does two small passes
  at a texel a cell, a few thousand texels.
- B: on the CPU, in `World::shown`, into the medium image. The spike did this: a
  summed-area table for each gas, over the view and a margin. It took 4.1 ms a frame for
  a view 321 × 194 cells on an M2 Max, in the `dev` build, which is a Debug build, and
  it takes as long again for each gas in view.
- C: on the GPU, inside the composite: a wider filter where it reads the medium. No new
  image, but every screen pixel would read 25 or more texels, where A reads them once a
  cell.

*Decided (2026-12-29):* A, as recommended.

### D2. What a gas's own cells are drawn as

- **A (recommended): as air, under the cloud.** As a flame's cells are (design 0027,
  D3): the cell image shows the air's colour, haze and all, and the cloud is drawn over
  it. The specks disappear; what is left is the cloud.
- B: as they are, with the cloud over them. The cloud fills the gaps, but the cells still
  show through it at `1 − covering`, so the cloud is speckled.

*Decided (2026-12-29):* A, as recommended.

### D3. How the spread covering becomes a cloud

- **A (recommended): a smoothstep, with fixed thresholds.** After the blur, each texel
  holds how much of the 5 × 5 cells round it is gas, from 0 to 1. A smoothstep from 0.05
  to 0.4 turns that into how covered the texel is. Where a cloud is dense it is covered
  fully, to the gas's covering; where it thins, its edge is soft but short; and a lone
  cell, at 0.04, gives nothing. The material's covering still sets how strong it is.
- B: linear: the blurred amount times the covering. Soft everywhere, with no edge: a
  thin fog round each cloud, and smoke from a small fire as a faint smear.
- C: as A, with the radius and the thresholds set for each material. Steam could be
  puffier than smoke, at the cost of three more numbers in a material's look for a
  difference nobody has asked for yet.

*Decided (2026-12-29):* A, as recommended.

### D4. Where a cloud may lie

- **A (recommended): over open cells only.** A cloud covers cells of air, of a gas and of
  a body, the cells a gas could be in. It doesn't spread onto a wall, the floor, a
  powder or a liquid: its edge there is the wall's, sharp. The composite needs to know
  which cells are open: one bit a cell, in the cloud image's upload, or worked out from
  the cell image.
- B: wherever the blur reaches. Simpler, but a cloud against a wall spills two cells
  onto the stone, and steam over water makes a pale band in the water.

*Decided (2026-12-29):* A, as recommended.

## Design

Assuming the recommendations.

**`World::shown`** gains one more span, `cloud`, of four half floats a cell, beside
`medium`.

- A cell of a gas with a covering writes its covering colour, lit by the cell's light,
  times its covering, into `cloud`, and 1 in alpha. It no longer writes into `medium`.
- The cell is drawn as air in the cell image, as a flame's is: `flames_as_air` becomes
  `drawn_as_air`, for flames and for gases with a covering.
- An open cell, one of air, of a gas or of a body, is marked in a second channel: the
  upload is the open bit and the gas, so the blur can carry both.
- A body's cell inside a gas is not looked for, as it is in a liquid (design 0031, D2).
  The blur spreads the cloud over a small body by itself, and a large body in a cloud is
  in front of it: the cloud is drawn over a body's cells only near the gas.

**The renderer** uploads the cloud image beside the medium, and blurs it in two passes
at a texel a cell, a box of 5 texels across then 5 down, into a second texture. The
composite reads it with `smooth_at`, as it reads the medium:

- `amount = blurred.a`, how much of the cells round it are gas;
- `covered = smoothstep(0.05, 0.4, amount) × open`;
- the colour is `blurred.rgb / amount`, the mean of the gases' lit colours there, so two
  gases blend where they meet;
- the scene mixes toward that colour by `covered`, after the medium and before the
  flames.

**The numbers** are the thresholds 0.05 and 0.4, and the radius, 2 cells. The spike used
them, and they are tuned by eye. Smoke's and steam's coverings may need tuning once the
cloud is drawn: in the spike, smoke at 0.35 is hard to see against a dark background.

**Sight and light are unchanged.** A gas cell is written into the cloud image where it
is seen, as a medium's is. Remembered gas isn't drawn as a cloud: a gas moves, so
memory of where it was is wrong by the time it is shown.

**Cost.** The CPU writes the gas cells it already looks at today. The GPU uploads one more
image of the view's size, and does two passes of 5 samples a texel at a texel a cell,
and four more bilinear samples a pixel in the composite.

## Alternatives considered

- **Bigger brushes for gases:** each gas cell drawn as a disc several cells across, as
  The Powder Toy's `PMODE_BLUR` does. Sprites over cells, with the same problem as B in
  D1: the cost grows with the gas in view, and overlapping discs add up unevenly.
- **Denser gas:** gases that spread less, so their cells touch. Steam and smoke would
  move as blocks; design 0035 already made them keep together as much as they can while
  still reading as a gas.

## Open questions

- **Keep the cloud over frames, as the flames are?** A gas's cells move a cell a tick,
  and the blur may be enough to keep its outline steady. If the edge shimmers, keeping
  the image and fading it, as design 0027 does for flames, would steady it at the cost
  of a trail behind a fast cloud. To be judged in the sandbox once it is built.
- **Smoke's and steam's coverings,** to be tuned in the showcase's Steam and Burning bays.

## Implementation notes

"Implement design 0036: gases drawn as clouds" (2026-12-29):

- **Two blurred images, not one.** The composite needs five numbers from the blur: the
  gases' lit colours times their coverings, their coverings, and how many of the cells
  are gas. So each pass draws into two targets: the sums in one, the count in the other.
  The cloud image from `World::shown` is still one span of four half floats.
- **Where a cloud may lie (D4)** isn't a separate bit. A cell a cloud doesn't cover has
  −1 in the cloud image's alpha. The blur counts only cells above 0, and the composite
  reads that alpha at the pixel's own cell, unblurred, so the cloud stops sharp at a
  wall, as decided.
- **How strong a cloud is.** The composite mixes the scene toward the gases' mean colour
  by the smoothstep (D3), times their mean covering, times how well the cell is seen.
- **The coverings, tuned** in the sandbox through Sonde: smoke from 0.35 to 0.6, steam
  from 0.25 to 0.5. A cloud is as strong as its covering only where it is whole, and the
  spike gained the covering twofold; at the old numbers a puff of steam was a dull grey.
  At 0.8 and 0.7 the clouds looked solid.
- **The cell image's margin** is now three cells round the view, not one, so a gas just
  outside the view still adds to the cloud at its edge. A renderer test pinned the old
  size; it now checks the new one.
- **A Sonde capture,** `render.cloud`, shows the blurred sums, as `render.medium` shows
  the medium.
- **Checked through Sonde** in the sandbox:
  - A puff of steam of radius 14 is a soft, pale cloud with an edge; a puff of smoke a
    darker one.
  - Smoke from a block of burning wood rises as a thin grey wisp, and stops cleanly
    under a stone roof, with none on the stone.
  - In the showcase's Burning bay, smoke, dark grey, is hard to see against the dark air
    behind it. That is its colour, not the cloud.
- **The open question of keeping the cloud** over frames: three ticks in a row of a puff
  of steam, close up, show its outline steady, with a few cells' bumps on its top edge
  changing. It is left as it is, for the maintainer to judge live.
- **Tests.** `World::shown` puts a gas's covering in `cloud`, not `medium`, draws its
  cell as air, and marks the terrain and a liquid −1 and air and a body's cell 0; a
  remembered gas gives nothing. On the GPU, a block of steam is drawn at its covering
  over air, a lone cell isn't drawn at all, and the rock beside the block isn't covered.
- The GPU passes' cost wasn't measured.

## References

- [Design 0022: How gases rise](0022-how-gases-rise.md)
- [Design 0026: Post-processing](0026-post-processing.md)
- [Design 0027: Fire that holds together](0027-fire-that-holds-together.md)
- [Design 0031: Liquids and gases drawn as a medium](0031-liquids-and-gases-drawn-as-a-medium.md)
- [Design 0035: Fire, water, oil and steam](0035-fire-water-oil-and-steam.md)
- [The Powder Toy: Renderer.cpp](https://github.com/The-Powder-Toy/The-Powder-Toy/blob/master/src/graphics/Renderer.cpp)
- [Sandspiel: fluid.js](https://github.com/MaxBittker/sandspiel/blob/master/js/fluid.js)
- [Ken Perlin: Applying Noise to Particle Clouds](https://cs.nyu.edu/~perlin/experiments/puff/)
- [Ben Kenwright: Smoke, gases and fluids](https://www.xbdev.net/misc_demos/demos/smoke_gases_and_fluids/paper.pdf)
- [GDC Vault: Exploring the Tech and Design of Noita](https://gdcvault.com/play/1025695/Exploring-the-Tech-and-Design)
- [80.lv: Noita, a game based on falling sand simulation](https://80.lv/articles/noita-a-game-based-on-falling-sand-simulation/)
