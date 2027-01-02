---
name: checking-mote
description: Check a change to Mote or the roguelike through Sonde. It says what each of Mote's Sonde objects, surfaces and methods gives, and which scripts are in tools/sonde. Load it before the first Sonde call or Lua probe of a check, and before writing a probe a second time, because what you are about to write may already be a tool.
---

# Checking Mote through Sonde

AGENTS.md says to check a change by using it: run the game or a sandbox scene, and drive
it through Sonde. This is what is there to do that with. Sonde's own skill, `sonde`, covers
Sonde's tools in general; this one covers what Mote adds. Design 0059 says why it exists.

## Starting

- `mise x -- sonde --app roguelike start`, or `--app sandbox` or `--app showcase`. In a
  shell without mise's prompt hook, such as an agent's, `sonde` is `mise x -- sonde`: the
  `dev` build makes it at `build/dev/sonde`.
- `SDL_AUDIO_DRIVER=dummy` before it keeps the game silent; the `sound` object still
  shows what plays.
- In the roguelike, `quick_start()` through `lua.run` goes to dungeon 1's first level with
  a new adventurer, and gives the player's id with `return game.player`. Or start there:
  `sonde --app roguelike start -- --start dungeon` (or `temple`, `volcano`, `city`, `tower`, or `guild`).
- `quick_temple()` goes to the temple's foot, `quick_volcano()` to the fire temple's, for
  lava (it makes the world's temple the fire temple if nobody has been in it), `quick_city()`
  to the lost city's edge,
  `quick_tower()` to the necromancer's tower's foot, and
  `quick_guild()` to the first settlement's guild with its window open.
- A run through Sonde keeps its saves in `build/dev/saves/<app>`, never the player's own,
  and every run shares it. For a run of its own, pass a fresh folder:
  `sonde --app roguelike start -- --saves DIR`.

## What is wanted, and what gives it

| Wanted | Use |
|---|---|
| Where a character is, how it moves, what it touches, its animation | `model_read` of `characters` |
| Where a body is, its mass, whether it is awake | `model_read` of `pixel_bodies` |
| A cell's material, coating, back, wind, temperature | `world_debug`: `material_at`, `coating_at`, `back_at`, `wind_at`, `temperature_at` |
| How much of a material is near | `world_debug.count_material` |
| The tick, the bodies awake, the specks, the particles, the cells heat is moving in | `object_inspect` of `sim_stats` |
| Pause, or step N ticks | `sim_stats`: `paused`, `step_once`, `step` (it pauses) |
| Step and watch a value | `sonde run tools/sonde/watch.js TICKS EVERY 'LUA'` |
| Any value the scripts know | `lua`: `run` with `return ...` |
| Make a body, push one | `world_debug`: `spawn_box`, `spawn_ball`, `push_body` |
| Move a body or the player | `world_debug.move_body`, or `world.move_body` in Lua |
| Press or push a game action for some ticks | `input`: `press(action, ticks)`, `push(action, value, ticks)` |
| A gamepad | `input_gamepad` on the `window` surface |
| Point or click at a cell | `input_move`, `input_click` on `world`, in cells |
| Point at the player | `input_move` with `"object": "camera"` |
| Click a panel's button | `input_click` on `window`, in points |
| What is on screen, and its places | `window_list` |
| A screenshot | `window_screenshot` of `window`; `world` for the whole world |
| A close look at part of it | `window_screenshot` with `x`, `y`, `width`, `height`, or `object` and `margin` |
| How long a method ran in the game | `object_invoke` with `"timed": true` |
| What an object holds, what a method does, what a surface's pixel is | `object_inspect`'s `description`, `window_list` |
| The user shows a bug, as steps to run again | `app_handover` with `"to": "show"`, then `event_read` of `handover` |
| A pass of the renderer | `window_screenshot` of `render.cells`, `render.light`, `render.scene`, `render.glow`, `render.flames`, `render.medium`, `render.cloud`, `render.relief`, `render.wind` or `render.temperature` |
| The view and its look | `camera`, `renderer` |
| What is lit and what the player sees | `light`, `sight` (`sight:reveal()` lights a floor for a shot) |
| The minimap, and its picture | `minimap`; `window_screenshot` of `render.minimap`, a pixel a block |
| See from another body, or look elsewhere | `sight.follow(body)` and `camera.follow(body)`; 0 for none |
| Triggers and effects | `triggers`, `effects` |
| Where a projectile is, how fast it goes | `model_read` of `projectiles`; `world.projectiles(effect)` in Lua |
| Where a light is | `model_read` of `light`; `world.light(id)` and `world.lights()` in Lua |
| Sound | `sound` |
| Saves and worlds in files | `saves` |
| The backdrops | `backdrops` |
| The scripts' log, after a reload | `event_read` with `"sources":["log"]`; `lua.reload` |

## Traps

- **`world` counts in cells, `window` in points.** Aim at a cell on `world`; don't work
  out its pixel on `window`. A cell out of the camera's view is refused: move the camera.
- **`sim_stats.step` pauses the world,** and stays paused. Set `paused` to false to let it
  run.
- **`input.press` needs `ticks`,** and holds the action down for that many.
- **A reload fails if `keep` holds a function:** it keeps only nil, booleans, numbers,
  strings and tables.
- **A character made anew has a new id.** `sight.follow` and `camera.follow` still name the
  old one, and screenshots show nothing. Move the player with `move_body` instead, which
  keeps the id. If one is made anew, point both at it again: the `sight` and `camera`
  objects' `follow(body)`.
- **In a script, read a method's value as `object_invoke({...}).value`,** not from its
  text, as `tools/sonde/watch.js` does.
- **A screenshot is one moment.** What changes over ticks wants `watch.js` or rows read
  after each step.

## When a probe repeats

A probe written a third time is a candidate for a tool (AGENTS.md). Check this table
first, then `window_list` and `object_inspect` of the objects. If it is missing, propose
it to the maintainer: a method or object of Mote's, a script in `tools/sonde/`, or a
Sonde rough edge in `docs/rough-edges.md` if it is Sonde's to do.

## References

Sections of `docs/guide/developing.md`, copied by `tools/skill_references.py`. Read one
only when you need what it says:

- `references/starting.md`: starting each app, stepping to the same tick, the tools for
  checking, and "show me", with real output.
- `references/objects.md`: each object's rows and methods, with real output.
- `references/input-and-screenshots.md`: the pointer and keys on the surfaces, and every
  screenshot surface.
