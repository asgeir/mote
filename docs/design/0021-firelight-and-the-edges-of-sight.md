# 0021: Firelight and the edges of sight

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-28 |
| **Updated** | 2026-12-28 |
| **Implemented in** | "Implement design 0021: firelight and the edges of sight" (2026-12-28) |
| **Updates** | [0020](0020-light-sight-and-memory.md) (D3, D4, D5 and D8) |
| **Updated by** | [0026](0026-post-processing.md) (D3: the tone curve is Khronos PBR Neutral, after the glow; D8: memory's edge filtered at the screen's resolution), [0063](0063-light-where-it-can-be-seen.md) (D7: "dimmed" is lit as far as the sight's area) |
| **Related** | [0019](0019-the-gpu-renderer-and-the-camera.md) (the composite) |

## Summary

Design 0020 made light part of the game. Played, three things look wrong:

- a big fire lights no more than a small one;
- a fire's light is too steady;
- the edges of what the player sees are too hard.

This document changes how glows add up, fall off and flicker. It adds a tone curve and
a glow in the air to the composite. It lets the player see a few cells into walls, and
shows what is out of view on a lit floor dimmed, not hidden. The engine's simulation,
the tick's order and `world.sees` don't change.

## Motivation

The first level has a brazier: a stone block at x 8–12, with fire kept burning above it
in a column about 70 cells high. Measured through Sonde in "Design 0020: light, sight
and memory, and its implementation" (2026-12-28):

- **It lights little.** Next to the column, the light's luminance was 1.25 to 1.51, with
  the level's ambient light at 1. Ten cells away it was 1.06 to 1.12.
- **It is steady.** The light wavered by about ±10% next to the column, and ±3% ten
  cells away.
- **It is hidden oddly.** The player, at x 30, saw none of the column's 74 fire cells.
  The door and its stone lintel hide the column, so the player sees a red halo over the
  lintel and black where the fire is. On a lit level, that black sits next to fully lit
  air.

The causes, all in design 0020:

- **The glow fill keeps the brightest glow at each cell (D3),** so 70 fire cells light
  no more than one.
- **A glow loses a fixed 1/12 a cell.** Fire's red reaches 19 cells, its green 10 and
  its blue 3. The light is short, and very red at its edge.
- **Light above 1 is clipped.** On the first level the ambient light is already 1, so
  the fire adds almost nothing to what is drawn.
- **Light only multiplies a cell's colour.** Air is nearly black, so lit air stays
  nearly black. Nothing shows a glow round a fire.
- **Each cell flickers on its own,** in patches of 3 cells. Keeping the brightest of
  many cells hides it, since some cell is always near full brightness.
- **Sight sees only the face of a wall (D5),** so the ground draws as a line one cell
  thick with black under it. And sight hides everything out of view, even on a lit
  floor.

Goals:

- a fire lights the space round it, more as it grows;
- firelight wavers visibly, as a whole flame;
- light above 1 brightens cells without clipping;
- walls look solid, and the edge of what is seen is soft;
- a lit floor isn't drawn as black outside the player's view.

Non-goals:

- **Bloom, and light bounced off walls:** both are post-processing, the next document.
- **Changing how creatures see.** `world.sees` keeps D5 and D6 of design 0020. What the
  player sees still decides what is remembered.
- **Coloured clarity:** green water tinting light. It is still a later widening (0020,
  D4, C).

## Prior art

- **Brogue CE's lighting**
  ([`Light.c`](https://github.com/tmewett/BrogueCE/blob/master/src/brogue/Light.c)):
  - *used:* lights add up at a cell, with no clamp, and falloff is linear to a
    percentage at the radius (`paintLight`). Mote's lights already do this; D1 makes
    glows add up too.
  - *not suitable:* every burning cell is its own light. That is design 0020's rejected
    D3 B, at a field of view per cell.
  - *not suitable:* flicker is a random term per light, drawn again each turn (the
    colour's `rand` fields). A turn-based game repaints once a turn. At 60 ticks a
    second this would be noise, not a flame.
  - *noted:* there is negative light, for darkness clouds, and flares that paint fading
    flashes into the air (`createFlare`). Out-of-view cells are not darkened. Its light
    catalogue, with the radii and fades, could not be read.
- **Tile lighting by spreading the brightest neighbour**, as Terraria-style engines do
  ([Terraria wiki](https://terraria.wiki.gg/wiki/Lighting_mode),
  [discussion](https://discussions.unity.com/t/terraria-starbound-style-lighting-round-2/590349)):
  *not suitable as it is.* Each tile takes its brightest neighbour, less a fixed amount.
  It is what Mote's glow fill does now, and the cause of the first two problems. The
  wiki gives no algorithm. A modder of Terraria reports that its decay is a colour, and
  a single number in its newer engine.
- **Vespertales' flood fill**
  ([Unity blog](https://unity.com/blog/vespertales-flood-fill-light)): *used again*
  (0020). It adds every light into one map in half floats. D1's crowd boost takes from
  it the idea of keeping one fill while letting light add up.
- **Tone mapping**, Reinhard's operator, as Matt Pettineo explains it
  ([post](https://therealmjp.github.io/posts/a-closer-look-at-tone-mapping)): *used,*
  in a simple form (D3). It compresses bright values more than dark ones, so light
  above 1 shows without clipping. Applied to each channel on its own, it washes colours
  out, so D3 applies it to luminance and keeps the hue.
- **Noita** ([GDC 2019 talk](https://gdcvault.com/play/1025695/Exploring-the-Tech-and-Design)):
  *not found.* No written source says how its lighting or fog works. One forum comment
  says its light is drawn at a finer resolution than its cells, which is not a source.
  [Its wiki](https://noita.wiki.gg/wiki/Light) names a fog-of-war particle that
  explosions and lights use, without saying how it works.

## Decisions

### D1. How a crowd of glowing cells adds up

- **A (recommended): a crowd boost in the one glow fill.** The world is divided into
  tiles of 8 × 8 cells. Each glowing cell's seed is its glow times √n, where n is the
  number of glowing cells in its tile, at most 4. A lone ember is as now. A tile full of
  fire shines four times as brightly, and so further. It is still one fill, keeping the
  brightest at each cell, so the cost is the area the glows reach. √n, not n, because
  64 cells' worth would light the whole floor.
- B: a true sum, a fill from each glowing cell. Exact, and hundreds of fills a tick:
  design 0020's D3 B.
- C: a diffusion: repeated passes in which each cell takes the average of its
  neighbours plus its own glow. It sums naturally and bends round corners, and it costs
  a pass over the lit area for every cell of reach.

*Decided (2026-12-28):* A, as recommended.

### D2. How a glow falls off

- **A (recommended): by a fraction a cell, and a small step so that it ends.** Each
  cell multiplies the glow by 0.9 (0.86 diagonally) and takes away 1/64. Light then
  fades as it does from a real fire: quickly near it, and a long tail. Fire's own
  glow (1.6) reaches about 23 cells, and a boosted tile's about 35. Its colour stays
  warm at the edge, as every channel shrinks by the same fraction. The fill's buckets
  are then spaced by the logarithm of the brightness, not evenly.
- B: keep the fixed step, smaller (1/32). Glows reach further, but are as red at the
  edge, and a boosted tile (D1, A) would reach 200 cells.
- C: fall with the square of distance from each source. It is what light does, but
  needs the distance to the source, which a fill from many sources doesn't keep.

*Decided (2026-12-28):* A, as recommended.

### D3. Light above 1

- **A (recommended): a tone curve in the composite, and the first level's ambient
  light lowered to 0.6.** The lit colour (the cell's colour times the light) is kept
  as it is below 0.8, and compressed above, towards 1. The curve is applied to the
  colour's luminance, scaling all three channels together, so firelight on stone turns
  bright orange, not white. With the ambient light at 0.6, the first level reads as an
  overcast day, and a fire visibly lights it.
- B: keep clipping, and lower the ambient light only. Firelight would show on the first
  level, but a bright torch near a pale wall would still flatten to white.
- C: a full tone mapping, with exposure that adapts to the scene. It belongs with bloom,
  in post-processing.

*Decided (2026-12-28):* A, as recommended.

### D4. A glow in the air

- **A (recommended): a new material field, `haze`, from 0 to 1, the light a cell
  scatters back towards the eye.** The composite adds the cell's haze times its light
  above the ambient. So the air near a fire glows orange, smoke round it glows more,
  and stone doesn't. Defaults: gases 0.08, smoke and steam 0.3, liquids 0.1, solids 0.
  The cell image carries it in its alpha, unused now, and the composite gets the
  ambient light as a uniform.
- B: leave it to bloom. Bloom spreads only what is already bright, so a dark cave
  round a fire would stay black.
- C: draw a halo round each light, as a sprite. Cheap, and it would ignore walls.

*Decided (2026-12-28):* A, as recommended.

### D5. How a fire flickers

- **A (recommended): two octaves of noise, and a flicker per tile.** The flicker's
  noise becomes the sum of two:
  - one at the material's `size` and `rate`;
  - one at half the size and twice the rate, at half the strength.

  D1's crowd boost flickers too, by the noise at the tile's centre, so a whole flame
  breathes. Fire is retuned: amount 0.6, size 8, rate 6. `Flicker` keeps its fields,
  and lights flicker the same way.
- B: a random dip per light and per tick, as Brogue does. At 60 ticks a second it
  reads as static, not a flame.
- C: keep the noise, and retune the numbers only. Larger patches would help, but the
  brightest of many cells would still hide it.

*Decided (2026-12-28):* A, as recommended.

### D6. Seeing into walls

- **A (recommended): a seen face shows the solid cells behind it, up to 3 deep, along
  the line from the eye.** Each is seen and remembered, lit by its face's light, so
  walls and floors look solid. A wall 3 cells thick or less shows its far face, but not
  what lies beyond. `Sight` gains `wall_depth`, 3 by default. It changes what the
  player sees only: `world.sees` still stops at faces.
- B: every solid cell next to a seen face, to the same depth, by a fill. It looks the
  same on straight walls, and goes round corners into rock the eye can't face.
- C: keep faces only.

*Decided (2026-12-28):* A′: how deep the eye sees into a wall depends on the light on
its face, and the same light makes seeing fade rather than stop. The maintainer: "if we
had an underground settlement that is well-lit, we would probably expect to see far
'into' the walls, to represent wall and floor textures of the rooms. Similarly, holding
only a single candle in a very dark room would probably only let you see one or two
cells deep. This sort of falloff should probably also affect vision in general, so we
don't see that hard cutoff we saw in the first level." So:

- **Depth by light.** To the eye, a solid cell passes on a fraction of the light,
  `wall_clarity`, 0.7 by default. A cell d cells behind a seen face, along the line from
  the eye, is seen while the face's light times 0.7^d is above the threshold (0.12). A
  candle lighting a face at 0.25 shows about 2 cells, daylight at 1 about 6, a bright
  hall at 3 about 9. Within darkvision, where unlit cells are seen, the depth is 1. It
  stops at 12. `Sight` gains `wall_clarity` instead of `wall_depth`.
- **Seeing is graded, when drawn.** How well a cell is seen goes from 0 at the threshold
  to 1 at three times it. The light image's alpha goes from 0.5 (remembered) to 1 by
  that amount, and the composite blends from the remembered look to the lit one.
- **The range fades.** Sight fades over its last 16 cells by the same blend, rather than
  cutting off in a circle.
- **The rules stay yes or no.** Memory and `sight.seen` still use the threshold, and
  `world.sees` and creatures don't change.

The hard edge on the first level came from the range and from the lintel's shadow, not
from light: there the light was 1 everywhere. The range's fade answers the first; D7
and D8 the second.

### D7. What lies out of view on a lit floor

- **A (recommended): `sight.outside`, "remembered" or "dimmed".** "remembered" is as
  now. "dimmed" draws what is out of view as it is now, lit, and dimmed as memory is,
  and memory is still kept. The first level uses "dimmed": the brazier's column then
  shows, dimmed, behind the lintel. The light image's alpha keeps its meaning; "dimmed"
  makes the renderer take the cell image's colours from the world, not from memory.
- B: turn the sight off on lit floors. Simple, and then there is no edge to look at:
  the first level wouldn't show where the player's eye reaches, and later lit floors
  (a lit hall in the dungeon) would have to choose.
- C: keep hiding it.

*Decided (2026-12-28):* A, as recommended.

### D8. The edge of the field of view

- **A (recommended): soften it in the composite.** The seen and remembered states (the
  light's alpha) are averaged over the cell's neighbours, 3 × 3, so the edge fades over
  about 1.5 cells, and walls' edges too. The light's colour stays crisp. It is nine
  samples a pixel.
- B: soften on the CPU, by distance from the edge. It needs that distance, for every
  seen cell.
- C: keep it crisp.

*Decided (2026-12-28):* A, as recommended.

## Design

### The glow fill

The fill of design 0020's D3, changed:

1. **Crowd.** While looking for glowing cells, count them in tiles of 8 × 8 cells.
   A glowing cell's seed is its flickered glow times min(√n, 4), and times the tile's
   own flicker (D5) when n > 1.
2. **Falloff.** A step to a neighbour multiplies the glow by 0.9 (0.9^√2, about 0.86,
   diagonally), then by the cell's clarity, and takes 1/64 away. A glow stops at 0.
3. **Buckets.** Bucket b holds the glows between 6.4 × 0.97^(b+1) and 6.4 × 0.97^b,
   so brighter cells still spread first and each cell's glow is final when it is taken
   out. There are 254 buckets, as now.

### Flicker

`flicker_dip` returns (noise(size, rate) + 0.5 × noise(size / 2, rate × 2)) / 1.5,
from the same lattice. Fire's flicker becomes amount 0.6, size 8, rate 6; embers' and
the torch's are retuned by eye. The values are part of the roguelike's and the engine's
materials, not of the API.

### Sight

- `Sight` gains `wall_clarity` (a float from 0 to 1, default 0.7) and `outside`
  (`Outside::remembered` or `Outside::dimmed`, default remembered).
- For each solid cell the field of view sees, the cells behind it, stepping away from
  the eye along the line from the eye, are seen while they are solid, for as long as
  the face's light times `wall_clarity` to the power of the depth is above
  `seen_luminance`; within darkvision, 1 deep. At most 12. Their light is the face's.
- Each seen cell has a visibility, from 0 to 1: its light (times what lies between)
  from `seen_luminance` to three times it, as smoothstep; 1 within darkvision; and,
  over the last 16 cells of the range, times the fraction of those cells left. The light
  image's alpha is 0.5 + 0.5 × visibility for a seen cell. Being seen, for memory and
  `sight.seen`, is still visibility above 0.
- Lua: `sight.wall_clarity` and `sight.outside` ("remembered" or "dimmed"). Sonde's
  `sight` object shows and sets both.

### Materials

`MaterialDef` gains `haze`, an optional float from 0 to 1. With none, gases take 0.08,
smoke and steam (by their clarity below 1) 0.3, liquids 0.1, and solids 0. Lua's
material tables take it too.

### The composite

- The cell image's alpha is the cell's haze.
- A new uniform holds the ambient light.
- For a seen cell: lit = c × l + haze × max(l − ambient, 0). Then the tone curve: with
  Y the luminance of lit, above 0.8 Y becomes 0.8 + 0.2 × (Y − 0.8) / (Y − 0.6), and
  the three channels are scaled by the same ratio.
- How well a cell is seen, and whether it is known, are each the average of the
  light's alpha over 3 × 3 cells (D8). The composite blends from the remembered look to
  the lit one by how well it is seen.
- With `outside` dimmed, the renderer uploads cells out of view from the world, not
  from memory, and their alpha in the light image is 0.5, as remembered.

### The roguelike

- The first level's ambient light becomes 0.6, and its sight `outside` "dimmed".
- The brazier's fire uses the engine's fire, retuned.
- The torch's light keeps its radius, and its flicker is retuned with fire's.

### Cost

The glow fill reaches further: about 35 cells from a full tile, against 19 now. The
brazier's fill grows from about 2,000 cells to about 5,000. The crowd count adds a
counter a glowing cell. Seeing into walls adds up to 12 steps a seen face. The composite
adds 8 samples a pixel. Each is measured, release and debug, in the implementation
notes, on the first level and on a dungeon floor with a torch.

## Alternatives considered

- **Radiance cascades** (design 0020's prior art): soft, summed, bounced light from
  every glowing cell, on the GPU. It would answer D1, D2 and D4 at once, but light
  must stay on the CPU, where the game reads it (0020, D1 and D8). It stays the
  candidate for the look, after the next document.
- **Turning each tile of fire into one light of design 0020's D2.** A field of view
  per tile gives hard shadows from a fire, which look wrong for a flame tens of cells
  tall, and costs a field of view per tile.

## Implementation notes

All in "Implement design 0021: firelight and the edges of sight" (2026-12-28).

- **What it did, measured through Sonde** on the first level, with Sonde 1.29.0:
  - Next to the brazier's column the light's luminance was 1.25 to 1.84 over an ambient
    light of 0.6, so the fire adds 0.65 to 1.24. Before, it added 0.25 to 0.5.
  - Ten cells away the fire added 0.15 to 0.48; before, 0.06 to 0.12. Its red reaches
    x 40, 30 cells off: `light_at(40, 300)` gave "0.663 0.6 0.6 from -0.02 0.00".
  - It wavers by about ±19% next to the column and ±18% ten cells away, against ±10% and
    ±3%.
  - The column shows, dimmed, behind the door's lintel, with an orange glow in the air
    round it, and the ground is seen about 4 cells deep.
  - On floor 1, a carried torch lights its chamber warmly, with a glow in the air round
    it, walls a few cells deep, and soft edges.
- **Cost.** In release, the roguelike's fountain test, 4,200 ticks of the first level,
  took 3.1 s with and without this change. In debug, run alone, it took 37.5 s against
  35.3 s, about 0.5 ms more a tick. In debug, the light pass on floor 1 with a torch took
  6.1 ms a tick at the median (`sonde marks --legs tick.stamp_done,tick.light_done`),
  against about 6 ms before.
- **Cells behind a face take the face's light** in the light buffer, where nothing lights
  them more, so `world.light_at` shows it too. The light buffer is the only place the
  renderer reads light from; without this, a wall would be seen into but drawn black.
- **The tone curve keeps the hue exactly.** Scaling by luminance alone still left a
  channel above 1 for bright sand, and clipping it alone shifted the hue, which the GPU
  test caught. So when a channel is still above 1, all three are scaled down together.
- **The haze is the cell image's alpha,** so `World::shown` now gives unknown cells a
  colour of 0, not opaque black, and the readback for screenshots makes every image
  opaque.
- **Haze is C++ only.** The roguelike's materials are C++ (`examples/roguelike/
  materials.cpp`), and there are no Lua material tables, so "Lua's material tables take
  it too" had nothing to change.
- **A cell seen at just the threshold** has a visibility of 0, so it is drawn as
  remembered, though it is seen for the game's rules. A cell barely lit fades in.
- **The tile's flicker** is the glowing cell's material's flicker at the tile's centre.
- **Retuned by eye:** pitch's flicker to amount 0.5, rate 6, size 4; the torch's light
  to amount 0.4, rate 6, size 8.
- **Out of view, dimmed, is dark.** "Dimmed as memory is" multiplies by 0.35 after
  greying, so the first level reads as dusk rather than an overcast day. Dimming less
  for `outside = dimmed` is a matter of tuning, left open below.

## Open questions

- Should "dimmed" dim less than memory, or not grey, so a lit floor out of view reads as
  daylight in shadow rather than dusk?

- Should a glowing cell be seen when out of view, if its light reaches a seen cell?
  With D7 "dimmed" the first level doesn't need it. In the dungeon, a fire round a
  corner would then show as a glow, not as fire.
- Light in the air could later carry smoke's own colour, for coloured fog.

## References

- `src/light.cpp`: the glow fill, the flicker and the sight.
- `include/mote/sight.h`, `include/mote/materials.h`: the new fields.
- `src/shaders/composite.frag`, `src/renderer.cpp`: the composite.
- `examples/roguelike/scripts/level.lua`, `examples/roguelike/scripts/main.lua`: the
  brazier and the first level's light.
- [Design 0020](0020-light-sight-and-memory.md).
