<!-- Written by tools/skill_references.py from docs/guide/developing.md: edit that, then run it. -->

# Mote's objects

Read this for what an object gives and its methods: bodies, triggers, effects, figures, sound, actions and gamepads, saves, places in files, the back layer, backdrops and Lua. Sections of docs/guide/developing.md.

## Bodies, triggers and effects

```bash
sonde call object_invoke '{"object":"world_debug","method":"spawn_box","args":[200,60,24,14,"wood"]}'
sonde call object_invoke '{"object":"world_debug","method":"spawn_ball","args":[420,40,9,"stone"]}'
sonde call object_invoke '{"object":"world_debug","method":"push_body","args":[1,0,-5000]}'
sonde call model_read '{"object":"pixel_bodies"}'
sonde marks --legs tick.grid_done,tick.lift_done,tick.box2d_done,tick.stamp_done --for 3
```

`spawn_box` and `spawn_ball` return the body's id. `push_body`'s impulse is in density ×
cells × cells a second: a body of mass 100 (`pixel_bodies` shows it; a cell of water
weighs 1, wood 0.7, stone 2.5) moves 50 cells a second faster for 5000.
`sim_stats` counts the bodies, the awake ones, the Box2D shapes and the particles, and
the cells picked and grown last tick for their coatings (`coatings_picked`,
`coatings_grown`), and the visual particles: how many there are, and how many were
emitted and dropped at the cap last tick (`specks`, `specks_emitted`, `specks_dropped`),
and the cells the last tick's heat pass visited (`warm_cells`, [design
0080](../../../../docs/design/0080-temperature-and-lava.md));
its `show_shapes`, `show_chunks` and `show_triggers` turn the overlays on.
`model_read` of `triggers` gives a row for each trigger volume (design 0039): its id,
shape, mask, materials and `at_least`, the bodies in it, its count, and whether it is
filled. In the roguelike, with a body put at the stairs down, its rows were trigger 1,
`rect 623,337 to 629,343`, mask 4, with body 4 in it, and trigger 2, the way out, `rect
27,337 to 33,343`, with none. `effects` (design 0040) names the
effects defined in `defined`, gives a row for each effect in flight: its id, name, where
it was played, its age and its projectiles; and `play(name, x, y, vx, vy)` starts one. In
the showcase's Effects bay, 45 ticks in, `defined` was `blast bolt bomblet bomblets
cluster pop`, and its one row was effect 1, `bolt`, at 18.0, 511.0, 15 ticks old, with 1
projectile. Its `source(name)` gives the file the effects editor would write for an
effect (design 0041), and `save(name)` writes it to `effects/NAME.lua` in the scripts
folder and gives the path. In the showcase, after `world.define_effect("spark_test", {
{ emit = { particle = "spark", n = 30, vy = -40, spread = 60 } } })` through `lua.run`,
`save` gave `.../examples/sandbox/showcase/effects/spark_test.lua`, which held:

```lua
-- Written by Mote's effects editor (design 0041).
return {
    { emit = { particle = "spark", n = 30, vy = -40, spread = 60 } },
}
```
 `world_debug`'s `coating_at(x,
y)` names a cell's coating and amount, as `"moss 3"`, and `coat(x, y, coating, amount)`
puts one there; `wind_at(x, y)` gives the wind, as `"vx vy"` in cells a second,
`emit(x, y, particle, n)` emits specks, and `temperature_at(x, y)` gives a cell's
temperature in degrees Celsius.

## Figures

Figures ([design 0043](../../../../docs/design/0043-animated-characters.md)): `characters`' rows show
each character's animation, its frame and which way it faces, and `world_debug`'s
`animate(id, name)` plays one, as `world.animate` does; an empty name gives the engine
its choice back. On the roguelike's first level, the player is body 3:

```bash
sonde --app roguelike call object_invoke '{"object":"world_debug","method":"animate","args":{"id":3,"name":"attack"}}'
sonde --app roguelike call object_invoke '{"object":"world_debug","method":"animate","args":{"id":3,"name":"dance"}}'
sonde --app roguelike call model_read '{"object":"characters"}'
```

```text
Invoked animate -> true
Invoked animate -> false
```

and the player's row ends `"attack"`, `"strike"`, `"right"`.

## Sound

Sound ([design 0044](../../../../docs/design/0044-sound.md)): the `sound` object shows whether the mix
reaches a device, the music, and each bus's `gain`, `low_pass` and `peak`, the loudest
sample of the last frame, so an agent can see that a sound played without hearing it.
Its rows are the sounds playing, and `play(name)`, `stop(id, fade)` and `music(name,
fade)` ask for them. To check sound without making any, start the game with SDL's
silent driver: `SDL_AUDIO_DRIVER=dummy sonde --app roguelike start`. Just after the
roguelike started:

```bash
sonde --app roguelike call object_invoke '{"object":"sound","method":"play","args":{"name":"explosion"}}'
sonde --app roguelike call object_inspect '{"object":"sound"}'
```

```text
Invoked play -> 1
```

and its properties:

```text
  device = true
  device_error = ""
  effects.gain = 1
  effects.low_pass = 20000
  effects.peak = 0.6923128962516785
  master.gain = 1
  master.low_pass = 20000
  master.peak = 0.619975209236145
  music = "dungeon"
  music.gain = 1
  music.low_pass = 20000
  music.peak = 0.13458004593849182
  playing = 1
```

## Actions and gamepads

Input ([design 0045](../../../../docs/design/0045-input-as-actions.md)): the `input` object's rows are
the game's actions, with their bindings, whether each is down and its value, and its
`pads` names the gamepads connected. Sonde's `input_gamepad` plugs a gamepad into the
`window` surface and presses its buttons and moves its sticks: SDL takes it for a real
one. Holding south, which jumps, then unplugging it:

```bash
sonde --app roguelike call input_gamepad '{"window":"window","buttons":"south","hold":true}'
sonde --app roguelike call object_invoke '{"object":"lua","method":"run","args":{"code":"return input.down(\"jump\")"}}'
sonde --app roguelike call input_gamepad '{"window":"window","connect":false}'
```

```text
Holding south on gamepad 0, connecting it first in surface 'window': 2 events over 2 pumps of its thread. The application took each. Sonde can't see where in the application an event went: check its effect in the surface's port objects. Connected: gamepad 0 holds south (input_gamepad with release lets go, with connect false unplugs).
Changed in thread game-loop's port objects:
  ...
Invoked run -> "true"
Disconnected gamepad 0 in surface 'window': 2 events over 2 pumps of its thread. The application took each. Sonde can't see where in the application an event went: check its effect in the surface's port objects.
Changed in thread game-loop's port objects:
  ...
  input.pads: Sonde gamepad → 
```

While Sonde's gamepad is plugged in, the game hears gamepads with its window in the
background, which SDL otherwise ignores. The object's methods act on an action by name,
not a control: `press(action, ticks)` holds a button action down, and `push(action,
value, ticks)` an axis at a value, for that many ticks. Just after the roguelike
started, walking at half speed:

```bash
sonde --app roguelike call object_invoke '{"object":"input","method":"push","args":{"action":"walk","value":0.5,"ticks":30}}'
sonde --app roguelike call model_read '{"object":"input","rows":5,"compact":true,"find":"walk"}'
```

```text
Invoked push -> true
@0xa1d8131e0 mote::Input#input: read on its thread, from its port: 29 row(s) x 5 column(s).
{
    "columnCount": 5,
    "headers": [
        "name",
        "kind",
        "bindings",
        "down",
        "value"
    ],
    "more": false,
    "rowCount": 29,
    "rows": [
        {
            "cells": [
                "walk",
                "axis",
                "key:A- key:D key:Left- key:Right pad:left_x",
                "yes",
                "0.50"
            ],
            "row": 27
        }
    ]
}
```

## Saves

Saves ([design 0046](../../../../docs/design/0046-saving-to-disk.md)): the `saves` object's `folder`
is where the game keeps its saves and `settings.lua`, and its rows are what is in that
folder, newest first: each one's name, its `kind` (`save`, `world`, `data` or
`folder`), its size and the `info` the game gave. `.sonde/config.json` gives each app
its own folder, `build/dev/saves/<app>`, so a run through Sonde never touches the
player's own saves. Every run shares that folder, and what one run does to its worlds
the next one finds. For a run of its own, give the game a fresh folder after `--`: the
last `--saves` wins.

```bash
sonde --app roguelike start -- --saves /tmp/mote-check/saves
```

The `saves` object's `write(name)` writes a save of the game as it is, and answers with
its size in `bytes` and the time it took in `ms`; `read(name)` reads one once the
frame's hooks have run, as `saves.read` does, paused or not; `remove(name)` removes
one, as `saves.remove` does. Just after the roguelike's first start, and
`quick_start()`, with its world's folder:

```bash
sonde --app roguelike call object_invoke '{"object":"saves","method":"write","args":{"name":"before the stairs"}}'
sonde --app roguelike call model_read '{"object":"saves","compact":true}'
```

```text
Invoked write -> {"bytes":3977504,"ms":503.31125}
@0xa131bfc60 mote::Saves#saves: read on its thread, from its port: 2 row(s) x 5 column(s).
{
    "columnCount": 5,
    "headers": [
        "name",
        "kind",
        "time",
        "bytes",
        "info"
    ],
    "more": false,
    "rowCount": 2,
    "rows": [
        {
            "cells": [
                "before the stairs",
                "save",
                "2026-12-30 09:24:05",
                "3977504",
                "nil"
            ],
            "row": 0
        },
        {
            "cells": [
                "worlds",
                "folder",
                "2026-12-30 09:23:59",
                "0",
                ""
            ],
            "row": 1
        }
    ]
}
```

The `dev` build is Debug: a release build writes a 3 MB save in about 16 ms.

## Places in files

Places ([design 0048](../../../../docs/design/0048-places-in-the-engine.md)): `write_world(name)`
writes the world alone to a new file, as `saves.write_world` does, and answers with the
file's name; `read_world(file)` loads it at once, at its own size. The `saves` object
shows one folder at a time: set its `showing` to a folder's name, or to `""` for the top
one. `world_debug`'s `clear(chunks_x, chunks_y)` empties the world and gives it a new
size; `clear()` keeps the size ([design 0065](../../../../docs/design/0065-adopting-sonde-1-32.md), D2). In the sandbox, a world at the cap of 24 × 16 chunks,
written twice and read back:

```text
$ sonde --app sandbox call object_invoke '{"object":"world_debug","method":"clear","args":{"chunks_x":24,"chunks_y":16}}'
Invoked clear -> true
$ sonde --app sandbox call object_invoke '{"object":"saves","method":"write_world","args":{"name":"places/cavern"}}'
Invoked write_world -> {"bytes":18886941,"file":"places/cavern.1","ms":2342.281542}
$ sonde --app sandbox call object_invoke '{"object":"saves","method":"write_world","args":{"name":"places/cavern"}}'
Invoked write_world -> {"bytes":18886941,"file":"places/cavern.2","ms":2342.629958}
$ sonde --app sandbox call object_set '{"object":"saves","property":"showing","value":"places"}'
@0x91d211dc0 mote::Saves#saves.showing = "places"
$ sonde --app sandbox call model_read '{"object":"saves","compact":true}'
@0x91d211dc0 mote::Saves#saves: read on its thread, from its port: 2 row(s) x 5 column(s).
{
    "columnCount": 5,
    "headers": [
        "name",
        "kind",
        "time",
        "bytes",
        "info"
    ],
    "more": false,
    "rowCount": 2,
    "rows": [
        {
            "cells": [
                "places/cavern.2",
                "world",
                "2026-12-31 23:42:39",
                "18886941",
                "nil"
            ],
            "row": 0
        },
        {
            "cells": [
                "places/cavern.1",
                "world",
                "2026-12-31 23:42:36",
                "18886941",
                "nil"
            ],
            "row": 1
        }
    ]
}
$ sonde --app sandbox call object_invoke '{"object":"world_debug","method":"clear"}'
Invoked clear -> true
$ sonde --app sandbox call object_invoke '{"object":"saves","method":"read_world","args":{"file":"places/cavern.1"}}'
Invoked read_world -> true
$ sonde --app sandbox call object_invoke '{"object":"saves","method":"remove","args":{"name":"places"}}'
Invoked remove -> true
```

At 24 × 16 chunks the `dev` build takes over 2 s to write a world; the release build
takes about 100 ms, and 65 ms to read one.

## The back layer and backdrops

The back layer ([design 0042](../../../../docs/design/0042-a-background-layer.md)): `world_debug`'s
`back_at(x, y)` names the back's material and its coating, `paint_back(x0, y0, x1, y1,
material)` paints it and `coat_back(x, y, coating, amount)` coats it. On a dungeon floor
of the roguelike, dungeon 1's floor 1, about 550 ticks after the player came down, where
moss had grown from a wall onto the back:

```bash
sonde --app roguelike call object_invoke '{"object":"world_debug","method":"back_at","args":{"x":232,"y":177}}'
sonde --app roguelike call object_invoke '{"object":"world_debug","method":"coat_back","args":{"x":229,"y":171,"coating":"rust","amount":4}}'
```

```text
Invoked back_at -> "brick, moss 1"
coat_back threw: "coating" must be a coating's name
```

The `backdrops` object has a row for each backdrop, with its picture's size or SDL's
error, its scroll, texel and area; `model_read` reads them. In the showcase:

```bash
sonde --app showcase call object_inspect '{"object":"backdrops"}'
```

```text
properties:
  back_layer = true
  back_shade = 0.550000011920929
  count = 3
  loaded = 3
```

The Mote panel's "Hide what's behind" draws neither, to tell them from the front.

## Lua

Lua, through the `lua` object ([scripting.md](../../../../docs/guide/scripting.md#through-sonde)):

```bash
sonde call object_invoke '{"object":"lua","method":"run","args":["world.spawn_circle(320, 100, 10, \"sand\")"]}'
sonde call object_invoke '{"object":"lua","method":"reload"}'
sonde call event_read '{"sources":["log"]}'
```
