# 0003: The pixel grid, its tick and the sandbox

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-27 |
| **Updated** | 2026-12-27 |
| **Implemented in** | "Implement design 0003: the pixel grid, its tick and the sandbox" (2026-12-27) |
| **Updated by** | [0005](0005-rigid-bodies.md) (the cell's body bytes, and the tick), [0006](0006-scripting.md) (the loop's hooks), [0019](0019-the-gpu-renderer-and-the-camera.md) (D8: the cell image and the camera), [0020](0020-light-sight-and-memory.md) (the material table's light, and the tick), [0022](0022-how-gases-rise.md) (D2 and D3: how a gas rises, and the update order), [0023](0023-how-materials-look.md) (D2: a cell's variant from a pattern), [0024](0024-coatings.md) (the cell's spare flags hold its coating, and the tick grows them), [0025](0025-visual-particles-and-wind.md) (the tick steps visual particles and the wind), [0028](0028-liquids-that-settle.md) (how a liquid moves sideways, and a liquid cell's `vx`), [0033](0033-the-order-of-the-chunks.md) (D5: the order of the checkerboard's passes), [0034](0034-falling-and-spreading.md) (D2: how powders and liquids move), [0035](0035-fire-water-oil-and-steam.md) (D3: which cells a swap marks as moved), [0037](0037-steam-and-smoke-in-a-room.md) (D1, D2, D6: a gas spreads only under a ceiling, a lifetime counts down by chance, and a gas cell's `vx` holds its churn), [0066](0066-settings-for-scripts-and-a-per-frame-hook.md) (D7: `Game::on_frame` and `RunConfig::args`), [0067](0067-changing-a-standard-material.md) (D2: `Materials::replace`) |
| **Related** | [0002](0002-layout-build-and-dependencies.md) (layout, build and dependencies) |

## Summary

Milestone 1 of the roadmap: the engine's simulated world. A grid of 8-byte cells in
64×64 chunks, each with a dirty rectangle, updated bottom-up on a fixed 60 Hz tick.
Seven materials (sand, water, oil, stone, wood, acid and fire), plus the smoke and steam
they make. Materials are data: a table of properties, and a table of reactions between
neighbours. The engine owns the loop: it pumps Sonde, runs the ticks, draws the world as a
texture on a quad, and then the game's ImGui panels. The sandbox gets a material brush,
pause and single-step. Agents see the world through two Sonde objects, `sim_stats` and
`world_debug`, and through timing marks on each stage of the tick.

## Motivation

0002 left a window with an ImGui panel and nothing in it. Everything later in the roadmap
stands on the grid: rigid bodies (milestone 2) lift and stamp themselves into it, Lua
(milestone 3) spawns and carves through it, and the player (milestone 4) walks on it. So
its data layout, its update order and its loop are decided here, and later documents
build on them.

**Goals:**
- The seven materials behave recognisably: sand piles, water and oil find their level
  and oil floats on water, fire spreads through wood and oil and leaves smoke, acid eats
  stone and wood.
- A full-screen grid (640×384 cells) holds 60 ticks a second on one core, with the
  sandbox's frame time measured by Sonde timing marks.
- A tick is deterministic: the same world, seed and inputs give the same next world.
  Tests and an agent's scenarios rely on it.
- An agent can set up a scenario (spawn, carve, pause, step) and read the result through
  Sonde, without a mouse.
- The update order, the cell layout and the chunking leave room for multithreading
  (the checkerboard of chunks) and for rigid bodies (a cell's body slot), without
  building either now.

**Non-goals:**
- Rigid bodies, Box2D, free-flying particles and the lift/stamp loop: milestone 2.
- Lua, and materials defined in it: milestone 3. This document's material table is
  shaped so Lua can add to it later.
- Temperature, heat transfer and phase changes by temperature (lava, ice). The cell's
  `life` byte is a lifetime here; a later document may give temperature a byte of its own.
- Worlds larger than the screen, scrolling and streaming chunks.
- Audio.

## Prior art

Opened on 2026-12-27.

- **Noita** (Nolla Games). The GDC 2019 talk, "Exploring the Tech and Design of Noita"
  (<https://gdcvault.com/play/1025695/Exploring-the-Tech-and-Design>), has no transcript
  that could be opened. Read instead: Petri Purho's interview,
  <https://80.lv/articles/noita-a-game-based-on-falling-sand-simulation/>.
  - The world is in "64×64 chunks", and each "keeps a dirty rect".
  - The world updates "from the bottom up".
  - Threads update chunks "in a checker pattern", four times. A pixel moves within its
    chunk "plus 32 pixels in each cardinal direction", which is what makes it safe.
  - A per-pixel frame counter was considered, but across threads it would need atomics.

  The interview doesn't confirm alternating the scan direction, or how Noita avoids
  updating a pixel twice. *Used:* chunks, dirty rectangles, bottom-up order, and the
  checkerboard with its 32-cell bound (D3, D4, D5).
- **The Powder Toy** (<https://github.com/The-Powder-Toy/The-Powder-Toy>):
  - Particles live in an array, with a grid of ids beside it (`pmap` in
    `src/simulation/Simulation.h`), visited in particle order, not by position.
  - Each element is a table of properties (`Weight`, `Falldown` for its state,
    `Flammable` and so on, in `src/simulation/Element.h`), plus an update function of
    its own (`src/simulation/elements/WATR.cpp`).
  - Whether one particle can displace another is precomputed from the weights into a
    table, `can_move[moving][destination]` (`src/simulation/SimulationData.cpp`).
  - Randomness is one xoroshiro128+ generator for the simulation.

  *Used:* the property table and the precomputed displacement table (D2). *Not
  suitable:* an update function per element (D2, B) and one generator (D6, C).
- **Sandspiel** (<https://github.com/MaxBittker/sandspiel>, `crate/src/lib.rs`,
  `crate/src/species.rs`, `js/render.js`):
  - A cell is 4 bytes: a species, two bytes for the species' own use, and a `clock`
    byte.
  - A cell whose clock is one ahead of the wrapping generation counter has already
    moved this tick; setting a cell stamps the clock. So nothing has to be cleared
    between ticks.
  - The cells are uploaded each frame as an RGBA texture, as they are, and coloured in a
    shader by species, with noise.
  - Randomness is a seeded SplitMix64.

  *Used:* the clock idea, as one parity bit (D1). *Not suitable:* 4-byte cells (D1, C).
  *Watched:* colouring in a shader (D8, B).
- **John Jackson, "Recreating Noita's Falling Sand Simulation in C and OpenGL".** The
  article (gamedev.net) answered 403. Read instead: its source,
  <https://github.com/GameEngineering/EP01_SandSim> (`source/main.c`).
  - It updates "bottom up", in place, alternating the x direction each frame.
  - A per-cell "updated" flag is cleared by a second pass over the grid every frame.
  - Liquids spread up to `spread_rate` cells sideways (water: 5).
  - Displacement is coded per pair of materials, with no density table.
  - The colours are written to an RGBA buffer, shown through a nearest-filtered texture.

  *Used:* in-place bottom-up updates with alternating direction (D3), spread by cells a
  tick, and the CPU-coloured buffer (D8). *Not suitable:* the clearing pass, which D1's
  parity bit avoids.
- **winterdev, "Falling sand simulations"** (<https://winter.dev/articles/falling-sand-simulations>)
  **and "Falling sand worlds"** (<https://winter.dev/articles/falling-sand-worlds>):
  - Moves are collected first and carried out at the end, picking at random between
    sources that target the same cell.
  - The second article grows each chunk's dirty rectangle by a margin, keeps it double
    buffered, wakes neighbouring chunks at the edges, and threads chunks with a pool
    and locks rather than a checkerboard.

  *Used:* double-buffered dirty rectangles and waking neighbours (D4). *Not suitable:*
  collecting moves (D3, B), and locks between chunks (D5).
- **Glenn Fiedler, "Fix Your Timestep!"** (<https://gafferongames.com/post/fix_your_timestep/>):
  - It runs fixed steps from an accumulator of real time.
  - It warns of the "spiral of death" and caps the frame time it accepts. It also
    suggests a cap on steps per frame.
  - It interpolates the drawing between the last two states.

  *Used:* the accumulator and a cap of steps per frame (D7). *Not suitable:*
  interpolation, since cells have no positions between cells.
- **SDL3's timers** (<https://wiki.libsdl.org/SDL3/SDL_GetTicksNS>,
  <https://wiki.libsdl.org/SDL3/SDL_GetPerformanceCounter>):
  - `SDL_GetTicksNS` counts nanoseconds since SDL started, and is safe from any thread.
  - Neither page promises a resolution.

  *Used:* `SDL_GetTicksNS` for the accumulator (D7). Its real resolution on each
  platform is for the implementation notes.
- **Sonde's `<sonde/threadport.h>`** (Sonde 1.24):
  - A `PortObject` has functions to read and write its values, named methods for
    `object_invoke`, and a table for `model_read`. All of them run inside `pump()`, on
    the game's thread.
  - A `Snapshot` publishes values without waiting.

  *Used:* `PortObject` for both objects (D9). *Not suitable:* a `Snapshot` alone
  (D9, B).

- **Taskflow** (<https://github.com/taskflow/taskflow>), suggested by the maintainer:
  - It is a task-parallel library: header-only, MIT-licensed, at v4.1.0, and in vcpkg.
  - Its GPU offloading uses CUDA Graph only, so it doesn't help on macOS.

  *Watched:* for the thread pool that D5 leaves to a later document, where the four
  checkerboard passes would be a task graph with a barrier between passes. That
  document should compare it with a plain `std::jthread` pool.

No stateless hash for the randomness was found in these sources (D6, A is Mote's own).
SplitMix64's output function is the hash: Sandspiel uses it as a generator.

## Decisions

### D1. The cell

- **A (recommended): 8 bytes, as the initial design has it, with a tick parity bit in
  place of "updated this tick".**

  ```cpp
  struct Cell {
      std::uint16_t material; // index into the material table; 0 is air
      std::uint8_t variant;   // colour variant, from noise when the cell is made
      std::uint8_t life;      // ticks left, for materials with a lifetime (fire, smoke)
      std::uint8_t flags;     // bit 0: parity of the tick that last moved it;
                              // bit 1: part of a rigid body (milestone 2)
      std::int8_t vx, vy;     // coarse velocity, cells a tick
      std::uint8_t body;      // rigid body slot, 0 for none (milestone 2)
  };
  static_assert(sizeof(Cell) == 8);
  ```

  A 64×64 chunk is then 32 KiB, and moving a cell is one 8-byte copy. The parity bit says a cell already
  moved this tick without a pass to clear the flags: a cell is skipped when its bit equals
  the tick's parity, and a move sets it. This is Sandspiel's clock byte in one bit.
  Noita's interview notes that a per-cell counter needs atomics across threads. The
  parity bit doesn't: in the checkerboard (D5), only one thread writes a cell in a pass.
- B: structure of arrays: one array each of materials, variants, lifetimes and so on. It
  reads a material-only pass (the renderer, counting) faster and suits SIMD. But a move
  touches six arrays, and most of the tick moves cells.
- C: 4 bytes (an 8-bit material, variant, lifetime and flags). Half the memory, but 256
  materials at most, and no velocity or body slot, which milestones 2 and 4 need.

*Decided (2026-12-27):* A, as recommended.

### D2. How materials are defined

- **A (recommended): a table of properties, generic movement by state, and a table of
  reactions.**
  - Each material is a row: its name, its state (solid, powder, liquid or gas), its
    density, its colours, how far it spreads sideways in a tick, whether it burns and how
    easily, its lifetime, and what it becomes when its lifetime runs out.
  - The engine moves cells by their state: one routine for powders, one for liquids, one
    for gases; solids don't move.
  - Whether a moving cell can displace another is precomputed from the densities into a
    table, `can_displace[moving][destination]`, as The Powder Toy does.
  - Reactions are rules between neighbours: "fire next to wood: the wood becomes fire,
    with probability p", "acid next to stone: both become air, with probability p". A
    tick checks a cell's four neighbours against its material's rules.
  - Materials get ids when they are registered, at startup. Lua (milestone 3) adds rows
    and rules to the same tables.

  The behaviour then lives in data that a tool, a test or an agent can read, and a new
  material needs no engine code unless it needs a new kind of behaviour.
- B: a function per material, as The Powder Toy writes its elements. Anything is
  possible, but every material is engine code, and Lua would have to call per cell,
  which the initial design rules out ("never invoke Lua per-pixel").
- C: materials in Lua from the start. That is milestone 3's work, and puts LuaJIT in
  the hot loop's design before it is in the build.

*Decided (2026-12-27):* A, as recommended.

### D3. The update order

- **A (recommended): one buffer, updated in place, bottom row first, with the direction
  along each row alternating.**
  - Rows go bottom to top, so a falling cell moves into space already settled this tick
    instead of being moved twice.
  - Within a row, the direction alternates (left to right on even rows of even ticks,
    and so on), so liquids and gases don't drift one way.
  - The parity bit (D1) skips a cell that moved into a row not yet visited.
  - A cell moves at most 32 cells in a tick, as the initial design says, which bounds how
    far a chunk's update reaches into its neighbours (D5).
- B: two buffers, reading the last tick and writing the next. No order effects, but two
  cells can claim the same target, which needs a resolution pass, and the memory doubles.
- C: Margolus neighbourhoods (2×2 blocks, offset on alternate ticks). Order-free and
  parallel by construction, but liquids spread and gases rise differently, slower and
  with visible block artefacts, and the techniques published for games are for A.

*Decided (2026-12-27):* A, as recommended.

### D4. Which cells a tick visits

- **A (recommended): chunks of 64×64 cells, each with a dirty rectangle, from the
  start.**
  - Each chunk keeps the rectangle of cells that changed this tick, grown by one cell,
    and the next tick visits only that rectangle. A chunk with an empty rectangle sleeps
    and costs nothing.
  - A change at a chunk's edge marks the neighbouring chunk too.
  - The world is a fixed grid of chunks, its size set when it is made: the sandbox's is
    10×6 chunks, 640×384 cells.

  A settled world then costs almost nothing per tick, and the chunks are what the
  checkerboard (D5) and milestone 2's bodies work in.
- B: visit every cell each tick, and add chunks later. Simpler to start, and 245,760
  cells may fit the budget. But the update order and the reach of a move would be
  designed twice, and a mostly settled world would cost as much as a busy one.

*Decided (2026-12-27):* A, as recommended.

### D5. Threads

- **A (recommended): one thread now, in the checkerboard's order.**
  - The tick visits chunks in four passes, as the checkerboard of 2×2 blocks of chunks
    would (all chunks at even x and even y, then odd x and even y, and so on), on one
    thread.
  - The rules that make the checkerboard safe hold from the start: a chunk's update
    writes only within 32 cells of the chunk (D3), and no state is shared between chunks
    of one pass except through the cells.
  - A thread pool comes in a later document, when the timing marks show the tick needs
    it, with ThreadSanitizer in CI as the review guide asks.
- B: the pool now (`std::jthread`, four passes, a barrier between them). Faster from the
  start, but every grid change is then a concurrency change, before there is a
  measurement saying it is needed.

*Decided (2026-12-27):* A, as recommended.

### D6. Randomness

- **A (recommended): a hash of the world's seed, the tick and the cell's position, with
  no state.**
  - A choice (fall left or right first, whether a reaction happens) uses
    `hash(seed, tick, x, y, purpose)`, for example SplitMix64 or PCG's output function over
    the packed inputs.
  - The result depends on where and when, not on the order cells are visited, so a tick
    is deterministic now and stays deterministic when chunks run on threads (D5).
- B: a generator per chunk, carried from tick to tick. Deterministic only while the
  chunks keep their order, and a chunk that sleeps changes every later draw.
- C: one global generator. Simplest, and nondeterministic as soon as there are threads.

*Decided (2026-12-27):* A, as recommended.

### D7. Who owns the loop

- **A (recommended): the engine, with the game as callbacks.**
  - `mote::run(game, config)` makes the window and the world, and loops: pump Sonde, take
    the events, run the ticks that are due, draw the world, then the game's ImGui panels,
    and present.
  - Ticks are fixed at 60 a second, from an accumulator of real time (SDL's
    nanosecond clock). At most 4 run in a frame; time beyond that is dropped, so a slow
    frame can't snowball (the "spiral of death").
  - The world is drawn as it is after the last tick, without interpolation: cells don't
    have positions between cells.
  - Pause and single-step belong to the loop, so the sandbox's buttons and Sonde's
    `sim_stats` drive the same thing.
  - The game implements `mote::Game`: `on_tick(world)` after each tick, `on_event(event)`
    for input, `on_ui(world)` for its panels.

  The initial design fixes the order of a frame (Sonde first, while the state is
  consistent; marks on each stage). Owning the loop keeps that order the same in every
  game. This replaces 0002's placeholder `mote::Window` in the public API.
- B: the game owns the loop, and the engine gives it `World::step()`, a renderer and the
  window. More freedom, but each game would have to get the order, the accumulator and
  the Sonde pump right, and pause and step would differ between games.

*Decided (2026-12-27):* A, as recommended.

### D8. Drawing the world

- **A (recommended): colour the cells into an RGBA buffer on the CPU, and upload it
  whole each frame.**
  - Each cell's colour comes from its material's palette and its variant.
  - The buffer is uploaded with `glTexSubImage2D` to a `GL_NEAREST` texture the size of
    the world, drawn on a quad at the largest whole multiple that fits the window, with
    bars around it.
  - At 640×384 that is under 1 MiB a frame.
- B: upload the cells themselves (material and variant) as an integer texture, and
  colour them in a shader from a palette texture. A quarter of the upload, and effects
  (glow, lighting) later belong in a shader anyway. But a colour is then two textures and
  a shader away from the cell, which is harder to check in a test or a Sonde read.
- C: upload only the dirty rectangles. Less to send, but more uploads, and the full
  upload costs too little to be worth it.

*Decided (2026-12-27):* A, as recommended.

### D9. What Sonde shows

- **A (recommended): the two objects of the initial design, on the game loop's port,
  and marks on each stage.**
  - `sim_stats` (class `mote::SimStats`): `tick`, `paused` (writable), `ticks_per_frame`,
    `awake_chunks`, `updated_cells` (in the last tick), and a method `step_once`.
  - `world_debug` (class `mote::WorldDebug`): methods `spawn_circle(x, y, radius,
    material)`, `carve_circle(x, y, radius)`, `material_at(x, y)`, `count_material(x, y,
    radius, material)` and `clear()`; and a table (`model_read`) of the materials, with
    their ids and properties.
  - Marks, with the tick as the id: `tick.start`, `tick.grid_done`, and per frame
    `frame.start`, `render.done`. `sonde marks --legs tick.start,tick.grid_done` then
    times the grid.
  - Materials are named by their names in both objects (`"sand"`), not their ids, which
    are assigned at startup.
- B: a read-only `Snapshot` of the stats, published every tick. It never waits, but
  agents can't set up scenarios with it, which is the point of `world_debug`.

*Decided (2026-12-27):* A, as recommended.

## Design

The whole picture, as decided.

### The public API

```cpp
namespace mote {

enum class State : std::uint8_t { solid, powder, liquid, gas };

struct MaterialDef {
    std::string name;
    State state;
    float density;                  // relative: air 0, water 1
    std::vector<std::uint32_t> colours; // RGBA, picked by a cell's variant
    std::uint8_t spread = 0;        // cells a tick a liquid or gas moves sideways
    std::uint8_t lifetime = 0;      // ticks; 0 for none
    std::string becomes = "air";    // what it becomes when its lifetime runs out
};

struct Reaction {
    std::string material, neighbour; // when `material` is next to `neighbour`,
    std::string material_becomes, neighbour_becomes;
    float probability;               // a tick, per neighbouring pair
};

class Materials {
public:
    MaterialId add(MaterialDef);                // ids from 1; 0 is air
    void add(Reaction);
    MaterialId id(std::string_view name) const; // throws for an unknown name
    const MaterialDef &operator[](MaterialId) const;
};

class World {
public:
    World(const Materials &, int chunks_x, int chunks_y, std::uint64_t seed);
    void step();                                  // one tick
    std::uint64_t tick() const;
    int width() const, height() const;            // in cells
    MaterialId material_at(int x, int y) const;   // air outside the world
    void spawn_circle(int x, int y, int radius, MaterialId);
    void carve_circle(int x, int y, int radius);  // to air
    std::size_t count(int x, int y, int radius, MaterialId) const;
    void colour(std::span<std::uint32_t> rgba) const; // width() × height()
};

class Game {
public:
    virtual ~Game() = default;
    virtual void on_tick(World &) { }
    virtual void on_event(const Event &) { }
    virtual void on_ui(World &) { }
};

struct RunConfig { std::string title; int chunks_x = 10, chunks_y = 6; std::uint64_t seed = 1; };
int run(Game &, Materials, const RunConfig &);    // returns main()'s exit code

Materials standard_materials();                   // the seven, with smoke and steam
}
```

`Cell`, `Chunk` and the movement routines stay in `src/`. `mote::Window` (0002's
placeholder) moves into `src/` as part of `run()`. `Event` is a small engine type
(mouse button and position in world cells, key, quit), so games don't see SDL.

### The tick

1. `tick.start` mark. Flip the tick's parity.
2. For each of the four checkerboard passes, for each chunk of the pass that is awake,
   for each row of its dirty rectangle from the bottom, in the row's direction:
   1. Skip the cell if its parity bit equals the tick's.
   2. If it has a lifetime, count it down; at zero it becomes its `becomes`.
   3. Check its reactions against its four neighbours, each with its probability from the
      hash (D6).
   4. Move it by its state (below), up to 32 cells, setting its parity bit.
   5. Grow the chunk's next dirty rectangle around every cell that changed, marking a
      neighbouring chunk when a change is at the edge.
3. `tick.grid_done` mark. Swap each chunk's next dirty rectangle in.

**Moving by state:**
- *Powder:* down if the cell below is air, a liquid or a gas lighter than it; else down
  and to one side, the side from the hash; else stay. Falling builds `vy` by one a tick,
  up to the cap; landing resets it.
- *Liquid:* as a powder, then sideways up to `spread` cells into air or a lighter liquid
  or gas. A liquid sinks through a lighter one by swapping (water under oil).
- *Gas:* up, up and to one side, then sideways, through anything lighter; air is the
  lightest.
- *Solid:* doesn't move. Reactions and lifetimes still apply.

### The materials

| Material | State | Density | Spread | Lifetime | Reactions |
|----------|-------|---------|--------|----------|-----------|
| sand | powder | 1.6 | | | |
| water | liquid | 1.0 | 5 | | extinguishes fire (fire → steam) |
| oil | liquid | 0.8 | 3 | | burns (→ fire), easily |
| stone | solid | 2.5 | | | eaten by acid |
| wood | solid | 0.7 | | | burns (→ fire); eaten by acid |
| acid | liquid | 1.1 | 4 | | eats stone and wood (both → air) |
| fire | gas | 0.0005 | 1 | 30–60 | becomes smoke |
| smoke | gas | 0.0008 | 2 | 120 | becomes air |
| steam | gas | 0.0006 | 2 | 180 | becomes water, rarely; else air |

The numbers are a start, to be tuned in the sandbox; the tests check behaviour, not them.

### The loop

Per frame: `frame.start` mark, `pump()` the Sonde port, take SDL's events (ImGui first;
then the game's `on_event`), add the frame's real time to the accumulator, and while at
least a tick's worth is there and fewer than 4 ran (or once, for a single step while
paused), `World::step()` and `on_tick`. Then colour the world into the RGBA buffer, upload
it, draw the quad, `on_ui`, the engine's own debug panel (tick, awake chunks, pause and
step, a chunk overlay toggle), `render.done` mark, and present.

### The sandbox

The material brush: pick a material in a panel, paint with the left mouse button, carve
with the right, a slider for the radius. Pause, single-step and the stats are the
engine's panel. A bottom row of stone and two stone walls make a basin to play in.

### Tests

- *Conservation:* spawn a known amount of sand, water and oil, run 600 ticks; the counts
  are unchanged.
- *Settling:* a column of sand becomes a pile no steeper than 45°; a block of water
  becomes a layer one row deep at most different from flat.
- *Density:* oil poured under water ends above it.
- *Reactions:* fire in a box of wood leaves no wood and, eventually, no fire or smoke;
  acid on a slab of stone eats through it.
- *Determinism:* two worlds with the same seed and inputs are identical, cell for cell,
  after 1,000 ticks; a different seed gives a different world.
- *Sleeping:* a settled world has no awake chunks.
- *Benchmark:* a `BENCHMARK` of one tick of a full, busy 640×384 world.

## Implementation notes

From "Implement design 0003: the pixel grid, its tick and the sandbox" (2026-12-27).

- **D1's parity bit doesn't survive sleeping chunks.** A cell is skipped when its bit
  equals the tick's parity. A cell that is visited and doesn't move keeps its bit, and
  so does every cell of a chunk that sleeps; two ticks later the parity is back to that
  bit, and the cell would be skipped though it never moved. One bit can't tell "moved
  this tick" from "moved two ticks ago". So bit 0 of `flags` is a *moved* flag: set
  when a cell moves or changes, and cleared at the end of the tick from a list of the
  positions that set it. Each chunk keeps its own list, so the checkerboard's threads
  (D5) still write only their own. The cell is still 8 bytes.
- **The moved flag travels with the cell,** so a position has to be listed every time
  a flagged cell lands on it, even if the cell was already flagged elsewhere. The first
  version listed a position only when its flag went from clear to set: a flagged cell
  swapped onto an unlisted position kept its flag for ever, was never visited again,
  and its chunk went to sleep around it. The fire test found it: fire and smoke froze
  in mid-air.
- **A reaction that could still happen keeps its cell awake.** Acid resting on stone
  doesn't move, so its chunk would sleep before the reaction's draw ever came up. When
  a cell has a neighbour it could react with, the tick wakes it for the next tick.
- **Wood burns as embers, a material the design's table doesn't have.** Fire is a gas:
  wood that became fire rose off at once, and the fire never reached the wood below.
  Wood next to fire becomes *embers*, a solid with a lifetime that spreads through wood,
  gives off fire into the air beside it, and leaves smoke. Water turns embers to smoke.
  It is all data in `standard_materials()`, through D2's tables; no engine code.
- **Steam always becomes water** when its lifetime runs out, where the table said
  "water, rarely; else air". A material has one `becomes`, and a chance between two
  would be a new kind of rule. The amounts are small.
- **Gases spread sideways only into heavier gases,** and liquids only into lighter ones,
  through a third precomputed table beside D2's `can_displace` (here `sinks_into` and
  `rises_into`, one for each direction).
- **Falling gathers speed,** one cell a tick per tick, up to 8 cells a tick, under the
  32-cell bound of D3.
- **`World` has a few more calls than the design's sketch:** `fill_rect()`, `clear()`,
  `seed()`, `materials()`, `awake_chunks()`, `updated_cells()`, and `count()` over the
  whole world. `Game` has `on_start()`. `RunConfig` has `name` (the game's name in
  Sonde) and `frame_limit`, for scripted runs.
- **`mote::Introspection` is no longer public.** `run()` owns Sonde now, so the class
  moved into `src/`; `<mote/introspection.h>` keeps `introspection_available()`. Its
  port objects are added after the world is made and removed before it ends.
- **`step_once` runs the tick inside the request,** and returns the new tick, rather
  than asking the loop for one. An agent then reads the result in the next call with no
  waiting. It pauses the loop first.
- **Checked by using it** (macOS, Apple silicon):
  - `ctest`: 21 tests pass in `ci` and in `dev`. The benchmark is tagged `[.]` and run
    by hand: `build/release/tests/mote-tests "[benchmark]"` measured one tick of a busy
    640×384 world (16 columns each of sand and water falling) at 4.2 ms in `release`.
  - The sandbox, through Sonde: `sim_stats.paused` set to true; `world_debug.clear`;
    a stone disc of radius 30 (2,821 cells) and an acid disc of radius 15 above it;
    121 calls of `step_once`. The stone went down to 2,569 cells, and `material_at`
    below the disc still read "stone". Wrong input came back as errors: `no material
    "lava"`, `"y" must be a whole number`, `"radius" must be within ±1000000`.
    `model_read` listed the 11 materials.
- **Circles visit only the cells inside the world.** Review found that a radius from
  Sonde was unbounded: `spawn_circle` with a radius of a million would have looped
  4×10¹² times on the game's thread, and squared past `int`. The loops are clamped to the
  world and use 64-bit distances, and `world_debug` refuses numbers beyond ±1,000,000.
  - With 16 discs of sand and water falling in the `dev` build (Debug), `sonde marks`
    timed `tick.start → tick.grid_done` at p50 17 ms, p99 27 ms: under 60 ticks a
    second, so the loop's cap of 4 ticks a frame dropped time as D7 says. Frames took
    8.3 ms at p50 once the world had settled. The `release` build has no Sonde, so its
    tick was measured by the benchmark above.
  - Painting with the mouse wasn't driven: Sonde can't move SDL's pointer. The brush
    goes through `World::spawn_circle()`, which the tests and `world_debug` use.

## Open questions

- Are 64×64 chunks right for this world size (60 chunks), or would 32×32 sleep better?
  The marks will say, once the sandbox runs.
- Where `life` goes once temperature arrives: a byte of its own (a 9-byte cell is a bad
  size), or shared, as the initial design's `lifetime_or_temp`.

## References

- The initial design document (not in the repository), sections 2.1, 2.3, 3, 5 and 7.
- Sonde's `<sonde/threadport.h>`: `PortObject` (values, methods and a table) and
  `Snapshot`, used in D9.
- [0002](0002-layout-build-and-dependencies.md): `mote::Introspection`, `MOTE_MARK` and
  the placeholder `mote::Window` that D7 replaces.
