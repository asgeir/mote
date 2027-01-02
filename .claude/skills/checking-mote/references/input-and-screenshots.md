<!-- Written by tools/skill_references.py from docs/guide/developing.md: edit that, then run it. -->

# The pointer, keys and screenshots

Read this for clicking, dragging and pressing keys on the surfaces, and the screenshots of the window, the world and the renderer's passes. Sections of docs/guide/developing.md.

## The pointer and keys

Input, as a mouse and keyboard give it ([design 0007](../../../../docs/design/0007-input-from-sonde.md)).
Sonde's input tools aim at one of two surfaces: `world`, whose x and y are cells, and
`window`, in points, for the panels. The events go through SDL's queue, so the game,
the scripts and the panels take them as real input:

```bash
sonde call input_click '{"window":"world","x":500,"y":200}'
sonde call input_drag '{"window":"world","x":520,"y":250,"toX":600,"toY":250,"steps":20}'
sonde call input_keys '{"window":"world","keys":"F5"}'
sonde call input_keys '{"window":"world","keys":"R","frames":60}'
sonde call input_click '{"window":"window","x":80,"y":227}'
```

```text
Clicked at (500, 200) in surface 'world': 3 events over 3 pumps of its thread. The application took each. Sonde can't see where in the application an event went: check its effect in the surface's port objects.
```

The first paints the brush's sand at cell (500, 200), the second a line of it, the third
reloads the scripts, and the fourth holds R for 60 frames, which rains sand from the
sandbox's script. The last clicks the engine panel's "Reload scripts" button. A click's
press and release come a frame apart; `frames` holds a key or button longer. Text input
isn't taken. Check what an input did through the objects: `lua`'s `reloads`, or
`world.count` through `lua.run`.

## Screenshots, the camera and the look

Screenshots ([design 0019](../../../../docs/design/0019-the-gpu-renderer-and-the-camera.md)):
`window_screenshot` takes `window` as shown, panels and all; `world` as the whole world
at a pixel a cell, whatever the camera shows, and all of it, seen or not;
`render.cells`, the renderer's image of the cells in view, as the player knows them;
and `render.light`, its light there ([design
0020](../../../../docs/design/0020-light-sight-and-memory.md)), black where nothing is seen; and
`render.relief`, how the materials' relief shades that light, grey, mid-grey where flat
([design 0023](../../../../docs/design/0023-how-materials-look.md)); and `render.wind`, the wind there,
its direction as the hue and its speed as the brightness, full at 10 cells a second
([design 0025](../../../../docs/design/0025-visual-particles-and-wind.md)); and `render.temperature`,
the cells' temperatures there, blue at the ambient or below, to red at 500 °C, then
through yellow to white at 1500 ([design 0080](../../../../docs/design/0080-temperature-and-lava.md));
and, at the window's
resolution, `render.scene`, the picture before its last pass, untoned and clipped at
1, and `render.glow`, the glow added to it, at half the resolution ([design
0026](../../../../docs/design/0026-post-processing.md)); and `render.flames`, the flames' image as the
renderer keeps it, at a pixel a cell, clipped at 1 ([design
0027](../../../../docs/design/0027-fire-that-holds-together.md)); and `render.medium`, what covers each
cell, its colour lit and times its covering, at a pixel a cell ([design
0031](../../../../docs/design/0031-liquids-and-gases-drawn-as-a-medium.md)); and `render.cloud`, the
clouds as blurred, the gases' colours lit and times their coverings, at a pixel a cell
([design 0036](../../../../docs/design/0036-gases-drawn-as-clouds.md)). Sonde saves each in
`.sonde/state/<app>/images/`. The `camera` object shows the view and moves it, and
`renderer` names the GPU backend (`metal` on macOS, `vulkan` on Linux), how many levels
the glow has and the first that adds at this zoom, and the camera's look, whose fields
`object_set` changes at once: `exposure`, `glow`, `saturation`, `contrast`, `tint_r`,
`vignette_strength`, `memory_dim` and the others.
`model_read` of `projectiles` gives a row for each projectile in flight: its effect,
where it is, its `vx` and `vy` in cells a second, and its age; and of `light`, a row for
each light: its id, `x` and `y` (from its body's centre if it has one), `body`, colour and
radius ([design 0074](../../../../docs/design/0074-what-the-scripts-can-read-back.md)). In the
roguelike at the tower's foot, with a light added on the player at `y = -4` and a bolt
played at 40 cells a second, `light`'s one row was light 5 at 0.00, -4.00, and
`projectiles`' one row was effect 1 at 26.0, 917.5.
`light` and `sight` show the light and the player's sight; `sight`'s `reveal()` shows
a whole dark floor, for a screenshot, and its `wall_clarity` and `outside` can be set,
to compare how sight looks ([design
0021](../../../../docs/design/0021-firelight-and-the-edges-of-sight.md)). `sight`'s `follow(body)`
points the sight at a body, or at nothing for 0, as `camera`'s `follow(body)` points the
camera ([design 0061](../../../../docs/design/0061-pointing-the-sight-from-sonde.md)); its `following`
shows which. Following the crate by the roguelike's oil pool, body 16, the sight saw
24,664 cells, where from the player it had seen 33,465; following 0, none. An id no
body has is refused, by the camera's `follow` as by the sight's:

```text
$ sonde --app roguelike call object_invoke '{"object":"sight","method":"follow","args":{"body":99999}}'
follow threw: no body 99999
$ sonde --app roguelike call object_invoke '{"object":"camera","method":"follow","args":{"body":99999}}'
follow threw: no body 99999
```

`minimap` shows the minimap ([design 0078](../../../../docs/design/0078-a-minimap.md)): how it shows,
its cells a pixel, the corner's size, how remembered blocks are dimmed and greyed, and
the least luminance of an open block ([design 0079](../../../../docs/design/0079-a-readable-minimap.md)),
which can all be set, and its picture's blocks. The picture is kept up only while the
minimap shows, and `render.minimap` gives it, a pixel a block, its alpha 255 where seen
in the last tick, 129 where remembered, and 0 where never seen, with the low bit clear
for an open block (254 and 128). At the lost city's edge, after `--start city`:

```text
$ sonde --app roguelike call object_inspect '{"object":"minimap"}'
properties:
  blocks_high = 96 (read-only)
  blocks_seen = 563 (read-only)
  blocks_wide = 368 (read-only)
  cells = 4
  floor = 0.1599999964237213
  height = 144
  memory_dim = 0.699999988079071
  memory_grey = 0.4000000059604645
  shown = "corner"
  width = 192
```

A method's arguments can be given by name, as `object_inspect` lists them:

```bash
sonde --app roguelike call window_screenshot '{"window":"window"}'
sonde --app roguelike call object_invoke '{"object":"camera","method":"pan","args":{"x":300,"y":300,"seconds":0.5}}'
sonde --app roguelike call object_invoke '{"object":"camera","method":"shake","args":[0.5]}'
sonde --app roguelike call object_inspect '{"object":"renderer"}'
sonde --app roguelike call window_screenshot '{"window":"render.light"}'
sonde --app roguelike call object_invoke '{"object":"sight","method":"reveal","args":[]}'
sonde --app roguelike call object_invoke '{"object":"sight","method":"follow","args":{"body":16}}'
```

A screenshot can be of part of a surface: `x`, `y`, `width` and `height` in its logical
pixels, or `object`, one of its places, with a `margin` around it. On `window` it is taken
at the device pixels, two to a point, so the player stands out without enlarging it by
hand:

```bash
sonde --app roguelike call window_screenshot '{"window":"window","object":"camera","margin":40}'
sonde --app roguelike call window_screenshot '{"window":"world","x":70,"y":290,"width":40,"height":40}'
```

```text
Surface 'window', region (305.803, 439.399) 104 × 144 logical pixels, 209x289 px. Surface pixel = (305.803 + px / 2, 439.399 + py / 2) for image pixel (px, py).
Surface 'world', region (70, 290) 40 × 40 logical pixels, 40x40 px. Surface pixel = (70 + px / 1, 290 + py / 1) for image pixel (px, py).
```
