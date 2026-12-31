# 0042: A background layer

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-29 |
| **Updated** | 2026-12-29 |
| **Implemented in** | "Implement design 0042: a background layer" (2026-12-29) |
| **Updated by** | [0062](0062-small-fixes-to-the-scripting-api.md) (`world.clear(chunks_x, chunks_y)` clears the backdrops) |
| **Related** | [0019](0019-the-gpu-renderer-and-the-camera.md) (the renderer and the camera), [0020](0020-light-sight-and-memory.md) (light, sight and memory), [0021](0021-firelight-and-the-edges-of-sight.md) (the ambient light), [0023](0023-how-materials-look.md) (how materials look, which left the background layer for later), [0026](0026-post-processing.md) (the composite and the offsets image) |

## Summary

Behind the grid there is nothing today: where a cell is air, the renderer draws air's
own dark colour, lit. This document adds two things behind it. The **back layer** is a
second grid at the cells' own scale, a material for each cell, which the game paints
like the world: brick behind a dungeon's rooms, rock behind its caves, planks behind a
house. It isn't simulated, and it is drawn darker than the front, where the cell in
front is air. **Backdrops** are pictures further back, loaded from PNG files, each
scrolling slower than the camera, for giant caverns and outside spaces: a far cave
wall, mountains, a sky. Backdrops show where both the front cell and the back cell are
air.

## Motivation

The roguelike's rooms and corridors are holes in rock, with the same flat dark behind
them as an open cave. A room reads as a room only by its walls round its edge; with
nothing behind the player, a dungeon looks like a cut-out, and a settlement couldn't
show its houses' inside walls. And the world has no depth: a cavern several screens
across, or the sky over the surface, looks like the inside of a box.

### Goals

- A dungeon or a settlement shows walls behind its rooms, painted by the game where it
  builds them, in the materials it builds with.
- A giant cavern or an outside space shows depth: pictures far behind that move slower
  than the camera.
- What is behind follows the light, sight and memory as the cells in front do: a back
  wall is lit by the torch in its room, and isn't shown where the player hasn't seen.
- No cost to a game that uses neither: no back grid painted and no backdrops draws
  exactly as today.

### Non-goals

- Simulating the back layer's materials: they don't burn, flow or fall (D2). Only the
  coatings on it grow and react.
- The back layer changing the light (D4): an inside lit apart from an outside is a design
  of its own.
- Animated backdrops, and drawing in front of the grid (foreground layers).

## Prior art

- **Terraria's background walls** ([Background walls](https://terraria.wiki.gg/wiki/Background_walls)):
  a layer of tiles behind the blocks, placed by the player on any tile with no wall,
  next to another wall or block, and removed with a hammer or explosives. They show
  over the biome's background. *Used* for the back layer: a grid of its own behind the
  cells, painted rather than simulated (D1, D2). The page doesn't say how walls take
  light, so that is decided here on its own (D4).
- **Terraria's biome backgrounds** ([Biome backgrounds](https://terraria.wiki.gg/wiki/Biome_backgrounds)):
  pictures behind everything, a set per biome. The surface's have several layers, and
  the underground and caverns have one each; they vary by biome and by depth. *Used*:
  several backdrops, each shown in an area of the world, so the sky is above the
  ground and a cavern's picture below it (D6).
- **Noita's biome backgrounds** ([Documentation: Biome](https://noita.wiki.gg/wiki/Documentation:_Biome)):
  a biome's XML names a `background_image`, with the height it starts at, its edges, and
  whether it is limited to the biome. The documentation describes a picture, not cells.
  *Used*: a backdrop is a picture from a file, with the area it is shown in (D5, D6).
  The pages read say nothing of how it scrolls.
- **Godot 4's `Parallax2D`** ([class reference](https://docs.godotengine.org/en/stable/classes/class_parallax2d.html),
  [tutorial](https://docs.godotengine.org/en/stable/tutorials/2d/2d_parallax.html)):
  `scroll_scale`, a multiplier of the camera's motion per axis (1 moves with it, 0 is
  fixed, less than 1 is further), and `repeat_size`, which tiles the texture along an
  axis so it seems endless. The tutorial's layers go from 0.7 for a forest to 0.1 for the
  sky. *Used*: a backdrop's `scroll` and its repeating are Godot's (D6).
- **SDL3's image loading** (`SDL_surface.h` in the SDL 3.5.2 that vcpkg installs):
  `SDL_LoadPNG` and `SDL_LoadJPG` are in SDL itself since 3.4.0, "for loading images from
  trusted sources". *Used* (D5): a backdrop's picture needs no new dependency, though
  design 0023 expected one. The files are the game's own, which is the trusted case.
- **Starbound's background tiles**: *not checked*. Its wiki's page was gone (404).

## Decisions

### D1. What the back layer is

- **A (recommended): a second grid, a material for each cell,** painted by the game as it
  paints the world: `world.paint_back(x0, y0, x1, y1, material)`. Air means none. It
  draws with the materials the game already has (their colours and patterns, design
  0023), so a brick wall's back looks like its bricks. It costs 2 bytes a cell: 2 MiB for
  a world of 1024 × 1024. A generated dungeon puts it where it carves rooms, in the same
  loop.
- B: a picture the world's size, which the game makes or loads. Free-form, but a
  generated level would have to draw it pixel by pixel, and it wouldn't match the
  materials round it.
- C: a backdrop with `scroll` 1 (D6), which moves with the world. No new grid, but it is
  one picture for the whole world: it can't follow rooms the game carves.

*Decided (2026-12-29):* A, as recommended.

### D2. What changes the back layer

- **A (recommended): only the game's own calls.** It isn't simulated, so it costs the
  tick nothing. A game that wants a blast to break the wall behind calls
  `world.paint_back_circle` in `on_effect` (design 0040).
- B: explosions carve it too, along the same rays, by its materials' hardness. Like
  Terraria's walls, but each blast reads a second grid, and an effect's result would
  depend on a layer that isn't drawn when it is covered.
- C: fire burns it as well. Wood behind would need the fire's rules to run on a second
  grid, which is a simulation of it.

*Decided (2026-12-29):* A′: only the game's calls change the back layer's materials, but
coatings such as moss grow on it as on the front (design 0024, D3, D4), by the same
random picks in the chunks that hold one. A back cell keeps a coating byte beside its
material, so the layer is 3 bytes a cell once painted. Asked how far that goes: they
grow over back cells whose front cell is air, cross between a front wall's face and the
back wall beside it, and react with the cell in front of them, so fire in front burns
back moss and water washes it.

### D3. How a back cell is drawn

- **A (recommended): with its material's colours and pattern, darkened by the world's
  `back_shade`,** 0.55 unless set, and lit by the light of the air cell in front. Its
  coating is drawn over it as a front cell's is (design 0024, D7), and darkened with
  it; a glowing coating's glow isn't. No rims and no relief: it is flat, behind. It is drawn into the cell image by the CPU,
  where the cell is air (`World::colour`, `World::shown`), so the renderer doesn't change
  for it.
- B: with colours of its own, `back_colours` in `MaterialDef`. Free, but each material
  would need both.
- C: with rims and relief as well, so its edges show. Costs as much as the front's, for a
  layer meant to sit back.

*Decided (2026-12-29):* A, as recommended.

### D4. Whether the back layer changes the light

- **A (recommended): no.** Light passes over it, and it doesn't glow, but for a glowing
  coating on it (D3). A room's back wall
  is lit by the torch in the room, and the light is as today.
- B: back cells shut out the ambient light, so an outside with no back wall is lit and an
  inside is dark, as Terraria's walls set what is indoors. Useful, but it changes how
  light is made (design 0021), so it is a design of its own.

*Decided (2026-12-29):* A, as recommended.

### D5. What a backdrop's picture is

- **A (recommended): a PNG file in the scripts folder,** `backdrops/sky.png`, loaded by
  `SDL_LoadPNG`. No new dependency (prior art). The world keeps its path, not its
  pixels, and the renderer loads it, keeping it by path, and loads it again after a
  reload, so a changed file is seen at F5.
- B: rows of text in Lua, as a material's pattern (design 0023, D1). No files, but a
  picture of mountains as text is hard to write and to change.
- C: a gradient of colours only, from top to bottom. Enough for a sky; not for a cave.

*Decided (2026-12-29):* A, as recommended.

### D6. Where a backdrop is, and how it moves

- **A (recommended): as Godot's `Parallax2D`.** A backdrop has:
  - `scroll`, `{ x, y }`: how much of the camera's motion it takes. 1 moves with the
    world, 0 stays on the screen; 0.1 for a far sky.
  - `at`, `{ x, y }`: the world point its picture's corner is at, when the camera looks
    there.
  - `texel`: cells a pixel of the picture covers, 1 by default.
  - `repeat_x`, `repeat_y`: whether it tiles along each axis.
  - `area`, `{ x0, y0, x1, y1 }`: where in the world it shows, all of it by default, so
    a sky is shown only above the ground.

  It zooms with the view, as in Godot. Up to four backdrops, drawn far to near in the
  order given, each over the ones before by its alpha.
- B: one `depth` from which both the scroll and the size come, so a far picture also
  zooms less. Truer, but less to tune, and unlike any engine a game's author knows.

*Decided (2026-12-29):* A, as recommended.

### D7. How a backdrop is lit

- **A (recommended): by the world's ambient light, times its own `tint`.** A torch
  doesn't light a mountain far away. A dungeon with little ambient light has dark
  backdrops, and the game raises their `tint` for a cavern that should show.
- B: by the light of the air cell in front, as the back layer is. A torch would light
  the far wall of a cavern as if it were near.
- C: not lit: its own colours, times `tint`. A sky at night would need its tint changed
  by the game.

*Decided (2026-12-29):* A, as recommended.

### D8. Sight and memory

- **A (recommended): as the air cell in front.** Seen, it is drawn; remembered, it is
  dimmed, greyed and tinted as memory is (design 0026, D7); unknown, black. A game with
  sight keeps its fog of war; one without sees all of it.
- B: always shown, through the dark. A sky seen through an unexplored hole would show
  where the hole is.

*Decided (2026-12-29):* A, as recommended.

### D9. Where they live

- **A (recommended): in the world.** The back grid, with its coatings, is part of the world, so a reload and
  `world.save` keep it, and `world.clear()` empties it. The backdrops are the world's
  too, as their paths and numbers, so a saved level brings its sky back, and a reload
  keeps them. The world doesn't load the pictures: the simulation includes nothing from
  the renderer (design 0030).
- B: the backdrops in the camera's look (design 0026), with the exposure and the tint.
  They would be set again by every script that sets a level, and not saved.

*Decided (2026-12-29):* A, as recommended.

### D10. Sonde and debugging

- **A (recommended): `world_debug` gains `back_at(x, y)`, the back material and its
  coating there, as `"brick, moss 3"`, `paint_back(x0, y0, x1, y1, material)` and
  `coat_back(x, y, coating, amount)`; a new object `backdrops` lists them,** a row each: its path, the
  picture's size or why it failed to load, `scroll`, `texel` and `area`. The Mote panel
  gains "Hide the back layer and the backdrops", to tell them from the front.
- B: only `world_debug`. The backdrops would be visible only on screen.

*Decided (2026-12-29):* A, as recommended.

### D11. What the games use

- **A (recommended): the roguelike paints brick behind the rooms of its dungeon's floors,
  wood behind a shop, and stone behind its first level;** its moss and glowcaps (design
  0024, D9) grow onto the back walls from the front ones. It is all underground, so it
  has no backdrop. **The showcase's whole
  scene gains a sky and far mountains above its ground, and a far cave wall below it,**
  as backdrops, with a back wall in one bay. Their pictures are made by a script,
  `tools/make_backdrops.py`, writing PNGs with Python's own `zlib`, checked in with
  the pictures, so they can be made again.
- B: only the showcase. The roguelike, the game that needs it most, would not show it.

*Decided (2026-12-29):* A, as recommended.

## Design

### The back layer

`World` gains, beside the cells, a grid of `MaterialId`, all air at first:

```cpp
void paint_back(int x0, int y0, int x1, int y1, MaterialId material); // corners included
void paint_back_circle(float x, float y, float radius, MaterialId material);
MaterialId back_at(int x, int y) const noexcept; // air outside the world
void set_back_shade(float shade); // 0 to 1; 0.55 unless set
float back_shade() const noexcept;
```

Painting throws `std::out_of_range` for a material that isn't one, and clears the
coating of each cell it paints. A world that has never had a back cell painted keeps no
grid, so it costs nothing (the goal).

Each back cell is a material and a coating byte, laid out as a front cell's coating bits
(design 0024, D2): three bits for which coating, three for how much. `World::coat` and
`world.coat` gain a `back` form: `world.coat_back(x, y, coating, amount)`.

### Coatings on the back layer

The tick touches the back layer only through its coatings (D2):

- **Growth.** `grow_coatings` (design 0024) counts a chunk's coated back cells with its
  front ones, and its picks pick from both layers. A picked back cell spreads to a back
  neighbour it grows on whose front cell is air, or thickens. A front coating may spread
  to the back cell behind an air neighbour, and a back coating to a front neighbour of
  the air cell in front of it, by the same rule of an open face.
- **Reactions.** A coated back cell's reactions are tried when the front cell in front
  of it is updated, with that cell as its neighbour: fire in front burns back moss, and
  the fire's rule for the air in front (design 0024, D5) applies as on the front. They
  run only in awake chunks, as the front's do.

In `World::Impl::colour_cells` and `World::colour`, a cell whose material is air and
whose back isn't takes its back material's colour, picked by the pattern at (x, y) as
`new_cell` picks one (design 0023, D2), times `back_shade`, with air's haze. Particles in
flight and specks are drawn over it as now. `World::shown`'s light for the cell is the
air cell's, so the back is lit by what lights the room.

### Backdrops

```cpp
struct Backdrop
{
    std::string image; ///< A PNG, relative to the scripts folder.
    Vec scroll = { 1, 1 };
    Vec at = { };
    float texel = 1;
    bool repeat_x = true;
    bool repeat_y = false;
    std::optional<Rect> area; ///< None: the whole world.
    Colour tint = { 1, 1, 1 };
};
void set_backdrops(std::vector<Backdrop> backdrops); // at most 4
const std::vector<Backdrop> &backdrops() const noexcept;
```

`set_backdrops` throws `std::invalid_argument` for more than four, a `texel` that isn't
above 0, or a `scroll` outside 0 to 1.

The renderer loads each picture by path with `SDL_LoadPNG`, converts it to RGBA and
keeps it as a texture, until the path leaves the list or a reload. A picture that fails
to load is drawn as nothing and named in Sonde's `backdrops` with SDL's error, and once in
the log.

In the composite, a pixel whose cell is open, air in front and behind, draws the
backdrops behind the cell's colour: for each, far to near, the picture's texel at

```text
p = at + (view centre) × (1 − scroll) + (cell − view centre)    then / texel
```

so that a `scroll` of 1 gives the cell itself and 0 a point fixed on the screen;
wrapped where it repeats, and nothing outside its `area` or past an edge that doesn't.
Each is lit by the ambient light times its `tint` (D7), mixed over the ones before by its
alpha, and the air's own colour is under them all. Sight and memory then apply as for the
cell (D8). Which cells are open is a bit in the offsets image (design 0026, D8), whose
codes use 0 to 8 of its byte: bit 7.

### Lua

| Function | What it does |
|---|---|
| `world.paint_back(x0, y0, x1, y1, material)` | Paints the back layer in a rectangle, corners included; `"air"` clears it |
| `world.paint_back_circle(x, y, radius, material)` | The same in a circle |
| `world.back_at(x, y)` | The back material's name there: `"air"` for none |
| `world.set_back_shade(shade)`, `world.back_shade()` | How dark the back layer is drawn, 0 to 1 |
| `world.set_backdrops(list)`, `world.backdrops()` | The backdrops, far to near, each a table of the fields above, `image` required |

```lua
world.set_backdrops({
    { image = "backdrops/sky.png", scroll = { x = 0.05, y = 0.02 }, texel = 2,
      area = { x0 = 0, y0 = 0, x1 = world.width() - 1, y1 = ground } },
    { image = "backdrops/mountains.png", scroll = { x = 0.3, y = 0.15 }, texel = 2,
      at = { x = 0, y = ground - 120 }, area = { x0 = 0, y0 = 0, x1 = world.width() - 1, y1 = ground } },
})
```

### Saving

`world.save` keeps the back grid with its coatings, its shade, and the backdrops' fields. A world saved
before this has none.

### Testing

- A painted back cell shows its material's colour, times the shade, in `World::colour`
  where the front is air, and the front's where it isn't; a carved front cell shows the
  back behind it.
- The back grid survives a save and a load, and `world.clear()` empties it.
- Moss on a back wall spreads over it where the front is air, not behind a front wall;
  it crosses from a mossy front wall to the back beside it; fire in front of it burns
  it.
- A world with no back painted and no backdrops draws exactly as today: the renderer's
  GPU tests stay as they are.
- The composite's arithmetic for a backdrop, `scroll` 0 and 1, repeating and `area`, by
  the GPU test's readback of `render.scene` at two camera positions.
- `set_backdrops` refuses five, a `texel` of 0, a `scroll` of 2.

### Cost

The back layer: 3 bytes a cell once painted, and one more read for each air cell drawn.
Its coatings: the picks a chunk already makes, shared between its layers, and a reaction
tried for each coated back cell whose front cell is updated.
The backdrops: in the composite, for each open pixel, a texture read for each backdrop,
at most four. Measured by the frame's marks in the implementation notes.

## Alternatives considered

- **The back layer as cells of the simulation,** a second world in the same grid that
  burns and is carved. Twice the tick's work and memory, for walls that mostly sit
  still.
- **Backdrops drawn by the game in `on_ui`,** with ImGui's draw list. No engine work,
  but they would be drawn over the world, not behind it, and outside light and sight.

## Open questions

- Should the back layer shut out the ambient light (D4, B), so an outside is lit and an
  inside dark? A design of its own, after this.
- Should a backdrop be animated, or change with the time of day, by frames or tints the
  game sets each tick?
- `SDL_LoadPNG` is for trusted files (D5). A game that loads pictures its players give it
  would need a loader made for untrusted input.
- Should the effects editor (design 0041) or a tool paint the back layer by hand, as the
  sandbox's brush paints the front?

## Implementation notes

"Implement design 0042: a background layer" (2026-12-29):

- **The placement's formula, as written above, has its sign the wrong way round.**
  `at + centre × (1 − scroll) + (cell − centre)` is `at + cell − scroll × centre`: with a
  `scroll` of 1 it moves with the camera, which is the opposite of what D6 and the
  sentence after it say. The composite does what they say: the picture's point at a cell
  is `(cell − at) − (centre − at) × (1 − scroll)`, then divided by `texel`. A scroll of 1
  gives `cell − at`, fixed in the world; 0 gives `cell − centre`, fixed on the screen;
  and the corner is at `at` whenever the camera looks there. In the showcase, with the
  camera moved 30 cells, the front moved 165 pixels on the screen and the mountains, at
  a scroll of 0.3, 49.
- **A back cell is 4 bytes, not 3:** its material, its variant and its flags. The
  variant is picked when it is painted, as a front cell's is when it is made, so a
  speckled material's speckle stays put and a pattern lines up with the front's.
- **The back's reactions are tried in `update()`'s pass for the cells that aren't gases,
  before its early return for air,** once for each cell of an awake chunk's dirty
  rectangle. So fire in front burns the moss behind it before the fire moves.
- **Which cells are open is bit 7 of the offsets image,** as the design says, set only
  while there are backdrops; the shimmer's codes are the byte less that bit.
- **Some additions the design didn't list:** `World::back_coating_at` and Lua's
  `world.back_coating(x, y)`, to read a back cell's coating; `World::has_back`; and
  `World::set_back_drawn`, which the Mote panel's checkbox uses. The checkbox is on the
  triggers' row, as "Hide what's behind", so the panel keeps its height.
  `paint_back_circle` takes whole cells, as `spawn_circle` does, not floats.
- **A backdrop's Lua table refuses a field that isn't one,** so a misspelt `scrol`
  is an error rather than a backdrop that doesn't scroll.
- **The showcase has no ground:** it is solid stone with its bays cut out. Its top
  storey stands for above the ground, with the sky and the mountains behind it, and the
  cave wall is behind the two storeys below. The back wall is in the Light bay, where
  its two lights and their shadows fall on it. Its backdrops' tints, 1.4 to 1.8, make up
  for its ambient light of 0.5.
- **The cost, measured** in the `dev` build, paused, with the showcase's whole scene in
  view: 108 ms a frame with its backdrops and back wall drawn, and 105 ms with the
  backdrops removed and the back hidden. The `dev` build is unoptimised; a bay in view
  drew at 67 to 76 frames a second.

## References

- `src/world/world.cpp`: `World::colour` and `World::Impl::colour_cells`, where the back
  is drawn.
- `src/render/renderer.cpp`, `src/render/shaders/composite.frag`: the composite, where
  the backdrops are drawn.
- `src/world/saved.cpp`: the saved world.
- `include/mote/world.h`, `src/scripting/lua_world.cpp`: the world's API.
- `examples/roguelike/scripts/level.lua` and `floor.lua`: where the roguelike builds its
  first level and its floors' rooms.
