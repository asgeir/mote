# 0026: Post-processing

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-28 |
| **Updated** | 2026-12-28 |
| **Implemented in** | "Implement design 0026: post-processing" (2026-12-28) |
| **Updated by** | [0027](0027-fire-that-holds-together.md) (D1 and D2: a flame image, kept from frame to frame, added to the scene and to the glow's source) |
| **Updates** | [0019](0019-the-gpu-renderer-and-the-camera.md) (D3, the frame: the composite draws into an image of its own, and passes follow it), [0021](0021-firelight-and-the-edges-of-sight.md) (D3, the tone curve, and D8, the edge of the field of view) |
| **Related** | [0020](0020-light-sight-and-memory.md) (the light image), [0025](0025-visual-particles-and-wind.md) (glowing specks, and the wind's heat), the [roadmap](../roadmap.md#next)'s renderer, of which this is the last document |

## Summary

After the composite has drawn the world at the screen's resolution, a few passes on the
GPU finish the picture before the panels are drawn over it:
- **glow:** what gives off light, and is seen, spreads into a soft halo, small and
  strong close to it and wide and faint further out;
- **tone mapping and exposure:** light above 1 is compressed towards white, after an
  exposure the game sets, which doesn't adapt by itself;
- **grading and vignette:** saturation, contrast and a tint, and a darkening towards
  the screen's edges, set from Lua and eased;
- **memory:** what is remembered is drawn dimmed and greyed, with an edge that is smooth
  at any zoom;
- **heat shimmer:** the air over a fire wavers, by whole cells, so the cells stay crisp.

## Motivation

The requirements were settled with the maintainer and are in the roadmap's table:
"Cells and distortions crisp on the grid. Glow, tone mapping and exposure, grading,
vignette and the look of memory smooth, at the screen's resolution."

Today:
- the composite (design 0019, D3) draws straight to the window, in one shader, and
  ImGui's panels in the same pass;
- light above 1 goes through design 0021's curve, inside the composite: kept below a
  luminance of 0.8 and compressed above it, the three channels together, so a colour
  never goes white;
- nothing glows past its own cell. A glowing cell lights its neighbours (design 0020),
  a glowing speck lights 2 cells round it (design 0025, D8), and the air near a fire
  glows by its haze (design 0021, D4), but bright things have no halo;
- the edge between seen and remembered is softened over 3 × 3 cells (design 0021, D8).

The maintainer gave Noita's release trailer as the look to aim for. Frames from it show
fire, lava and bursts with a halo far wider than their pixels, the air round a fire
lit warm, the hottest flame going to white, and dark caves nearly black. Without a
glow, Mote's fire is a speckled column of cells.

Goals:
- a fire, a lava pool, a glowcap patch or a flying spark looks bright, with a halo,
  whatever the zoom;
- darkness stays dark: what isn't seen gives no glow, and the exposure doesn't brighten
  a cave by itself;
- a floor, a potion or a scroll can change the look (darker, colder, a red tint) from
  Lua, eased;
- the cells stay crisp: the glow, the vignette and the memory's edge are smooth, and the
  cells under them are not.

Non-goals:
- **Short-lived lights,** such as a burst that lights a room for a few frames: they are
  light, in the tick (design 0020), not post-processing. A light with a life is small,
  and comes on its own.
- **Fire that holds together** (the roadmap's "Later"): how fire moves and what colours
  it takes is the simulation's, in a design that updates 0022. This design gives it a
  glow to be judged by.
- **Colour look-up tables** (D6, B), **lens effects** (dirt, flares, chromatic
  aberration) and **HDR output** to an HDR display.

## Prior art

- **Noita's release trailer** (a copy the maintainer gave, 1 min 50 s; frames every 4
  seconds, and three in full): *used, as the aim.* Fire, lava, a burning beam and bursts
  have a halo many times wider than their pixels, strong near them and hazy further
  out; round a fire, the air looks lit. A flame's core goes white. Dark areas are
  nearly black, and glowing things show across them. Single pixels of dust and sparks
  stay crisp under the glow. A burst throws thousands of specks; those are mostly the
  simulation's own cells, out of scope here.
- **Noita's GDC talk, "Exploring the Tech and Design of Noita"** (its transcript, read for
  design 0025): *checked, nothing here.* It is about the simulation and the design, and
  says nothing about lighting or post-processing.
- **Jimenez's bloom for Call of Duty: Advanced Warfare** (SIGGRAPH 2014), as written up
  in LearnOpenGL's
  [Physically Based Bloom](https://learnopengl.com/Guest-Articles/2022/Phys.-Based-Bloom):
  *used for D3.* A chain of images at half the size each, 5 or 6 of them: a 13-tap
  downsample with weights that sum to 1, then each level upsampled through a 3 × 3 tent
  and added to the one above. The article uses no threshold and mixes the result in at
  a small strength, about 0.04. A "Karis average" on the first downsample weights each
  group of taps by 1 / (1 + luma), so a lone bright pixel doesn't flicker the glow as
  it moves. The article also clamps the first level at a tiny positive value, against
  black squares from exact zeros.
- **Khronos PBR Neutral** ([KhronosGroup/ToneMapping](https://github.com/KhronosGroup/ToneMapping),
  `PBR_Neutral/pbrNeutral.glsl`): *used for D4.* A tone curve that keeps colours as they
  are below a peak channel of 0.76 and compresses above it, with no shift of hue, and
  then desaturates what is very bright towards white (a `desaturation` of 0.15).
  Analytically invertible, and a dozen lines of GLSL. Design 0021's curve is the same
  idea, without the way to white.
- **Godot's environment and post-processing**
  ([its documentation](https://docs.godotengine.org/en/stable/tutorials/3d/environment_and_post_processing.html)):
  *used in part.*
  - Glow levels: small ones are strong glows round objects, large ones hazy glows over
    the screen (D3's weights per level). An HDR threshold at 1.0 is the usual. Its
    blend modes, from additive, the strongest, to soft light, the default and weakest.
    A glow map that weakens the glow on parts of the screen.
  - Tone maps: linear, Reinhard, filmic, ACES ("desaturates bright values") and AgX (best
    at keeping hue, and the slowest); an exposure multiplies before the curve.
  - Adjustments: brightness, contrast, saturation, and colour correction by a 1D
    gradient or a 3D LUT, 17 to 65 a side (D6, B).
  - Auto exposure, with sensitivity bounds and a speed: *not used* (D5): Mote's darkness
    is part of play.
- **glengine2,** the maintainer's earlier OpenGL engine (`ge2compositor.cpp`,
  `ge2posteffects.cpp`): *used in part.*
  - The scene draws its colour and its glow into two targets of one framebuffer, and a
    glow effect spreads only the second: D2's choice, a glow image apart from the
    picture.
  - The glow and the bloom both go to a buffer a quarter of the size, are blurred twice
    by a 9-tap Gaussian with linear sampling, and are added on. That is a halo of one
    width in screen pixels, D3's option C: there is no near halo and far haze, and the
    halo doesn't follow a zoom.
  - The bloom takes what is brighter than a white point, by luminance, with a hard edge:
    D2's option B, without its soft knee.
  - The tone map is Uncharted 2's filmic curve, after an exposure and over a white point,
    then a gamma: D4's option C, a filmic curve.
  - Each effect is a step in a list, ping-ponging between two buffers. A fixed order of
    passes is enough here.
  - FXAA and light shafts (a radial blur from a light's position on screen, through a
    stencil): *not suitable.* FXAA would blur the crisp cells, and Mote's light is in
    cells, with no one light to cast shafts from.
- **SDL3's GPU API** ([SDL_GPUTextureUsageFlags](https://wiki.libsdl.org/SDL3/SDL_GPUTextureUsageFlags),
  [SDL_GenerateMipmapsForGPUTexture](https://wiki.libsdl.org/SDL3/SDL_GenerateMipmapsForGPUTexture),
  [SDL_BlitGPUTexture](https://wiki.libsdl.org/SDL3/SDL_BlitGPUTexture)): *used.* An
  image that is drawn into and then sampled is made with `SAMPLER | COLOR_TARGET`.
  Blits, with nearest or linear filtering, and mipmap generation run outside a pass.
  The glow's own filters need a render pass for each level. Whether a pass can draw
  into one mip level of a texture wasn't settled from the pages read: the design uses
  a texture for each level, which needs nothing more.

## Decisions

### D1. Where post-processing runs

- **A (recommended): the composite draws into an image of its own, and passes follow.**
  The composite draws the world, lit and not yet toned, into an image the size of the
  window, in 16-bit floats (`R16G16B16A16_FLOAT`), linear. The glow's passes read it;
  a last pass tones, grades, vignettes and lays a fade or flash over it, into the
  window. ImGui's panels are drawn after, over the finished picture, and nothing
  post-processes them. `Window::end_frame` gains a step for passes before the window's
  pass.
- B: all in the composite, in one shader: no new images, but a glow wider than a few
  cells needs many samples a pixel, and the composite already takes nine.
- C: at the cell image's size, a pixel a cell, then scaled up: cheap, but the glow is
  in blocks the size of a cell, and grows and shrinks with the zoom.

*Decided (2026-12-28):* A, as recommended.

### D2. What glows

- **A (recommended): what gives off light, where it is seen, from an image of its own.**
  `World::shown` writes a third image beside the colours and the light: each cell's
  own glow, its material's or its coating's, flickering as it does, and a glowing
  speck's (design 0025). Where the cell isn't seen, it is black, unless the cell's
  field of view reached it, as a glowing speck shows (design 0025, D7): a fire across a
  dark cave glows, and one behind a wall doesn't. The composite draws it at the
  screen's resolution, and the glow spreads that. A lit wall beside a fire doesn't
  glow; the fire does.
- B: whatever is bright in the composited image, above a soft threshold (Godot's 1.0):
  no new image, but a wall in strong light glows as a fire does, and the threshold has
  to be tuned against the exposure.
- C: all of the image, faintly, with no threshold (LearnOpenGL's): everything a little
  soft, the lit air and the walls too; the glow round a fire is no stronger than the
  rest.

*Decided (2026-12-28):* A, as recommended.

### D3. How the glow spreads

- **A (recommended): a chain of images at half the size each, 6 levels, Jimenez's
  filters, each level weighted.** A 13-tap downsample, with a Karis average on the
  first, so a spark moving from cell to cell doesn't flicker its halo; then a 3 × 3
  tent upsample from the smallest up, each level added to the one above with a weight
  of its own: the near levels strong, a halo a few cells wide, and the far ones faint,
  a haze over a room. The levels are chosen by the zoom, so a halo is about as many
  cells wide whatever the scale. The glow is added to the image before it is toned.
- B: Gaussian blurs, separable, at two or three radii: the same look, with a cost that
  grows with the radius.
- C: a fixed blur in screen pixels: a halo the same on screen at every zoom, so it is
  wide round a fire when zoomed out and thin when zoomed in.

*Decided (2026-12-28):* A, as recommended.

### D4. Tone mapping

- **A (recommended): Khronos PBR Neutral, in the last pass, after the glow and the
  exposure.** It replaces design 0021's curve, which it is close to: colours kept below
  a peak channel of 0.76, compressed above without shifting their hue, and the very
  brightest taken towards white. A fire's core goes white, as in Noita's frames, and
  firelight on stone stays orange, as 0021's D3 wanted.
- B: design 0021's curve, moved to the last pass: nothing goes white, so the hottest
  flame and a lava pool are the same orange as their light on a wall.
- C: AgX or ACES, filmic curves: made for photographs; ACES shifts hues, AgX keeps them
  best and is the slowest. Both flatten the game's saturated colours.

*Decided (2026-12-28):* A, as recommended.

### D5. Exposure

- **A (recommended): set by the game, not adapted.** An exposure on the view, 1 by
  default, that multiplies the light before the tone curve, eased from Lua and C++ like
  a fade: a floor in daylight lowers it, a potion that lets the player see in the dark
  raises it. The picture never brightens a dark cave by itself.
- B: adapted to the picture, as an eye adapts (Godot's auto exposure): a dark cave
  brightens until the dark is no longer dark, and darkness is part of play.
- C: adapted within bounds the game sets: less wrong, and still a cave lightens as the
  player stands in it.

*Decided (2026-12-28):* A, as recommended.

### D6. Grading and vignette

- **A (recommended): a few settings on the view, eased.** Saturation, contrast and a
  tint (a colour the picture is multiplied by); and a vignette: how strong, from where,
  how soft, and its colour. All in the last pass, after the tone curve, smooth at the
  screen's resolution. Eased from Lua and C++ like a fade.
- B: a 3D look-up table, 33 a side, made in an image editor (Godot's, Unreal's): any
  grading at all, but each one is a file to make, and easing between two is a blend of
  two tables.
- C: none: the game's look comes from its materials and lights only.

*Decided (2026-12-28):* A, as recommended.

### D7. The look of memory

- **A (recommended): its edge smooth at the screen's resolution, and its look a setting.**
  The seen and known states are filtered over 4 × 4 cells with a B-spline at each
  pixel, rather than averaged over 3 × 3 at each cell (0021, D8): the edge is round and
  smooth at any zoom, about 2 cells wide. The cells stay crisp. How remembered cells
  look, how dim, how grey and a tint, is a setting on the view (D6), so a floor can
  remember in cold blue.
- B: blur what is remembered, too: dreamlike, and the map loses the detail the player
  plays by.
- C: keep 0021's 3 × 3: at a high zoom its steps show, cell by cell.

*Decided (2026-12-28):* A, as recommended.

### D8. Distortions, crisp on the grid

- **A (recommended): an image of offsets, a whole cell at most, and heat shimmer the
  first use.** `World::shown` writes each cell's offset, -1, 0 or 1 cells on each axis;
  the composite looks the cell up that far away. The first use is the air over fire:
  where the wind (design 0025, D5) rises fast from heat, cells waver sideways by noise
  that moves with the tick, so the air over a brazier shimmers. Cells move by whole
  cells and stay crisp.
- B: the image of offsets, and no use yet: the place for a spell's shock wave or water's
  refraction, and nothing to show it works.
- C: smooth offsets, in fractions of a cell: a real shimmer, and the cells blur.

*Decided (2026-12-28):* A, as recommended.

### D9. Lua, Sonde and testing

- **A (recommended): `View::look`, eased from Lua; Sonde to see and set it; GPU tests.**
  A `Look` (exposure, glow, saturation, contrast, tint, the vignette and memory's look)
  on the view, eased by `Camera::look(look, seconds)`, and in Lua `camera.look({ ...
  }, seconds)` with any of its fields. Sonde's `renderer` object shows the look and
  sets it; new surfaces `render.glow` (what glows, and its spread) and `render.scene`
  (the picture before the last pass, toned for show). The GPU tests (design 0019, D10)
  check that a bright cell glows round it and an unseen one doesn't, the tone curve's
  white, and the vignette.
- B: C++ only: no floor, potion or scroll could change the look.

*Decided (2026-12-28):* A, as recommended.

### D10. What the roguelike uses

- **A (recommended): glow everywhere, a look for each kind of floor, and shimmer over
  fire.** The brazier's fire, lava, glowcaps and sparks glow. The first floor is
  overcast: a little desaturated, a soft vignette. Deeper floors are darker and colder,
  and remembered in blue-grey. The potion of darkvision raises the exposure while it
  lasts, with a green tint. The air over the brazier shimmers.
- B: the defaults only: glow and the tone curve, the same on every floor.

*Decided (2026-12-28):* A, as recommended.

## Design

### The frame

1. The copy pass uploads the cell image, the light image and, new, the glow image and
   the offsets image (D2, D8), from `World::shown`.
2. **The composite** draws into `scene`, the window's size, `R16G16B16A16_FLOAT`: the
   world lit, with its haze, and remembered cells in memory's look, untoned. It looks
   cells up through the offsets (D8), and filters the seen and known states with a
   B-spline (D7). It draws the glow image, at the same crisp sampling as the cells, into
   `glow0`, a second target of the same pass.
3. **The glow**, 6 levels (D3): `glow1` to `glow6`, each half the size of the last, by
   the 13-tap downsample (a Karis average from `glow0`); then back up through the tent,
   each level added to the one above at its weight.
4. **The last pass**, into the window: `scene` plus the glow at its strength, times the
   exposure; Khronos PBR Neutral; saturation, contrast and tint; the vignette; the fade's
   or flash's colour.
5. ImGui's panels, into the same pass, over it.

`Window::end_frame` takes a step that records passes before the window's pass, with the
window's size; the renderer keeps its images and makes them again when the size changes.
A screenshot of `window` is of the finished picture.

### The look

```cpp
struct Vignette
{
    float strength = 0;  // 0 for none, to 1, black at the corners
    float from = 0.6f;   // where it starts, from the centre (0) to a corner (1)
    float softness = 0.4f;
    Colour colour = { 0, 0, 0 };
};

struct Memory
{
    float dim = 0.35f;   // design 0020's, as it is now
    float grey = 0.6f;
    Colour tint = { 1, 1, 1 };
};

struct Look
{
    float exposure = 1;
    float glow = 1;      // 0 for none
    float saturation = 1;
    float contrast = 1;
    Colour tint = { 1, 1, 1 };
    Vignette vignette = { };
    Memory memory = { };
};
```

`View::look` is the look now; `Camera::look(Look, seconds)` eases every field to the
new one, as a fade eases its colour. Lua's `camera.look(fields, seconds)` changes the
fields given and keeps the rest.

### What glows, and the glow's weights

`World::shown` gains a span for the glow image, `std::uint16_t` × 4 a cell, as the light
image is. A cell's glow is its material's glow, flickered, plus its coating's by its
amount (design 0024), and each glowing speck's at its cell; black where the cell isn't
seen and the field of view didn't reach it (design 0025, D7). The level weights start at
1, 0.8, 0.6, 0.4, 0.3 and 0.2, from the nearest; the zoom shifts which level is the
first, so the nearest halo is about 2 cells wide at any scale. `Look::glow` scales the
sum. The weights are tuned on the roguelike's brazier and lava against the trailer's
frames, and recorded in the implementation notes.

### Heat shimmer

`World::shown` gains a span for the offsets, a byte a cell. A cell of air or gas, in a
square of wind that rises faster than 3 cells a second, is offset sideways by -1, 0 or 1,
by noise over the cell and the tick (design 0022's noise), with a chance that grows with
the speed. Elsewhere the offset is 0.

### Lua and Sonde

| Lua | What it does |
|---|---|
| `camera.look(fields, seconds)` | Eases the look's fields given to their new values |
| `camera.look()` | The look now, as a table |

The `renderer` object gains the look's fields, readable and writable; `render.scene`
and `render.glow` are screenshots only.

### Testing

The GPU tests, headless: a world of one glowing cell in the dark, seen: the pixels round
it are lit by its glow, less further out; unseen: none. A colour far above 1 comes out
near white; one below 0.76 as it went in. A vignette of 1 is black at the corners. The
CPU tests: `World::shown`'s glow image is the cell's glow where seen and black where not,
and the offsets are 0 away from heat.

### Cost

At 1920 × 1080: `scene` and `glow0` are 16 MB each, and the 6 levels about 11 MB in
all. Per frame on the GPU: the composite as now, plus 6 downsamples and 6 upsamples
over a third of the window's pixels in all, and the last pass. On the CPU, `World::shown`
writes two more images for the cells in view. A mark in the implementation notes says
what it costs.

## Alternatives considered

- **Glow on the CPU,** in the light image: it would spread over cells, a blur the size of
  a cell at each step, and cost the CPU what the GPU does for nothing.
- **A glow that ignores sight:** a fire behind a wall would shine through it.

## Open questions

- Should the glow be weakened by walls between a glowing cell and the pixel, so a halo
  doesn't spill over the wall beside a fire? A screen-space glow can't know, and
  Noita's spills too.
- Should exposure adapt, within bounds, as an option for games whose darkness isn't part
  of play (D5, C)?

## Implementation notes

"Implement design 0026: post-processing" (2026-12-28):

- **PBR Neutral without its toe.** Khronos's curve first takes up to 0.04 off every
  colour, a toe for a specular highlight's floor. Mote leaves it out, so a colour whose
  channels are all below 0.76 comes out as it went in, as D4 said.
- **The way to white is slow.** Sand at three times its colour is paler, not white; at
  twenty times it is still pale yellow; at a hundred, near white. In the roguelike, the
  brazier's core goes pale yellow with the potion of darkvision's exposure, and stays
  orange without it.
- **Metal's textures were bound in the wrong order.** SPIRV-Cross numbers a shader's
  textures in the order its code first uses them, not by their `binding`, so the
  composite's four samplers were swapped and its scene came out black. The shaders are
  now built with `--msl-decoration-binding`. The composite had used its samplers in the
  order it declared them until now, which hid it.
- **The shimmer starts at 1.5 cells a second, not 3,** and is at its most at 6. The wind
  rises about 5 cells a second in the square just over heat, and half as fast each
  square higher: at 3, the air would shimmer only in the square just over it.
- **The offsets look the wind up once for each square,** not each cell: the wind is the
  same over a square of 4 × 4.
- **The glow goes up through images of its own,** one for each level beside its
  downsample, rather than blending back into the downsamples; the smallest takes a black
  texel from below. There are up to 10 levels, none smaller than 2 pixels across. The
  first that adds is `round(log2(2 × scale))`: at the roguelike's 8 pixels a cell on a
  Retina display, level 4 of 9.
- **The weights are as designed,** 1, 0.8, 0.6, 0.4, 0.3 and 0.2: not tuned against the
  trailer. The halo round the brazier shows, and is fainter than Noita's; `glow` in the
  look scales it.
- **A cell's glow in the glow image doesn't take its tile's crowd** (design 0021, D1):
  only its material's and its coating's, flickered, and its specks'. Many cells' halos add
  up anyway.
- **`camera:look`'s seconds are 0 by default,** at once, unlike a fade's 0.5: a floor's
  look is set as the floor comes up out of black.
- **Sonde shows the look's colours as fields of their own,** `tint_r`, `memory_tint_b`
  and so on, since an object's property is a number; `render.scene` is clipped at 1, not
  toned.
- **What it costs,** in a debug build, on the roguelike's first level at 2560 × 1536:
  `World::shown` takes 11 ms, against 9.7 ms without the new images, nearly all of it the
  glow image's; recording the GPU's passes takes 0.1 ms. The GPU's own time wasn't
  measured.
- **Not seen in the game:** the shimmer, which a screenshot can't show and the unit test
  checks; and memory's edge at a high zoom, since the camera stops at 8 pixels a cell and
  floor 1's cave was too dark there to judge. The GPU test of the edge passes.

## References

- The maintainer's copy of Noita's release trailer (2026-12-28).
- [Physically Based Bloom](https://learnopengl.com/Guest-Articles/2022/Phys.-Based-Bloom),
  LearnOpenGL, after Jimenez's "Next Generation Post Processing in Call of Duty:
  Advanced Warfare", SIGGRAPH 2014.
- [KhronosGroup/ToneMapping](https://github.com/KhronosGroup/ToneMapping), PBR Neutral.
- [Environment and post-processing](https://docs.godotengine.org/en/stable/tutorials/3d/environment_and_post_processing.html),
  the Godot documentation.
- [SDL_GPUTextureUsageFlags](https://wiki.libsdl.org/SDL3/SDL_GPUTextureUsageFlags),
  [SDL_GenerateMipmapsForGPUTexture](https://wiki.libsdl.org/SDL3/SDL_GenerateMipmapsForGPUTexture)
  and [SDL_BlitGPUTexture](https://wiki.libsdl.org/SDL3/SDL_BlitGPUTexture), the SDL3
  wiki.
