# 0025: Visual particles and wind

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-28 |
| **Updated** | 2026-12-28 |
| **Updated by** | [0064](0064-small-additions-to-the-scripting-api.md) (`world.specks` in Lua), [0067](0067-changing-a-standard-material.md) (D10: the roguelike's water mists) |
| **Implemented in** | "Implement design 0025: visual particles and wind" (2026-12-28) |
| **Updates** | [0003](0003-the-pixel-grid.md) (the tick, a step for particles and the wind), [0020](0020-light-sight-and-memory.md) (D8, how light is drawn: particles' glow in the look only) |
| **Related** | [0005](0005-rigid-bodies.md) (the simulation's particles, cells in flight), [0022](0022-how-gases-rise.md) (the breeze), the [roadmap](../roadmap.md#next)'s renderer, of which this is the fifth document |

## Summary

Visual particles are specks the size of a cell that are only looked at: sparks off a
fire, dust motes in torchlight, drips, mist over water. Nothing in the simulation reads
them. They:
- are emitted by materials, picked at random among the cells in view, and from Lua, from
  a stencil or from cells already in the world;
- touch the grid: they stop, bounce or vanish when they meet something that isn't air or
  a gas;
- are moved by a wind field: a coarse grid of air that the breeze stirs, heat lifts and
  walls stop;
- are hidden by sight, except that a glowing one shows wherever the eye's view reaches;
- light the look, and not the light the game plays by.

## Motivation

The requirements were settled with the maintainer (2026-12-28) and are in the roadmap's
table: "Visual only, cell-sized, touching the grid, emitted by materials and from Lua.
Spawned from a stencil or from existing cells, moved by a wind field. Hidden by sight
unless they glow. They light the look only; light that matters for play rides on bodies
(a thrown torch or glowstick)."

Today:
- the world's particles (design 0005) are cells in flight: a cell a body pushed aside,
  or shaken loose, flies under gravity and lands back in the grid. They are part of the
  simulation, saved with it;
- the roguelike's sparks are a material, `spark`: a gas that glows, rises and dies out
  (design 0022, D5). Each is a cell of the grid, which wakes its chunk, lights the world
  as a glowing cell does, and is updated as gas is;
- there is no wind. Gases sway by the breeze, smooth noise (design 0022, D2), which
  knows nothing of walls or fire.

Goals:
- fire throws sparks, a dusty room has motes in its light, water drips and mists, and
  none of it costs the simulation anything;
- what is drawn shows the air moving: sparks swirl up from a fire and turn at the
  ceiling, and mist drifts out of a doorway, not through the wall;
- the cost is bounded by the view and a cap, not by the world's size.

Non-goals:
- **Wind that moves the simulation:** gases keep their breeze (D6). A field that sways
  fire and smoke is an open question.
- **Light that matters for play from particles:** a light that lights the way rides on a
  body, as the requirements say.
- **Particles on the GPU** (D1, C): later, if the counts call for it.
- **Emission on events,** such as dust when sand lands or a splash when a body hits
  water: an open question. Here a material emits only on its picks, and Lua on its call.

## Prior art

- **Godot's 2D particles**
  ([CPUParticles2D](https://docs.godotengine.org/en/stable/classes/class_cpuparticles2d.html),
  [ParticleProcessMaterial](https://docs.godotengine.org/en/stable/classes/class_particleprocessmaterial.html),
  [Particle systems (2D)](https://docs.godotengine.org/en/stable/tutorials/2d/particle_systems_2d.html)):
  *used in part.* Emission shapes are a point, a sphere, a rectangle, a ring, or a list of
  points ("directed points" with a normal each); the GPU particles can take their points
  from a texture. A collision mode is rigid, with a bounce and a friction, or "hide on
  contact". Turbulence is a noise field with a strength, a scale and a speed, on the GPU
  only. D3 takes the shapes, with a stencil for the list of points; D2 the three ways of
  touching; D5 has a noise field as its base. Godot's 2D particles collide only with
  occluders; Mote's touch the cells.
- **The Powder Toy's air** (its source,
  [`src/simulation/Air.cpp`](https://github.com/The-Powder-Toy/The-Powder-Toy/blob/master/src/simulation/Air.cpp),
  and [`SimulationConfig.h`](https://github.com/The-Powder-Toy/The-Powder-Toy/blob/master/src/SimulationConfig.h)):
  *used.* Air is a coarse grid, a square of 4 × 4 pixels each ("larger than 1 to prevent
  extreme lag"), of pressure and velocity. Walls block it (`bmap_blockair`); velocity
  near walls is cleared, and each step blurs it through a 3 × 3 kernel; pressure follows
  from the velocity. Particles are pushed by the air at their square. D5 is this, without
  the pressure.
- **Sandspiel's wind** ([its source](https://github.com/MaxBittker/sandspiel), whose
  README says its fluid code is adopted from
  [WebGL-Fluid-Simulation](https://github.com/PavelDoGreat/WebGL-Fluid-Simulation)):
  *not suitable, now.* Wind is a fluid simulation on the GPU, with 25 pressure iterations
  and vorticity, read back each frame into a `Wind` a cell (`dx`, `dy`, `pressure`) that
  the cells read, and fire writes heat into it. It swirls and flows through gaps as a
  real fluid; it is D5's option B, at many times the cost, and on the GPU it needs a
  readback each frame.
- **Noita:** *not checked.* Its sparks and visual effects are known to be particles
  apart from its cells; no written account was found here, and nothing rests on it.

## Decisions

### D1. What a visual particle is, and where it lives

- **A (recommended): a list of its own in the World, stepped in the tick, never saved.**
  Each is a position and velocity in cells, a colour, a glow, a life in ticks and its
  kind (D2). They are stepped after the grid, from the world's draws, so the same seed
  and view make the same specks; nothing in the simulation reads them, and a save
  leaves them out. They are apart from the simulation's particles (design 0005), which
  are cells that land back in the grid. At most 8192, a world setting; at the cap, a new
  one replaces the oldest.
- B: in the renderer, a frame at a time: they couldn't be emitted by the tick's
  materials, and they'd move faster at a higher frame rate unless stepped by time.
- C: on the GPU, in a compute pass over the cell image: tens of thousands for little
  CPU, but emission, sight and Sonde's view of them all live on the CPU, and SDL3's
  compute pipelines are a new piece of the renderer. Later, if the cap is too low.

*Decided (2026-12-28):* A, as recommended.

### D2. How a particle is defined

- **A (recommended): `ParticleDef`s in the material table,** by name, as coatings are: its
  colours, a life and a variation, how much gravity pulls it (0 for a mote, 1 for a
  drip, below 0 for what rises), its drag, how much the wind moves it, a glow and a
  flicker, and what it does when it touches a cell that isn't air or a gas: `stop` (it
  lies there until its life runs out), `bounce` (with a bounce and a friction, 0 to 1)
  or `vanish`. A liquid counts as touched, so drips vanish into a pool.
- B: a particle as a material's cell in flight, as design 0005's are: no new table, but
  a material has no gravity scale, drag or bounce, and a spark would need a material of
  its own anyway.

*Decided (2026-12-28):* A, as recommended.

### D3. How a particle is spawned

- **A (recommended): from a point, a shape, a stencil or the cells of a material.**
  From Lua and C++: at a point with a velocity and a spread; over a rectangle or a
  circle; over a stencil, rows of text as `spawn_body` takes them, where each marked
  cell emits; and from the cells of a material within a rectangle, where each such
  cell emits with a chance and the particle takes the cell's colour, so a wall can
  crumble into dust of its own colours. A count or a chance a cell.
- B: from a point only, and Lua loops for the rest: about 50 calls into C++ for a burst
  of 50.

*Decided (2026-12-28):* A, as recommended.

### D4. How a material emits

- **A (recommended): on picks among the cells in view.** A material names a particle, a
  chance a tick and whether only where it faces the open (as coatings grow, design
  0024, D4). Each tick a fixed number of cells in the view are picked, 512 by default;
  a picked cell of such a material emits with its chance, with a velocity it names.
  The renderer tells the world its view each frame. A particle is only looked at, so
  what is out of view needn't emit: the cost is the picks and the view, whatever the
  world's size. Coals throw sparks, and a still pool mists, though its chunk sleeps.
- B: in the grid's update of awake cells: a fire's sparks come, but a still pool, in a
  sleeping chunk, never mists; and the cost follows what moves in the whole world.
- C: every cell of an emitting material each tick: exact, and a world of water would cost
  a draw for each of its cells every tick.

*Decided (2026-12-28):* A, as recommended.

### D5. The wind field

- **A (recommended): a coarse grid of air, 4 × 4 cells a square, relaxed each tick.** A
  velocity a square, from three things: the breeze (design 0022, D2) as where it relaxes
  to, so the wind agrees with how gases sway; heat, an upward push from the squares
  with fire, embers or anything that glows hot (a material's `heat`, D9); and pushes
  from Lua. Each tick it moves part of the way to the mean of its neighbours (the
  Powder Toy's blur), squares inside solids are still and stop their neighbours'
  motion into them, and it eases back towards the breeze. No pressure: it doesn't go
  round corners as a fluid does, but it stops at walls, rises over fires and spreads
  under ceilings. For a 640 × 384 world, 15,360 squares, a few reads each a tick, only
  round the view (D4's view and a margin of 16 squares); elsewhere it is the breeze.
- B: a fluid, as Sandspiel's: the same grid, with a pressure solve of about 20
  iterations a tick. Swirls, and flows through a door and round a corner, at about 20
  times A's cost, on the CPU; on the GPU, a readback each frame.
- C: the breeze alone, smooth noise and no field: no rising over fires, and sparks go
  through walls' air as if they weren't there.

*Decided (2026-12-28):* A, as recommended.

### D6. What the wind moves

- **A (recommended): the visual particles only.** Gases keep their breeze, which is the
  field's base, so the two agree in the open; near a fire or a wall, the particles show
  more than the gases do. The simulation doesn't change.
- B: gases too: a gas sways by the field's x and rises faster where it is lifted. The
  field is stepped in the tick from the world's draws, so it could: but it is worked
  out only round the view (D5), so the simulation would depend on the camera, and fire
  would rise differently off screen.

*Decided (2026-12-28):* A, as recommended.

### D7. Sight

- **A (recommended): a particle shows where its cell is seen; a glowing one also where
  the eye's view reaches it in the dark.** The sight already finds the cells its field
  of view reaches before it asks which are lit (design 0020, D5); it keeps that, a bit a
  cell. So a spark is seen in a dark cave from across it, and a mote of dust only in
  the light. Nothing shows through a wall, and nothing shows in memory: a particle is
  never remembered.
- B: seen cells only: a spark in the dark, out of the player's darkvision, is invisible,
  against the requirement.
- C: a glowing particle shows wherever it is: sparks behind a wall show through it.

*Decided (2026-12-28):* A, as recommended.

### D8. Light and drawing

- **A (recommended): drawn into the cell image at its cell, and its glow into the light
  image only.** A particle is drawn over the grid at the cell it is in, crisp, as the
  simulation's particles are. A glowing one adds its glow to the light image where it
  is drawn (`World::shown`), at its cell and falling off over 2 cells, so it lights its
  neighbours in the look. The tick's light, which the sight and `world.sees` use, never
  sees it.
- B: into the tick's light, as a glowing cell: sparks would light what the player sees,
  and what monsters see, against the requirement.
- C: drawn at its position between cells, as a sprite: smooth, but no longer a cell on
  the grid, and blurred when the camera moves by less than a cell.

*Decided (2026-12-28):* A, as recommended.

### D9. Lua, Sonde and the material table

- **A (recommended): definitions in C++, spawning from C++ and Lua, and Sonde to see
  them.** `Materials::add_particle(ParticleDef)`; `MaterialDef::emits`, `{ particle,
  chance, open, velocity, spread }`, and `MaterialDef::heat`, its lift on the wind. In
  C++ and Lua: `emit`, `emit_rect`, `emit_circle`, `emit_stencil`, `emit_from` (D3),
  `push_wind(x, y, radius, vx, vy)` and `wind_at(x, y)`. In Sonde: `sim_stats` counts
  the particles, those emitted and those dropped at the cap; `world_debug`'s `wind_at`
  and `emit`; and a surface, `render.wind`, the field round the view as colours, the
  direction as the hue and the speed as the brightness.
- B: C++ only: the roguelike's effects (a potion's splash, a scroll's flash of sparks)
  are written in Lua, and couldn't make any.

*Decided (2026-12-28):* A, as recommended.

### D10. What the roguelike uses

- **A (recommended): sparks off fire and coals, motes in the light, and drips and mist.**
  The `spark` material goes: coals and fire emit `spark` particles that glow, rise on
  the heat and swirl. Dust motes drift in lit rooms, from the walls' faces, seen only
  in the light. Water drips from the ceilings of wet rooms and mists over pools. A
  shattered potion throws glass of its own colours (`emit_from`).
- B: sparks only, as the one effect the game has today, moved to particles.

*Decided (2026-12-28):* A, as recommended.

## Design

### The material table

`include/mote/materials.h` gains `ParticleDef` and its touch:

```cpp
enum class Touch : std::uint8_t { stop, bounce, vanish };

struct ParticleDef
{
    std::string name;
    std::vector<std::uint32_t> colours;
    std::uint16_t life = 60;          // ticks
    std::uint16_t life_variation = 0;
    float gravity = 0;                // 1 falls as a cell in flight; below 0 rises
    float drag = 0.02f;               // of its speed, a tick
    float wind = 1;                   // how much the wind moves it
    Touch touch = Touch::vanish;
    float bounce = 0.4f;              // for Touch::bounce
    float friction = 0.3f;
    Colour glow = {};
    Flicker flicker = {};
};

struct Emits
{
    std::string particle;
    float chance = 0;                 // a pick, 0 to 1
    bool open = true;                 // only where it faces air or a gas
    float vx = 0, vy = 0, spread = 0; // cells a second
};
```

`MaterialDef` gains `std::optional<Emits> emits` and `float heat = 0`. `Materials` gains
`add_particle` and `particle(name)`; `CompiledMaterials` resolves the names.

### The particles

`World::Impl` keeps a `std::vector<Speck>` (position, velocity, life, kind, colour) and a
cap, 8192 by default (`World::set_particle_cap`). Each tick, after the light:

1. The wind's step (below).
2. Each speck: its life counts down; gravity and the wind's pull at its square,
   `(wind − velocity) × wind × 0.1`, change its velocity; drag slows it; it moves, a cell
   at a time along its path, as the simulation's particles do. At a cell that isn't air
   or a gas it stops, bounces (the velocity along the face's normal reversed and scaled
   by `bounce`, the rest by `1 − friction`) or vanishes. Outside the world, it vanishes.
3. Emission: 512 picks among the cells of the view (`draw(…, Purpose::emit)`); a picked
   cell whose material emits, facing the open if it must, emits one with its chance.

`World::set_view(x, y, width, height)`, called by the renderer each frame with the
camera's view, says where to pick and where the wind is worked out. With no view set, the
whole world is the view.

### The wind

A grid of squares, 4 × 4 cells, over the view and a margin of 16 squares, each a
velocity. Each tick, for each square:

- a square with any solid or powder cell in it is still;
- otherwise, its velocity moves 0.2 of the way to the mean of its four neighbours, where a
  still neighbour counts as stopping the motion into it (its component towards it is
  dropped), and 0.02 of the way to the breeze at its centre (design 0022's noise, as a
  sideways wind of 2 cells a second at most);
- its heat, the sum of its cells' materials' `heat`, lifts it: `vy −= heat × 0.5`;
- pushes from Lua add to it, falling off over their radius.

Outside the grid, the wind is the breeze. `wind_at(x, y)` reads the square, in cells a
second.

### Sight, drawing and light

- The sight keeps a bit a cell, `reached`: its field of view reached the cell this tick,
  lit or not. `Sight::reached(x, y)`.
- `World::colour` draws each speck over the grid at its cell, after the simulation's
  particles. `World::shown`, which draws what the player sees, draws a speck where its
  cell is seen, or where it is reached and the speck glows; and adds its glow to the
  light image, at its cell and its neighbours, by 1, ½ and ¼ over 2 cells.

### Lua and Sonde

| Lua | What it does |
|---|---|
| `world.emit(x, y, particle, n, vx, vy, spread)` | n particles at a point |
| `world.emit_rect(x0, y0, x1, y1, particle, chance)` | Each cell of a rectangle, with a chance |
| `world.emit_circle(x, y, radius, particle, chance)` | Each cell of a circle |
| `world.emit_stencil(x, y, rows, particle)` | Each marked cell of rows of text |
| `world.emit_from(x0, y0, x1, y1, material, particle, chance)` | Each cell of the material in the rectangle, in the cell's colour |
| `world.push_wind(x, y, radius, vx, vy)` | A gust |
| `world.wind_at(x, y)` | The wind there, in cells a second |

Each takes an optional table `{ vx, vy, spread }` after its required arguments for the
velocity, where it doesn't name one. `sim_stats` gains `specks`, `specks_emitted` and
`specks_dropped`; `world_debug` gains `wind_at(x, y)` and `emit(x, y, particle, n)`; the
renderer's Sonde surfaces gain `render.wind`.

### The roguelike

`examples/roguelike/materials.cpp`: `spark` becomes a particle (rising, gravity −0.3,
glowing, flickering, bouncing off ceilings), emitted by coals and fire, which gain heat;
`mote`, a pale speck with gravity 0, drag 0.1 and wind 1, emitted by brick's and stone's
open faces with a small chance, seen only in the light; `drip`, emitted by the
underside of brick in wet rooms (the floor script marks them, `emit_rect` each few
ticks), gravity 1, vanishing; `mist`, emitted by water's open face, rising slowly and
fading. A shattered potion calls `emit_from` over its shards.

### Testing

- A speck falls under its gravity, stops, bounces or vanishes at a cell as its kind says,
  and passes through air and gases.
- The same seed, view and calls give the same specks.
- The cap: at it, a new speck replaces the oldest, and `specks_dropped` counts.
- A material emits only in the view, and only where it faces the open when it must; a
  pool in a sleeping chunk mists.
- The wind is still in a wall, rises over a hot square, and is the breeze far from
  anything.
- A speck is drawn only where its cell is seen, a glowing one also where it is reached;
  its glow is in the light image and not in `light_at`.
- Nothing about the simulation changes with particles: a world stepped with and without
  them has the same cells.
- Lua's functions, and their errors.

### Cost

Per tick: the specks, a few reads each, at most 8192; 512 picks; the wind round the view,
about 4,000 squares for the roguelike's view of 320 × 190 cells with its margin, a few
reads each. A guess of 0.3 ms in release, measured by a mark in the implementation notes.

## Alternatives considered

- **Particles as cells of the grid,** as the roguelike's sparks are today: they wake
  chunks, light the world and are updated as gas; the cost follows the world, and the
  light they give matters for play.
- **A wind for the whole world:** the simulation could use it (D6, B), at a cost that
  grows with the world, for air nobody sees.

## Open questions

- Should a material emit on events, such as dust when a powder lands, or a splash when a
  body or a fast cell falls into a liquid?
- Should gases be moved by the wind (D6, B), with the wind worked out for the whole world?
- Should particles drift on the GPU (D1, C), once the effects want more than 8192?

## Implementation notes

"Implement design 0025: visual particles and wind" (2026-12-28):

- **The speed is a struct of its own, `EmitSpeed`,** not `World::Speed`: a struct nested
  in `World`, with default member initialisers, can't be a default argument of `World`'s
  own functions. In Lua it is the optional table D9 names.
- **The view is what was just drawn.** The engine's loop calls `World::set_view` after
  each frame with the renderer's cell image, which is the camera's view and a cell round
  it.
- **The standard table has the `spark`,** and fire and embers throw it and have `heat`:
  fire is a standard material, and a game can't change one
  ([rough edges](../rough-edges.md)). For the same reason, water doesn't mist, which D10
  asked for; it waits on that rough edge.
- **A still square's heat lifts the square above it.** Coals and embers are solid, so the
  square they are in is still (D5): as designed, their heat lifted nothing.
- **The wind was too slow as designed:** 2.7 ms a tick in a debug build for the
  roguelike's view, reading 16 cells and the breeze's noise for each of about 9,000
  squares. A square's cells are now read again only when its chunk changed, or a body
  covered it this tick or the last (a body moves without waking its chunk); the breeze
  is read for a row in eight a tick; and the buffers are kept. Then 0.85 ms in debug. A
  release benchmark of a 640 × 384 world of rooms: the tick costs 69 µs more with
  particles, for the roguelike's view, and 120 µs with the whole world in view.
- **A broken bottle throws `shard`s from a point,** in glass's colours, not `emit_from`
  over its cells: when it breaks, its cells are flying as the simulation's particles,
  not in the grid.
- **Drips come from Lua,** as the design said: the floor keeps the ceilings near water
  and, every 3 ticks, drips from one picked by the tick.
- **A speck that stops stays,** even if what it stopped against goes. It lives a few
  seconds at most.
- **`World::colour` draws every speck;** `World::shown` draws them by the sight. Where a
  glowing speck shows on a cell that isn't seen, the cell's light is the speck's glow.
- **Checked in the game:** on floor 1, about 120 specks, most of them motes. With coals
  beside the player, `wind_at` gave −4.1 cells a second upwards just above them, −2.8
  higher up, and 0 at the ceiling and inside walls and the player's body.

## References

- [CPUParticles2D](https://docs.godotengine.org/en/stable/classes/class_cpuparticles2d.html),
  [ParticleProcessMaterial](https://docs.godotengine.org/en/stable/classes/class_particleprocessmaterial.html)
  and [Particle systems (2D)](https://docs.godotengine.org/en/stable/tutorials/2d/particle_systems_2d.html),
  the Godot documentation.
- [Air.cpp](https://github.com/The-Powder-Toy/The-Powder-Toy/blob/master/src/simulation/Air.cpp),
  The Powder Toy.
- [Sandspiel](https://github.com/MaxBittker/sandspiel), and
  [WebGL-Fluid-Simulation](https://github.com/PavelDoGreat/WebGL-Fluid-Simulation).
