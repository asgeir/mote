# 0079: A readable minimap

| | |
|---|---|
| **Status** | Implemented |
| **Implemented in** | "Implement design 0079: a readable minimap" (2027-01-01) |
| **Created** | 2027-01-01 |
| **Updated** | 2027-01-01 |
| **Updates** | [0078](0078-a-minimap.md) (D3: how remembered blocks and open blocks are drawn) |
| **Related** | [0026](0026-post-processing.md) (the look, and its memory), [0020](0020-light-sight-and-memory.md) (sight and memory) |

## Summary

The minimap of design 0078 is hard to read in the roguelike. It dims remembered blocks
as the look dims memory in the view, and its open blocks are the colour of air or of the
back wall behind it, which is nearly black. So most of the map is drawn close to the
black of blocks never seen. This design gives the minimap its own dimming of what is
remembered, lighter than the view's, and draws open blocks no darker than a floor, so a
passage stands apart from the unknown.

## Motivation

Design 0078's D3 drew a remembered block "dimmed, as memory is in the view". In the
view that works: a remembered cell is drawn under the look's exposure and vignette,
beside lit cells, and the eye reads it in place. On the map it doesn't, because two
things stack.

- **The dimming.** The roguelike's look dims memory to 0.35 and greys it 0.72 in the
  lost city (`look_of` in `examples/roguelike/scripts/main.lua`). On the map that
  applies to almost every block: only what is in sight now is spared.
- **Open blocks are dark to begin with.** An open block takes the colour of its
  remembered air, which is the back wall behind it where there is one, and air's own
  colour, `rgb(18, 18, 24)`, where there isn't. Both are dark: that is what makes the
  view's open space read as depth.

Measured on the lost city's picture after `sight:reveal()`, through the `render.minimap`
surface (368 × 96 blocks, all remembered), with the shader's arithmetic applied to each
block's colour:

| | Luminance, 10th / 50th / 90th percentile (of 255) | Blocks drawn darker than 12 |
|---|---|---|
| The picture's colours, undimmed | 18.4 / 42.8 / 98.3 | 0% |
| As drawn now (dim 0.35, grey 0.72, the look's tint) | 5.8 / 13.5 / 31.2 | 28% |
| Dim 0.6, grey 0.5, no tint | 11.1 / 25.7 / 59.0 | 17% |

A block never seen is drawn at about 5 (0.02, 0.02, 0.03 at 85% over the game). So as
drawn now, over a quarter of the map is within a few steps of the unknown, and half of
it darker than 14. The screenshots in 0078's check showed the same: the walls' outlines
faintly, the passages not at all.

Lighter dimming alone helps the walls but not the passages: at dim 0.6, 17% of blocks
are still darker than 12, and those are the open ones, the ones a map is for.

## Prior art

- **Terraria's minimap** ([terraria.wiki.gg/wiki/Minimap](https://terraria.wiki.gg/wiki/Minimap),
  as read for design 0078): an area is mapped "with the greatest brightness with which
  the character has ever seen" it; what is out of sight is not dimmed further. Its map
  colours are fixed per tile and per background wall, chosen to read on a map, not the
  tile's lit colour. *Used:* what was seen stays readable; the map doesn't show age.
  *Not used:* colours of the map's own for each material, which would be a new field
  of every material, for a problem a floor solves.
- **Mote's look** ([design 0026](0026-post-processing.md), D7): memory as `dim`, `grey` and
  `tint`, on `camera.look.memory`, set per floor by the roguelike. *Used:* the same
  three, as the minimap's own, with its own defaults.
- **Design 0078's implementation** (`src/world/minimap.cpp`, `minimap.frag`): a block is
  open or solid by its remembered cells, but the picture keeps only the colour and
  whether it was seen now; the shader can't tell an open block from a dark solid one.
  *Changed* by D2: the picture says which.

## Decisions

### D1. How remembered blocks are dimmed

- **A (recommended): the minimap's own memory look, `minimap.memory`, with `dim`, `grey`
  and `tint`, lighter by default than the roguelike's view: dim 0.7, grey 0.4, no
  tint.** The map and the view are read differently, so they want different dimming,
  and a game can still match them. Remembered stays told apart from seen now, which is
  what the dimming is for.
- B: no dimming on the map. Simplest and brightest, as Terraria's; but the map no
  longer shows what is in sight now, which the corner is often looked at for.
- C: the view's look, scaled by one factor of the minimap's (`minimap.memory_lift`).
  One value; but grey and tint are still the view's, and the map changes each time
  the game changes its look, floor by floor.

*Decided (2027-01-01):* A, as recommended.

### D2. How open blocks stand apart from the unknown

- **A (recommended): open blocks are drawn no darker than a floor, `minimap.floor`, a
  luminance from 0 to 1 (0.16, about 41 of 255), lifted in their own hue.** The picture
  says which blocks are open, in the low bit of the alpha, clear for open (255 and 254
  seen now, solid and open; 129 and 128 remembered), and the shader lifts only those. Walls keep their
  colours; passages read at once. A block that is open but bright (water in daylight)
  is unchanged.
- B: draw the unknown differently instead: a hatch, or the game showing through. It
  leaves open blocks dark, so they are told apart only by being smooth, and a hatch in
  a 4-point corner is noise.
- C: lift every dark block, open or solid. No change to the picture, but a dark wall
  (the roguelike's brick is `rgb(62, 58, 56)`) and a passage come out the same grey.

*Decided (2027-01-01):* A, as recommended.

### D3. How the roguelike sets it

- **A (recommended): the engine's defaults, set once.** The map then looks the same on
  every floor, which helps it be read; the view's look already says how deep the
  player is.
- B: per floor, beside `look_of`: darker and bluer deeper down, as the view. Consistent
  with the view, but it brings back the dark map the deeper floors most need a map for.

*Decided (2027-01-01):* A, as recommended.

## Design

### The engine

`Minimap` gains `Memory memory{ 0.7f, 0.4f, { 1, 1, 1 } }` (the same struct as the
look's, `include/mote/camera.h`) and `float floor = 0.16f`. The picture's alpha says
how a block is known and whether it is open: 255 seen now and solid, 254 seen now and
open, 129 and 128 remembered, solid and open, 0 never seen: the low bit is clear for an
open block. `minimap_colour` already knows which; it
clears the low bit for an open block.

The shader takes the minimap's memory in place of the look's, and for a texel whose
alpha's low bit is clear (254 or 128), after the dimming, raises its luminance to `floor` if it
is below, by adding the difference to each channel, so its hue is kept and a black
block becomes grey.

### The scripts

- `minimap.memory = { dim = 0.7, grey = 0.4, tint = { r = 1, g = 1, b = 1 } }`, read
  back as a table, each field from 0 to 1 (the tint from 0 to 2, as the look's).
- `minimap.floor = 0.16`, from 0 to 1.

Wrong values are errors that say what is wrong, as the rest of `minimap`'s.

### Sonde

The `minimap` object gains `memory_dim`, `memory_grey` and `floor`, settable, so the
look can be compared from outside, as `renderer`'s `memory_*` can. `render.minimap`'s
description says what the alpha values mean.

### The roguelike

Nothing to set, by D3. The `map` action and where the corner shows are unchanged.

### Testing

- A unit test that the picture's alpha tells open from solid, seen and remembered.
- A Lua test of `minimap.memory` and `minimap.floor` and their mistakes.
- Checked in the roguelike through Sonde, in the lost city after `sight:reveal()`: the
  same measurement as above, on the window's corner this time, and a screenshot.

## Alternatives considered

- **Map colours per material** (Terraria's way): each material gains a colour for the
  map. The most control, but a field on every material in both games for what a floor
  and a dimming do; a game that wants it can still change `remembered_colour` later.
- **Drawing the map as two tones,** open and solid, ignoring colour. Very readable, but
  it loses water, lava and the back walls, which tell places apart.

## Open questions

- Whether the floor should also apply in the whole view, or only in the corner. The
  design applies it to both; the whole view is over the game dimmed, where black blocks
  read no better.

## References

- [Design 0078](0078-a-minimap.md), D3 and its implementation notes.
- [Design 0026](0026-post-processing.md), D7: the look's memory.

## Implementation notes

- "Implement design 0079: a readable minimap" (2027-01-01): as designed, with these
  differences.
- **`Memory` has a header of its own,** `<mote/memory_look.h>`. `Minimap` holds one, and
  `minimap.h` can't include `camera.h`, which includes `world.h`, which includes
  `minimap.h`. The look still uses it as before.
- **The name `open_bit` was taken.** The first build drew every open block with alpha
  127. `World::Impl` has its own `open_bit` (0x80, for the cells' offsets), and inside
  its member functions class lookup finds it before a constant at file scope, with no
  warning. The constant is `open_alpha_bit`. The unit tests caught it, because they
  check the alpha of open blocks, seen and remembered.
- **The renderer's minimap no longer takes the view.** It took it only for the look's
  memory.
- Checked in the roguelike through Sonde, in the lost city after `sight:reveal()`,
  measuring the luminance of the corner's pixels on the window, in the rows the city
  fills. With the old dimming set through Sonde (`memory_dim` 0.35, `memory_grey` 0.72,
  `floor` 0; the look's tint isn't settable there, so left out), the 10th, 50th and
  90th percentiles were 6.1, 15.1 and 28.6 of 255, and 13% of pixels were darker than
  12. With the new defaults they were 40.7, 41.1 and 57.6, and none were darker than 12.
  In the screenshots, the passages, water and brick all read, in the corner and in the
  whole view. A `floor` of 2 was refused with "it takes a number from 0 to 1".
- **The median sits on the floor.** Half the corner is open blocks lifted to the floor,
  so its median is the floor itself, 41. That is what D2 asked for; whether 0.16 is the
  right floor is worth a look in play.
