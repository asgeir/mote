<!-- Written by tools/skill_references.py from docs/guide/developing.md: edit that, then run it. -->

# Starting the game, stepping, and the tools for checking

Read this for starting the sandbox, the showcase or the roguelike, stepping to the same tick, and the places, move_body and watch.js, and "show me". Sections of docs/guide/developing.md.

## Starting it

In the `dev` build, `sonde start` runs the sandbox, and
`sonde start --app roguelike` the roguelike: `.sonde/config.json` names both, and they
can run side by side. Give the other commands the same `--app` (`sonde --app roguelike
call ...`); without it they go to the sandbox. Either program's port, `game-loop`, has
fourteen objects: `sim_stats`, `world_debug`, `pixel_bodies`, `characters`, `triggers`,
`effects`, `projectiles`, `light`, `sight`, `minimap`, `lua`, `sound`, `input` and `saves`, and three
more once the
window is open: `camera`, `renderer` and `backdrops`. Sonde 1.33.0 or later is needed.
`object_inspect` of each says what it holds and what its methods do, and `window_list`
what each surface shows ([design 0065](../../../../docs/design/0065-adopting-sonde-1-32.md), D1):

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
temple, with its lava ([design 0081](../../../../docs/design/0081-a-volcano-temple.md)): if the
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

## The same shot twice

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

## Tools for checking

Three things checks kept writing by hand ([design
0059](../../../../docs/design/0059-tools-for-checking-through-sonde.md)).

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

## Showing the agent a bug

"Show me" ([design 0065](../../../../docs/design/0065-adopting-sonde-1-32.md), D3 to D5): the agent
hands the user control with `app_handover`, the user does what goes wrong, and the agent
gets the steps as tool calls, to run again with `sonde run` while it fixes it. The game
draws the turn in a window of its own at the top of its window: "Your turn", with
"Recording what you do, for the agent" while it records, the agent's message, a reply and
"Hand back"; then "Agent working", with the agent's message and "Take back", until the
agent closes the turns with `"to": "close"`. "Take back" gives the user the turn again
([design 0077](../../../../docs/design/0077-adopting-sonde-1-33.md)), with "You took control back.",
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
