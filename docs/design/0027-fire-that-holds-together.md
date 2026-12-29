# 0027: Fire that holds together

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-28 |
| **Updated** | 2026-12-28 |
| **Implemented in** | "Implement design 0027: fire that holds together" (2026-12-28) |
| **Updated by** | [0035](0035-fire-water-oil-and-steam.md) (how oil and wood burn) |
| **Updates** | [0022](0022-how-gases-rise.md) (how fire looks: its colours, and its smoke's), [0026](0026-post-processing.md) (D1, the composite, and D2, the glow's source) |
| **Related** | [0020](0020-light-sight-and-memory.md) and [0021](0021-firelight-and-the-edges-of-sight.md) (the light fire gives), [0025](0025-visual-particles-and-wind.md) (sparks) |

## Summary

In Noita's release trailer, fire is one bright body that glows well past its cells, and
its smoke is plainly apart from it. Ours is a thin, speckled column of separate cells,
and its smoke is close to the flame's colours. This document draws a flame material as
one body rather than as cells: its cells' colours, by their age, go into a flame image
that is kept from frame to frame and fades, filtered smoothly at the screen's resolution
and added over the scene. A flame is pale and bright when young, and darkens through
orange and red as it dies; it lights the world more when young; and smoke is darker and
neutral. How fire moves in the grid (design 0022) is unchanged.

## Motivation

Measured through Sonde on the roguelike's first level, on 2026-12-28, after "Implement
design 0026: post-processing" (2026-12-28), with the door cut away so that the player
sees the brazier:

- **The flame is sparse.** Over six reads, 16 to 25 fire cells were in the 6 × 45 cells
  over the brazier, a tenth of them. A map of the cells shows about one fire cell a row,
  scattered over five columns, with empty rows between. The three coals give fire at
  0.35 a tick each; a fire cell lives 16 to 32 ticks and rises by chance (0.8).
- **It is drawn as specks.** Each fire cell is drawn as a square of one of four colours,
  picked at random when it is made, and lit by the light. The glow of design 0026 puts a
  haze round the flame, but the cells still read as separate.
- **The light on the flame** reads 2.9 to 3.75 in red, so the tone curve takes its
  brightest cells to pale yellow: but only cell by cell.
- **Smoke is close to the flame.** Smoke's colours are grey (60 to 88), and near the fire
  it is lit orange by it; in the screenshot it reads as dim embers among the flame.

Goals:

- a flame reads as one body, without holes between its cells, at any zoom;
- it is pale and bright where it is young, and darkens to red and nothing as it dies;
- it gives more light, and its glow follows its body;
- smoke is dark, neutral and apart from the flame;
- the grid stays as it is, deterministic: this is how fire is drawn, and what light it
  gives.

Non-goals:

- **How fire moves and spreads,** which design 0022 settled. Flames that cling together
  in the grid were considered (D1, C) and left out.
- **Burning as a state of the burning material,** as Noita has (`on_fire`, `fire_hp`):
  a change to the cell and the reactions, and a design of its own if it is wanted.
- **Temperature,** as The Powder Toy simulates it.
- **Fire faster than a row a tick,** design 0022's open question.

## Prior art

- **Noita's shaders** (`post_glow1.frag`, `post_glow2.frag` and `post_final.frag`, in a
  public dump of the game's data,
  [WUOTE/noita-latest-build-data-contents](https://github.com/WUOTE/noita-latest-build-data-contents/tree/main/Contents/shaders)):
  *used.* Glowing cells (`gfx_glow`, "remapped to HDR") are drawn into a glow image of
  their own, which is blurred, 11 taps across and 11 down at 1.5 texels, and mixed with
  the previous frame's: `new * 0.125 + mix(blurred previous, new, 0.05)`, a gain of
  about 0.94 a frame. The glow builds up where fire stays and lingers a little where it
  has gone, so moving cells draw a steady body. It darkens the previous frame near the
  screen's edges, so that nothing is left behind when the camera moves. Mote takes the
  image kept from frame to frame (D1), anchored to the world rather than the screen, so
  it needs no such edge.
- **Noita's materials** (`data/materials.xml`, in a dump of the game's data,
  [NathanSnail/noitadata](https://github.com/NathanSnail/noitadata)), and the
  [wiki's page on fire](https://noita.wiki.gg/wiki/Fire): *read, not used.* `fire` has
  one colour, `ff6000`, and `gfx_glow="255"`; smoke is a grey `848485`. Burning
  materials carry `on_fire`, `fire_hp` and `generates_smoke`: burning is a state of the
  burning cell, as Mote's non-goals leave aside. Nothing in the data colours fire by its
  age; how it does, if it does, is in the closed engine.
- **The Powder Toy** ([`FIRE.cpp`](https://github.com/The-Powder-Toy/The-Powder-Toy/blob/master/src/simulation/elements/FIRE.cpp),
  [`SMKE.cpp`](https://github.com/The-Powder-Toy/The-Powder-Toy/blob/master/src/simulation/elements/SMKE.cpp),
  [`Renderer.cpp`](https://github.com/The-Powder-Toy/The-Powder-Toy/blob/master/src/graphics/Renderer.cpp)):
  *used.* A fire particle's colour is a gradient by its life (`flameTableAt(life)`), pale
  gold when new, through brown-orange, to black: it fades into the dark, not into smoke
  (D2). It doesn't draw its own pixel (`PMODE_NONE | FIRE_ADD`): it adds its colour to a
  coarse buffer, a value each 4 × 4 cells, which is splatted with a soft kernel, blurred
  and faded each frame (D1, D3). Smoke is a flat grey (55, 55, 55), blended in faintly
  (D5).
- **Sandspiel** ([`species.rs`](https://github.com/MaxBittker/sandspiel/blob/master/crate/src/species.rs),
  [`sand.glsl`](https://github.com/MaxBittker/sandspiel/blob/master/js/glsl/sand.glsl)):
  *used* for brightness past 1 and for flicker that is smooth in space and time. Fire's
  brightness is `0.7 + 0.3 · ra/255 + (noise + 0.8) · 0.5`, with simplex noise over the
  cell's place and the time, so neighbouring cells brighten together, and it often
  passes 1. Mote's flicker (design 0021, D5) is already smooth in space and time; D2
  applies it to the flame's colour.
- **DOOM's PSX fire** ([Fabien Sanglard](https://fabiensanglard.net/doom_fire_psx/)):
  *used* for the palette by intensity, from white through yellow, orange and red to
  black (D2). *Not suitable* as a whole: it is a field that cools as it rises, a layer
  apart from the grid, where Mote's fire is cells that the world acts on.
- **Noita's GDC 2019 talk** ([GDC Vault](https://www.gdcvault.com/play/1025695/Exploring-the-Tech-and-Design)):
  *not found* for fire. Its abstract covers the falling sand and the bodies; no
  transcript was found. [An interview with 80.lv](https://80.lv/articles/noita-a-game-based-on-falling-sand-simulation/)
  says only how burning spreads: a burning pixel looks in a random direction for one to
  light.

## Decisions

### D1. How a flame is drawn as one body

- **A (recommended): through a flame image kept from frame to frame.** `World::shown`
  gives each seen flame cell's colour in a flame image, at the cells' resolution, as it
  gives their glow now (design 0026, D2). The renderer keeps the image from frame to
  frame, anchored to the world, and each frame adds the new one to what was there,
  faded: half of it is gone in about 50 ms. The composite filters it by a cubic B-spline,
  as memory's edge (design 0026, D7), so a body of cells a cell or two apart is smooth
  and whole at any zoom, and adds it over the scene. A cell that moved leaves its colour
  for a few frames, so cells that rise by chance draw one steady flame: Noita's glow
  does this, and The Powder Toy's fire mode. It costs an image of the cells' size,
  uploaded each frame, and a pass; and a screenshot depends on the frames before it.
- B: the same image, not kept: each frame's flame cells, filtered. Simpler, and the same
  each frame for the same world; but a flame's holes move with its cells, a row a tick,
  so the body shimmers with holes rather than holding together.
- C: in the grid: fire cells that cling, moving where other fire is, and more fire from
  each source. The flame is then truly one body, to burn and to light; but it changes
  design 0022's motion, which was tuned by eye, and denser fire set the roguelike's door
  alight within 20 seconds when 0022 was tuned. It can come later, on top of A.

*Decided (2026-12-28):* A, as recommended.

### D2. What colour a flame is

- **A (recommended): by its age, from a gradient of colours above 1.** A flame material
  gives its colours from young to old, in light's units, so a young flame is brighter
  than the world's light and the tone curve takes it to white. A cell is at the start of
  the gradient while it has more than its material's `lifetime` left, then goes along
  it over its last `lifetime` ticks: every cell goes through the whole gradient, however
  long its life. The material's flicker (design 0021, D5) dims it, smooth in space and
  time. Fire's: pale yellow (3, 2.6, 1.6), orange (2.4, 1.3, 0.35), red-orange
  (1.6, 0.5, 0.1), dark red (0.7, 0.12, 0.03) and nearly nothing (0.15, 0.02, 0.01). A
  flame then darkens into the dark as it dies, as in The Powder Toy and DOOM.
- B: by how much flame is round it: a hot core where it is dense, red at its edges.
  Reads well on a big fire; on a thin one, everything is the edge.
- C: the four random colours, as now, made paler and brighter. No new data; the flame
  doesn't change as it rises.

*Decided (2026-12-28):* A, as recommended.

### D3. Whether a flame's cells are drawn themselves

- **A (recommended): no: only through the flame image.** A flame material's cell is
  drawn as air would be, and the flame image draws it, as in The Powder Toy. No square
  edges show at any zoom.
- B: yes, as now, under the image. The cells' squares show through the body, and the
  speckles stay.
- C: dimmed, under the image: a compromise; the squares still show at a high zoom.

*Decided (2026-12-28):* A, as recommended.

### D4. How much light a flame gives

- **A (recommended): by its age, the same on average, and fire's raised.** A flame
  cell's glow (design 0020) is its material's, times how bright its colour in the
  gradient is against the gradient's mean: a young flame lights the world more than an
  old one, and on average as much as its glow says. Fire's glow goes from (1.6, 0.8,
  0.25) to (2.2, 1.1, 0.3), tuned in the game. The glow of design 0026 takes its source
  from the flame image too, so the halo follows the body, and lingers with it.
- B: fire's glow raised only. Simple; old and young light alike.
- C: the glow added to the light, as Noita's `post_final.frag` does (`lights += glow`),
  so the halo lights the walls round the fire at the screen's resolution rather than
  hazing over them. A change to design 0026's last pass, and worth an open question.

*Decided (2026-12-28):* A, as recommended.

### D5. How smoke looks

- **A (recommended): darker and neutral, under the flame.** Smoke's colours go from
  60–88 grey to 34–48, without a tint; fire becomes it as now. Where smoke is in the
  flame, the flame's body is added over it and hides it; above the flame it is dark
  against the glow, as in the trailer.
- B: dark, and drawn faintly over what is behind it, as The Powder Toy blends its smoke.
  In the roguelike's caves what is behind smoke is mostly the dark, so it would show
  little; and it needs blending that cells don't have.
- C: as now. Smoke stays lit orange near the fire, and close to its colours.

*Decided (2026-12-28):* A, as recommended.

### D6. How a material says it is a flame

- **A (recommended): `MaterialDef::flame`, an optional `Flame` with its gradient.**
  `struct Flame { std::vector<Colour> colours; }`, young to old. A material with one is
  drawn by D1 and D3, coloured by D2, and lights by D4. Fire has one; no other standard
  material does. Lua doesn't define materials, so it changes only C++.
- B: two features apart: colours by age, for any material (steam that thins, embers that
  cool), and a flag that draws a material through the flame image. More general, and
  two fields to keep in step where one would do; the colours by age can come later if a
  material wants them.
- C: nothing new: the engine treats the material called `fire` so. A game couldn't make
  a blue flame of its own.

*Decided (2026-12-28):* A, as recommended.

### D7. The roguelike's brazier

- **A (recommended): unchanged, then tuned by watching.** First see the brazier's flame
  drawn by D1 to D4; then, with the maintainer watching, as design 0022 was tuned, change
  its coals or fire's chance only if the flame is still too thin. The door must stay
  whole for 90 seconds, as 0022 checked.
- B: a wider bed of coals, five rather than three, now. A fuller flame for sure; the door
  is three cells from it, and the room's light changes.
- C: a stronger chance of fire from the coals, 0.6, which 0022 found "very intense, but
  convincing". It burnt the door in 0022's tuning.

*Decided (2026-12-28):* A, as recommended.

## Design

### The flame image

`World::shown` gains `std::span<std::uint16_t> flames = { }`, like `glow`: RGBA16F, four
halves a cell. For a cell whose material has a `flame`, where the player sees it, or the
field of view reached it, or the sight is off (as for glow), it gives:

- `t`, how far along the gradient it is: 0 while `life ≥ lifetime`, then
  `1 − life / lifetime`;
- the colour: the gradient at `t`, linear between its colours, times `1 − amount · dip`,
  the material's flicker;
- alpha 1.

Elsewhere, zeros. Flame specks are not drawn into it: sparks keep their glow.

### Keeping it

The renderer keeps two images of the flame, at the cells' resolution, the size of the
view's cells plus their margin, and swaps them each frame. A pass draws the new one:

`kept = new + previous × exp(−seconds / 0.072)`, clamped to 64,

where `previous` is sampled at the same cell of the world: when the view's first cell
moves by (dx, dy) cells, the previous image is read (dx, dy) cells over, and black
outside it. Half of what was there is gone in 50 ms, three frames at 60 a second.
Because it is anchored to the world, a moving camera leaves nothing behind.

### Drawing it

In the composite:

- a cell whose material has a flame is drawn as air;
- the kept image, filtered by the cubic B-spline of design 0026's memory edge, is added
  to the scene, times the look's exposure as all light is;
- it is added to the glow's source (`given`), so the halo follows the body.

The tone curve (design 0026, D4) takes a young flame's 3 towards white, and an old
flame's 0.7 stays red.

### Light

`World::Impl::own_glow`, for a flame cell, multiplies the material's glow by the
gradient's luminance at `t` over its mean luminance along the gradient. The standard
fire's glow becomes (2.2, 1.1, 0.3).

### Materials

`include/mote/materials.h`:

```cpp
/// A material drawn as flame (design 0027): as one body, not as cells, coloured by its
/// age and giving light by it.
struct Flame
{
    /// Young to old, in light's units: above 1 is brighter than the world's light.
    std::vector<Colour> colours;
};

std::optional<Flame> flame; // in MaterialDef
```

Checked when added: at least two colours, each finite and not negative, and a
`lifetime` above 0. The standard fire gets the gradient of D2; smoke gets the colours of
D5.

### Sonde

A surface `render.flames`, the kept image at the cells' resolution, clipped at 1, for
screenshots. The developing guide lists it with the others.

### Testing

- `World::shown` gives a flame cell the gradient's first colour while it has more than
  its lifetime left, its last near its end, and nothing out of sight.
- The light a flame gives averages its material's glow over its life.
- On the GPU: a column of flame cells two cells apart draws with no dark pixel between
  them, at the column's middle, at 4 and at 16 pixels a cell; a young flame's pixel is
  paler than an old one's; a flame out of sight draws nothing; after the flame is gone,
  the image is black within 20 frames of 1/60 s.
- The tick's determinism tests are unchanged: nothing here changes the grid.
- In the game, through Sonde: the brazier's flame in `window` and in `render.flames`;
  the light beside the brazier, at (14, 325), against today's red of 1.59 to 2.72 (four
  reads, 2026-12-28); the door whole after 90 seconds.

### Cost

One more image the size of the view's cells, filled in `World::shown` beside the glow
and uploaded each frame, two more at the cells' resolution on the GPU, and one pass over
them. Measured in the implementation notes, against `World::shown`'s 11 ms in a debug
build.

## Alternatives considered

- **Fire as a field,** as DOOM's: an intensity that cools as it rises, drawn apart from
  the grid. A continuous body by construction; but it would be a second fire, beside the
  cells that burn things.
- **Burning as a state,** as Noita's `on_fire`: a burning cell of wood stays wood, gives
  off fire and smoke, and counts down its `fire_hp`. It would change the cell and the
  reactions, and isn't needed for how fire looks.
- **A temperature,** as The Powder Toy simulates: colour by heat, ignition by heat. A
  field the grid doesn't have, and much more than this needs.

## Implementation notes

"Implement design 0027: fire that holds together" (2026-12-28):

- **The flame hides what it covers.** As first built, the kept image was only added over
  the cells, so smoke inside the flame still showed: the maintainer saw white specks
  hanging in it. Smoke scatters back 0.3 of the light above the ambient (design 0021,
  D4), and beside the brazier that light is now up to 7, so a smoke cell in the flame
  drew at 1 to 1.8 in every channel: 3 to 8 of the 23 to 27 smoke cells in and over the
  flame, in three reads. Now the kept image's alpha is how much flame covers a cell,
  kept the same way and at most 1, and the composite draws that share of the flame in
  place of what is under it, twice the B-spline's cover, since a lone cell's covers less
  than half its cell. D5 said this; the first build didn't do it.
- **A flame cell is drawn as air with air's haze,** not its own.
- **A flame out of view is still drawn, at full strength.** As first built, the flame
  image had flame only where the cell was seen or the eye's view reached it, as a speck's
  glow does (design 0025). Out of view on a lit floor (design 0020, D7) the cells are
  drawn, dimmed, so behind the roguelike's door the walls were lit orange by a fire that
  wasn't there: the maintainer saw the door's sight shadow look wrong. Drawn at half, as
  the cells there are, the flame read as blobs: its glow round it was too weak to join
  its old cells together. The maintainer suggested that a light shouldn't be dimmed as
  the surfaces round it are, so it is drawn as bright as in view. Where out of view is
  black, it isn't drawn.
- **A still flame adds up.** The kept image is the new flame plus 0.79 of the last at 60
  frames a second, so a flame that stays put is drawn at about 4.8 times its colour, and
  takes about 35 frames to fade to black once it goes, not the 20 the testing plan said.
  Noita's feedback adds up the same way, to about 3.5 times. In the game the cells rise,
  so a cell's place adds up less.
- **Sparks were lit like cells.** The specks that still showed, rarely, at the flame's
  thin top by the lintel, were sparks (design 0025): their pale yellow times a light of
  about 6 toned to white. With the maintainer's agreement, a glowing speck is now drawn
  as its own colour, at a light of 1 and with no haze: a spark is a light, not a lit
  surface. Specks that don't glow are lit as before.
- **A spark leaves a flame as fast as it rises.** Fire rises 0.8 rows a tick, about 48
  cells a second; its sparks started at 6, so they seemed to hang as the flame went past.
  At the maintainer's suggestion, a speck a material emits now starts with the mean rise
  of the gases in the 3 × 3 cells round it, air not counted, added to its own speed; the
  wind's pull slows it after. Specks emitted from Lua keep the speed given. This changes
  design 0025's D4.
- **The light by age is strong where the walls are.** The young end of fire's gradient
  is 2.8 times its mean luminance, and the cells nearest the walls are the young ones,
  low in the flame: the light beside the brazier, at (14, 325), read 3.3 to 7.4 in red in
  four reads, against 1.59 to 2.72 before. The maintainer watched it and didn't ask
  for it to be toned down; fire's glow, or a flatter gradient, would.
- **`WorldRenderer::render` takes the frame's time,** for the fade; the loop passes the
  time the camera moves by.
- **The brazier is unchanged** (D7): watching it, the maintainer found it "starting to
  look really nice", and asked for no more fire.
  The door didn't stay whole for 90 s, as D7 asked: in three runs left alone it caught
  between 60 and 90 s, at its top. The lintel overhangs the door by two cells on the
  brazier's side; fire that sways out there can't rise, lingers by the door's top corner,
  and sets it smouldering. Fire moves as it did before this design, which changes only how
  it is drawn and lights, so the door was likely at the same risk before; that wasn't
  checked. The maintainer watched it burn and judged it convincing: the flame is tall and
  the door close. So the level is unchanged.
- **What it costs,** in a debug build, on the roguelike's first level:a frame, from its start to the
  renderer's end, took 34 ms at the median and 46 ms at the 95th percentile, over 4 s
  with the fire in view, against about 30 ms at the median before. `World::shown`'s
  share wasn't measured apart.

## Open questions

- Should the glow light the scene, as Noita's does, rather than haze over it (D4, C)?
- Should embers and coals cool through a gradient too, once colours by age are wanted
  outside flames (D6, B)?
- Should flames cling together in the grid, too (D1, C)?

## References

- `src/light.cpp`: `World::shown`, `shown_glow`, `own_glow`.
- `src/renderer.cpp`, `src/shaders/composite.frag`: the composite and the glow's source.
- `src/materials.cpp`, `include/mote/materials.h`: the standard fire and smoke.
- `examples/roguelike/materials.cpp`, `examples/roguelike/scripts/level.lua`: the
  brazier.
- [Design 0022](0022-how-gases-rise.md), [design 0026](0026-post-processing.md).
