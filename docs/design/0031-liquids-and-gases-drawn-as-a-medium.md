# 0031: Liquids and gases drawn as a medium

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-28 |
| **Updated** | 2026-12-28 |
| **Implemented in** | "Implement design 0031: liquids and gases drawn as a medium" (2026-12-28) |
| **Updated by** | [0036](0036-gases-drawn-as-clouds.md) (D4: a gas's covering drawn as a cloud) |
| **Updates** | [0023](0023-how-materials-look.md) (a material's look gains a covering) |
| **Related** | [0015](0015-water-flows-round-bodies.md) (what a body displaces), [0026](0026-post-processing.md) (the composite and its passes), [0027](0027-fire-that-holds-together.md) (fire drawn as one body) |

## Summary

A body stamps its cells into the grid, so a box or a character in water replaces the
water where it is: nothing of the water is in front of it, and it looks cut out of the
pool rather than in it. This document draws a liquid, and a thick gas such as smoke, as
a medium: a translucent covering of its colour, smooth at the screen's resolution, over
its own cells and over the cells of any body inside it. A body's cell is inside when
its row has the medium on both sides of the body. The cells stay visible under the
covering, so the pixel look is kept. How liquids and gases move is unchanged.

## Motivation

In the roguelike's first level, through Sonde, a stone box and a wooden box were dropped
into the water pool, and the world captured at a pixel a cell (`window_screenshot` of
`world`). The stone box, sunk to the bottom, is a grey block the colour of the floor,
with water round it: it looks like part of the floor. The wooden box floats with half of
it under the surface, but it is drawn whole, its lower half as dry as its upper. A
character wading looks the same: surrounded by water, not in it.

The cause is in the data, not the drawing. Design 0005 stamps a body's cells into the
grid, and 0015 hands the liquid they displace to the cells round it. Where a body is,
there is no liquid; the renderer draws each cell's own colour (design 0023), so there
is nothing to draw the water with. Fire had the opposite problem, separate cells that
should look like one body, and design 0027 drew it as one. A medium needs both: its
cells drawn as one body, and drawn where a body has pushed them out.

### Goals

- A body, character or item in a liquid looks inside it: the part below the surface
  covered by the liquid's colour, the part above it not.
- A pool reads as one body of liquid, while its cells' texture still shows.
- Smoke and steam read as clouds a character is in.
- No change to the simulation, to sight, or to how a body displaces a liquid.

### Non-goals

- Refraction or a wobble below the surface (see D3 and open questions).
- Terrain under a liquid drawn as covered: the floor and walls of a pool stay as they are.
- Light through a medium: light already passes water by its `clarity` (design 0021).

## Prior art

- **Mote's own fire, [design 0027](0027-fire-that-holds-together.md):** flame cells go
  into an image of their own, drawn over the scene through a cubic B-spline at the
  screen's resolution, so a body of separate cells reads as one. *Used:* the same image
  and filter (D3), without the keeping from frame to frame, which a liquid at rest
  doesn't need.
- **Sigil of Kings,
  ["New liquid style in level"](https://byte-arcane.github.io/sigil-of-kings-website/2022/03/10/level-liquids)
  (2022):** a creature in a liquid is covered by an amount that follows the liquid's
  depth, and the covered part is distorted; the game re-renders only the underwater
  parts of its sprites, through the stencil buffer. *Used:* covering the part of a body
  below the surface (D1). *Not used:* the distortion, for now (D3), and the stencil,
  since Mote's bodies are cells, not sprites.
- **Catlike Coding,
  ["Looking Through Water"](https://catlikecoding.com/unity/tutorials/flow/looking-through-water/):**
  what is under water is fogged by the water's colour by how far the eye looks through
  it. *Considered:* Mote looks at its world side on, so every covered cell is "one cell
  deep" from the eye; a covering of one strength per medium does the same at no cost.
- **Noita:** a character in its liquids looks like it is in them. A search found nothing
  published on how it draws them. *Not used,* for lack of a source.
- **The Slow Rush,
  ["Spraying Fluids"](https://slowrush-com.pages.dev/news/sprayable-fluids) (2024):**
  about how its fluids move, not how they are drawn. *Not relevant.*

## Decisions

### D1. What the covering covers

- **A (recommended): a medium's own cells, and the cells of a body inside it.** The
  liquid reads as one body, and a box or character in it is covered below the surface.
  Terrain is never covered: the walls and floor of a pool are where it ends, not in it.
- B: only the cells of a body inside it. The liquid's own cells stay as they are. The
  smallest change, but the pool stays a field of separate cells, which is half of what
  was asked.
- C: everything inside a medium's outline, terrain too: a closing of the medium's mask
  on the GPU. A stone pillar in a pool would look under water, but so would the pool's
  floor and walls, up to the closing's radius.

*Decided (2026-12-28):* A, as recommended.

### D2. How a body's cell is found to be inside

- **A (recommended): along its row, on the CPU.** `World::shown`, which already makes
  every image the renderer draws, looks left and right from a body's cell, past the
  body's own cells, to the first cell that isn't a body's. The cell is inside when both
  of those are the same medium. Above the surface they are air, so the covering stops at
  the surface's row by itself. A body against a pool's wall has stone on one side, so it
  is inside when the other side is the medium and the wall's side is a solid below the
  surface: the first cell above the body's row on that side is checked to be the medium.
  Only body cells are looked at, a few thousand at most.
- B: on the GPU, a closing of each medium's mask by the size of the largest body. No CPU
  cost, but it also fills corners and gaps that aren't bodies, and it doesn't know where
  a body is.
- C: remember the medium a cell held before a body came into it. Exact while the body is
  still; wrong once it moves, since the liquid has flowed on (design 0015).

*Decided (2026-12-28):* A, as recommended.

### D3. How the covering is drawn

- **A (recommended): mixed over the scene, smoothly.** Each covered cell gives the
  medium's colour and its strength, its `covering`, into a medium image at a texel a
  cell. The composite reads it through the same B-spline as the flames (design 0027,
  D1), so the covering's edge is smooth at any zoom, and mixes the lit scene toward the
  lit medium colour by that strength. The cells under it still show, at `1 − covering`.
  The medium's top cells, those with something else above, are drawn a little brighter,
  a surface line.
- B: as A, and a wobble below the surface: the cell looked up a little to the side, by a
  slow wave, as heat shimmer already does (design 0026, D8). Reads more as water, but
  moves the pixels of whatever is in it, which can look like a fault at small zooms.
- C: replace the medium's cells with the smooth covering, no cells under it. Reads most as
  one body, and loses the texture design 0023 gave water and oil.

*Decided (2026-12-28):* A, as recommended.

### D4. Gases

- **A (recommended): the same, for a gas with a covering.** Smoke and steam get a
  covering, lighter than a liquid's; air has none, so nothing is covered in open air. A
  character in a cloud of smoke is in it, and the smoke reads as a cloud, not specks.
- B: liquids only, now; gases later. Smoke stays as cells, which it mostly is today.

*Decided (2026-12-28):* A, as recommended.

### D5. Where two media meet

- **A (recommended): one image, filtered across.** Where oil lies on water, the
  covering's colour blends from one to the other over about two cells, through the
  B-spline. The cells under it still show the sharp line between them.
- B: an image a medium, each filtered on its own and drawn in order. A sharp line between
  oil and water, at the cost of an image and a lookup for each medium in view.

*Decided (2026-12-28):* A, as recommended.

### D6. Where a material's covering is set

- **A (recommended): in its look, as a strength.** A material definition gains
  `covering`, from 0 (none, the default) to 1 (hides what is in it), beside `clarity` and
  `haze`. Its colour is the material's mean colour. The roguelike sets water 0.45, oil
  0.7, smoke 0.35 and steam 0.25 in its `materials.cpp`, tuned by eye in the game.
- B: from the state: every liquid at one strength, every gas but air at another. Nothing
  to set, but oil and water can't differ, and neither can smoke and steam.

*Decided (2026-12-28):* A, as recommended.

## Design

Assuming the recommendations.

**The data.** `MaterialDef` gains `float covering = 0`, beside `clarity` and `haze`, and
`CompiledMaterials` keeps, for each material, its covering and its mean colour. Materials
are defined in C++ (the roguelike's `materials.cpp`), so Lua is unchanged.

**What is covered** is worked out in `World::shown` for the rectangle in view, into a
new span `medium` of four half floats a cell: the medium's colour, and its strength in
alpha, 0 where there is none.

- A cell whose material has a covering gives its own.
- A body's cell (`body_flag`) looks left and right along its row, past the cells of
  bodies, to the first cell that isn't one, at most 64 cells. If both are the same
  material with a covering, the cell gives that one. If one is that medium and the other
  is not a gas, the cell gives it when the cell above the body's edge on the other side
  is also that medium; so a box against a pool's wall is covered below the surface.
- A surface cell, a medium's cell or a covered body cell with neither above it, has its
  colour brightened by a fixed step, for the surface line.

**The renderer** uploads the medium image beside the flame image, at a texel a cell, and
the composite samples it with `smooth_at`, as it does the flames. The scene's colour,
lit, becomes `mix(scene, medium.rgb × light, medium.a)`, before the flames are added, so
a fire over water is still drawn over it. A new Sonde capture, `render.medium`, shows the
image as it is uploaded.

**Sight and light are unchanged.** The covering is drawn where a cell is drawn, seen or
remembered, and multiplied by the cell's light like the cell itself, so a pool out of
view is as dim as it was.

**Cost.** The CPU looks along rows from body cells only, so it costs nothing without a
body in a medium. The GPU does four more bilinear samples a pixel in the composite.

## Alternatives considered

- **Drawing bodies after the grid, as sprites,** with the liquid drawn over them. Bodies
  are cells in the grid by design 0005; making them sprites again is a different engine.
- **Keeping the medium from frame to frame,** as the flames are. A liquid at rest
  doesn't flicker; a splash's cells are already drawn where they are.

## Open questions

- **A wobble below the surface** (D3, B) could come later as a setting of the look, off
  by default, if water still looks too still.
- **A character's eyes under water:** whether sight should change when its head is in a
  medium is for a design about sight.

## Implementation notes

"Implement design 0031: liquids and gases drawn as a medium" (2026-12-28):

- **The coverings are set in the standard materials,** in the engine's
  `src/world/materials.cpp`, not the roguelike's: water, oil, smoke and steam are the
  engine's, and the roguelike starts from them. The values are D6's.
- **A body's covered cell is lit as the medium's cell beside it,** not as itself. As
  first built, the covering was multiplied by the cell's own light, as the Design
  section says. In the roguelike's pool, through Sonde, a stone box sunk to the bottom
  then drew as a dark hole: a stone body passes no light, so its cells' light is near 0,
  and the water in front of it was as dark. Now the CPU lights the covering by the light
  of the medium cell it found along the row, and the composite uses it as it comes.
- **The image is premultiplied:** its colour is times its covering, so the B-spline fades
  it to nothing at its edge rather than towards black.
- **The wall case is simpler than D2 said.** A run of body cells is covered when the
  medium is on both sides, or on one side with a solid, a powder or the world's edge on
  the other. The check of the cell above the body's edge isn't needed: above the
  surface, the row has air on the other side, so it isn't covered. There is no 64-cell
  limit; the look along a row stops at the run's end.
- **Only a liquid has a surface line,** 1.35 times as bright, on a cell whose cell above
  isn't the same medium. A gas has no surface.
- **Where remembered, a cell is covered by the remembered material alone,** at the
  remembered light, so a body that was in a pool isn't remembered in it.
- **Smoke still reads as specks.** Its cells show through its covering (D3), and its
  colour, 40, is close to the air's, 18, so the covering barely shows over the dark and
  the specks dominate. Drawing a covering gas's own cells as air, as flames are (design
  0027, D3), was tried and left out: the smoke then almost vanished. A gas that reads
  as a cloud needs its colour and covering tuned by eye, and perhaps its haze; that is
  for the maintainer to settle.
- **Sight still hides a sunk body's inside.** Sight treats a body as a wall, so a box
  under water shows its faces and is black within, covering and all. That is design
  0020's rule, unchanged here.

## References

- Design [0023](0023-how-materials-look.md), how materials look, which this updates.
- Design [0027](0027-fire-that-holds-together.md), the flame image and its filter.
