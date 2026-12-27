# Scripting in Lua

A Mote game can put its content in Lua: what items do, what happens on a key press, what
spawns where. The engine runs the scripts with LuaJIT, and reloads them while the game
runs. [Design 0006](../design/0006-scripting.md) says why it works this way.

- [Where scripts live](#where-scripts-live)
- [The hooks](#the-hooks)
- [The world table](#the-world-table)
- [What scripts can use](#what-scripts-can-use)
- [Keeping the world deterministic](#keeping-the-world-deterministic)
- [Reloading](#reloading)
- [Errors](#errors)
- [Through Sonde](#through-sonde)

## Where scripts live

A game names its scripts' folder in `RunConfig::scripts`. The engine runs `main.lua`
from it first. `require("items.potions")` runs `items/potions.lua` from the same
folder, once, and returns what it returns.

The sandbox runs its scripts from the source tree, `examples/sandbox/scripts/`, so an
edit takes effect at the next F5 without a build. `mote-sandbox --scripts DIR` runs
another folder.

## The hooks

The scripts may define these global functions. The engine calls each one, if it exists,
on the loop's thread:

| Hook | When |
|------|------|
| `on_start()` | Once, when the scripts first load, before the game's `on_start` |
| `on_tick()` | After each tick of the world, before the game's `on_tick` |
| `on_event(e)` | For each input event, before the game's `on_event`. `e.type` is `"mouse_down"`, `"mouse_up"`, `"mouse_move"`, `"key_down"` or `"key_up"`; `e.x` and `e.y` are in cells, `e.button` is 1, 2 or 3, and `e.key` is the key's name, as SDL gives it (`"R"`, `"Space"`) |
| `on_reload()` | After a reload, in place of `on_start` |

The engine looks each hook up by name every time it calls it. After a reload, the new
functions run.

## The world table

Materials are named, as in `standard_materials()`: `"sand"`, `"water"`, `"wood"`. Positions are
cells, from the top left; y grows downwards.

| Function | What it does |
|----------|--------------|
| `world.width()`, `world.height()` | The world's size, in cells |
| `world.tick()`, `world.seed()` | The tick, and the world's seed |
| `world.material_at(x, y)` | The material's name there: `"air"` outside the world |
| `world.count(x, y, radius, material)` | Cells of the material within the radius |
| `world.spawn_circle(x, y, radius, material)` | Fills a circle |
| `world.carve_circle(x, y, radius)` | Fills a circle with air, cutting bodies too |
| `world.fill_rect(x0, y0, x1, y1, material)` | Fills a rectangle, corners included |
| `world.spawn_box(x, y, width, height, material)` | A rigid body; returns its id, or 0 |
| `world.spawn_ball(x, y, radius, material)` | A round body; returns its id, or 0 |
| `world.spawn_body(x, y, rows, legend)` | A body drawn in rows, its top left at (x, y); returns its id, or 0 |
| `world.body_at(x, y)` | The id of the body there, or 0 |
| `world.body(id)` | A table: `x`, `y`, `angle`, `vx`, `vy`, `spin`, `cells`, `mass`, `awake`; or nil once the body is gone |
| `world.push_body(id, ix, iy)` | An impulse; false if the body is gone |

A body's materials must be solid (stone, wood). In `spawn_body`, each character of the
rows is a cell. The legend names the material of each character, and a space is air:

```lua
world.spawn_body(100, 40, { "##########", "#        #", "##########",
                            " ##    ## ", " ##    ## " }, { ["#"] = "wood" })
```

## What scripts can use

Scripts get `base`, `math`, `string`, `table`, `bit` and `coroutine`, and two more
functions:
- `require`, as above;
- `sorted_pairs(t)`, below.

`print` writes to standard output and to Sonde's log.

Left out, so that a script can't reach files, memory or the clock:
- the libraries `io`, `os`, `ffi`, `jit`, `debug` and `package`;
- the functions `dofile`, `loadfile` and `collectgarbage`.

`load` and `loadstring` take Lua's text only, not compiled bytecode.

LuaJIT is Lua 5.1: there is no `//` operator, so use `math.floor(a / b)`.

## Keeping the world deterministic

The same seed and the same input give the same world. Scripts keep that if they follow
two rules:

- **Use `math.random`.** It is seeded from the world's seed, and `math.randomseed` is
  gone.
- **Don't let `pairs()` order matter.** LuaJIT visits a table's keys in an order that
  changes from one run to the next. Where the order changes the world, use
  `sorted_pairs(t)`: numbers in order, then strings in order. Use `ipairs` for arrays.

The test "worlds run by the same scripts, each with a new state, stay the same" catches
a script that breaks the second rule. With `pairs` in place of `sorted_pairs`, it failed
three runs out of three.

## Reloading

F5, the "Reload scripts" button in the engine's panel, or Sonde's `lua.reload` reloads
the scripts:
- A reload builds a new Lua state and runs `main.lua` in it, then calls `on_reload()`,
  or `on_start()` if there is none.
- The world is untouched. Whatever the scripts kept in their own variables starts
  afresh.
- If the new scripts fail to load, the old ones keep running, and the error is
  reported.

## Errors

An error in a script never stops the game.
- Each error is printed to standard error, with a traceback, and logged to Sonde's log
  in the category `lua`.
- The panel shows the last error and counts them.
- A hook that fails runs again at the next tick. The same error every tick is counted,
  but printed once.

The world's functions check their arguments, and name the function and the argument
when one is wrong, as in `world.spawn_circle: no material "snad"`.

## Through Sonde

In the `dev` build, Sonde's `lua` object shows:
- `folder`;
- `loaded`, whether scripts are running;
- `reloads`;
- `errors`, the count;
- `last_error`.

Its `reload()` reloads the scripts, and fails with the error if they don't load. Its
`run(code)` runs Lua in the game's state, between ticks, and returns the results as
text:

```bash
sonde call object_invoke '{"object":"lua","method":"run","args":["world.tick(), world.width(), world.height()"]}'
```

```text
Invoked run -> "1010, 640, 384"
```

`run` sees what the scripts see, the hooks included, so it can play an event to them:

```bash
sonde call object_invoke '{"object":"lua","method":"run","args":["on_event({type=\"key_down\", x=0, y=0, button=0, key=\"B\"}); local id = world.body_at(316, 56); local b = world.body(id); return id, b and b.cells"]}'
```

```text
Invoked run -> "2, 30"
```

An error comes back as the call's failure:

```text
run threw: world.spawn_circle: no material "snad"
stack traceback:
	[C]: in function 'world.spawn_circle'
```

Script errors and `print` go to Sonde's log: `sonde call event_read '{"sources":["log"]}'`.
The mark `tick.scripts_done` follows `on_tick`, so
`sonde marks --legs tick.stamp_done,tick.scripts_done --for 5` times the scripts. In the
sandbox, with sand raining from its script, `on_tick` took 21 µs a tick at p50.
