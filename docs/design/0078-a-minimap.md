# 0078: A minimap

| | |
|---|---|
| **Status** | Implemented |
| **Implemented in** | "Implement design 0078: a minimap" (2027-01-01) |
| **Created** | 2027-01-01 |
| **Updated** | 2027-01-01 |
| **Updated by** | [0079](0079-a-readable-minimap.md) (D3: how remembered and open blocks are drawn) |
| **Related** | [0020](0020-light-sight-and-memory.md) (sight and memory), [0019](0019-the-gpu-renderer-and-the-camera.md) (the renderer and the camera), [0049](0049-the-world-map-and-travel.md) (the world map), [0071](0071-the-lost-city-in-the-jungle.md) (the lost city) |

## Summary

A small map of the place the player is in, in a corner of the screen, showing what they
have seen and what they haven't yet; and the whole place on the screen at the press of a
button. The engine draws it from the sight's memory, as a part of the renderer, and the
scripts set it through a `minimap` global, as they set the `sight`. The roguelike shows
it in every place but the world map, with Tab (or the pad's back button) for the whole
place.

## Motivation

The roadmap's "Later" has "A minimap", the maintainer's idea of 2027-01-01. The lost city
([design 0071](0071-the-lost-city-in-the-jungle.md)) is 1,472 cells across and 384 high;
the camera shows about 260 × 160 of them. It is the first place too wide to keep in one's
head, and the tower, 960 cells high, is the second. The player can't tell where they
haven't been, nor find their way back to the stairs.

The engine already knows what the player has seen. The sight
([design 0020](0020-light-sight-and-memory.md), D7) remembers each cell as it was last
seen, for the whole world, and the memory is saved with a place. What is missing is a
way to show it other than the camera's view.

Goals:

- The player sees, at a glance, where they are in the place, and what of it they have
  explored.
- The whole place can be looked at, larger, when they want to find their way.
- It costs little each frame: the lost city's memory is 565,248 cells.
- A game chooses whether it has one, where it is, and how large.

Non-goals:

- **A map of the world map.** The world map ([design 0049](0049-the-world-map-and-travel.md))
  is a map already; the roguelike hides the minimap there.
- **Drawing pictures in the `ui` table.** A general `ui.image` is a game's own
  interface's to design (the roadmap's "Later"). This design doesn't add it.
- **Notes the player writes on the map, and panning it with the mouse.** A later design
  can add them to the whole-place view.
- **Creatures on the map.** What the player sees is on the screen already; the map shows
  the place, and where the player is in it.

## Prior art

- **Terraria's minimap** ([terraria.wiki.gg/wiki/Minimap](https://terraria.wiki.gg/wiki/Minimap),
  read 2027-01-01): four modes, a framed square in the upper-right corner (the default),
  a transparent overlay of the whole screen, hidden, and a full-screen map. An area is
  mapped "with the greatest brightness with which the character has ever seen" it, and
  "areas explored without a light source will not be mapped"; a change to an explored
  tile shows. Zoom on + and −, and the wheel in full screen. It marks players, friendly
  people and bosses with head icons, and some places (spawn points, the last death).
  *Used:* a framed corner and a full view, mapped by what was seen, with zoom; *not
  used:* the overlay, which hides the game it is over, and the markers beyond the
  player's, for a first design.
- **Noita** has no map of its own; mods add one. *Not suitable* as prior art for how,
  but it shows a falling-sand game can do without one: Noita's world is explored once,
  downwards, and Mote's places are returned to.
- **NetHack** has no minimap: its map is the whole screen, and a level fits it. *Not
  suitable:* Mote's places don't fit a screen.
- **Mote's own sight and renderer:** the sight keeps `m_memory`, a cell's material and
  variant as last seen, with a bit for "ever seen", for the whole world
  (`include/mote/sight.h`); `World::Impl::remembered_colour` colours a remembered cell,
  and the cells pass uses it for what is out of view (`src/light/light.cpp`). The
  renderer uploads only the cells in view each frame ([design
  0019](0019-the-gpu-renderer-and-the-camera.md), D3). *Used:* the minimap is coloured
  as the cells pass colours a remembered cell, and kept up as the cells pass is, a
  region at a time.
- **Dear ImGui 1.93.1** (`imgui_impl_sdlgpu3.h`, as vcpkg installs it): takes an
  `SDL_GPUTexture*` as an `ImTextureID`, so a texture the renderer makes could be drawn
  in a `ui` window. *Considered* for D1's option B.

## Decisions

### D1. Who draws the map

- **A (recommended): the engine, in the renderer.** It keeps a picture of the place at
  the map's scale, made from the sight's memory, and draws it over the composite, in a
  frame, as the last thing before the panels. The scripts only set it (D6). Every game
  on Mote gets a minimap by setting a few values, and the memory never crosses into Lua.
  What it costs: a new part of the renderer, with its own texture and a draw, and a look
  that is the engine's until a game's own interface comes.
- B: the game, through two new calls: `world.known_picture(x, y, w, h, step)` makes a
  picture of the memory, and `ui.image(picture)` draws it in a window (Dear ImGui takes
  a texture). The game places it in its own panels, but it is two APIs to design, a
  picture type among them, and the game pays in Lua each time the picture changes.
- C: a world of its own, as the world map is (design 0049, D1): the place drawn small
  into another world, shown by switching to it. Nothing new in the engine, but the game
  stops while it is shown, and it can't be in a corner while the player plays.

*Decided (2027-01-01):* A, as recommended.

### D2. How it shows

- **A (recommended): a framed corner, and the whole place on a button.** The corner shows
  the place around the player, at the map's scale, in the top-right corner: 192 × 144
  points by default, with a border. The whole view fills most of the screen, the place
  scaled to fit, over a dimmed game that goes on (it doesn't pause). The scripts switch
  between `"corner"`, `"whole"` and `"hidden"`; the roguelike puts the whole view on a
  `map` action, Tab or the pad's back button, held or toggled (D7).
- B: the corner only. Simpler, but a place as wide as the lost city doesn't fit a
  corner at any scale that shows its passages.
- C: the whole view only. A map to open, as Terraria's full screen, but nothing to
  glance at while playing.

*Decided (2027-01-01):* A, as recommended.

### D3. What a pixel of the map shows

- **A (recommended): a block of cells as the player remembers them, coloured as the
  cells pass colours a remembered cell, and black where none was seen.** A map pixel
  is `cells` × `cells` cells (4 by default); it takes the colour of the block's
  remembered solid cells if most of the block's seen cells are solid, and of its
  remembered air otherwise, so passages stay open and walls stay closed at any scale.
  Cells seen now are drawn at full brightness and the rest dimmed, as memory is in the
  view. The player's place is a dot, in a colour the scripts set, at the centre of the
  corner.
- B: a block as its most common remembered material's colour. Simple, but a one-cell
  passage through rock vanishes at 4 cells a pixel.
- C: one cell a pixel, scaled down by the GPU's sampler. Exact, but the picture is the
  whole memory (565,248 pixels for the lost city), and a passage shimmers as the map
  moves.

*Decided (2027-01-01):* A, as recommended.

### D4. How the map is kept up

- **A (recommended): a picture of the whole place at the map's scale, updated where
  the sight saw in the last tick, and uploaded in rows.** The sight marks the blocks it
  saw each tick (it touches only those in view, as the cells pass does); the renderer
  colours those blocks again and uploads the rows they are in. A clear, a load and
  `sight:forget()` make the whole picture again, once. The lost city at 4 cells a pixel
  is 368 × 96 pixels, 141 KB.
- B: make the whole picture each frame from the memory. Simplest, but 565,248 cells a
  frame, each looked up in its material's colours, is of the order of a millisecond on
  the CPU (an estimate, not measured), as much as the roguelike's whole tick, 1.1 ms.
- C: upload the memory as a texture and make the map in a shader. Exact, and cheap on
  the GPU, but the memory changes each tick, so each frame uploads what changed of 2.2
  MB of it, the same bookkeeping as A over a picture 16 times larger.

*Decided (2027-01-01):* A, as recommended.

### D5. The map's scale and view

- **A (recommended): the scripts set `cells`, a whole number from 1 to 16 (4 by
  default); the corner shows a window of the picture, centred on the player and kept
  inside the place; the whole view scales the picture to fit.** `minimap.zoom(n)` steps
  `cells` for a game that binds zoom keys; the roguelike doesn't, for now.
- B: the engine picks the scale for each place, to fit the corner. The lost city would
  be a thin strip in it, at 8 cells a pixel.
- C: the corner zooms with the camera. The map then changes with each zoom of the game,
  and is no help when the camera is close.

*Decided (2027-01-01):* A, as recommended.

### D6. The scripts' API, and Sonde

- **A (recommended): a `minimap` global, as `sight` is,** with `minimap.shown`
  (`"corner"`, `"whole"` or `"hidden"`, hidden by default), `minimap.cells`,
  `minimap.width` and `minimap.height` (the corner's size in points),
  `minimap.marker` (the player's dot's colour, `{ r, g, b }`), and `minimap.zoom(n)`.
  The player's place is the sight's: where the body it follows is. A `minimap` Sonde
  object shows and sets the same values, and a `render.minimap` surface gives the
  whole picture, for a screenshot.
- B: fields on `camera`, such as `camera.minimap`. The camera is the view; the minimap
  is another view beside it, with its own scale, and the camera's API is long already.
- C: a game-level setting in C++ only. A game couldn't hide the map on its world map,
  nor put it on a button, without its own C++.

*Decided (2027-01-01):* A, as recommended.

### D7. How the roguelike uses it

- **A (recommended): the corner in every place but the world map, and the whole view
  while `map` is held.** A new action `map`, bound to Tab and the pad's back button.
  Held, not toggled, as a look at a map is; let go, the corner comes back. The marker is
  the player's light's colour. The guide and the "You" window say so.
- B: toggled by `map`. The whole view could be left up by mistake, over play that goes
  on.
- C: hidden until the player finds a map, as an item. Fits a roguelike, but a first
  design should show the map working; an item can come later.

*Decided (2027-01-01):* A, as recommended.

## Design

### The engine

A `Minimap` beside the `Sight` in the world, set by the scripts, and a part of the
renderer that draws it.

- **The picture.** `ceil(width / cells)` × `ceil(height / cells)` RGBA pixels, kept on
  the CPU and in a texture of the renderer's. Each pixel is one block of the sight's
  memory, coloured by D3's rule with `remembered_colour`, black where the block has no
  remembered cell, and with alpha 1 where it has, so the corner's background shows
  through the unexplored.
- **Keeping it up (D4).** The sight's update marks the blocks of the cells it saw that
  tick in a bit per block. After the tick, the renderer colours the marked blocks, and
  uploads the rows from the first marked to the last. A world cleared or loaded, a
  `sight:forget()`, and a change of `cells` mark every block.
- **Drawing it (D2, D5).** After the composite and before the panels, a textured quad: in
  the corner, a window of the picture around the player, `width` × `height` points, with
  a border and the marker; in the whole view, the picture scaled to fit 90% of the
  window, over the game dimmed to a third. Nearest sampling, so blocks stay crisp.
  Nothing is drawn when it is hidden, nor when the sight is off.
- **Seen now, and memory (D3).** A second bit per block, "seen in the last tick", drawn
  at full brightness; the rest at the look's memory dim, as remembered cells in the view
  are.

### The scripts

```lua
minimap.shown = "corner"            -- or "whole", or "hidden" (the default)
minimap.cells = 4                   -- cells a pixel, from 1 to 16
minimap.width, minimap.height = 192, 144 -- the corner, in points
minimap.marker = { r = 1, g = 0.8, b = 0.4 }
minimap.zoom(1)                     -- a step larger: cells - 1; -1 a step smaller
```

A wrong value is a Lua error naming the field and what it takes, as the sight's are.

### Sonde

A `minimap` object with `shown`, `cells`, `width`, `height`, and read-only `blocks_wide`,
`blocks_high` and `blocks_seen`, with `settable` naming the first four (design 0077). A
`render.minimap` surface gives the picture at a pixel a block.

### The roguelike

A `map` action, bound to Tab and `pad:back`. `minimap.shown` is `"corner"` in every place
but the world map, where it is `"hidden"`, and `"whole"` while `map` is down.

### Testing

- Unit tests: the picture's size for a world and `cells`; a block's colour by D3's rule
  (solid, air, a passage one cell wide through rock at 4 cells a pixel); only the blocks
  seen in a tick change; a clear, a load and `forget` make it again.
- Lua tests: each field's checks, and its errors.
- Checked through Sonde in the roguelike: a screenshot of the corner in the lost city
  after walking through it, the whole view with `map` held, `render.minimap`, and
  `sim_stats`'s timing before and after, to show what it costs a frame.

## Alternatives considered

- **The overlay of Terraria's modes,** the map drawn transparent over the whole screen.
  It hides the game it is over, and in a falling-sand game what is on the screen is what
  matters.

## Open questions

- Whether the player's light's colour is a good marker in every place, or the dot wants
  an outline against a bright map. To be seen in the check.

## References

- `include/mote/sight.h`: the sight's memory.
- `src/world/back.cpp`: `World::Impl::remembered_colour`.
- `src/light/light.cpp`: the cells pass's colours for what is out of view.
- `src/render/renderer.h`: the renderer's upload and composite.
- `examples/roguelike/scripts/main.lua`: the roguelike's actions.
- The roadmap's "Later": "A minimap".

## Implementation notes

- "Implement design 0078: a minimap" (2027-01-01): as designed, with these differences.
- **A passage narrower than `cells` − 1 cells can vanish.** D3's rule takes a block as
  solid where most of what it remembers is solid, and says a passage stays open "at any
  scale". That holds for a passage at least `cells` − 1 cells wide, which always has
  half a block's width in one block; a one-cell passage through rock, at 4 cells a
  pixel, is drawn as rock, as B's was said to be. The roguelike's passages are wider
  than a character, so it doesn't show there. The scripting guide says so.
- **Liquids count as open,** with air and gas, and are drawn in their colour; solid and
  powder fill.
- **The picture lives in the world,** beside the sight (`src/world/minimap.cpp`), and the
  sight marks a block in `see_cell`, the one place it remembers a cell. The sight has a
  generation, changed by a forget, a clear, a load and `remember_all()`, which makes the
  picture again. The renderer's part, `MinimapRenderer` (`src/render/minimap.cpp`), is a
  part of `WorldRenderer`, in a file of its own: it uploads in the renderer's upload, and
  draws after the last pass, with alpha blending, one triangle over the target that
  `minimap.frag` discards outside the frame.
- **The texture must not be cycled.** An upload of a few rows with `cycle` true left the
  rest of the texture undefined, drawn magenta on Metal; found in the check below.
- **`blocks_seen` is kept as it changes,** not counted each frame: with the lost city's
  35,328 blocks counted each frame, the update took 583 µs at the median; without, 328 µs,
  in two runs of the same walk.
- **Two timing marks,** `minimap.start` and `minimap.done`, round the update in the
  frame loop, for `sonde marks`.
- Checked in the roguelike through Sonde, at the lost city's edge (`--start city`): the
  corner showed the place round the player, with its dot; after `sight:reveal()` the
  corner and, with `map` held, the whole view showed the whole city over the game
  dimmed. The first run showed a magenta band, the cycled texture above. Measured in the
  `dev` build, which is a Debug build, in a quiet window agreed with the other sessions:
  the update took 328 µs a frame at the median (521 µs at the 90th percentile) while the
  player walked, and 28 ms in the one frame that made the whole picture again after the
  reveal; a whole frame took 87 ms with the minimap hidden and 88 ms with it in the
  corner, against a tick whose light alone took 18 ms.
- **Dark in the roguelike.** Remembered blocks are dimmed by the look's memory, 0.35 and
  greyed 0.72 in the roguelike, on cell colours that are dark already, so the
  remembered map is hard to read; seen blocks are clearer. As D3 decided; whether the
  map wants its own dimming is the maintainer's to decide.
