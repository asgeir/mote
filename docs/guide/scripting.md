# Scripting in Lua

A Mote game can put its content in Lua: what items do, what happens on a key press, what
spawns where. The engine runs the scripts with LuaJIT, and reloads them while the game
runs. [Design 0006](../design/0006-scripting.md) says why it works this way.

- [Where scripts live](#where-scripts-live)
- [The game's settings](#the-games-settings)
- [The hooks](#the-hooks)
- [The world table](#the-world-table)
- [Characters](#characters)
- [Impacts, breaking and cutting](#impacts-breaking-and-cutting)
- [The ui table](#the-ui-table)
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

## The game's settings

A game's C++ hands its scripts settings in `RunConfig::args`, named strings, from its
own command line ([design 0066](../design/0066-settings-for-scripts-and-a-per-frame-hook.md)).
The scripts read them in the global table `args`:
- It is there before `main.lua` runs, so a module can read it as it loads.
- Each value is a string; a name the game didn't set is nil.
- It is made afresh at each reload, so what a script changes in it lasts until then.

The roguelike's `--start dungeon|temple|city|guild` is `args.start`, and its `on_start` goes
straight there. The sandbox's `--scene basin|showcase` is `args.scene`. A test sets them
with `Simulation::set_args`, before `start()`.

## The hooks

The scripts may define these global functions. The engine calls each one, if it exists,
on the loop's thread:

| Hook | When |
|------|------|
| `on_start()` | Once, when the scripts first load, before the game's `on_start` |
| `on_tick()` | After each tick of the world, before the game's `on_tick` |
| `on_event(e)` | For each input event, before the game's `on_event`. `e.type` is `"mouse_down"`, `"mouse_up"`, `"mouse_move"`, `"key_down"` or `"key_up"`; `e.x` and `e.y` are in cells, `e.button` is 1, 2 or 3, and `e.key` is the key's name, as SDL gives it (`"R"`, `"Space"`). A press that a panel takes doesn't come; a release always does. For what the player does, read [actions](#input) in `on_tick` instead |
| `on_hit(e)` | For each impact of a watched body in the last tick, after the tick and before `on_tick` (design 0009). `e.body` is the watched body, `e.other` the body it hit or 0 for the terrain, `e.x` and `e.y` where, and `e.speed` how fast, in cells a second |
| `on_trigger(e)` | For each change in a trigger volume in the last tick, after `on_hit` and before `on_tick` (design 0039). `e.trigger` is the trigger, and `e.type` is `"enter"`, `"leave"`, `"filled"` or `"emptied"`; `e.body` is the body that entered or left, and `e.count` the count that filled or emptied it |
| `on_animation(e)` | For each frame with an event that a character's animation showed in the last tick, and each `once` animation that ended, after `on_effect` and before `on_tick` (design 0043). `e.type` is `"event"` or `"end"`; `e.body` is the character, `e.animation` the animation's name, and an event has `e.event`, its name |
| `on_body_gone(e)` | For each body that went since the last tick's hooks, last of the events, after `on_animation` and before `on_tick` (design 0076). `e.body` is its id, and `e.why` is `"lost"` (it lost cells, burnt, dissolved or cut, until no piece was big enough to be a body), `"left"` (it left the world), `"removed"` (`world.remove_body`) or `"shattered"` (`world.shatter_body`); `e.x` and `e.y` are where its centre of mass was last. A body the scripts took is reported after the next tick's step, and the bodies a clear or a load takes aren't reported |
| `on_effect(e)` | For each thing an effect did in the last tick that the scripts hear of, after `on_trigger` and before `on_tick` (design 0040). `e.type` is `"hit"`, `"signal"` or `"end"`; `e.effect` is the effect's id, `e.name` its name, and `e.x` and `e.y` where, and `e.by` the body that played it, as `world.play`'s `by`, or 0 (design 0062). A hit has `e.body`, the body it hit or 0, and `e.material`, the material's name; a signal has `e.signal`, its name |
| `on_ui()` | Each frame, while Dear ImGui draws, before the game's `on_ui`: the only place the `ui` table works. Not called without a window |
| `on_reload()` | After a reload, in place of `on_start` |
| `on_load(name)` | After a save is read, in place of `on_start`, with the save's name; `on_reload()` if there is none (design 0046) |
| `on_quit()` | Once, before the window closes, when the player closes it or the run reaches its last frame. The settings are written after it (design 0046) |

The engine looks each hook up by name every time it calls it. After a reload, the new
functions run.

The game's C++ has one hook more, `Game::on_frame(world, seconds)`: once a frame, after
the input and before the ticks, paused or not. Scripts have no twin of it, since a
frame's time is a clock, and what changes once a frame isn't the same from run to run
(design 0066, D5). Use `on_tick` for the world and `on_ui` for windows.

## The world table

Materials are named, as in `standard_materials()`: `"sand"`, `"water"`, `"wood"`. Positions are
cells, from the top left; y grows downwards.

| Function | What it does |
|----------|--------------|
| `world.width()`, `world.height()` | The world's size, in cells |
| `world.chunks_x()`, `world.chunks_y()` | The world's size, in chunks of 64 × 64 cells |
| `world.tick()`, `world.seed()` | The tick, and the world's seed |
| `world.material_at(x, y)` | The material's name there: `"air"` outside the world. A body's or character's cell gives its material, as the grid holds it; `world.body_at` says whether it is one |
| `world.state_at(x, y)` | Whether the material there is `"solid"`, `"powder"`, `"liquid"` or `"gas"`: `"gas"` outside the world, as air is ([design 0058](../design/0058-aiming-from-the-hands.md)) |
| `world.gravity()` | Gravity, in cells a second each second (98): what pulls bodies, characters, cells in flight and specks, for working out where a throw lands |
| `world.count(x, y, radius, material [, options])` | Cells of the material within the radius. Bodies' and characters' cells count too, unless `options` is `{ loose = true }` ([design 0074](../design/0074-what-the-scripts-can-read-back.md)) |
| `world.count(material [, options])` | Cells of the material in the whole world, with the same option |
| `world.spawn_circle(x, y, radius, material)` | Fills a circle |
| `world.carve_circle(x, y, radius)` | Fills a circle with air, cutting bodies too |
| `world.fill_rect(x0, y0, x1, y1, material)` | Fills a rectangle, corners included |
| `world.coat(x, y, coating, amount)` | Coats the cell with a coating, 1 to its most thick; 0 takes it off. False outside the world or on air |
| `world.coat_rect(x0, y0, x1, y1, coating, amount)` | Coats the cells of a rectangle that the coating grows on; how many |
| `world.coating(x, y)` | The cell's coating and how thick it is, or nil |
| `world.paint_back(x0, y0, x1, y1, material)` | Paints the back layer in a rectangle, corners included; `"air"` clears it (below) |
| `world.paint_back_circle(x, y, radius, material)` | The same in a circle |
| `world.back_at(x, y)` | The back layer's material there: `"air"` for none, and outside the world |
| `world.coat_back(x, y, coating, amount)` | Coats the back cell, as `world.coat` does a front one. False outside the world or where the back is air |
| `world.back_coating(x, y)` | The back cell's coating and how thick it is, or nil |
| `world.set_back_shade(shade)`, `world.back_shade()` | How dark the back layer is drawn: its colour times this, 0 to 1; 0.55 unless set |
| `world.set_backdrops(list)`, `world.backdrops()` | The pictures behind it all, far to near (below) |
| `world.emit(x, y, particle, n[, speed])` | n visual particles at a point; how many. `speed` is `{ vx, vy, spread }`, in cells a second |
| `world.emit_rect(x0, y0, x1, y1, particle, chance[, speed])` | One at each cell of a rectangle, with a chance |
| `world.emit_circle(x, y, radius, particle, chance[, speed])` | One at each cell of a circle, with a chance |
| `world.emit_stencil(x, y, rows, particle[, speed])` | One at each cell of rows of text marked by anything but a space or a `.` |
| `world.emit_from(x0, y0, x1, y1, material, particle, chance[, speed])` | One at each cell of the material in a rectangle, with a chance, in the cell's colour |
| `world.specks(x0, y0, x1, y1)` | The particles in flight in a rectangle, its corners in whole cells: a list of `{ x, y, vx, vy, kind, colour, life }`, `kind` the particle's name, `colour` `{ r, g, b }` from 0 to 255, and `life` the ticks left (design 0064) |
| `world.wind_at(x, y)` | The wind there: vx and vy, in cells a second |
| `world.push_wind(x, y, radius, vx, vy)` | A gust in the next tick, weaker towards its edge |
| `world.clear()` | Air everywhere, with no bodies, characters or particles: for a new level |
| `world.clear(chunks_x, chunks_y)` | The same, and the world becomes that many chunks each way: for a new place of its own size, so it has no backdrops either (design 0062). What was defined stays, and the tick goes on |
| `world.save(name)` | Keeps the whole world as it is, by name: its cells, its bodies with their ids, and its particles in flight. A reload keeps it |
| `world.load(name)` | Puts back the world saved by that name, in place of the one there is, at its own size; false if there is none. Bodies keep their ids, and a new body never has a saved one's |
| `world.forget(name)` | Drops the world saved by that name; false if there was none |
| `world.spawn_box(x, y, width, height, material)` | A rigid body; returns its id, or 0 |
| `world.spawn_ball(x, y, radius, material)` | A round body; returns its id, or 0 |
| `world.spawn_body(x, y, rows, legend)` | A body drawn in rows, its top left at (x, y); returns its id, or 0 |
| `world.body_at(x, y)` | The id of the body there, or 0 |
| `world.cast(x0, y0, x1, y1 [, filter])` | The first cell on the line that blocks sight, a solid cell of the terrain or of a body, as `x, y, material, body` (`body` is 0 for the terrain); nil if the line is clear. The first cell is left out; liquids, powders and gases don't block it. `filter`, a table, may say `mask`, the categories that block (all, if left out), and `through`, a body whose cells don't |
| `world.body(id)` | A table: `x`, `y`, `angle`, `vx`, `vy`, `spin`, `cells`, `mass`, `awake`, `character`, `category`; or nil once the body is gone |
| `world.set_category(id, bits)` | Puts the body in the categories `bits`, which a cast's `mask` picks out: by default 2 for a body and 4 for a character, and 1 is the terrain. A body that breaks keeps them in each piece. False if the body is gone |
| `world.push_body(id, ix, iy)` | An impulse; false if the body is gone |
| `world.move_body(id, x, y)` | Moves it at once, its centre of mass to (x, y) as `world.body` gives it, or the nearest place within 32 cells where it fits, up first; stopped, keeping its angle and its id, so a character's sight and camera still follow it ([design 0059](../design/0059-tools-for-checking-through-sonde.md)). False if it is gone or nothing near fits |
| `world.spawn_character(x, y, def)` | A character, the middle of its feet at (x, y); returns its id, or 0 |
| `world.steer(id, throttle, jump, dive [, rise])` | Its input from the next tick on: `throttle` from -1 to 1, whether to jump, whether to dive, and whether to rise (false if left out); false if it isn't a character |
| `world.character(id)` | A table: `x`, `y`, `vx`, `vy`, `throttle`, `on_ground`, `rising`, `submerged`, `touching`, `facing` (1 right, -1 left), `feet_x` and `feet_y`, the cell `world.spawn_character` takes to make it again where it stands (design 0062), and with a figure `figure`, `animation` and `frame`, by name; or nil if it isn't a character |
| `world.define_figure(name, def)` | Keeps a character's figure by name, replacing one of that name (below) |
| `world.load_figures()` | As `world.load_effects()`, for the files `figures/NAME.lua` |
| `world.animate(id, name)` | Plays the character's animation of that name over the engine's choice, from its first frame; `nil` gives the choice back. False if it has no figure, or its figure no such animation |
| `world.set_figure(id, name)` | Gives the character the figure of that name in place of its own, going on with its animation if the new figure has it; `nil` takes the figure away. False if it isn't a character, there is no such figure, or it doesn't fit (below) |
| `world.face(id, dir)` | Turns the character: `1` right, `-1` left; false if it isn't a character |
| `world.watch_hits(id, speed)` | Calls `on_hit` for the body's impacts at `speed` cells a second or faster; 0 stops it. False if the body is gone |
| `world.shatter_body(id)` | Breaks the body into its cells, which fly off and land; false if it is gone |
| `world.remove_body(id)` | Takes the body and its cells away; false if it is gone |
| `world.bodies_in(x, y, radius)` | The ids of the bodies, characters included, with a cell in the circle, smallest first |
| `world.cut_circle(x, y, radius)` | Carves the bodies' cells in the circle, but not the terrain's or a character's |
| `world.add_trigger(def)` | A trigger volume (below); returns its id |
| `world.move_trigger(id, x, y)` | Puts the trigger's first corner, or its centre, at (x, y), from the next tick; false if it is gone |
| `world.remove_trigger(id)` | Takes the trigger away, with no events; false if it was gone |
| `world.trigger(id)` | A table: `bodies` (their ids, in order), `count`, `filled`, and its shape, `x0`, `y0`, `x1`, `y1` or `x`, `y`, `radius`; or nil once it is gone |
| `world.define_effect(name, def)` | Keeps an effect's definition by name, replacing one of that name (below) |
| `world.load_effects()` | Defines each file `effects/NAME.lua` of the scripts folder as the effect NAME, in order of name, reading the files again each call. Returns the names; none if there is no such folder. A file that fails is an error that names it |
| `world.play(name, x, y [, opts])` | Starts the effect from the next tick; `opts` may give `vx` and `vy`, or `angle` and `speed` (1 by default), for its direction, and `by`, the body that played it. Returns its id, or 0 with 4096 in flight |
| `world.stop_effect(id)` | Ends the effect, its projectiles and its lights, with no event; false if it had ended |
| `world.effect(id)` | A table: `name`, `x`, `y` (where it was played), `age` in ticks, and `projectiles`, how many; or nil once it has ended |
| `world.projectiles(id)` | The effect's projectiles in flight, in the order they were loosed: a list of `{ x, y, vx, vy, age }`, in cells, cells a second and ticks; nil once the effect has ended |

A body or character isn't made inside terrain. If any of its cells would be on solid or
powder terrain, or outside the world, it is made at the nearest place within 32 cells
where none is, up first among places as near. With no such place it isn't made, and the
spawn returns 0. Liquids and gases don't count: a body pushes them aside. `world.body(id)`
and `world.character(id)` say where it was made.

A body's materials must be solid (stone, wood). In `spawn_body`, each character of the
rows is a cell. The legend names the material of each character, and a space is air:

```lua
world.spawn_body(100, 40, { "##########", "#        #", "##########",
                            " ##    ## ", " ##    ## " }, { ["#"] = "wood" })
```

## Heat

Every cell has a temperature, in degrees Celsius, which moves with it ([design
0080](../design/0080-temperature-and-lava.md)). Neighbouring cells pass heat between them
by the lesser of their materials' conduction, and the open air cools or warms towards the
world's ambient temperature, 20 unless set. Everything else cools towards it too, much
more slowly, losing about half its difference in two minutes, so the warmth round a
steady fire stops spreading. Only where heat is still moving, between cells more than 2 °C
apart, is it worked out, so a world at rest costs nothing.

| Function | What it does |
|----------|--------------|
| `world.temperature(x, y)` | The cell's temperature; the ambient outside the world |
| `world.heat(x, y, radius, degrees)` | Adds degrees to the cells within the radius, or takes them away when negative, kept from −273.15 to 100000 |
| `world.ambient_temperature()` | The open air's temperature |
| `world.set_ambient_temperature(degrees)` | Sets it. Cells at the old ambient go to the new one; the rest find it through the air |

A material's heat is set in C++, in `MaterialDef`:

- `conduction`, from 0 to 1: how well heat passes through it. By default 0.1 for solids,
  0.05 for powders and gases, and 0.2 for liquids. The standard water has 0.3.
- `temperature`: what its cells are made at. By default the ambient; the standard fire is
  made at 800, embers at 700, burning oil at 600 and steam at 100. The standard fire has a
  conduction of 0.01, so a brazier warms the rock round it without making it glow.
- `melts`, `freezes` and `ignites`, each `{ at, becomes }`: hotter than `melts.at` it
  becomes `melts.becomes`, colder than `freezes.at` it becomes `freezes.becomes`, and
  hotter than `ignites.at` it catches fire. Each happens by a chance a tick that grows with
  how far past it a cell is, and the cell keeps its temperature. Set a freezing point a
  little below the melting point, so a cell at the line doesn't flicker between them. The
  standard water boils at 100; the standard wood catches at 300.
- `hold`: its cells keep their `temperature`, and never melt, freeze or catch fire by
  heat. For coals in a brazier, or a pool that should never set.
- `glows_when_hot`, true unless set: a cell hotter than 500 °C glows by its heat, dull red
  to white at 1500, in its colour and in the light. The standard fire, embers and burning
  oil glow by their own `glow` instead. A glowing cell with a gas beside it also loses its
  heat faster, as light, so the surface of a hot flow cools first.

A saved world keeps its ambient temperature, every cell's that differs from it, and the
temperature of each cell in flight.

### Lava

A liquid with a `yield`, in cells, is thick, as lava is. It moves sideways only where the
depth of the flow through it times the drop beside it is at least its yield squared, or
where the drop alone is at least its yield. So a deep flow spreads, its edge stops when it
is thinner than its yield, and it runs fast down a steep slope. Its other fields, in
`MaterialDef`:

- `stickiness`, from 0 to 1: the chance a tick that a cell touching a solid holds on, so
  it creeps over the ground and leaves a coat on a slope. With its own flow bearing down
  on it, it clings less, the steeper the slope.
- `hot` and `cold`, each `Thickness{ at, yield, stickiness }`: its yield and stickiness
  at those temperatures, and between them in proportion. So a flow thickens and stops as
  it cools.
- `bursts`, from 0 to 1, and `bursts_gas`: the chance a tick that a cell at the surface,
  hotter than its `hot`, throws a blob of itself into the air, leaving a puff of that gas.
  A hot cell that lands hard after a fall may leap out again.

It loses heat only through its neighbours, so its crust keeps its core molten. The
standard `lava` is made at 1150 °C, thickens from a yield of 1.5 at 1100 to 5 at 750,
and sets into `lava crust` below 700. The crust is a powder that rides on the lava and
melts back into it at 1000; at rest and below 300 it sets into `basalt`. Flowing lava
melts the crust and basalt under it, so a fresh flow cuts through an old one. Stone melts
into lava at 1200, so lava runs over it without melting it, and water that meets lava
boils and crusts it.

## The back layer and backdrops

Behind the cells there are two things, both from [design
0042](../design/0042-a-background-layer.md). The **back layer** is a second grid of
materials, a cell for each cell: brick behind a dungeon's rooms, planks behind a house.
The game paints it, and nothing else changes its materials: it doesn't fall, burn or
melt. Where the cell in front is air, it is drawn in its material's colours and pattern,
darker by the shade, and lit by the light in front of it. It doesn't stop light or
sight.

```lua
world.paint_back(0, 0, world.width() - 1, world.height() - 1, "brick")
world.paint_back(shop.x0, shop.y0, shop.x1, shop.y1, "wood")
```

Coatings grow on it as on the front: over back cells whose front is air, and across from
a wall's face onto the back wall beside it, and back. They react with the cell in front:
fire there burns the back's moss as it would burn a wall's. A save keeps the back layer,
and `world.clear()` empties it.

**Backdrops** are pictures farther back, drawn where the front and the back are both
air: a sky, far mountains, the far wall of a giant cave. There are at most four, drawn
far to near, each over the ones before by its alpha. Each is a table:

| Field | What it is |
|---|---|
| `image` | A PNG's path in the scripts folder; needed |
| `scroll` | `{ x, y }`: how much of the camera's motion it takes, 0 to 1. 1 moves with the world, 0 stays on the screen; 0.1 for a far sky (1, 1) |
| `at` | `{ x, y }`: the world point its picture's corner is at, when the camera looks there (0, 0) |
| `texel` | Cells a pixel of the picture covers (1) |
| `repeat_x`, `repeat_y` | Whether it tiles along each axis (true, false) |
| `area` | `{ x0, y0, x1, y1 }`: where in the world it shows (all of it) |
| `tint` | `{ r, g, b }`: times the ambient light, which is all that lights it (1, 1, 1) |

```lua
local top = { x0 = 0, y0 = 0, x1 = world.width() - 1, y1 = 183 }
world.set_backdrops({
    { image = "backdrops/sky.png", scroll = { x = 0, y = 1 }, at = { y = 8 },
      texel = 4, area = top },
    { image = "backdrops/mountains.png", scroll = { x = 0.3, y = 1 },
      at = { y = 136 }, texel = 2, area = top },
})
```

A backdrop zooms with the view. A field that isn't one of these is an error, and so
are five backdrops, a `texel` that isn't above 0, and a `scroll` outside 0 to 1. A
picture that doesn't load is drawn as nothing; Sonde's `backdrops` object says why, and
the log says it once. The pictures are read again after a reload, so an edited picture
shows with F5. The world keeps the backdrops, and a save; `world.clear()`, for a new level, keeps them,
and `world.clear(chunks_x, chunks_y)`, for a new place, clears them (design 0062).
Sight and memory treat both as the air in front of them: seen, they are drawn;
remembered, dimmed and greyed; unknown, black.

## Characters

A character (design 0008) is a body that doesn't turn and walks under control: the
player, and later the monsters. It is drawn as its cells, floats or sinks by its
material's density, splashes, and pushes bodies, as other bodies do. Fire and carving
don't take its cells.

`def` names its material, which must be solid, and may set the rest:

| Field | Default | What it is |
|-------|---------|------------|
| `material` | (needed) | Its cells' material, by name |
| `width` | 6 | Cells across |
| `height` | 16 | Cells from its head to its feet |
| `step` | 4 | How long its legs are: it walks up steps lower than this |
| `max_speed` | 60 | Cells a second, walking |
| `jump_speed` | 55 | Cells a second, up |
| `air_steer` | 0.3 | How much it can steer in the air, from 0 to 1 |
| `levitate_speed` | 0 | Cells a second, up, while it rises; 0 for a character that can't |

`steer` holds until the next `steer`, so a script can steer from the keys held. A jump
works from the ground. In liquid, with at least half its cells beside it, a jump is a
swim stroke instead: one every quarter of a second, weaker in denser liquids. A dive is
the same stroke down, and does nothing out of liquid. A character lighter than the
liquid floats back up when it stops. `on_ground` is true when it stands on ground it can
walk on: up to 45°.

A rise is held, not taken once: while `steer` says to rise, a character with a
`levitate_speed` goes straight up at that speed, from the ground or in the air, and
`rising` is true. It doesn't rise in liquid, where a jump swims. Letting go, it falls.
How long it may rise is the script's to say ([design 0053](../design/0053-levitation.md)):
the roguelike's player has a meter of two seconds.

```lua
local player = world.spawn_character(30, 344, { material = "flesh" })
function on_tick()
    world.steer(player, (right and 1 or 0) - (left and 1 or 0), jumping, false)
end
```

`touching` counts the cells beside the character's cells, by material, at the last
tick: `{ stone = 4, water = 12 }`. Air and its own cells aren't in it. A game's stains
come from it: the roguelike's `stains.lua` makes the player wet from `touching.water`.

The roguelike's `examples/roguelike/scripts/main.lua` is a whole example.

### Figures

A character with no figure is drawn as its capsule's cells, in its material. A **figure**
(design 0043) gives it frames: before each stamp, its cells are replaced by its frame's.
Its capsule, its mass and how it moves stay as they are; only what its cells are
changes. A frame's cells are cells like any other: lit, seen, remembered, and pushed
through water and sand.

A figure is a table, best kept in a file `figures/NAME.lua` of the scripts folder and
defined with `world.load_figures()`; a character's `def` names it with `figure = "NAME"`.

```lua
-- figures/rat.lua
return {
    width = 8, height = 6, -- every frame's size
    legend = { u = "fur", f = "flesh", e = "eye" },
    frames = {
        stand = { "     u  ", "    uuu ", "f uuuuue", " fuuuuu ", "  u  u  ", "  u  u  " },
        walk1 = { ... }, walk2 = { ... }, leap = { ... }, bite = { ... },
    },
    animations = {
        stand = { frames = { "stand" } },
        walk = { frames = { "walk1", "walk2" }, stride = 2 },
        jump = { frames = { "leap" } },
        attack = { frames = { "bite" }, ticks = 8, play = "once" },
    },
}
```

- **Frames** are rows of characters, each `width` long, `height` of them: a space is
  air, and every other character must be in the legend and name a solid. They are drawn
  facing right, and mirrored when the character faces left. A frame's bottom middle is
  the capsule's: a frame may be wider or taller, for an arm's swing or a hat. A figure's
  width and its capsule's must both be odd or both even, so it mirrors about its middle.
- **Animations** name their frames in order: a name, or `{ "name", ticks = 3, event =
  "hit" }` for one with its own length or an event. `ticks` is a frame's length (6
  unless set); `play` is `"loop"` (the default), `"ping_pong"` or `"once"`. A `stride`
  times it by distance instead: a frame for every `stride` cells walked over the ground,
  so its feet keep pace at any speed.
- **The engine picks** each tick, in this order: `swim` with half its cells or more in
  liquid; `jump` in the air going up; `fall` in the air coming down; `walk` on the ground
  faster than 2 cells a second; `stand` otherwise. `stand` is needed; a figure missing
  another uses the next in that order that it has. A new animation starts at its first
  frame; a walk keeps its distance.
- **The game plays** its own with `world.animate(id, name)`: a `once` one until it ends,
  and `on_animation` hears `"end"`; another until `world.animate(id, nil)`. A frame's
  `event` is sent to `on_animation` each time the frame is shown.
- **Facing:** the way it steers, else the way it moves when faster than 2 cells a
  second, else the way it last faced. `world.face(id, dir)` turns it.
- **Changing figure:** a character keeps the figure it was spawned with until
  `world.set_figure(id, name)` gives it another, such as the same figure in other
  clothes. Its body stays as it was made: the new figure must be no bigger than the
  capsule and the first figure, each way, and as odd or even in width.

The roguelike's player swings its sword from its `attack`'s `"hit"` frame:

```lua
function on_animation(e)
    if e.type == "event" and e.event == "hit" and e.body == game.player then
        game.swing = sword.start(game.swing, game.aim)
    end
end
```

## Impacts, breaking and cutting

Design 0009 gives scripts what a game's weapons and thrown things need:

- **Impacts.** `world.watch_hits(bottle, 30)` asks for `on_hit(e)` whenever the bottle
  hits something at 30 cells a second or faster. Only watched bodies are reported, as
  Box2D advises. One impact is one call for each pair of bodies in a tick; a hit between
  two watched bodies calls `on_hit` for each. A body that breaks keeps the watch on its
  biggest piece.
- **Breaking.** `world.shatter_body(id)` turns each of the body's cells loose, flying at
  the body's speed there, with a little scatter: glass leaves shards where it broke.
  `world.remove_body(id)` leaves nothing.
- **Going.** `on_body_gone(e)` is called once for each body that goes, whether it burnt
  or dissolved away or a script took it, with why and where it was (design 0076). A game
  that keeps lists of ids tidies them there, rather than asking `world.body(id)` of each
  every tick.
- **Cutting.** `world.cut_circle` carves bodies but spares the stone round them and the
  character swinging. A sword in Lua sweeps a few such circles along an arc, and pushes
  what `world.bodies_in` finds with `world.push_body`.

```lua
function on_hit(e)
    if bottles[e.body] then
        world.shatter_body(e.body)
        world.spawn_circle(math.floor(e.x), math.floor(e.y) - 4, 4, "oil")
        bottles[e.body] = nil
    end
end
```

The roguelike's `sword.lua` and `potions.lua` are whole examples.

## Trigger volumes

A trigger volume (design 0039) is an area that tells the scripts what comes into it and
goes out of it: a pressure plate, a room that wakes its monsters, a pit that floods.
`world.add_trigger(def)` makes one. `def` gives its shape, and may set the rest:

| Field | Default | What it is |
|-------|---------|------------|
| `x0`, `y0`, `x1`, `y1` | | A rectangle, corners included |
| `x`, `y`, `radius` | | Or a circle, as `spawn_circle` fills |
| `mask` | 6 | The categories of the bodies it sees: 2 bodies, 4 characters |
| `materials` | none | The materials it counts, by name |
| `at_least` | 1 | It is filled while it holds at least this many of them |

After each tick, each trigger finds the bodies with a cell in it, and counts its
materials' cells; the cells of bodies aren't counted. What changed since the tick before
calls `on_trigger(e)`:

- `"enter"` and `"leave"`, with `e.body`. A body that is taken away, burnt away or cleared
  leaves. A body that breaks keeps its id in its biggest piece, which stays in; its other
  pieces enter as new bodies.
- `"filled"` when the count reaches `at_least`, and `"emptied"` when it falls below it,
  with `e.count`. Cells flying as particles count once they land.

What is in a trigger when it is made enters at the next tick. The events come in the
order of the triggers' ids; within one, its bodies that left, then those that entered,
each in the order of their ids, then filled or emptied. Between events,
`world.trigger(id)` says what is in it.

Triggers belong to the world, as bodies do: a reload keeps them, `world.save` keeps them
with what was in them, and `world.clear()` takes them away. Keep their ids where the
scripts keep the bodies', in `keep` or with a saved world's other state.

```lua
local plate = world.add_trigger({ x0 = 200, y0 = 298, x1 = 215, y1 = 299, mask = 4 })
local pit = world.add_trigger({ x = 420, y = 330, radius = 12, materials = { "water" },
                                at_least = 200 })
function on_trigger(e)
    if e.trigger == plate and e.type == "enter" then open_the_door() end
    if e.trigger == pit and e.type == "filled" then print("the pit is flooded") end
end
```

The roguelike's stairs down and way up are triggers, made with their floor in
`main.lua`'s `mark_stairs`, from `floor.stairs_area`.

## Effects

An effect (design 0040) is a spell, an explosion, or anything like them, as data the
world runs: a fire bolt that flies and leaves flames, a bomb that blows a hole in the rock
and throws the rubble, a shell that breaks into bomblets. An effect is a list of parts, in
a Lua table, best kept in a file of its own that returns it:

```lua
-- effects/fire_bolt.lua
return {
    { projectile = {
        speed = 180, gravity = 0.1, lifetime = 90,
        light = { colour = { r = 1, g = 0.55, b = 0.2 }, radius = 30 },
        trail = {
            { every = 3, spawn = { material = "fire", chance = 0.5 } },
            { emit = { particle = "spark", n = 1, spread = 15 } },
        },
        on_hit = "blast", on_end = "blast",
    } },
}
```

`world.define_effect(name, def)` keeps it by name. `world.load_effects()` defines every
file in the scripts folder's `effects/`, each by its file's name, and reads them again
each time. Call it at the start and again in `on_reload`, so a changed file is used at
once:

```lua
function on_start() world.load_effects() end
function on_reload() world.load_effects() end
```

Each part does one thing:

| Part | Fields, with their defaults | What it does |
|------|-----------------------------|--------------|
| `explode` | `radius` 8, `strength` 20, `push` 0, `throw` 0, `throw_speed` 120, `leave = { material, chance }` | Carves along rays from its centre: each solid or powder cell costs a ray the material's `hardness`, and the ray stops when it can't pay, so a hard wall shelters what is behind it. Of what it carves, `throw` flies off as cells in flight, away from the centre and faster nearer it; `leave.chance` becomes `leave.material`; the rest is air. Liquids, gases and characters aren't carved. Pushes the bodies and characters in its radius away, `push` cells a second at the centre and less towards the edge |
| `carve` | `radius` 8, `strength` 20 | As `explode`, with no push, and nothing thrown or left |
| `spawn` | `material`, `radius` 0, `chance` 1, `over` none | Fills the circle with the material, each cell with the chance: air only, or the materials `over` names too. Never a body's cell |
| `emit` | `particle`, `n` 1, `vx`, `vy`, `spread` 0 | Visual particles, as `world.emit` |
| `light` | `colour`, `radius` 32, `ticks` 10, `fade` true | A light for so many ticks, fading to nothing |
| `push` | `radius` 8, `speed` 30 | Pushes as `explode` does, without carving |
| `projectile` | below | A point that flies |
| `effect` | `name`, `count` 1, `angle` 0, `spread` 0, `speed` | Another effect, or `count` of them, their directions fanned over `spread` radians round this effect's own, turned by `angle`; `speed`, if given, in place of this effect's. `effect = "name"` for one |
| `signal` | `name` | Calls `on_effect` with `e.signal`; `signal = "name"` for short |

Any part may also have `at`, the tick of its effect it runs at, 0 by default; `every`,
to run again that many ticks later, and `times`, how often in all, 1 by default and 0 for
until the effect is stopped; and `chance`, of each run.

A `projectile` flies from where its effect is, in its effect's direction:

| Field | Default | What it is |
|-------|---------|------------|
| `speed` | the effect's | Cells a second |
| `angle`, `spread` | 0 | Turned from the effect's direction by `angle`, and up to `spread` radians either way at random |
| `gravity` | 0 | 1 falls as a cell in flight does; less floats, and below 0 rises |
| `drag` | 0 | The fraction of its speed it loses a tick |
| `lifetime` | 120 | Ticks |
| `bounces`, `bounce` | 0, 0.6 | How often it bounces off what it hits, and the speed it keeps |
| `liquids` | false | Whether liquids stop it |
| `through` | none | Materials it passes through, by name |
| `light` | none | `{ colour, radius }`: a light that goes with it |
| `trail` | none | Parts run along its path, `every` so many cells, 1 by default |
| `on_hit`, `on_end` | none | Effects played, by name, where it hits, and where its lifetime ends |

It stops at the first cell that blocks it: a solid, a powder, a liquid if told to, a
body's or a character's, but not those of the body that played it until it has been out
of them. It isn't drawn: it is seen by its trail and its light. One that leaves the world
is gone, with nothing played.

Effects run each tick after the bodies are stamped and before the triggers look, so a
trigger sees what an effect did in the same tick. What an effect starts, by `effect`,
`on_hit` or `on_end`, starts at the next tick. An effect ends once its parts have all run
and its projectiles and lights are gone, and `on_effect` hears `"end"`.

Effects in flight belong to the world, as bodies and triggers do: a reload keeps them,
`world.save` keeps them, and `world.clear()` ends them. The definitions stay through a
clear and a load. A definition given again is used at once by the effects in flight; a
projectile already flying keeps the part that fired it.

Damage and the camera are the game's: the engine says what an effect hit, and the game
does the rest.

```lua
function on_effect(e)
    if e.type == "signal" and e.signal == "shake" then camera:shake(0.6) end
    if e.type == "hit" and e.body ~= 0 then hurt(e.body, 4) end
end
```

Each material has a `hardness`, set where the game makes its materials in C++: in the
standard ones, sand 2, embers and wood 5, stone 20, and 0, carved freely, for the rest.
`math.huge` is never carved. The roguelike's scrolls of fire and of fire bolts are
effects, in `scripts/effects/`; the showcase's Effects bay keeps its effects in
`showcase/effects/`.

### The effects editor

The Mote panel's **Effects...** button opens the effects editor (design 0041). It lists
the effects defined, the parts of the one selected, with a projectile's trail under it,
and the fields of the part selected. An edit is given to the world at once, so an
effect playing already uses it; a value the world refuses is shown in orange under the fields, and the last
good one stays. Ctrl+Z and Ctrl+Shift+Z (Cmd on a Mac) undo and redo, up to 100 edits
for each effect.

To see an effect, tick **Pick**, then press in the world where it should play and drag
for its direction and speed, 4 cells a second for each cell dragged. **Play** plays it
there; with **again every** ticked it plays again every so many ticks. **New** makes an
effect of the name typed (letters, digits and `_`), with one light.

**Save** writes the effect to `effects/NAME.lua` in the scripts folder, the file
`world.load_effects()` reads. The editor writes the file itself, with only the values
that aren't the defaults; its first line says the editor wrote it. Before replacing a
file without that line, a file written by hand, it asks, since the comments and layout
would be lost. **Revert** reads the file again. The editor never deletes a file: to
remove an effect, delete its file.

## The ui table

In `on_ui()`, a script draws its own windows with Dear ImGui, through the `ui` table:

| Function | What it does |
|----------|--------------|
| `ui.window(title, x, y)` | Starts a window, at (x, y) in points when it first appears; ends the one before |
| `ui.text(s)` | A line of text |
| `ui.bar(label, fraction)` | A label and a bar filled from 0 to 1 |
| `ui.button(label)` | A button; true in the frame it was clicked |
| `ui.tabs(id, labels[, select])` | A row of tabs, one for each label in the list; the label of the one shown. Draw that tab's content after it. Dear ImGui remembers the tab shown, by `id`; `select`, a label, shows that one (design 0064) |

Outside `on_ui`, each raises an error, and so do `text`, `bar`, `button` and `tabs`
before a `ui.window`. The engine ends the last window. The windows don't take the keyboard from
the world.

```lua
function on_ui()
    ui.window("You", 10, 10)
    ui.bar("Health", game.health / 100)
    if ui.button("Drink") then drink() end
end
```

A window with tabs draws only the one shown:

```lua
function on_ui()
    ui.window("The guild", 340, 10)
    if ui.tabs("guild", { "Guild", "Tome" }) == "Tome" then
        draw_tome()
    else
        draw_jobs()
    end
end
```

## The camera table

The `camera` table moves the view of the world ([design
0019](../design/0019-the-gpu-renderer-and-the-camera.md)). It shows the whole world
until a script says otherwise.

**Zoom.** `camera.scale` is pixels a cell; reading it gives the scale in use.
`camera:fit(w, h)` picks the largest scale that shows at least `w` × `h` cells, and
`camera:fill(w, h)` the smallest that fills the window with no more than that.
`camera.whole` (true by default) keeps the scale a whole number, so every cell is the
same size; `min_scale` and `max_scale` bound it.

**Following.**

| Setting | What it does |
|---------|--------------|
| `camera.follow` | A body's id, a point `{ x, y }`, or nil |
| `camera.offset` | Cells added to the target, `{ x, y }`: y negative looks up |
| `camera.lead` | Seconds of the target's velocity to look ahead by |
| `camera.dead_zone` | `{ width, height }`, fractions of the view the target moves in without the camera moving |
| `camera.smoothing` | A half-life, in seconds: after it, the camera has come half way. 0 snaps |
| `camera.limits` | `{ x0, y0, x1, y1 }` that the view stays inside, or nil for the world |
| `camera:snap()` | Jumps to the target this frame, without smoothing: after a teleport |

**Moves.** `camera:pan(target, seconds, ease)`, `camera:zoom(scale, seconds, ease)` and
`camera:hold(seconds)` queue shots that run in order; `camera:shots(list)` queues
several, each a table of `pan`, `zoom`, `seconds`, `hold` and `ease`. The ease is
`"linear"`, `"in"`, `"out"` or `"in_out"` (the default). `camera.busy` is true while
shots remain, and `camera:stop()` drops them. Following pauses for the shots and stays
paused until `camera.follow` is set again.

**Effects.** `camera:shake(amount)` adds trauma, from 0 to 1; the shake is trauma
squared, so small knocks barely show. `camera.shaking` sets its `distance` (cells),
`angle` (degrees), `frequency` and `decay` (trauma lost a second). `camera.sway` is a
slow drift, for drunkenness: its `distance`, `angle` and `period`. `camera:fade(colour,
alpha, seconds)` moves to a tint and holds it; `camera:flash(colour, seconds)` covers the
view and fades out. A colour is `{ r, g, b }` from 0 to 1.

**The look** ([design 0026](../design/0026-post-processing.md)). After the world is
drawn, the picture is finished: what gives off light glows, light above 1 is toned
towards white, and the look grades it. `camera:look(fields, seconds)` eases the fields
given to their new values over `seconds` (0, at once, by default), and keeps the rest;
`camera:look()` gives the look now, as a table. Its fields:

| Field | What it does | Default |
|---|---|---|
| `exposure` | The light times this, before the tone curve | 1 |
| `glow` | The glow's strength; 0 for none | 1 |
| `saturation` | 0 for grey | 1 |
| `contrast` | Round the middle grey | 1 |
| `tint` | The picture times this colour | `{ r = 1, g = 1, b = 1 }` |
| `vignette` | A darkening to the edges: `strength` (0 to 1), `from` (0 at the centre, 1 at a corner), `softness` and `colour` | 0, 0.6, 0.4, black |
| `memory` | How remembered cells look: `dim`, `grey` (0 to 1) and `tint` | 0.35, 0.6, white |

Exposure is the game's to set: nothing adapts it to a dark cave by itself.

`camera.view` gives what is shown: `x` and `y` (the centre), `width` and `height` in
cells, `scale`, and its edges `x0`, `y0`, `x1` and `y1`.

```lua
camera:fit(320, 192)
camera.offset = { x = 0, y = -12 }
camera.lead = 0.6
camera.follow = game.player
camera:snap()

-- A boss: look at it and hold. Once camera.busy is false, set camera.follow again.
camera:shots({ { pan = { x = boss.x, y = boss.y }, seconds = 1.5 }, { hold = 1 } })

-- A cold floor, remembered in blue, over two seconds.
camera:look({ saturation = 0.8, tint = { r = 0.9, g = 0.95, b = 1.05 },
              vignette = { strength = 0.5 }, memory = { tint = { r = 0.8, g = 0.9 } } }, 2)
```

The camera moves once a frame, not once a tick, so it doesn't change the world: a
script may read it, but what a tick does shouldn't depend on it.

## Input

The `input` table is what the player does, as **actions**
([design 0045](../design/0045-input-as-actions.md)): the game names them, binds keys,
mouse buttons and a gamepad's controls to each, and asks each tick whether one is down.
Define them before the first tick, at the top of `main.lua` or in `on_start`:

```lua
input.define({
    walk = { axis = true, bind = { "key:A-", "key:D", "pad:left_x", "pad:dpad_left-",
                                   "pad:dpad_right" } },
    jump = { bind = { "key:Space", "pad:south" } },
    throw = { bind = { "key:Q", "pad:right_trigger" }, dead_zone = 0.5 },
})
```

An action is a button unless it is marked `axis`. Its `dead_zone` (0.2) is how far a
stick or trigger must go before it counts; past it, the value is scaled so that the dead
zone's edge is 0. Defining an action again replaces it and keeps the others. A binding
that can't be read fails, saying why.

**Bindings** are text: a device, a colon and a control.

| Binding | What it is |
|---|---|
| `key:Space`, `key:A`, `key:Left` | A key, by SDL's name for it, in any case: `key:space` is `key:Space` |
| `mouse:left` | A mouse button: `left`, `middle`, `right`, `x1` or `x2` |
| `pad:south`, `pad:dpad_left`, `pad:start` | A gamepad's button, by SDL's name in lower case. Buttons are named by place: `south` is Xbox's A and PlayStation's cross |
| `pad:left_x`, `pad:right_trigger` | A gamepad's axis: `left_x`, `left_y`, `right_x`, `right_y`, `left_trigger` or `right_trigger`. A stick's y is positive downwards |

A trailing `-` or `+` takes half of an axis: `pad:left_y+` is the left stick pushed
down, which can drive a button. On an axis action, a key or button with `-` pushes it to
-1, and without, to 1. An axis's value is the strongest push each way, added: holding A
and D together gives 0.

**Reading them,** in `on_tick` or anything it calls:

| Call | What it gives |
|---|---|
| `input.down(name)` | Whether the action is down at this tick's start |
| `input.pressed(name)` | Whether it went down since the last tick |
| `input.released(name)` | Whether it went up since the last tick |
| `input.value(name)` | An axis's value, -1 to 1; a button's is 0 or 1 |
| `input.bind(name, bindings)` | Replaces the action's bindings |
| `input.bindings(name)` | Its bindings, as a list of text |
| `input.listen()` | The next control pressed, as a binding, or nil until there is one. That press reaches no action. `input.listen(false)` stops listening |
| `input.pads()` | The gamepads connected, by name |
| `input.pointer()` | The cell under the mouse, as `{ x, y }`, through this tick's camera, or nil while the mouse is off the window ([design 0058](../design/0058-aiming-from-the-hands.md)). The loop turns the mouse's place into a cell each frame, so the cell follows the camera even while the mouse is still |

An action's name that isn't defined fails, so a misspelt one doesn't quietly read as
never pressed. Outside a tick, in `on_event` or `on_ui`, the calls give what the last
tick saw.

Each tick takes what came since the one before, first, before the world steps. A press
is seen by exactly one tick: if a frame has no tick, it waits for the next; if a frame
has two, only the first sees it. A key pressed and let go between two ticks is both
pressed and released on the next, without being down. While the loop is paused, nothing
is taken. While a panel has the keyboard or the mouse, a press doesn't reach the
actions, but a release always does: a key held into a text field is let go.

**Gamepads.** Every gamepad connected drives the actions, as one player: the strongest
push of any wins. SDL knows most gamepads; for one it doesn't, put SDL's
`gamecontrollerdb.txt` in the scripts folder. A gamepad unplugged lets go of what it
held.

**Rebinding.** To let the player choose a key, call `input.listen()` each tick until it
gives a binding, then `input.bind`. The bindings last until the game quits: to keep them
through a reload, keep them in the [`keep` table](#the-keep-table) and bind them again in
`on_reload`.

## Sound

The `sound` table is what the player hears ([design 0044](../design/0044-sound.md)).
Sound plays on SDL's audio thread; what a script asks for is carried out once a frame,
after the ticks. While the loop is paused, all but the music bus are paused too. With no
audio device, as on a server, the game runs the same, silent.

| Call | What it does |
|---|---|
| `sound.play(name, opts)` | Plays the sound `name` (below); gives its id, or nil and a message if there is no such sound. `opts`: `x` and `y`, where it is; `gain` and `pitch`, which multiply the definition's; `loop`; and `range`, the cells at which it falls silent (400) |
| `sound.stop(id, fade)` | Stops it, fading out over `fade` seconds (0) |
| `sound.move(id, x, y)` | Moves a sound played with a place |
| `sound.music(name, opts)` | Plays the piece `name`, fading the one before out and this one in over `opts.fade` seconds (0); nil fades to silence. Gives true, or nil and a message |
| `sound.bus(name, fields, seconds, ease)` | Eases the bus's fields given from where they are over `seconds`, as `camera:look` does, making the bus if it is new. `ease` is `"linear"` (the default), `"in"`, `"out"` or `"in_out"` |
| `sound.bus(name)` | The bus's fields now, as a table; nil if there is no such bus |
| `sound.listener(x, y)` | Where sounds with a place are heard from; `sound.listener()` gives it back to the camera's centre |
| `sound.load(names)` | Loads a sound, or a list of them, now rather than when first played; fails naming what is wrong |

**Sounds.** `sound.play("step")` plays the definition `sounds/step.lua` of the scripts
folder, if there is one, else the file `sounds/step.ogg` or `sounds/step.wav`. A
definition is read the first time its name is used, and again after a reload:

```lua
-- sounds/step.lua
return {
    files = { "step1.wav", "step2.wav", "step3.wav" }, -- or file = "step.wav"
    bus = "effects",       -- the default
    gain = 0.5,
    pitch = { 0.85, 1.15 }, -- picked between the two each time, or one number
    voices = 6,             -- at most this many at once; one more stops the oldest (8)
}
```

A file is picked, and a pitch, from the sound's own random numbers, seeded from the
world's seed: the world's own are untouched.

A sound with a place is panned by where it is across the listener, and quieter with
distance, to silence at its `range`. Without one, it is heard as it is.

**Music.** `sound.music("dungeon")` plays the definition `music/dungeon.lua`, if there
is one, else `music/dungeon.ogg` or `.wav`, looping. One piece plays at a time:

```lua
-- music/combat.lua
return { file = "combat.ogg", gain = 0.8, loop_from = 4.0 } -- seconds into the file
```

A definition's `tempo`, `metre`, `layers` and `transitions` are for later, and are
refused as not done yet.

**Buses.** Every sound plays on a bus: `master`, which all go through, `music`,
`effects`, or one the game makes by naming it. A bus has a `gain` (1) and a `low_pass`
cutoff in hertz (20 000, which filters nothing). Under water, for example:

```lua
sound.bus("effects", { low_pass = 600 }, 0.3, "out") -- muffled
sound.bus("effects", { low_pass = 20000 }, 0.3, "out") -- clear again
```

## Light and sight

Light is worked out at the end of each tick, from that tick's world ([design
0020](../design/0020-light-sight-and-memory.md)). A script reads it in `on_tick`.

**The ambient light** is everywhere, before any light: `world.set_ambient{ r, g, b }`
and `world.ambient()`. It is white unless set; a dark cave is `{ r = 0, g = 0, b = 0 }`.

**Lights.** `world.add_light{ x, y, colour, radius, flicker }` returns the light's id. A
light reaches what a straight line from it reaches, out to its radius, and falls off to
nothing there; a wall throws a shadow. With `body = id`, it rides on the body, `x` and
`y` from its centre, its own cells don't block it, and it goes when the body does.
`world.move_light(id, x, y)` and `world.remove_light(id)` return whether the light was
there. `world.light(id)` reads a light back as `world.add_light` took it, with `body` 0
for none and its defaults filled in, or nil once it is gone; `world.lights()` gives every
light's id, smallest first ([design 0074](../design/0074-what-the-scripts-can-read-back.md)).

| Field | Default | What it is |
|-------|---------|------------|
| `colour` | `{ r = 1, g = 0.85, b = 0.6 }` | Each part may be above 1, for a bright light |
| `radius` | 48 | Cells |
| `flicker` | none | `{ amount, colour, rate, size }`: how far it dims (0 to 1), a colour it leans toward as it dims, how fast (about that many changes a second) and, for a material, the size of the patches that flicker together |

**Materials** that glow light their surroundings, round corners too, and are set in
C++: `MaterialDef::glow`, `clarity` (how much light passes: 0 for a wall, 1 for air),
`flicker`, and `haze` (how much of the light on it a cell gives back to the eye, so the
air round a fire glows: 0.08 for air, 0.3 for smoke and steam, 0 for solids). Fire and
embers glow; water, oil, smoke and steam let some light through. A glow fades by a
fraction a cell, so it stays warm to its edge, and glowing cells crowded together shine
brighter and farther, up to four times, as a whole fire does ([design
0021](../design/0021-firelight-and-the-edges-of-sight.md)). Light above 1 brightens what
it falls on without washing it out to white.

**Where light is worked out.** While the sight sees, a tick lights only what it could
see: the cells within its `range` of its eye, and within each viewpoint's radius, and
as far beyond as a glow or a light reaches. A glow or light that can't reach them is
left out, and a cell out of their reach has the ambient light, for `world.light_at` and
`world.sees` alike: a creature far from the player sees by its darkvision, or by the
daylight outdoors. Inside, the light is as if everything were lit. With the sight off,
everything is ([design 0063](../design/0063-light-where-it-can-be-seen.md)). Sonde's
`sim_stats` and `light` objects give `light_skipped`, the glowing cells and lights left
out in the last tick.

**Surfaces** ([design 0023](../design/0023-how-materials-look.md)) are set in C++ too:
- `pattern`, rows of indices into `colours` (`0`–`9`, then `a`–`z`), anchored to the
  world where a cell is made; the cell keeps its colour as it moves, so a body cut from
  a brick wall keeps its bricks.
- `rim`: for the `top`, `side` and `bottom`, a `tint` its cells are multiplied by within
  `depth` cells of an exposed face, one the eye sees into.
- `heights`, one a colour, `relief` and `bevel`: the cells' heights give each a normal,
  which shades its light by where the light comes from, and from in front where it has
  no direction. A bevel rounds the edges.

Stone is rough, lighter along its top and darker underneath; the roguelike's built walls
are `brick`.

**Coatings** ([design 0024](../design/0024-coatings.md)), such as moss, are a thin layer
on a cell: the cell keeps its material, and a coating takes no space, so a character
walks over it. They are set in C++, with `Materials::add_coating`, at most 7 of them:
- `colours`, shown over the cell's own colour, more of the cell the thicker it is;
- `grows_on`, the materials it grows on, and `growth`, its chance to grow when picked.
  A few cells of each chunk with a coating are picked each tick, even in a quiet room;
  a picked coating spreads to a neighbour it grows on that faces the air, or thickens,
  up to its `most`;
- `glow`, the light it gives off at its thickest.

A coating goes with its cell, when it falls or is carried by a body, and goes when the
cell becomes another material. A `CoatingReaction` changes it beside a material, as a
reaction changes a material: a `coating_becomes` of `"none"` takes it off. In the
roguelike, moss grows near water, and fire sets it smouldering, which gives off flames;
below the first floor, glowcaps light the walls faintly.

**Visual particles** ([design 0025](../design/0025-visual-particles-and-wind.md)) are
specks a cell in size that are only looked at: sparks, dust, drips, flying glass. Nothing
in the simulation reads them, and a save leaves them out. A kind is set in C++, with
`Materials::add_particle`:
- `colours`, `life` and `life_variation`, in ticks;
- `gravity`, 1 to fall as a cell in flight, 0 to float, below 0 to rise; `drag`, the
  speed it loses a tick; and `wind`, how much the wind carries it;
- `touch`: at a cell that isn't air or a gas, it `stop`s there, `bounce`s off, or
  `vanish`es. A liquid counts, so a drip vanishes into a pool;
- `glow` and `flicker`. A glowing speck lights its cell and those round it in the
  picture, never the light that sight and `world.sees` go by. It is drawn as its own
  colour, whatever the light where it is: a spark is a light, not a lit surface.

A material emits them with `MaterialDef::emits`: a few hundred cells in the camera's view
are picked each tick, and a picked cell of the material emits one with its chance, only
where it faces the open unless `open` is false. Out of view, nothing emits. To make a
standard material emit, or change anything else about it, copy it, change the copy and
put it back with `Materials::replace`, before the world is made; `replace_particle` does
the same for a kind of particle, such as the standard `spark` ([design
0067](../design/0067-changing-a-standard-material.md)). A speck a
material emits starts with the rise of the gas round it as well as its own speed, so a
spark leaves a flame as fast as the flame rises, and slows as the wind takes it. Lua emits
them with `world.emit` and its kin, at the speed given. The wind moves them: a coarse grid of air round the
view that the breeze sets going, walls stop, and a material's `heat` lifts. A speck is
shown where its cell is seen; a glowing one also wherever the eye's view reaches, even in
the dark, but never through a wall. The standard table's fire and embers throw `spark`s.
In the roguelike, the brazier throws them too, dust motes drift off the brick into the
light, ceilings near water drip, pools mist, and a broken bottle throws glass.

**What falls** gathers speed, a cell a tick each tick, up to 8; past 2, it falls up to 2
cells short of its speed, by chance, so a pour comes down as a stream, not in layers
([design 0034](../design/0034-falling-and-spreading.md)). A powder that can't fall slides
one cell down and to a side, or two to a side where it has room. Its `friction`, from 0
to 1, is the chance a tick that it holds instead: 0.1 for sand, so a heap's grains slide
off it a few at a time.

**Liquids** come to rest ([design 0028](../design/0028-liquids-that-settle.md)). A
liquid cell that can't fall moves sideways before it slides, up to its `spread` cells a
tick: to the nearest place where it can fall, and on over it while it still could, as
down a slope, so a poured liquid runs out flat ([design
0034](../design/0034-falling-and-spreading.md)). When it lands on a liquid it becomes
restless for 120 such moves, which it spends going the way it last went, turning only at
what blocks it, so a poured pool levels out. With none left, it moves only towards a
place where it can fall, which it looks for up to 64 cells away along its own liquid's
surface; else it rests, and its chunk sleeps. A pool rests with its top within 2 cells
of level, and a drop on a floor stays where it lands.

**Gases** rise unevenly and sway, so a flame licks and smoke billows ([design
0022](../design/0022-how-gases-rise.md)). Two fields of `MaterialDef` set how:
- `rise` is the chance a tick that a cell rises. Without one, a gas rises more readily
  the lighter it is than air.
- `drift` is how much a slow breeze sways it, 0.3 if not set.

A gas spreads sideways, up to its `spread` cells a tick, only when it has no room above,
as a liquid flows only when it can't fall: under a ceiling it spreads along it as a
layer, and in open air a puff keeps together ([design
0037](../design/0037-steam-and-smoke-in-a-room.md)). Fire rises at 0.8 and sways at 0.25,
and doesn't spread, so a flame keeps together. Smoke rises at 0.5 and sways at 0.6, and
steam at 0.9 and 0.4; both spread 4.

A material's `lifetime` counts at most 255 ticks. Its `ageing`, from above 0 to 1, is the
chance each tick that the lifetime counts down, so it lasts `lifetime / ageing` ticks on
average. Steam, at 0.25, lives about 15 seconds before it becomes water; smoke, at 0.4,
about 8. A flame keeps 1, since its colours go by its life.

**What burns** ([design 0035](../design/0035-fire-water-oil-and-steam.md)). In the
standard table:
- Wood beside fire smoulders into embers, which spread slowly through it (0.008 a tick)
  and live 150 to 250 ticks, giving off flames and smoke, and then become smoke; a block
  of 40 by 40 burns for about 40 seconds.
- Oil beside fire becomes `burning oil`, a liquid a little lighter than oil, so it rises
  to the top of the pool and burns there: it lights the oil beside it, gives off fire into
  the air above it, and smoke, and becomes smoke after 180 to 240 ticks. A pool burns
  down from its surface, longer the deeper it is. Water sinks through it and doesn't put
  it out.
- Fire leaves no smoke: when it dies it becomes air. What burns gives off the smoke, into
  the air beside it, embers and burning oil at 0.03 a tick, so a fire's smoke is as much
  as its fuel's, and a brazier's flames don't fill a room ([design
  0037](../design/0037-steam-and-smoke-in-a-room.md), D4). A material's reactions with
  one neighbour each have their own chance, tried in order until one fires.
- Fire beside water goes out at once, as steam. A gas that a falling or flowing cell
  moves aside still takes its own turn that tick, so fire carried into water goes out
  there, rather than rising through the pool.

**Flames** ([design 0027](../design/0027-fire-that-holds-together.md)) are drawn as one
body, not as cells. A material with `MaterialDef::flame` gives its colours, young to old,
in light's units, so above 1 is brighter than the world's light; it needs a `lifetime`.
A cell keeps the first colour while it has more than its lifetime left, then goes along
them over its last `lifetime` ticks, and its material's flicker dims it. The renderer
keeps the flames' image from frame to frame, fading, half of it in 50 ms, draws it
smoothly over the cells it covers, which are drawn as air, and glows round it. A flame
cell lights the world by its age: a young one more than its `glow`, an old one less, and
as much on average. The standard fire is pale yellow when young, through orange and red
to nothing; smoke is a neutral grey.

**Clouds** ([design 0036](../design/0036-gases-drawn-as-clouds.md)). A gas with a
`covering` is drawn as a cloud, not as cells: its cells are drawn as air, and the
renderer spreads each one's covering over the 5 × 5 cells round it. Where a twentieth of
those cells or more are the gas, a cloud begins, and where two fifths are, it is whole,
as strong as the gas's covering. So a puff of steam reads as one soft body, and a lone
cell or a thin wisp shows little or nothing. A cloud lies over air, gases and bodies, not
over the terrain, a powder or a liquid. Smoke covers by 0.6, steam by 0.5. A cloud
churns: each of its cells takes a value from smooth noise where it is made, which moves
with it, and its covering pulses by it, from 0.15 to 1.85 times, so the cloud thickens
and thins in patches that move with the gas and break up as it mixes ([design
0037](../design/0037-steam-and-smoke-in-a-room.md), D6).

`world.light_at(x, y)` gives a cell's light: `r`, `g`, `b`, its `luminance`, and `dx`,
`dy`, toward where it comes from.

**Seeing.** `world.sees(x0, y0, x1, y1, options)` is whether a looker at the first cell
sees the second: the line between them, the same both ways, meets nothing opaque, and
the far cell is lit or within the looker's darkvision. The options are `range`,
`darkvision`, `mask` (which categories block, as in `world.cast`; terrain and bodies by
default, not characters) and `through`, a body that doesn't block, such as the
looker's.

**The player's sight.** The global `sight` is what the screen shows. Off, as it is until
a script sets it, everything is drawn, lit. Once it follows a body, the screen shows
what the body sees: its field of view, where lit or within its darkvision. It sees into
walls as far as the light on their faces allows: a few cells by a candle, more in a lit
hall. What it sees fades into the dark as the light gets too dim, and over the last 16
cells of its range. What it has seen is remembered, drawn dimmed and grey, and the rest
is black; with `sight.outside = "dimmed"`, as on a lit floor, what is out of view is
drawn as it is now, dimmed, rather than as remembered. It is lit only as far as the
sight's range and a light's reach (design 0063), so keep the range at least as far as
the camera's view reaches, as the roguelike does. The memory is saved with the
world, and `world.clear()` forgets it.

| | |
|---|---|
| `sight.follow` | A body's id, or nil |
| `sight.eye_x`, `sight.eye_y` | The eye, from the body's centre (0, -4) |
| `sight.darkvision` | Cells seen in the dark (0) |
| `sight.range` | Cells; nothing farther is seen (256) |
| `sight.wall_clarity` | To the eye, how much light a wall cell passes on, so how deep it sees into walls: 0 for faces only (0.7) |
| `sight.outside` | How what is out of view is drawn: `"remembered"`, or `"dimmed"`, as it is now (`"remembered"`) |
| `sight:viewpoint{ x, y, radius, seconds, through_walls }` | Another place seen from, for a while (nil `seconds`: for good); with `through_walls`, all within its radius |
| `sight:seen(x, y)`, `sight:remembered(x, y)` | Whether the cell was seen in the last tick, or ever |
| `sight:forget()`, `sight:reveal()` | Forget everything, or remember the whole world as it is |
| `sight.seen_count`, `sight.remembered_count`, `sight.viewpoints`, `sight.on` | Read only |

The engine draws a minimap of the place from the sight's memory ([design
0078](../design/0078-a-minimap.md)), set through the global `minimap`. A pixel of it is a
block of cells as the player remembers them: drawn solid where most of what is
remembered of it is solid or powder, open otherwise, so a passage at least `cells` − 1
cells wide stays open; black where nothing was seen. What is remembered but not seen in
the last tick is dimmed by the minimap's own memory look, lighter than a view's usually
is, and an open block is drawn no darker than a floor, so a passage stands apart from
what was never seen ([design 0079](../design/0079-a-readable-minimap.md)). The player's dot is where the body the sight follows is. It
draws nothing while the sight is off.

| | |
|---|---|
| `minimap.shown` | `"corner"`, a frame in the top-right corner round the player; `"whole"`, the whole place scaled to fit, over the game dimmed; or `"hidden"` (`"hidden"`) |
| `minimap.cells` | Cells a pixel, across and down, from 1 to 16 (4) |
| `minimap.width`, `minimap.height` | The corner's size, in points, from 16 to 4096 (192 and 144) |
| `minimap.marker` | The player's dot's colour, `{ r, g, b }` |
| `minimap.memory` | How remembered blocks are drawn, `{ dim, grey, tint }`, as the look's `memory`: dim and grey from 0 to 1, the tint's parts from 0 to 2; a field left out is kept (0.7, 0.4 and white) |
| `minimap.floor` | The least luminance an open block is drawn at, from 0 to 1, lifted in its own hue (0.16) |
| `minimap.zoom(n)` | A step larger for 1, a cell fewer a pixel; smaller for −1; within 1 to 16 |

```lua
minimap.marker = { r = 1, g = 0.72, b = 0.4 }
function on_tick()
    minimap.shown = input.down("map") and "whole" or "corner"
end
```

```lua
world.set_ambient({ r = 0, g = 0, b = 0 })
sight.follow = game.player
sight.darkvision = 12
local torch = world.add_light({ body = game.player, y = -6, radius = 56,
    colour = { r = 1, g = 0.72, b = 0.4 }, flicker = { amount = 0.4, rate = 6 } })
```

## What scripts can use

Scripts get `base`, `math`, `string`, `table`, `bit` and `coroutine`, and three more
functions:
- `require`, as above;
- `sorted_pairs(t)`, below;
- `mark(name[, id])`, which takes a timing mark for `sonde marks` (design 0064). `id`
  is a string or a whole number, and the tick if left out. It does nothing in a build
  without Sonde, and returns nothing, so a script learns no time from it.

`print` writes to standard output and to Sonde's log.

Left out, so that a script can't reach files, memory or the clock:
- the libraries `io`, `os`, `ffi`, `jit`, `debug` and `package`;
- the functions `dofile`, `loadfile`, `collectgarbage`, `newproxy` and `gcinfo`.

`load` and `loadstring` take Lua's text only, not compiled bytecode.

LuaJIT is Lua 5.1: there is no `//` operator, so use `math.floor(a / b)`.

## Keeping the world deterministic

The same seed and the same input give the same world, on every platform Mote runs on
([design 0070](../design/0070-maths-the-same-on-every-platform.md)). Scripts keep that if
they follow two rules:

- **Use `math.random`.** It is seeded from the world's seed, and `math.randomseed` is
  gone.
- **Don't let `pairs()` order matter.** LuaJIT visits a table's keys in an order that
  changes from one run to the next. Where the order changes the world, use
  `sorted_pairs(t)`: numbers in order, then strings in order. Use `ipairs` for arrays.

The test "worlds run by the same scripts, each with a new state, stay the same" catches
a script that breaks the second rule. With `pairs` in place of `sorted_pairs`, it failed
three runs out of three.

**`math` is Mote's.** The C library's maths gives different answers on macOS and on
Linux, in the last bit, and a world that ticks on those answers drifts apart. So
`math.sin`, `cos`, `tan`, `atan`, `atan2`, `exp`, `log` and `pow`, and the operator `^`,
are Mote's, correctly rounded, and the same everywhere:

- `math.atan(y, x)` is `math.atan2(y, x)`, as in Lua 5.3; `math.log(x, base)` takes a
  base.
- `math.asin`, `acos`, `log10`, `sinh`, `cosh` and `tanh` are gone: each raises an error
  saying so. Write them from the others where you need them, such as
  `math.atan2(x, math.sqrt(1 - x * x))` for `asin(x)`.
- The rest of `math` was the same everywhere already: `sqrt`, `floor`, `abs`, `min`,
  `fmod` and the others are exact.

## Reloading

F5, the "Reload scripts" button in the engine's panel, or Sonde's `lua.reload` reloads
the scripts:
- A reload builds a new Lua state and runs `main.lua` in it, then calls `on_reload()`,
  or `on_start()` if there is none. Reading a save is a reload too
  ([below](#saving-to-disk)), though the scripts' status counts it apart, as `reads`.
- The world is untouched. Whatever the scripts kept in their own variables starts
  afresh, except the table `keep` (below).
- If the new scripts fail to load, the old ones keep running, and the error is
  reported.

### The keep table

What a game puts in the global table `keep` is copied into the new state at a reload,
before `main.lua` runs (design 0010). So one line at the top of `main.lua` works on a
first start and after a reload alike:

```lua
keep.game = keep.game or { health = 100 }
game = keep.game
```

`keep` starts empty. It holds plain data:
- nil, booleans, numbers and strings, and tables whose keys are numbers, strings or
  booleans;
- a table reached from two places is one table after the copy too, and a cycle stays a
  cycle;
- metatables are dropped.

Anything else fails the reload, with the path to it, and the old scripts keep running:

```
reloading the scripts: copying keep: keep.game.oops is a function: keep holds only nil, booleans, numbers, strings and tables
```

Keep ids, numbers and names, not functions: a body's id is a number, and a hook can be
found again by name.

### Saved worlds

`world.save(name)` keeps the whole world outside the Lua state, so a reload keeps it
too (design 0016). The roguelike kept each floor the player left this way, saving the
floor as "floor 1" and loading it when the player came back, until its floors became
places in files of their own (design 0049; "Places" below). What the scripts hold
about a floor, the ids of its monsters and items, goes in `keep` beside it. A body's id
is the same after a load, so those tables still match.

A saved world is about 8 bytes a cell: 2 MB for the roguelike's 640 × 384 cells. It
stands still while it is saved. Box2D's bodies are made again at a load, so a body at
rest may settle by a fraction of a cell.

## Saving to disk

A save is a file that holds what a reload keeps (design 0046): the world as it is, with
its tick and seed; each world the scripts saved by name; and `keep`. Nothing else of the
Lua state is in it, so a game that keeps its state in `keep` saves it all. Reading a save
is a reload from disk.

The effects a game defines aren't in a save, as its materials aren't: its scripts define
them again. But a save, and a world's file, keep the definitions of what is in flight:
each effect's, each effect a projectile plays where it hits or ends, and each one those
play in turn. On a read, those the game hasn't defined are defined; a definition the
game has keeps its own. So a spell defined only when it is cast still hits after a
restart ([design 0075](../design/0075-effect-definitions-in-a-saved-world.md)).

| Call | What it does |
|---|---|
| `saves.write(name, info)` | Writes the save now; `true`, or `nil` and a message. `info` is a small table of plain data, which `saves.list` shows |
| `saves.read(name)` | Reads the save once the hook that asked returns, before the next tick; `true` if it exists, or `nil` and a message |
| `saves.list(folder)` | What is in the folder, or the top one without it, newest first: each entry's `name`, `kind` (`save`, `world`, `data` or `folder`), `time` (seconds since 1970), `bytes` and `info` |
| `saves.remove(name)` | Removes the save and the data file of that name, or a world's file by the name `saves.write_world` gave; with none of those, the folder of that name and all in it. `false` if there was nothing |
| `saves.write_settings()` | Writes `settings` now |

A name is letters, digits, spaces, `-` and `_`, at most 64 of them, or up to four such
names joined by `/`, for folders: `"Amber Vale/places/floor 3"` (design 0048). A write
makes the folders it needs. The save is the file `NAME.save` in the game's folder for
saves:
- by default, the user's own folder for the game, which SDL names: on macOS,
  `~/Library/Application Support/<game>/`, and on Linux, `~/.local/share/Mote/<game>/`
  (or under `$XDG_DATA_HOME`), where `<game>` is the run's name, as `mote-roguelike`;
- or the run's own, as `--saves DIR` gives it to the roguelike and the sandbox.

A save's world may be of any size: reading it gives the world its size, as
`world.clear(chunks_x, chunks_y)` does.

A read is a reload from the save: a new Lua state, with the save's `keep`, runs
`main.lua`, then `on_load(name)`. Set up there what isn't in the world or in `keep`, such
as what the camera follows. Without `on_load`, `on_reload()` runs; `on_start()` never
does, since it would build the game again over the save's. `math.random` is seeded
from the world's seed and the save's tick, so a save read twice draws the same numbers.

A read checks the whole file before anything changes. A save that can't be read is
reported, as a reload's error is, and the game goes on as it was:
- one of another format: `a save of format 2, by Mote 0.1.0; this is Mote 0.1.0, which
  reads format 1`;
- one with a material the game hasn't: `the save has the material "sand", which this
  game hasn't`. Materials are matched by name, so a game may add materials, or reorder
  them, and still read its saves;
- a damaged one: `section WRLD is damaged: its CRC doesn't match`;
- one whose parts don't agree with each other, damaged or edited: `the save is broken: a
  cell naming body slot 99, which the file hasn't` ([design
  0069](../design/0069-how-far-a-save-file-is-trusted.md)). A file is trusted for
  nothing that could harm the game, and a world's file is read as carefully.

A game that changes what it keeps in `keep` reads its old saves itself: put a version
number in `keep`, and bring older data up to date in `on_load`.

To go on from the last save when the game starts, read it in `on_start`. Build a new
game first: if the save can't be read, the game has one to play. A game with one save,
`run`, as the roguelike had before its world (design 0049), does this:

```lua
function on_start()
    new_run()
    saves.read("run") -- read in place of the new run, once on_start returns
end

function on_quit()
    if game.health > 0 and not game.won then
        saves.write("run", { run = game.run, depth = game.depth, health = game.health })
    end
end
```

A save is written to `NAME.save.tmp`, synced, and renamed over the old one, so a crash
leaves the old save or the new one, never part of one. A failed write leaves the old
save as it was. The roguelike's save was about 4 MB, and a save is written on the loop's
thread: in the release build a 3 MB save takes about 16 ms to write and 12 ms to read
(measured on an Apple M2 Max).

### Places: a world in a file of its own

A game of many places, each a world of its own size, keeps the places the player has
left on disk, a file each, rather than in memory (design 0048). Beside the save, which
holds the whole game, these write and read one world, and plain data:

| Call | What it does |
|---|---|
| `saves.write_world(name, info)` | Writes the world as it is, alone, to a new file, and returns its name: `name.N`, N one more than any of that name in its folder. `nil` and a message if it can't |
| `saves.read_world(file)` | Loads the world from the file of that name, now, in place of the one there is, at its own size; `true`, or `nil` and a message, with the world as it was. The tick goes on, moved forward to the file's if that is later, and the next body's id likewise; `keep` is untouched |
| `saves.write_data(name, t)` | Writes `t`, plain data as `keep` holds, to `name.data`: for a world's index. `true`, or `nil` and a message |
| `saves.read_data(name)` | The data, or `nil` and a message |
| `saves.tidy(folder, keep)` | Removes the world files in the folder that the list `keep` doesn't name, and any write a crash left half done; how many |

A world's index names the files of its places. Each write of a place is a new file, so
the index on disk never names a file that has changed since it was written. Leaving a
place, write it, then the index, then remove the old file; on start, read the index and
tidy the rest. A crash at any moment leaves an index whose files are whole. The
sandbox's P travels this way between its basin and a cavern:

```lua
local file = assert(saves.write_world("sandbox/places/" .. places.here))
local old = places.files[places.here]
places.files[places.here] = file
assert(saves.write_data("sandbox/index", places))
if old then
    saves.remove(old)
end
```

The tick and body ids last across sessions (design 0068). A world's file keeps the tick
it was written at, and the id the next body would get. Reading it moves each forward to
the file's, never back. So in a new session, reading the file the game wrote last brings
back the tick and ids of the session before, and a tick or an id kept in a creature's
record stays right. Read that file first: a tick or id kept in a data file
(`saves.write_data`) that is later than the world file read can still be in the future.

A world's file is written as a save is, to a temporary file renamed over it. In the
release build, a place of 24 × 16 chunks, 1536 × 1024 cells, is a file of 19 MB, which
takes about 100 ms to write and 65 ms to read (measured on an Apple M2 Max): a moment a
fade between places can cover. A place left is in no memory but its file.

The roguelike keeps a world this way (design 0049), in `worlds/<name>/`: `map`, the
map's tiles, written once; `places/`, a file for each place left, the map among them;
and `index`, written after them, with the clock, each place's file and what of it
lives in Lua, and where the adventurer is. Its `worlds.lua` does the writing, and
`on_quit` writes the place the adventurer is in.

### Settings

The global table `settings` is for what the player chooses: the volume, the keys. It
holds plain data, as `keep` does. The engine puts nothing in it.
- It is read from `settings.lua` in the folder for saves, before `main.lua` runs.
- A reload keeps it, as it keeps `keep`. A save doesn't hold it.
- It is written after `on_quit`, and by `saves.write_settings()`.

`settings.lua` is a table in Lua's own syntax, which a player may edit:

```lua
-- The game's settings (design 0046, D8): plain data, read when the game starts.
return {
    keys = {
        [1] = true,
        jump = "Space",
        list = {
            [1] = "a",
            [2] = "b\n",
        },
    },
    quits = 1,
    volume = 0.5,
}
```

It is read as data only: in a Lua state of its own, with no libraries and a limit on
what it may run. A file that calls a function, or runs on, is reported, and the game
starts with no settings. Text can't hold a cycle, or one table reached twice, so
`settings` mustn't have either.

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
- `reads`, the saves read, as each runs the scripts afresh (design 0074);
- `errors`, the count;
- `last_error`.

Its `reload()` reloads the scripts, and answers `ok`, and the `error` when they don't
load (design 0064):

```text
Invoked reload -> {"ok":true}
Invoked reload -> {"error":"reloading the scripts: main.lua:1937: '<name>' expected near '='\nstack traceback:\n\t[C]: in function 'base.require'","ok":false}
```

Its `run(code)` runs Lua in the game's state, between ticks, and returns the results as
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

The `light` and `sight` objects show the light and the player's sight, and answer
questions about them; on the first level, between the brazier and the door, lit by the
ambient light and by the brazier's fire, which flickers, so each run reads a little
differently:

```bash
sonde --app roguelike call object_invoke '{"object":"light","method":"light_at","args":[14, 325]}'
```

```text
Invoked light_at -> "1.71 1.07 0.685 from -0.37 -0.32"
```

`sight`'s `reveal()` remembers the whole world, as a scroll of magic mapping does, and
returns the count; `window_screenshot` of `render.light` shows the light alone.

Script errors and `print` go to Sonde's log: `sonde call event_read '{"sources":["log"]}'`.
The mark `tick.scripts_done` follows `on_tick`, so
`sonde marks --legs tick.stamp_done,tick.scripts_done --for 5` times the scripts. In the
sandbox, with sand raining from its script, `on_tick` took 21 µs a tick at p50.
