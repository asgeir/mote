# Developing Mote

How to build Mote, run its checks, and get a change merged. The rules a change
follows are in [AGENTS.md](../../AGENTS.md#rules); this guide says how.

- [Set up](#set-up)
- [Build and test](#build-and-test)
- [The checks and the git hooks](#the-checks-and-the-git-hooks)
- [Branches and pull requests](#branches-and-pull-requests)
- [Making a release](#making-a-release)

## Set up

You need a C++20 compiler (Apple Clang on macOS; GCC 13 or Clang 17 or later on Linux),
Python 3, `pkg-config` (vcpkg needs it to build some packages: `brew install pkgconf`,
or `apt install pkg-config`), and [mise](https://mise.jdx.dev), which installs the
versions of CMake, Ninja, clang-format, clang-tidy and gitleaks that `mise.toml` pins.

The libraries come from [vcpkg](https://vcpkg.io), in manifest mode
([design 0002](../design/0002-layout-build-and-dependencies.md)): `vcpkg.json` lists them,
and its `builtin-baseline` pins every version. Get vcpkg at that baseline with:

```bash
mise install
mise run bootstrap
```

That clones vcpkg into `.cache/vcpkg`, which CMake uses unless `VCPKG_ROOT` names
another checkout. Run `mise run bootstrap` again after the baseline changes. The first
configure of a preset builds every library, which takes a few minutes; vcpkg keeps them
in `~/.cache/vcpkg/archives`, so later configures take seconds. On Linux, SDL3 needs the
X11 and Wayland development packages; `.github/workflows/checks.yml` lists them for
Ubuntu.

**Sonde** is only in the `dev` preset, which fetches the release `src/CMakeLists.txt`
pins and builds it with Mote ([design 0060](../design/0060-getting-sonde.md)). It needs
Qt 6.8 or later from the system: on macOS `brew install qt`; on Linux, the
distribution's if it is new enough (Ubuntu 24.04's is 6.4), or Qt's own installer. The `dev` build makes the `sonde` command at `build/dev/sonde`, and mise
puts `build/dev` on `PATH`, so in a shell where mise is active `sonde` is this checkout's.
mise sets `PATH` from a hook that runs at each prompt of an interactive shell; in a
script, or an agent's tool that runs commands without a prompt, use `mise x -- sonde`.
To work on Sonde itself, point `CMAKE_PREFIX_PATH` at an install of the same version,
and the `dev` build uses it in place of the release.

Then install the git hooks:

```bash
python3 tools/check.py hooks
```

## Build and test

The engine's sources are in `src/`, one directory for each subsystem ([design
0030](../design/0030-a-structure-for-the-source-files.md)):

| Directory | What |
|---|---|
| `world/` | The grid, its materials and its tick, coatings, terrain, specks, wind, saving |
| `bodies/` | Rigid bodies, characters, the outlines of their shapes |
| `light/` | Light, sight and memory |
| `render/` | The GPU renderer, its shaders, the camera, the window |
| `scripting/` | Lua, its bindings, and what survives a reload |
| `loop/` | The game loop and `mote::Simulation` |
| `introspection/` | Sonde's objects |
| `base/` | Hashing, noise and the maths the simulation uses, which anything may use |

The first four are the simulation, which includes nothing from the others, so that it
runs without a window, Lua or Sonde; a check (`simulation includes`) holds it to that.
The simulation and the scripts use the maths of `src/base/maths.h`, never the C
library's, whose results differ from one platform to another; the check `simulation
maths` holds them to that ([design 0070](../design/0070-maths-the-same-on-every-platform.md)).
Its functions are [CORE-MATH](../../third_party/core-math/README.md)'s, in
`third_party/core-math/`, which is left unformatted and unchecked, as it came.
Inside `src/`, an include names its header's directory: `#include "world/world_impl.h"`.
The public headers stay in `include/mote/`, the tests in `tests/`, flat.

Without Qt, use the `ci` preset in place of `dev`.

```bash
cmake --preset dev                  # Debug, with Sonde, in build/dev
cmake --build --preset dev
ctest --preset dev -j8
build/dev/examples/sandbox/mote-sandbox
```

In the sandbox, the left mouse button paints the material chosen in the "Brush" panel
and the right one carves. The Box and Ball tools drop a body of the chosen solid (stone,
wood) at the pointer, and Push throws the body under it upwards. The "Mote" panel
pauses and steps the world, counts the bodies and the particles in flight, outlines the
cells each tick visits, and draws the bodies' Box2D shapes and the terrain's chains.
`mote-sandbox --frames N` quits after N frames; `--seed S` sets the world's seed.

The sandbox also runs a Lua script, `examples/sandbox/scripts/main.lua`. Hold R to rain
sand on the pointer; press B to drop a wooden cart; press P to travel between the basin
and a cavern of 24 × 16 chunks, each kept in a file of its own while the other is played
(design 0048). Edit the script and press F5: the change takes effect, and the world
stays. `--scripts DIR` runs another folder of scripts.
[scripting.md](scripting.md) describes the Lua API.

**The showcase** ([design 0032](../design/0032-a-showcase-scene.md)) is the sandbox's
second scene: `mote-sandbox --scene showcase`. In place of the basin it has nine bays in
three storeys, each set up to show one thing the engine does: water and oil, fire, burning,
acid, steam, surfaces, light, bodies and effects. Keys 1 to 9 frame a bay, `[` and `]` step
through them, 0 shows the whole scene, and Backspace builds it again; the "Showcase"
panel has the same as buttons. Its scripts are in `examples/sandbox/showcase/`, and the
sandbox's tools work in it too. A change to how something looks or moves adds a bay or
changes one, and its pull request shows the bay before and after.

The roguelike, `build/dev/examples/roguelike/mote-roguelike`, is the example game
(designs 0008 to 0014). It starts in a world ([design
0049](../design/0049-the-world-map-and-travel.md)): the first start makes one from the
seed and shows its map and settlements. Left and right choose one, and E or Space sets
out from it, with what it gives, in its street by the guild hall ([design
0050](../design/0050-settlements.md)). T to the guildmaster opens the guild's board of
jobs and its news; the road at either end of the street leads to the map. On the map,
A, D, W and S or the arrows travel a tile a step, each step taking the land's minutes on
the world's clock; E on a dungeon's or a settlement's tile goes in, and on the
mountain temple's, in purple beside a mountain, climbs it ([design
0052](../design/0052-the-mountaintop-temple.md)): from the snowy flank at its foot, up
through its halls by rising on the guild's amulet, to a shrine at the top whose one
blessing lasts the adventurer's life. Up or W at its foot goes back out. E on the lost
city's tile, in gold in the jungle, enters it at its edge ([design
0071](../design/0071-the-lost-city-in-the-jungle.md)): under the canopy and through the
ruins below, a goblin warband's, to a sanctum at the far side with a tablet and a vault.
A swing cuts its vines. Up or W at its edge goes back out. Once a game day the
world's dungeons and settlements are stepped, whether the player is there or not. Each
adventurer has a name, and the world keeps a history of what they did ([design
0051](../design/0051-history-and-the-dead.md)): the worlds screen's history button, and
the guild's records, show it, with the world's ten worthiest deeds. A dead adventurer's
remains and pack lie where they fell, and their home's guild pays to bring them back. A
run ends when the adventurer dies, or when the player retires them at a guild, "Retire
here" on its board ([design 0054](../design/0054-risk-reward-and-retiring.md)): they
settle there with a title from their reputation, the worth of their deeds, and the
guild keeps a roll of the ten best. A deed counts once a guild records it, when the
player talks to a guildmaster; one never recorded is a rumour once its adventurer is
dead. Later starts list the worlds kept, each in its own folder, and go
on where the last adventurer was. A dungeon's first level tries the player's moves and tools:
- A and D or the arrows walk, and Space, W or Up jumps, or swims up in liquid; held in
  the air, it rises on the guild's amulet while its meter lasts ([design
  0053](../design/0053-levitation.md)); Down or S dives in liquid;
- on a gamepad, the left stick walks, climbs and dives, and south or the left shoulder
  jumps; the d-pad's left and right choose the pack's slot, its up talks and its down
  turns the tome's page; north uses and east picks up;
- the mouse aims, or on a gamepad the right stick, while the left stick walks: the
  player can strike one way while getting away the other. An arrow at the hand shows the
  aim, and without either the player aims the way they face ([design
  0058](../design/0058-aiming-from-the-hands.md));
- the left mouse button or F swings the weapon wielded along the aim, a sword at the
  start (on a gamepad, the right trigger): left of the start, a door to cut through, and
  a brazier beyond it;
- the pack holds nine items, chosen with 1 to 9: it starts with a labelled potion of
  water, oil, acid and poison. E uses the chosen item (drinks a potion, reads a
  scroll, wears a weapon, armour or a cloak in place of what was worn), and G picks up
  the item nearest. Q held shows where the chosen item would fly, as an arc, and let go
  throws it from the hand along the aim (on a gamepad, the right shoulder). What is worn is out of the pack,
  and the HUD lists it ([design 0055](../design/0055-equipment.md));
- the right mouse button or C casts the tome's open page along the aim (on a gamepad, the
  left trigger), a bolt of fire at the start, if the mana bar under health holds its
  cost; X turns to the next written page. A stone tablet
  by a temple's shrine or a dungeon's amulet teaches a rune with E, and the tome is
  written at a guild or a shrine, in its window ([design 0057](../design/0057-magic.md));
- what the player touches stains them (wet, oiled, burning, acid, poisoned), and the
  HUD at the top left shows the world's clock, their health and stains; once they are
  dead, R chooses a settlement for the next adventurer, in the same world;
- Up or W under the archway where the level starts goes out to the map;
- beyond the pool of oil, the stairs: Down or S, standing under the archway, goes down
  to the dungeon. Each floor is made from the world's seed, the dungeon's number and
  the floor's depth (`--seed` changes them), with doors, fountains, items to pick up,
  and stairs down to the next. The dungeon is kept from one adventurer to the next. A
  floor is drawn deeper the greater the dungeon's threat: more monsters, worse ones,
  costlier items and more gold. The deepest floor has its amulet, guarded by a goblin
  chief: slaying the chief, and carrying the amulet out, are deeds, and the run goes
  on.
  A fountain gives so much and no more, and drains in its room's floor take its
  overflow.
  An item found there is unknown, "a murky potion", until what it does is seen. From
  floor 1 down, monsters sleep at the floors' marks: rats, goblins and, from floor 2,
  acid slimes. Seeing the player, they come after them and bite, but don't walk off a
  drop they couldn't climb back up unless the player is below; the sword, fire, acid
  and poison kill them.
  Some floors have a shop, and some a lost adventurer: T talks to them. An adventurer
  asked comes along and fights beside the player; a shopkeeper sells for gold, buys
  what is put down in its shop, and turns on a thief. M lists every creature's mind.

The game is its Lua scripts, in `examples/roguelike/scripts/`; it takes the sandbox's
options.

### Driving it through Sonde

What a check of a change reaches through Sonde: the objects, the surfaces, and the
tools for checking. Agents have it as a skill, `checking-mote`
(`.claude/skills/checking-mote/`), whose references are these sections, copied by
`tools/skill_references.py`.

#### Starting it

In the `dev` build, `sonde start` runs the sandbox, and
`sonde start --app roguelike` the roguelike: `.sonde/config.json` names both, and they
can run side by side. Give the other commands the same `--app` (`sonde --app roguelike
call ...`); without it they go to the sandbox. Either program's port, `game-loop`, has
fourteen objects: `sim_stats`, `world_debug`, `pixel_bodies`, `characters`, `triggers`,
`effects`, `projectiles`, `light`, `sight`, `minimap`, `lua`, `sound`, `input` and `saves`, and three
more once the
window is open: `camera`, `renderer` and `backdrops`. Sonde 1.33.0 or later is needed.
`object_inspect` of each says what it holds and what its methods do, and `window_list`
what each surface shows ([design 0065](../design/0065-adopting-sonde-1-32.md), D1):

```text
$ sonde --app roguelike call object_inspect '{"object":"characters"}'
...
description: the characters: a row each, with its id, where it is in cells, how it moves, its throttle (-1 to 1), whether it is on the ground, how submerged, what it touches, and its figure's animation
```

The roguelike's walkthroughs below start in dungeon 1's first level: `quick_start()`
goes there from the start, with a new adventurer from the world's first settlement:

```bash
sonde --app roguelike call object_invoke '{"object":"lua","method":"run","args":{"code":"quick_start() return game.at"}}'
```

```text
Invoked run -> "dungeon 1 floor 0"
```

`quick_temple()` does the same, then goes on to the foot of the world's temple, and
answers false if the world has none. `quick_volcano()` goes to the same temple as the fire
temple, with its lava ([design 0081](../design/0081-a-volcano-temple.md)): if the
world's temple stands on the mountain and nobody has been in it, it becomes the fire
temple in the world's map; if somebody has, it answers false. `quick_city()` goes on to the edge of the world's
lost city in the same way, and `quick_tower()` to the foot of its necromancer's tower. `quick_guild()` goes instead to the first
settlement's guild, with its window open, and answers the settlement's number.

`--start dungeon`, `--start temple`, `--start volcano`, `--start city`, `--start tower` or `--start guild` on the command
line goes to the
same places from the start, by hand or through Sonde:

```bash
sonde --app roguelike start -- --start temple
sonde --app roguelike call object_invoke '{"object":"lua","method":"run","args":{"code":"return args.start, game.at, keep.screen"}}'
```

```text
Invoked run -> "temple, temple 1, nil"
```

```bash
sonde call object_set '{"object":"sim_stats","property":"paused","value":true}'
sonde call object_invoke '{"object":"world_debug","method":"spawn_circle","args":[320,200,15,"acid"]}'
sonde call object_invoke '{"object":"sim_stats","method":"step_once"}'
sonde call object_invoke '{"object":"world_debug","method":"count_material","args":[320,200,40,"acid"]}'
sonde marks --legs tick.start,tick.grid_done --for 3
```

#### The same shot twice

The world's randomness is keyed on its seed and its tick, so a
fresh run, started paused and stepped to the same tick, draws the same picture.
`sonde start --app showcase` runs the showcase that way (`--scene showcase --paused`).
The `step` method runs many ticks in one call; in the `dev` build, keep each call to 100
ticks or fewer, or it outlasts Sonde's 5 second wait. Then frame a bay and take the shot:

```bash
sonde start --app showcase
for i in 1 2 3 4 5 6; do
  sonde --app showcase call object_invoke '{"object":"sim_stats","method":"step","args":{"ticks":100}}'
done
sonde --app showcase call object_invoke '{"object":"lua","method":"run","args":{"code":"return showcase.go(\"Fire\")"}}'
sonde --app showcase call object_invoke '{"object":"sim_stats","method":"step","args":{"ticks":1}}'
sonde --app showcase call window_screenshot '{"window":"render.scene","maxSize":1200}'
```

The tick after the camera moves draws the bay framed. Two such shots of the Fire bay,
each from a fresh start, differed in 978 pixels of 864,000, by 1 level in 255, all in the
flames: their trail fades by the frame's own time (design 0027), not by the tick.
Everything else matched. A start clears `.sonde/state/showcase/images/`, so copy a shot
out before starting again.

#### Bodies, triggers and effects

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
0080](../design/0080-temperature-and-lava.md));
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

#### Figures

Figures ([design 0043](../design/0043-animated-characters.md)): `characters`' rows show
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

#### Sound

Sound ([design 0044](../design/0044-sound.md)): the `sound` object shows whether the mix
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

#### Actions and gamepads

Input ([design 0045](../design/0045-input-as-actions.md)): the `input` object's rows are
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

#### Saves

Saves ([design 0046](../design/0046-saving-to-disk.md)): the `saves` object's `folder`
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

#### Places in files

Places ([design 0048](../design/0048-places-in-the-engine.md)): `write_world(name)`
writes the world alone to a new file, as `saves.write_world` does, and answers with the
file's name; `read_world(file)` loads it at once, at its own size. The `saves` object
shows one folder at a time: set its `showing` to a folder's name, or to `""` for the top
one. `world_debug`'s `clear(chunks_x, chunks_y)` empties the world and gives it a new
size; `clear()` keeps the size ([design 0065](../design/0065-adopting-sonde-1-32.md), D2). In the sandbox, a world at the cap of 24 × 16 chunks,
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

#### The back layer and backdrops

The back layer ([design 0042](../design/0042-a-background-layer.md)): `world_debug`'s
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

#### Lua

Lua, through the `lua` object ([scripting.md](scripting.md#through-sonde)):

```bash
sonde call object_invoke '{"object":"lua","method":"run","args":["world.spawn_circle(320, 100, 10, \"sand\")"]}'
sonde call object_invoke '{"object":"lua","method":"reload"}'
sonde call event_read '{"sources":["log"]}'
```

#### The pointer and keys

Input, as a mouse and keyboard give it ([design 0007](../design/0007-input-from-sonde.md)).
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

#### Screenshots, the camera and the look

Screenshots ([design 0019](../design/0019-the-gpu-renderer-and-the-camera.md)):
`window_screenshot` takes `window` as shown, panels and all; `world` as the whole world
at a pixel a cell, whatever the camera shows, and all of it, seen or not;
`render.cells`, the renderer's image of the cells in view, as the player knows them;
and `render.light`, its light there ([design
0020](../design/0020-light-sight-and-memory.md)), black where nothing is seen; and
`render.relief`, how the materials' relief shades that light, grey, mid-grey where flat
([design 0023](../design/0023-how-materials-look.md)); and `render.wind`, the wind there,
its direction as the hue and its speed as the brightness, full at 10 cells a second
([design 0025](../design/0025-visual-particles-and-wind.md)); and `render.temperature`,
the cells' temperatures there, blue at the ambient or below, to red at 500 °C, then
through yellow to white at 1500 ([design 0080](../design/0080-temperature-and-lava.md));
and, at the window's
resolution, `render.scene`, the picture before its last pass, untoned and clipped at
1, and `render.glow`, the glow added to it, at half the resolution ([design
0026](../design/0026-post-processing.md)); and `render.flames`, the flames' image as the
renderer keeps it, at a pixel a cell, clipped at 1 ([design
0027](../design/0027-fire-that-holds-together.md)); and `render.medium`, what covers each
cell, its colour lit and times its covering, at a pixel a cell ([design
0031](../design/0031-liquids-and-gases-drawn-as-a-medium.md)); and `render.cloud`, the
clouds as blurred, the gases' colours lit and times their coverings, at a pixel a cell
([design 0036](../design/0036-gases-drawn-as-clouds.md)). Sonde saves each in
`.sonde/state/<app>/images/`. The `camera` object shows the view and moves it, and
`renderer` names the GPU backend (`metal` on macOS, `vulkan` on Linux), how many levels
the glow has and the first that adds at this zoom, and the camera's look, whose fields
`object_set` changes at once: `exposure`, `glow`, `saturation`, `contrast`, `tint_r`,
`vignette_strength`, `memory_dim` and the others.
`model_read` of `projectiles` gives a row for each projectile in flight: its effect,
where it is, its `vx` and `vy` in cells a second, and its age; and of `light`, a row for
each light: its id, `x` and `y` (from its body's centre if it has one), `body`, colour and
radius ([design 0074](../design/0074-what-the-scripts-can-read-back.md)). In the
roguelike at the tower's foot, with a light added on the player at `y = -4` and a bolt
played at 40 cells a second, `light`'s one row was light 5 at 0.00, -4.00, and
`projectiles`' one row was effect 1 at 26.0, 917.5.
`light` and `sight` show the light and the player's sight; `sight`'s `reveal()` shows
a whole dark floor, for a screenshot, and its `wall_clarity` and `outside` can be set,
to compare how sight looks ([design
0021](../design/0021-firelight-and-the-edges-of-sight.md)). `sight`'s `follow(body)`
points the sight at a body, or at nothing for 0, as `camera`'s `follow(body)` points the
camera ([design 0061](../design/0061-pointing-the-sight-from-sonde.md)); its `following`
shows which. Following the crate by the roguelike's oil pool, body 16, the sight saw
24,664 cells, where from the player it had seen 33,465; following 0, none. An id no
body has is refused, by the camera's `follow` as by the sight's:

```text
$ sonde --app roguelike call object_invoke '{"object":"sight","method":"follow","args":{"body":99999}}'
follow threw: no body 99999
$ sonde --app roguelike call object_invoke '{"object":"camera","method":"follow","args":{"body":99999}}'
follow threw: no body 99999
```

`minimap` shows the minimap ([design 0078](../design/0078-a-minimap.md)): how it shows,
its cells a pixel, the corner's size, how remembered blocks are dimmed and greyed, and
the least luminance of an open block ([design 0079](../design/0079-a-readable-minimap.md)),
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

#### Tools for checking

Three things checks kept writing by hand ([design
0059](../design/0059-tools-for-checking-through-sonde.md)).

**The characters in view are places** on the `window` and `world` surfaces, which
`window_list` lists and the input tools aim at with `object`. Each is named `character
<id>`, its id as `characters` gives it, and the one the camera follows is also named
`camera`, so an agent can point at the player without working out where they are. A
place is the box of the character's capsule, in points on `window` and in cells on
`world`. Just after `quick_start()`, the player was body 14:

```bash
sonde --app roguelike call window_list
sonde --app roguelike call input_move '{"window":"world","object":"camera"}'
```

```text
Surfaces, which input_* aim at with "window": in logical pixels, in a space, or at a place:
'window' (thread game-loop): 1280 × 768 logical pixels, device pixel ratio 2; takes a gamepad (input_gamepad)
  places ("object"): 'character 14' (108, 542.667) 24 × 64, 'camera' (108, 542.667) 24 × 64
...
Moved at 'camera', at (30, 335.667) in surface 'world': 1 events over 1 pumps of its thread. The application took each. Sonde can't see where in the application an event went: check its effect in the surface's port objects.
```

**`world_debug`'s `move_body(id, x, y)`** moves a body or a character, as
`world.move_body` does: its centre of mass to (x, y), or the nearest place where it
fits, at once, and stopped. It keeps its id, so the sight and the camera still follow
it.

**`tools/sonde/watch.js`** steps the world and prints what a Lua expression gives every
few ticks, in one `sonde run`: `sonde run tools/sonde/watch.js TICKS EVERY 'LUA'`. It
leaves the world paused. The player, moved into the air and watched as they fell:

```bash
sonde --app roguelike call object_invoke '{"object":"world_debug","method":"move_body","args":{"id":14,"x":90,"y":300}}'
sonde --app roguelike run tools/sonde/watch.js 60 15 'string.format("%.1f %.1f", world.character(game.player).x, world.character(game.player).y)'
```

```text
Invoked move_body -> true
tick 253: 90.0 306.1
tick 268: 90.0 317.8
tick 283: 89.5 319.4
tick 298: 89.5 319.4
```

A script reads a method's value as `object_invoke({...}).value`, as `watch.js` does.

**`"timed": true`** on `object_invoke` says how long the method ran in the game, without
`sonde`'s own start or the wait for the game's thread:

```bash
sonde --app roguelike call object_invoke '{"object":"lua","method":"run","args":{"code":"return worlds ~= nil"},"timed":true}'
sonde --app roguelike call object_invoke '{"object":"sim_stats","method":"step","args":{"ticks":60},"timed":true}'
```

```text
Invoked run -> "false" in 0.1 ms
Invoked step -> 358 in 798.5 ms
```

#### Showing the agent a bug

"Show me" ([design 0065](../design/0065-adopting-sonde-1-32.md), D3 to D5): the agent
hands the user control with `app_handover`, the user does what goes wrong, and the agent
gets the steps as tool calls, to run again with `sonde run` while it fixes it. The game
draws the turn in a window of its own at the top of its window: "Your turn", with
"Recording what you do, for the agent" while it records, the agent's message, a reply and
"Hand back"; then "Agent working", with the agent's message and "Take back", until the
agent closes the turns with `"to": "close"`. "Take back" gives the user the turn again
([design 0077](../design/0077-adopting-sonde-1-33.md)), with "You took control back.",
and the agent's tools say when they took it. Clicking the window doesn't take the game's
keys, nor reach the game; only typing a reply takes the keys. While it is the user's turn, the tools that act on the game
are refused. What the user does to the hand-over window itself isn't recorded.

```bash
sonde --app roguelike call app_handover '{"to":"show","message":"Hold Right or D for about a second, then click Hand back. Then press Right again."}'
sonde --app roguelike call event_read '{"sources":["handover"]}'
```

The user held Right for about a second and handed back. The event's message:

```text
The user handed control to the agent, and showed you 2 step(s):
  input_keys({"hold":true,"keys":"Right","window":"window"})
  // held 1280 ms
  input_keys({"keys":"Right","release":true,"window":"window"})
```

The steps, as a script for `sonde run`, walked the player again, from x 177.8 to 238.1:

```js
input_keys({ hold: true, keys: "Right", window: "window" });
sleep(1280);  // held while recording
input_keys({ keys: "Right", release: true, window: "window" });
```

The pointer is recorded on `window`, in points, and a click on a character names it, as
`input_click` aims at it. A recording holds input only: run it from the state it was
made in, such as after `quick_start()`.

### Tests, benchmarks and presets

**The tests** use the public API only, as a game would. `mote-tests` tests the engine;
it runs scripts through `mote::Simulation`, a world and its scripts without a window.
`roguelike-tests` tests the roguelike's player, tools, floors and world through its own
scripts, keys and pointer, in a `Simulation` too. `mote-gpu-tests` tests the renderer on
a GPU device with no window: Metal on macOS, Vulkan on Linux. Without a GPU, Mesa's
lavapipe gives Vulkan on the CPU (`mesa-vulkan-drivers` on Ubuntu), as in CI.
`mote-file-tests` breaks one thing at a time in a whole save or world's file, past the
public API, and checks that reading it refuses it ([design
0069](../design/0069-how-far-a-save-file-is-trusted.md)). `ctest` runs them all, and
reads each file of the fuzz corpus (below).

**The same world on every platform.** The test "one scene of everything ticks to the same
world on every platform", in `tests/test_maths.cpp`, runs a scene of every material,
bodies, a character, effects, light and a script for 600 ticks, and compares a hash of
what it leaves with the value written in the test. CI runs it on Linux and on macOS, so
a difference between the two fails there. A change that changes the simulation on
purpose changes the hash: the test prints the new value, to write in its place. One that
shouldn't, and does, is a bug. To see it on Linux from a Mac, build `ci` in Docker, as
CI's Ubuntu does.

**The chaos test** ([design 0073](../design/0073-a-chaos-test-of-the-lua-api.md)) calls
every function and method a script can reach the way nobody means to: 20 seeds of 500
calls on one world, each argument right, or with a chance of 1 in 4 wrong (the wrong
type, nil, NaN, a huge number, a name nobody defined, a table missing a field). After
each call it checks that the call returned or raised a Lua error that names the
function, that the world steps a tick with no error, and that bodies, light, wind and
the camera are finite; now and then, that the cells add up; and at the end, that a saved
world reads back the same. It also checks that each function was called rightly at
least once, so that a wrong entry doesn't test only its argument checks. The runner is
`tests/chaos/main.lua`, and `tests/chaos/api.lua` lists what each function takes.

- **A new binding needs an entry in `api.lua`:** the test "the chaos test's list has an
  entry for every function a script can reach, and no other" fails until it has one.
  The file's top says what an entry holds.
- **A failure is cut down** to the fewest calls that still fail the same way, and printed
  as Lua, to run after `chaos.setup(seed)`. On the engine before the test's fixes, the
  first seed gave:

  ```text
  seed 1, call 1: invariant 3: an error names the function
  stack index 1, expected userdata, received number: value is not a valid
  userdata (bad argument into 'void(mote::Sight &)')
  -- 1 calls, after chaos.setup(1), cut down:
  return sight.forget((0/0))
  ```

- **A crash** ends the process, so the test writes each call to a file before it makes
  it, and says where. `mote-tests --cut FILE` cuts that file down, running each try in a
  process of its own, and writes what is left to `FILE.cut`; `mote-tests --replay FILE`
  runs a file's calls, and cuts them down if they fail.
- **What it found is kept** in `tests/chaos/kept/`, a file of calls for each, with the
  date and what it found; the test "the calls the chaos test once failed on, kept, pass"
  runs them all. Keep the calls, not the seed: a seed's calls change whenever `api.lua`
  does.
- **Longer runs:** `mote-tests "every function*" --chaos-seeds 1000` runs 1,000 seeds
  more, from 21 (`--chaos-from` to start elsewhere). With the `fuzz` preset's
  AddressSanitizer build (Fuzzing, below), it also finds memory errors that don't
  crash: `ASAN_OPTIONS=detect_leaks=0 build/fuzz/tests/mote-tests "[chaos]"`.

**The benchmarks** are left out of `ctest`: the grid's tick, and 100 bodies falling into a
pool. Run them on the `release` build:
`build/release/tests/mote-tests "[benchmark]"`.

The presets are `dev` (Debug, with Sonde), `ci` (Debug at `-O1`, without Sonde: what
the git hooks and CI build) and `release`. Each builds in `build/<preset>`. Warnings are
errors in all of them. `ci` keeps Debug's assertions but optimises a little, which runs
the tests about eight times faster; debug with `dev`, which is at `-O0` ([design
0029](../design/0029-faster-ci.md), D1). The hooks configure `build/ci` again when
`CMakePresets.json` changes.

**Fuzzing** (design 0069, D4). A save or a world's file is trusted for nothing that could
harm the game: reading one either refuses it, with a message, or gives a world that
loads and ticks. `tests/fuzz/read_save.cpp` is a libFuzzer target that tries that on
any bytes. `ctest` runs it over each file in `tests/fuzz/corpus/`, on every platform. To
fuzz, use the `fuzz` preset, with a clang that has libFuzzer: Xcode's clang has
AddressSanitizer but not libFuzzer, so on macOS use Homebrew's LLVM.

```bash
CC=/opt/homebrew/opt/llvm/bin/clang CXX=/opt/homebrew/opt/llvm/bin/clang++ cmake --preset fuzz
cmake --build --preset fuzz
build/fuzz/tests/mote-fuzz-read-save -max_total_time=300 /tmp/found tests/fuzz/corpus
```

The first configure builds the dependencies again with that compiler. A fuzz build
reads on past a section whose CRC doesn't match, or nearly every change the fuzzer
makes would be refused there; the replay in `ctest` mends the CRCs of each file first. libFuzzer writes
what it finds to the first folder, `/tmp/found` here. A crash is saved as a
`crash-…` file: fix the cause, and copy the file into `tests/fuzz/corpus/`, so it stays
a test. `build/dev/tests/mote-file-tests` with `MOTE_FUZZ_CORPUS=<folder>` writes every
file its tests make into that folder, whole and broken, as seeds.

## The checks and the git hooks

`tools/check.py` runs every check, for the git hooks, for CI and by hand. The project's
own steps (formatting, the build, the tests, the linters) are in `tools/checks.toml`.
`python3 tools/check.py list` shows them, and the stages they run in.

**clang-tidy** runs in pre-push, with the checks `.clang-tidy` lists, and makes every
finding an error. The file says why each check it leaves out is left out. When a finding
is wrong for one line, put `// NOLINTNEXTLINE(check-name)` above it, with a comment
saying why. It runs through `tools/tidy_cache.py`, which skips a file it found clean if
nothing that goes into it has changed: the file, the headers it includes, its compile
command, `.clang-tidy` or clang-tidy itself. The cache is in `.cache/clang-tidy/`;
delete it to check every file again. To run it alone after a build:

```bash
python3 tools/check.py run clang-tidy
```

- **pre-commit** runs the steps the staged files call for: formatting for the files
  being committed, and the build and fast tests when code is staged. A
  documentation-only commit takes seconds. It also refuses a commit on `main`, and
  checks links and design documents when they are staged.
- **pre-push** runs every pre-push step on every file, and the built-in checks: links,
  design documents, and that a branch changing code changes the changelog. CI runs
  `python3 tools/check.py pre-push` too, so a push that passes its hook passes CI's
  checks on the same platform. On a branch that changes nothing under `code_paths` since
  it left `main`, the `when_code` steps (configure, build, tests, clang-tidy) are left
  out, and CI skips installing the build tools; `python3 tools/check.py changes` says
  which it is. On `main` everything runs. There (where `CI=true`), the changelog check fails
  when it has no default branch to compare with, rather than skipping itself.
- **The built-in checks** are in `tools/workflow_checks.py`, which is the same in every
  project that uses this workflow. Change it in the project-workflow plugin, and copy
  it here, so that a fix reaches every project.
- **A tree that passed at a commit isn't tested again at the push.** When the pre-commit
  steps marked `tested_tree` pass and nothing is left unstaged, the tree is recorded. A
  push of the same tree, or of one that differs only outside `code_paths` (a
  documentation commit after a tested one), skips those steps.
- **At a commit, the file checks see what is staged.** A step with a `fix` command, such
  as formatting, first fixes the staged files whose working copy is what is staged, and
  stages the result: a new file needn't be formatted by hand first. A file with unstaged
  changes isn't fixed, since that would commit them. The step checks it through its
  `stdin` command, given the staged content; a step without one fails for such a file and
  says so: stage it, or set the rest aside with `git stash --keep-index`.
- **Builds and tests see the working tree.** Unstaged changes are part of what they
  check; the hook says when there are any. Stashing them for the hook instead would risk
  losing work when the stash fails to apply.
- **Every step has a timeout,** 600 s unless `step_timeout` or the step's `timeout` says
  otherwise. A step that runs over fails, and is ended with everything it started, as it
  is on Ctrl-C; so is anything a step leaves running when it finishes.
- **Skip the hooks once** with `git commit --no-verify` or `git push --no-verify`, for
  a work-in-progress commit on your own branch. CI runs the checks anyway.
- **Your Mac vouches for macOS** ([design 0004](../design/0004-macos-checks-from-the-developers-mac.md)).
  A pull request's macOS check is the commit status `macos-local`, not a hosted job:
  hosted macOS runners can take hours to come. When the pre-push hook passes on a Mac,
  it posts `macos-local` to each pushed commit whose tree is the one it checked, with
  nothing left uncommitted. A process in the background posts it once GitHub has the
  commit, through `gh`, which needs to be signed in with write access to the repository.
  - `python3 tools/check.py vouch-log` shows what it posted, or why it didn't.
  - After a push with `--no-verify`, or one from Linux, `python3 tools/check.py vouch`
    on a Mac runs the checks and posts for `HEAD`.
  - **Only commits pushed from a Mac get the status.** A commit GitHub makes itself has
    none, and branch protection then blocks the pull request, with nothing failed to show
    why: "Update branch" on a pull request, a merge made in its conflict editor, and a
    suggestion committed from a review. To bring a branch up to date with `main`, merge
    `main` into it on your Mac and push: the hook checks the merge and vouches for it. If
    GitHub made the commit already, check the branch out at that commit and run
    `python3 tools/check.py vouch`.
  - The hosted macOS job runs on `main` every Monday, so a clean machine checks what your
    Mac vouched for, within a week ([design 0029](../design/0029-faster-ci.md), D5). It
    no longer runs after each merge, where it often found no runner. To run it on a
    pull request's branch, use "Run workflow" on the "checks" workflow in GitHub's
    Actions tab.

Run one step with `python3 tools/check.py run NAME`, such as `run "fix format"`. It
runs on the files git tracks, and names the untracked ones it leaves out; `run NAME
--untracked` takes them too.

### The fields of checks.toml

```toml
[project]
default_branch = "main"  # the branch nobody commits on directly
code_paths = ["src/"]           # prefixes whose changes need the build, tests and a changelog entry
design_dir = "docs/design"      # the numbered design documents
changelog = "CHANGELOG.md"
cache_key_files = []            # files whose change makes earlier results stale
step_timeout = 600              # seconds a step may run

[builtin]                       # the stages of the built-in checks; [] runs one only by hand
branch = ["pre-commit"]
links = ["pre-commit", "pre-push"]
design = ["pre-commit", "pre-push"]
changelog = ["pre-push"]

[[step]]
name = "format"                 # its name in the output and in `check.py run`
run = "formatter --check {files}"   # a shell command; {files} becomes the files it applies to
stdin = "formatter --check --stdin-name {file} -"  # the same, on one file's staged content
fix = "formatter {files}"       # at a commit, fixes the wholly staged files first, and stages them
files = ["*.ext"]               # at a commit, the step runs only if a staged file matches
stages = ["pre-commit", "pre-push"] # or [] for a step run only by hand
when_code = false               # at a commit, run only if a file under code_paths is staged;
                                # at a push, only if the branch changes one
tested_tree = false             # skip at the push when it passed at a commit of this tree
keep_going = true               # a failure doesn't stop the steps after it
env = {}                        # environment variables for the step
keep_git_env = false            # keep git's hook variables, for a step that reads the index
timeout = 600                   # seconds, instead of step_timeout
```

Keep pre-commit under a minute. A check that is slow, or needs something not everyone
has (a container, a sanitizer build), goes in pre-push, or in a step run by hand and
named in [reviewing.md](reviewing.md#step-1-run-the-checks) for the changes that need
it.

### Adding a check

When a rule can be checked by a program, add it as a step rather than relying on review,
and say so after the rule in [AGENTS.md](../../AGENTS.md#rules). A check that fails says
what is wrong and how to fix it.

## Branches and pull requests

- Work on a branch; `main` is protected, and changes reach it only through a
  pull request whose checks pass.
- Open the pull request at the branch's first push, so CI and reviews see it.
- Merge with "Rebase and merge", or "Squash and merge" when the branch has merge commits
  in it.
- **CI keeps three caches,** all saved by the pushes to `main` and read by pull requests,
  which save none: vcpkg's built libraries, ccache's compiled objects, and the files
  clang-tidy found clean. A pull request is checked against what `main` last built, so
  its first run after a big merge is the slowest ([design
  0029](../design/0029-faster-ci.md)).

## Making a release

Releases are made from `main`, once its CI passes.

1. **Choose the version** from the changelog's "Unreleased" section: only fixes make a
   patch release; new features a minor one; anything that breaks
   [the stability rule](../../AGENTS.md#rules) a major one.
2. **Review every change since the last minor release,** for a minor or major release:
   bugs, races, lifetimes, not style. Fix what it finds, or list it under "Known
   issues".
3. **Check the file format.** If what a save or a world's file holds, or its layout,
   changed since the last release, raise `save_format` in
   `src/scripting/save_file.h`, once for the release. A file from the last release is
   then refused with a message naming both versions, rather than read wrongly. Files
   written between releases carry no such promise: the format may change under them
   without it.
4. **Make the release commit,** "Release X.Y.Z", on a branch: the version wherever it is
   kept (`CMakeLists.txt` and `vcpkg.json`), and the changelog's "Unreleased" heading
   changed to "X.Y.Z (date)" with a new, empty "Unreleased" above it. Begin the section
   with a short summary of the release, and end it with "Known issues": the open entries
   of [rough-edges.md](../rough-edges.md).
5. **Merge it, then tag it.** Merge its pull request once its checks pass, then tag the
   commit it made on `main` `vX.Y.Z`, annotated, and push only the tag.
6. **Publish the release** on the forge, with the changelog's section as its notes.


