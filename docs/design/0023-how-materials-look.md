# 0023: How materials look

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-28 |
| **Updated** | 2026-12-28 |
| **Updated by** | [0031](0031-liquids-and-gases-drawn-as-a-medium.md) (a covering for liquids and gases) |
| **Implemented in** | "Implement design 0023: how materials look" (2026-12-28) |
| **Updates** | [0003](0003-the-pixel-grid.md) (D2, the material table: a cell's variant), [0020](0020-light-sight-and-memory.md) (D8, how light is drawn) |
| **Related** | [0019](0019-the-gpu-renderer-and-the-camera.md) (the cell image and the composite), the [roadmap](../roadmap.md#next)'s renderer, of which this is the third document; coatings, the second half of its "Materials" requirement, are [0024](0024-coatings.md) |

## Summary

A material looks like a handful of colours picked at random, one a cell. This document
gives a material a surface:
- a pattern anchored to the world, such as bricks, which a cell keeps when it moves, and
  a body when it falls;
- rims along its exposed faces, worked out from its neighbours as the world changes;
- relief: a height for each of its colours, from which each cell gets a normal, lit by
  the direction the light comes from.

Coatings, such as moss on the bricks, are the next document.

## Motivation

The requirements were settled with the maintainer (2026-12-28) and are in the roadmap's
table: "Patterns anchored to the world that bodies take with them, auto-tiling from
neighbours, normal maps at cell resolution." The maintainer's example: brick tiles, with
normal mapping for the gaps between the bricks.

Today (`World::colour`, `src/world.cpp`):
- each material has a list of `colours`, and a cell's `variant` picks one, drawn at
  random when the cell is made;
- a wall of stone is noise in three greys, with no edge, no shape and no depth;
- the light (design 0020) knows the direction it comes from, `dir`, two floats a cell,
  but nothing uses it for drawing.

Goals:
- a material can look built (bricks, planks, tiles) or natural (rough stone, packed earth);
- what is drawn follows the simulation: dig into a wall and the new face gets its rim and
  its relief at once;
- bricks keep their pattern when a wall falls as a body, or when it crumbles to rubble;
- the cell stays 8 bytes (design 0003, D1);
- it is cheap enough to do every frame for the cells in view.

Non-goals:
- **Coatings** (moss, fungus) that grow, burn and glow: the next document, since they
  change the simulation.
- **Images from files.** Patterns are written in C++ here (D1); loading PNGs needs a
  new dependency, and so a design of its own.
- **Animated surfaces** (water that ripples, lava that churns): later, with
  post-processing.
- **A background layer and see-through materials:** later, as the roadmap says.

## Prior art

- **Godot's 2D normal maps**
  ([2D lights and shadows](https://docs.godotengine.org/en/stable/tutorials/2d/2d_lights_and_shadows.html),
  "Normal and specular maps"): *used.* A 2D light has a "Height", its virtual height above
  the surface, since a light in the plane would only graze a normal map: 0 is parallel to
  the surfaces, 1 perpendicular. A normal map is usually made from a height map. D4 gives
  Mote's light the same height. Godot lights at the screen's resolution, and suggests
  snapping to the pixel grid for pixel art; Mote lights a cell at a time anyway.
- **Godot's terrain auto-tiling** (the TileSet's terrain modes, as described in
  [Godot's forum](https://forum.godotengine.org/t/godot-tilemap-terrains/125110) and the
  [terrain-autotiler](https://github.com/dandeliondino/terrain-autotiler) add-on; no
  official page was found for the counts): *used in part.* "Match sides" looks at the
  four neighbours, 16 cases; "match corners and sides" at all eight, 47 cases, each a
  tile drawn by an artist. At one pixel a cell a tile is one pixel, so 47 looks can't be
  told apart. What carries over is the idea: a cell's look from which of its sides are
  exposed, which D3 uses, with a depth.
- **Noita** (the
  [GDC 2019 talk](https://gdcvault.com/play/1025695/Exploring-the-Tech-and-Design)): *not
  found in writing.* Its materials are known to have textures, and the noita.wiki.gg
  modding page on materials is gone (404); no written account was found of whether a
  texture is sampled at the world's coordinates when a cell is made. D2 does that, and
  doesn't rest on Noita doing it.

## Decisions

### D1. How a material's surface is written

- **A (recommended): a pattern of colour indices as rows of text, with a height for each
  colour, in `MaterialDef`.** For example, bricks:

  ```cpp
  .colours = { rgb(120, 112, 104), rgb(150, 72, 52), rgb(164, 82, 60) },
  .heights = { 0.2f, 1, 1 },    // mortar low, bricks high
  .pattern = { "21212120",
               "12121210",
               "00000000",
               "12102121",
               "21201212",
               "00000000" },
  ```

  Each character is an index into `colours` (`0` to `9`, then `a` to `z`), so a pattern
  can be any size and a material up to 36 colours. It is checked when the material is
  added. It needs no files and no new dependency, it is reviewed as text, and a pattern
  is small, since a cell is a pixel.
- B: images, PNGs read with SDL3_image or stb_image. Easier for an artist to paint, and
  the colours come with them. A new dependency, assets to find at run time, and the
  same decisions below, so it can be added later beside A.
- C: patterns from noise and parameters only (stripes, grain, cracks). No art at all,
  and nothing built: bricks need exact rows.

*Decided (2026-12-28):* A, as recommended.

### D2. Where a pattern is anchored

- **A (recommended): to the world, where the cell is made, and then kept by the cell.**
  When a cell of a patterned material is made at (x, y), its `variant` is the pattern's
  index at (x mod width, y mod height); without a pattern it is drawn at random, as now.
  The cell keeps it as it moves, so:
  - a wall built with `fill_rect` shows whole bricks, lined up across the wall;
  - a body cut from the wall carries its bricks as it falls and turns, since a body's
    cells keep their variants (design 0005);
  - sand poured from a patterned material keeps the colours it was made with, scattered.

  Nothing new is stored: the variant byte is now an index into the colours rather than
  always random. A cell made by a reaction (wood to embers) takes the new material's
  pattern where it is.
- B: to the world, at draw time: each cell is drawn with the pattern at its place now.
  A wall's pattern stays put however it is changed; anything that moves through it
  shimmers, and a falling body's bricks would slide through it.
- C: at draw time, by the body's own coordinates for a body's cells and the world's for
  the rest. Bodies keep their patterns without the variant, but a cell that leaves a
  body (rubble) would change colour, and the draw needs each body cell's local place.

*Decided (2026-12-28):* A, as recommended.

### D3. Auto-tiling: rims along exposed faces

- **A (recommended): a rim for each side, how many cells deep, as a tint.** A material
  may give a `rim` for its top, its sides and its bottom: a colour its cells are
  multiplied by, and a depth. A cell is in the top rim if one of the `depth` cells above
  it is exposed; the sides and bottom alike. A face is exposed where the neighbour is a
  material the eye sees into, `clarity` above 0 (air, water, gas), so stone against wood
  has no rim. It is worked out when drawing, from the cells, so a face dug today has its
  rim at once. Top over side over bottom where they meet. For example a stone wall
  lighter along its top, as if worn, and darker underneath.
- B: a table of 16 or 47 cases, as Godot's terrains, each giving a colour. At one pixel a
  cell most cases look the same, and a depth of more than a cell can't be said.
- C: no rims: the relief of D4 alone shades the edges. Fewer fields; an edge only shows
  where the light falls on it.

*Decided (2026-12-28):* A, as recommended.

### D4. Relief: normals from heights, lit by the light's direction

- **A (recommended): a height a cell from its colour, a bevel near exposed faces, and a
  normal from the heights round it, shading the light on the CPU.**
  - Each colour has a height, 0 to 1 (`heights`, default 1). A cell within `bevel` cells
    of an exposed face is lowered towards it, so edges are rounded; an exposed neighbour
    counts as height 0.
  - Its normal comes from the heights of its four neighbours (central differences),
    scaled by the material's `relief`, 0 for flat (the default) to 1.
  - The light's direction comes from `dir`, lifted off the plane by a height, as Godot's
    light: 0.5 by default, so light falling on a face from the left lights its left
    slopes. Its shading is the normal's dot product with that direction, over a flat
    cell's, so a flat cell is lit as now.
  - The shading multiplies the cell's light when the light image is made (`World::shown`),
    so the composite and the GPU are unchanged.
- B: on the GPU: a normal image and an image of the light's direction sent each frame,
  and the shading in the composite. The GPU does the arithmetic, at the cost of two more
  images to upload and a shader change for what is a few multiplications a cell.
- C: normal maps written by hand, as patterns, rather than heights. More control, and
  nothing follows the world: a new face gets no bevel.

*Decided (2026-12-28):* A, as recommended.

### D5. Relief under light that has no direction

The ambient light, and light from all round, has no direction (`dir` is zero), and the
first level is mostly lit by its ambient light.

- **A (recommended): light with no direction comes from in front of the world, straight
  at the eye.** A flat cell is then lit as now, and a slope less, so the mortar between
  bricks and the bevels along edges show darker in daylight too, as relief does under a
  light from in front. A cell's light is part directional, part not, by how long `dir`
  is.
- B: no shading without a direction. Relief shows only by firelight and torches; the
  first level's walls look flat.
- C: an ambient direction the game sets, such as daylight from above. More to set, and
  not wanted underground, where there is no sky.

*Decided (2026-12-28):* A, as recommended.

### D6. Debugging it, Lua and Sonde

- **A (recommended): a `render.relief` surface in Sonde, and nothing in Lua yet.**
  - Sonde captures `render.relief`: each cell's shading, grey, at a pixel a cell, as
    `render.light` is captured now. The maintainer asked for the compositor's buffers
    in Sonde (design 0019, D9).
  - The shading is already in `render.light`.
  - Materials are defined in C++ (design 0003, D2), so patterns, heights, rims and relief
    are too. Lua defines no materials today.
- B: also a debug view in the game, through the ImGui panels: the shading drawn over the
  world. Useful by eye, and another thing to keep up; Sonde's surface does it for an
  agent.
- C: no new surface: the shading is seen only mixed into `render.light`.

*Decided (2026-12-28):* A, as recommended.

### D7. What the roguelike uses

- **A (recommended): bricks for the dungeon's built walls, and relief and rims on its
  stone.**
  - A `brick` material, as D1's example, for the walls the floors' rooms are built from
    (`#` in `floor.lua`), with a bevel of 1 and relief 0.6; the caves stay stone.
  - The standard stone gets rough heights over its three greys, relief 0.3, a lighter top
    rim one cell deep, and a darker bottom rim.
  - The first level keeps its stone.
- B: relief on stone only, and no bricks. Less to see, and nothing tries a pattern.
- C: nothing in the roguelike; the sandbox only. The game is where the look matters.

*Decided (2026-12-28):* A, as recommended.

## Design

### The material table

`MaterialDef` gains, all optional:

| Field | Type | Default | What |
|---|---|---|---|
| `pattern` | rows of text | none | Colour indices, `0`–`9` then `a`–`z`, all rows the same length (D1) |
| `heights` | a float per colour | 1 each | How high each colour stands, 0 to 1 (D4) |
| `relief` | float | 0 | How strongly the heights shade it, 0 to 1 |
| `bevel` | cells | 0 | How far from an exposed face its heights are lowered |
| `rim` | `{ top, side, bottom }`, each `{ tint, depth }` | none | Its rims (D3) |

`Materials::add` checks them: the rows the same length, the indices within `colours`, the
heights and relief from 0 to 1, a depth and bevel of at most 4. `CompiledMaterials` keeps
the pattern, the heights, the relief and the rims, and whether any material has relief,
so that a world with none does no extra work.

### Making a cell

`World::Impl::new_cell(x, y, material)`, which picks a cell's variant for `make` and the
fills, picks the pattern's index at (x mod width, y mod height) when the material has a pattern, and draws one at
random otherwise (D2). Nothing else changes in the tick.

### Drawing

`World::colour` (the cell image) and `World::shown` (the light image), for each cell in
view:

1. Its colour, from its variant, as now.
2. Its exposure: for each side, how many cells to the nearest exposed face, up to the
   largest depth or bevel any material uses (at most 4). A cell's four neighbours are
   read to find its exposed faces; the rest is a walk of at most 4 cells along each axis,
   only for materials with a rim or a bevel.
3. Its rim's tint, by the top, side and bottom depths (D3), multiplying the colour.
4. Its height: its colour's height, lowered to 0 over its bevel (D4).
5. Its normal: from the heights left and right, above and below, where an exposed
   neighbour is 0 and a neighbour of another material is its own height. Scaled by the
   material's relief; z is 1 before normalising.
6. Its shading: the light's direction as (dx, dy, 0.5), normalised; with no direction,
   (0, 0, 1) (D5). The shading is n · l over a flat cell's (0, 0, 1) · l, clamped to 0 to
   1.5, and mixed between the directional and non-directional by `dir`'s length.
7. In `World::shown`, the light's colour is multiplied by the shading.

Memory draws the colour with its rim, and no relief: what is remembered is not lit.

### Sonde

A surface `render.relief`: the shading of the cells in view, grey, 0.5 for flat, from
the same pass that makes the light image (D6). `sight` and `light`'s object texts name
it.

### The roguelike

`brick` in `examples/roguelike/materials.cpp`, for the floors' built walls; the standard
`stone`'s relief and rims in `src/materials.cpp` (D7). `floor.lua`'s `#` becomes `brick`.

### Testing

- A patterned material made by `fill_rect` has the pattern's colours, lined up with the
  world: two walls far apart show the same bricks at the same place in the pattern.
- A body cut from a patterned wall keeps its cells' colours as it falls.
- A face dug into a wall gets its rim in the next drawn image.
- Under a light from the left, a raised cell's left slope is brighter than its right;
  with no direction, a flat cell's light is as before, and a slope's darker.
- A world of materials with no relief draws exactly as today (the renderer's existing
  GPU tests stay as they are).
- Sonde's `render.relief` is captured, at the cells' size.

### Cost

Per drawn cell: four neighbour reads for exposure, a short walk for rimmed or bevelled
materials, and a few multiplications. At 640 × 384 cells in view, about 250,000 cells a
frame: a guess of half a millisecond in release, measured by the frame's marks in the
implementation notes. A world with no relief or rims skips steps 2 to 6.

## Alternatives considered

- **Doing it all on the GPU** (D4, B), with an image of material ids and the material
  table in a texture: the way to go if the CPU's share of a frame shows in the marks, or
  when post-processing (the roadmap's fifth document) works at the screen's resolution.
- **Storing each cell's height and normal** in the cell: it has no room (design 0003,
  D1), and they follow from its neighbours, which change.

## Implementation notes

All in "Implement design 0023: how materials look" (2026-12-28).

- **The cost was seven times the guess, then five.** A hidden benchmark, "Benchmark:
  World::shown of 640x384 cells of walls, with and without relief", draws a whole world
  of walls with rooms in them:

  | `World::shown`, 640 × 384 cells | Release | Debug |
  |---|---|---|
  | Plain walls, no material with relief | 2.0 ms | 22 ms |
  | Brick, each height worked out five times | 5.7 ms | 108 ms |
  | Brick, each height once | 4.6 ms | 61 ms |
  | Plain walls, in a table where stone has relief | 3.2 ms | 32 ms |

  At first each cell's shading worked out its four neighbours' heights, each walking to
  its faces, so every height was found five times. Now `World::shown` finds them once,
  into a buffer of the rectangle and a cell round it. The last row is the price of
  that: the buffer is filled whenever any material has relief, even where no cell in
  view does. The game's view is about 320 × 190 cells, a quarter of the benchmark's, so
  surfaces cost about 0.65 ms a frame in release. On floor 1 of the roguelike, in debug,
  a frame took 14 ms from its start to its render being done, and a tick 5.2 ms of
  that; with the whole floor lit and drawn (sight's `outside` "dimmed"), 49 ms, before
  the buffer.
- **The design's test of a ramp was wrong:** a pattern of heights 0, 0.5 and 1 has no flat
  cell, since each cell's neighbours differ. The test checks that the steeper slope is
  the darker.
- **Two existing tests changed.** "Colours come from each material's palette" checked a
  lone stone cell, which now has its top rim; it checks the middle of a block. The GPU
  tests' scene was standard stone, which now shades its light; it is "rock", a stone
  with no surface, since those tests are about how the composite samples.
- **Acid eats brick,** as it eats stone, at 0.04 a tick.
- **In the game, through Sonde,** on floor 1 revealed: the walls show their courses and
  mortar, and the faces their rims. `render.relief` was flat there, as it should be:
  revealed cells are remembered, and memory isn't lit. Lit, with the sight's `outside`
  "dimmed" and a lamp, `render.relief` shows each course's mortar darker and the faces
  near the lamp bright.

## Open questions

- Should patterns be loadable from images (D1, B) once there are artists' patterns to
  load, and through which library?
- Should Lua be able to define materials, with their surfaces? Today it can't define any.
- Should the light's height (0.5) be a setting, per light or for the world?
- Should the height buffer be filled only round cells with relief, so a table with one
  such material costs nothing where none is in view?

## References

- `src/world.cpp`: `new_cell`, `make`, `colour`.
- `src/light.cpp`: `shown`; `src/light.h`: `Lighting::dir`.
- `src/materials.cpp`, `include/mote/materials.h`, `src/compiled_materials.h`.
- `src/introspection.cpp`: the `render.*` surfaces.
- `examples/roguelike/materials.cpp`, `examples/roguelike/scripts/floor.lua`.
- [Design 0003](0003-the-pixel-grid.md) D1 and D2, [design 0005](0005-rigid-bodies.md),
  [design 0019](0019-the-gpu-renderer-and-the-camera.md) D3 and D9,
  [design 0020](0020-light-sight-and-memory.md) D8.
