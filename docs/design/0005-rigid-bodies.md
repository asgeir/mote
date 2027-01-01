# 0005: Rigid bodies made of pixels

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-27 |
| **Updated** | 2026-12-27 |
| **Implemented in** | "Implement design 0005: rigid bodies made of pixels" (2026-12-27) |
| **Updates** | [0003](0003-the-pixel-grid.md) (the cell's body bytes, and the tick) |
| **Updated by** | [0015](0015-water-flows-round-bodies.md) (what a body displaces flows round it), [0038](0038-bodies-that-break-keep-their-motion.md) (D8: the velocity a piece starts with, and when it is first stamped), [0056](0056-bodies-made-inside-terrain.md) (a body made in terrain is moved to where it fits), [0070](0070-maths-the-same-on-every-platform.md) (D9: the maths is made the same on every platform too) |
| **Related** | [0002](0002-layout-build-and-dependencies.md) (dependencies) |

## Summary

Milestone 2 of the roadmap: objects made of pixels (crates, boulders, planks, debris) that
move as rigid bodies under Box2D v3, and stay pixels in the world: they burn, dissolve and
break like the rest of it. A body keeps its own small grid of cells. Each tick:
- the grid runs with every body stamped into it, so its pixels are obstacles and
  reactions can damage them;
- the moving bodies are lifted out, and the damage is read back;
- a damaged body is rebuilt, and split if it broke in two;
- Box2D steps;
- each moving body is stamped back where Box2D put it. Sand, water or smoke in the way
  is thrown out as a free particle, which lands back in the grid when it hits something.

A body's collision shape comes from its outline (marching squares, simplified, then
triangulated). The terrain's comes from the solid and powder cells near moving bodies, as
Box2D chains.

## Motivation

The game's hook is a dungeon where everything is pixels and physics: doors that splinter,
boulders that roll, bridges that break, potions that shatter. The grid of 0003 moves
cells one at a time and can't make an object hold together, fall as one and tumble.
Milestone 3 (Lua) and 4 (the player, weapons, thrown potions) both spawn, hit and carve
bodies, so how they work is decided here.

**Goals:**
- Bodies fall, tumble, collide with each other and with the terrain, and come to rest.
- A body is pixels: fire burns it, acid eats it, a carve cuts it, and a body cut in two
  becomes two bodies.
- A body moving into sand, water or smoke pushes it aside, with a splash; wood floats on
  water and stone sinks.
- A tick stays deterministic (0003's goal).
- A sandbox full of bodies keeps 60 ticks a second on one core, in the `release` build.
- An agent can spawn bodies, push them and read them through Sonde.

**Non-goals:**
- Terrain that breaks off and falls as a body (cave-ins). The roguelike wants it; it
  needs a way to decide what is attached, which is a design of its own.
- Joints (hinged doors, ropes, chains of planks).
- Bodies made from images: milestone 3 brings assets with Lua. Here bodies are made from
  shapes (box, circle) and from a mask of cells, through the API.
- Threads for Box2D (0003, D5, applies: one thread until the marks say otherwise).
- Characters: the player of milestone 4 isn't a pixel body.

## Prior art

Opened on 2026-12-27.

- **Noita** (Nolla Games). The GDC 2019 talk, "Exploring the Tech and Design of Noita"
  (<https://youtu.be/prXuyMCgbTc>), read through its machine captions (about 05:42 to
  09:17); the slides on GDC Vault couldn't be opened.
  - Box2D does the rigid bodies: "i'm using box 2d for the rigid body stuff".
  - A body's pixels know their material and their body. Marching squares gives the
    outline, Douglas–Peucker reduces it, and a triangulation turns it into Box2D shapes.
  - Each frame the body pixels are taken out of the world, the sand and Box2D each step
    once, and the pixels are put back. A pixel in the way is taken out and thrown into
    the particle system: that is where splashes come from.
  - A destroyed body pixel means the outline and the Box2D body are made again.
  - The static world gets outlines only (marching squares and Douglas–Peucker, no
    triangles), and only where rigid bodies are, or will be.

  The 80.lv interview (<https://80.lv/articles/noita-a-game-based-on-falling-sand-simulation/>)
  adds that a destroyed pixel can split the body, and that collapsing terrain becomes
  bodies. *Used:* the outline pipeline (D4), the outlines of the terrain near bodies (D5),
  displacement into particles (D6, D7), rebuilding on damage (D8). *Not suitable:* taking
  bodies out during the sand's step (D2, B), since then the sand can't damage them.
- **Box2D v3.2.0** (<https://github.com/erincatto/box2d>, tag v3.2.0, the version
  vcpkg's baseline pins; `docs/` in the repository):
  - It is "tuned to work well with moving shapes between 0.1 and 10 meters". Using pixel
    units without calling `b2SetLengthUnitsPerMeter()` is listed as a common mistake;
    that call only rescales the tolerances (`B2_LINEAR_SLOP` is 0.005 m).
  - A polygon is convex with at most 8 vertices (`B2_MAX_POLYGON_VERTICES`).
    `b2ComputeHull` returns an empty hull for points that are too close or in a line,
    and `b2MakePolygon` on an empty hull gives a 1 m box in a release build: the hull's
    count must be checked.
  - Chains are one-sided, massless, for static bodies, "an efficient way to… construct
    your static game worlds". A loop has at least 3 points, more than a slop apart, and
    mustn't cross itself (not checked).
  - Destroying a shape destroys its contacts. When adding many shapes, create them with
    `updateBodyMass = false` and call `b2Body_UpdateMassFromShapes` once.
  - It is "deterministic across thread counts and platforms", following the order bodies,
    shapes and joints were created in; Box2D builds itself with `-ffp-contract=off`, and
    "you can break determinism by choosing different compiler flags".
  - No sample does destruction or pixel terrain; "Recreate Static" recreates a static body
    every step.

  *Used* throughout (D3, D4, D5, D9).
- **FallingSandSurvival** (PieKing1215, <https://github.com/PieKing1215/FallingSandSurvival>,
  BSD-3-Clause, archived; `world.cpp` `updateRigidBodyHitbox`, `Game.cpp`):
  - Box2D v2 in pixel units, unscaled.
  - Marching squares, Douglas–Peucker with a tolerance of 1 pixel (outlines under 3 points
    skipped), holes removed, ear-clipping into triangles, one shape per triangle.
  - Each frame a body's pixels are rotated into the world and written to the nearest
    cell. Sand or liquid there is thrown out as a particle, and the body's velocity is
    multiplied by 0.99 (sand) or 0.998 (liquid), as drag.
  - Next frame each pixel is looked for where it was written; one that isn't there was
    destroyed.
  - Static terrain goes through the same pipeline, per chunk, into triangles.

  *Used:* the tolerance, reading damage back from where pixels were written (D8), drag
  from what is displaced (D6). *Not suitable:* forward-mapping pixels, which leaves holes
  when a body turns (D2 stamps by inverse mapping), and triangles for the terrain (D5).
- **mapbox/earcut.hpp** (<https://github.com/mapbox/earcut.hpp>, ISC, header-only,
  v3.2.5, in vcpkg as `earcut-hpp` at the baseline): rings in, the first the outline
  and the rest holes; triangle indices out. It doesn't promise a correct triangulation of
  rings that cross or touch themselves, or have zero-length edges. *Used* (D4), with
  outlines made so they don't.
- **Polygon partitioning** (polypartition, <https://github.com/ivanfratric/polypartition>,
  MIT, not in vcpkg): Hertel–Mehlhorn merges triangles into convex pieces, at most four
  times the minimum number, but the pieces may have more than 8 vertices.
  *Watched:* for fewer shapes per body, if the marks show shape counts matter (D4, C).
- **DTerrain** (<https://github.com/crustos/DTerrain>, MIT, little used): rebuilding
  colliders is "about 90%" of its cost; it merges pixel runs into boxes, and notes that
  chains avoid "catching on the seams between boxes". *Used:* chains for the terrain (D5).
  *Not suitable:* boxes for bodies (D4, B).
- **FallingSandJava** (<https://github.com/DavidMcLaughlin208/FallingSandJava>, no licence,
  so read, not copied) and **Web-Engine-for-Enhanced-Dynamics**
  (<https://github.com/brotochola/Web-Engine-for-Enhanced-Dynamics>, ISC, skimmed) do the
  same outline, simplify, partition pipeline; the second retries with a coarser
  simplification and falls back to a shape per cell when triangulation fails.
  *Used:* a fallback when triangulation fails (D4).

## Decisions

### D1. Where a body's pixels live

- **A (recommended): each body keeps its own grid of cells; the world's cells name the
  body they were stamped from.**
  - A body is a small grid of 0003's `Cell`s, in its own coordinates: material, colour
    variant and life move with it, so a burning plank keeps burning as it falls.
  - Only solid materials make bodies; a body of sand would be a powder that doesn't fall.
  - In the world, a stamped cell has `body_flag` set, and its three last bytes (`vx`, `vy`,
    `body`), unused by a cell that the grid doesn't move, hold the body's slot: up to 16
    million bodies, where `body` alone would allow 255. This updates 0003's D1, which kept
    the `body` byte for this.
  - A body's slot is reused once the body is gone; bodies live in a pool in the `World`.
- B: a slot in the `body` byte only, as 0003 has it: at most 255 bodies. Explosions and
  broken bridges can make more debris than that.
- C: no local grid: a body is a list of world cells. Turning it would mean moving pixels
  in the world, which leaves gaps and loses which pixel is which.

*Decided (2026-12-27):* A, as recommended.

### D2. The order of a tick

- **A (recommended): the grid with the bodies in it, then lift, rebuild, Box2D, stamp.**
  1. The grid steps (0003) with every body stamped in: its pixels are solid, sand piles
     on them, and reactions burn and eat them.
  2. *Lift:* each awake body's stamped cells are cleared. A cell that is no longer the
     body's (a reaction changed it, or a carve took it) is a pixel the body lost (D8).
  3. *Rebuild* the bodies that lost pixels: their shapes, and new bodies for the pieces.
  4. Box2D steps one tick (1/60 s).
  5. *Stamp:* each awake body is written back where Box2D put it, by inverse mapping:
     every world cell in its box is mapped back into the body's grid, so a turning body
     has no holes. What was in a cell is displaced (D6).

  Sleeping bodies (Box2D puts resting bodies to sleep) stay stamped and cost nothing,
  unless the grid damages them, which marks them for step 2.
- B: Noita's order: lift, the grid, Box2D, stamp. The grid then runs without the bodies,
  so fire can't burn them and acid can't eat them; they'd need a simulation of their own,
  which the initial design sketched ("internal cellular simulation"), and sand would fall
  into a body's space every tick, to be displaced again.

*Decided (2026-12-27):* A, as recommended.

### D3. Units

- **A (recommended): Box2D works in cells, with `b2SetLengthUnitsPerMeter(10)`.**
  - 10 cells are a metre: a 16-cell crate is 1.6 m, a person-sized player (milestone 4)
    about 18 cells. Box2D's tolerances then suit the sizes in the game.
  - Positions and sizes need no conversion between the grid and Box2D; gravity is
    9.8 m/s², 98 cells/s², and is a world setting.
  - The setting is global to the process, so it is set once, before any world is made.
- B: Box2D in metres, converting at the boundary. The same result, with a conversion at
  every call, and every number in a debugger in two units.

*Decided (2026-12-27):* A, as recommended.

### D4. A body's collision shapes

- **A (recommended): its outline, simplified, then triangulated, one Box2D polygon a
  triangle.**
  - Marching squares on the body's cells gives each island's outline and its holes, with
    the saddle cases (pixels that touch only at a corner) always resolved as apart, so no
    outline touches itself.
  - Ramer–Douglas–Peucker simplifies them, with a tolerance of 1 cell.
  - earcut triangulates them; each triangle goes through `b2ComputeHull`, and one with an
    empty hull (too thin) is dropped.
  - If that leaves nothing (a body a few cells across), the body gets a box per cell row
    instead.
  - Mass comes from the cells (their materials' densities), not from the triangles.

  Smooth outlines let a boulder roll and a plank slide; it is Noita's method.
- B: boxes from runs of cells (greedy rectangles). Exact, robust and simple, with no
  dependency; but a round body is a staircase, and rolls like one, and a diagonal edge
  needs a box per cell.
- C: merge triangles into convex pieces (Hertel–Mehlhorn) before Box2D. Fewer shapes,
  but pieces over 8 vertices must be split again, and polypartition isn't in vcpkg.

*Decided (2026-12-27):* A, as recommended.

### D5. What bodies collide with in the grid

- **A (recommended): Box2D chains around the solid and powder cells, built per chunk,
  only near awake bodies.**
  - A chunk within reach of an awake body (its box, grown by a chunk) gets chains: the
    marching-squares outlines of its solid and powder cells, simplified as in D4, on one
    static body per chunk.
  - They are rebuilt when the chunk's solid-or-powder cells changed (the grid knows its
    dirty rectangle), and dropped when no awake body is near.
  - Powders count, so a crate lands on a sand pile rather than sinking through it; it
    sinks into a liquid (D6).
  - Stamped body cells aren't terrain: bodies meet bodies through Box2D.
- B: chains for the whole world, always. Simpler bookkeeping, but every change anywhere
  (falling sand) rebuilds them, near a body or not.
- C: solids only, so bodies sink through sand, pushing it aside with drag, as
  FallingSandSurvival does. Simpler, but a sand floor holds nothing up.

*Decided (2026-12-27):* A, as recommended.

### D6. What a body does to what it moves into

- **A (recommended): displaces it, as particles, with drag, and liquids hold it up.**
  - When a stamp finds a cell holding a liquid, a gas or a powder (one that moved there
    since D5's chains were built), that cell is thrown out as a free particle (D7), with
    the body's velocity at that point and a push away from the body.
  - Each cell of liquid displaced in a tick slows the body by a drag factor, and pushes
    it up with the liquid's density times gravity (a buoyancy force per cell), so wood
    (0.7) floats on water (1.0) and stone (2.5) sinks.
  - Gases are displaced without drag.
- B: displace into the nearest empty cell, without particles. No particle system, but no
  splashes either, and a body sinking into a full pool would have nowhere to put the
  water.

*Decided (2026-12-27):* A, as recommended.

### D7. Free particles

- **A (recommended): a small particle system for cells in flight.**
  - A particle is a cell (material, variant, life) with a position and a velocity in
    floats; gravity pulls it, and it moves along its path a cell at a time.
  - When it would enter a cell that isn't air, it lands in the last free cell it passed,
    and becomes an ordinary cell again.
  - It lives in the `World` and steps after Box2D, before the stamp; its count is capped
    (excess particles land at once).
  - Milestone 4's explosions and shattering potions use the same system.
- B: none: displaced cells go to the nearest empty cell (D6, B).

*Decided (2026-12-27):* A, as recommended.

### D8. Damage, and bodies breaking apart

- **A (recommended): read damage back at the lift, and split by flood fill.**
  - The grid marks a body when a reaction or a carve changes one of its stamped cells
    (`World` sees it in the routine that writes a cell).
  - At the lift, each stamped cell that is no longer the body's own removes that pixel
    from the body's grid.
  - A body that lost pixels is flood-filled (4-way): one island keeps the body, with new
    shapes (D4); each other island becomes a new body, with the old one's velocity at its
    centre.
  - An island of fewer than 4 cells is too small to be a body: its cells become particles
    (D7).
  - A body with no cells left is destroyed.
- B: rebuild every body every tick. Simple, and costs a flood fill and a triangulation per
  body per tick, for bodies that weren't touched.

*Decided (2026-12-27):* A, as recommended.

### D9. Determinism, and Box2D's threads

- **A (recommended): one thread, bodies made in a fixed order, and the engine built
  with `-ffp-contract=off`.**
  - Box2D runs with `workerCount = 1` (0003, D5).
  - Bodies, shapes and chains are created in an order that depends only on the world:
    bodies by slot, chunks by index, islands by their first cell. Box2D's results follow
    that order.
  - The engine's own float code (stamping, particles, buoyancy) is built with
    `-ffp-contract=off`, as Box2D's is, so a fused multiply-add on one platform doesn't
    make its worlds differ from another's.
- B: determinism on one platform only, without the flag. The tests would still pass, but
  a replay recorded on a Mac wouldn't replay on Linux.

*Decided (2026-12-27):* A, as recommended.

### D10. What Sonde and the panel show

- **A (recommended): a bodies table, more stats, debug methods, marks, and a wireframe.**
  - `sim_stats` gains `bodies`, `awake_bodies`, `particles` and `shapes`.
  - A new object, `pixel_bodies` (class `mote::PixelBodies`), has a table (`model_read`)
    of the bodies: id, position, angle, velocity, cells, awake.
  - `world_debug` gains `spawn_box(x, y, width, height, material)`,
    `spawn_ball(x, y, radius, material)` and `push_body(id, ix, iy)`, an impulse.
  - Marks per tick: `tick.grid_done`, `tick.lift_done`, `tick.box2d_done`,
    `tick.stamp_done`.
  - The engine's panel gets a toggle for a wireframe of the bodies' shapes and the
    terrain's chains, and the body count.
- B: the stats only. Agents couldn't make the scenarios this milestone is about.

*Decided (2026-12-27):* A, as recommended.

## Design

The whole picture, as decided.

### The public API

```cpp
namespace mote {

/// A body's id; stable while the body lives. 0 is none.
enum class BodyId : std::uint32_t { none = 0 };

struct BodyState
{
    float x, y;          // centre of mass, in cells
    float angle;         // radians
    float vx, vy;        // cells a second
    float spin;          // radians a second
    std::size_t cells;
    bool awake;
};

class World {
public:
    // ... as in 0003, plus:

    /// A body from a mask of cells (width × height, row by row; 0 for none), its top left
    /// at (x, y). The materials must be solid. Returns none if no cell is set.
    BodyId spawn_body(int x, int y, int width, int height, std::span<const MaterialId> cells);
    BodyId spawn_box(int x, int y, int width, int height, MaterialId);
    BodyId spawn_ball(int x, int y, int radius, MaterialId);

    std::optional<BodyState> body(BodyId) const;   // none once it is gone
    void push_body(BodyId, float ix, float iy);    // an impulse at the centre of mass
    void for_each_body(const std::function<void(BodyId, const BodyState &)> &) const;
    std::size_t body_count() const;
    std::size_t particle_count() const;
};
}
```

A body that splits keeps its id for the biggest piece; the others get new ids. Box2D's
types don't appear in the API.

### The tick

`World::step()` becomes:
1. The grid, as in 0003. `tick.grid_done`.
2. Lift every awake body, and every body the grid marked: clear its stamped cells, and
   read back its lost pixels. `tick.lift_done`.
3. Rebuild the bodies that lost pixels: flood fill, new bodies for the pieces, shapes.
4. Terrain chains: for each chunk near an awake body, rebuild its chains if its solid or
   powder cells changed; drop the chains of chunks no longer near one.
5. Box2D steps (1/60 s, 4 substeps). `tick.box2d_done`.
6. Particles step.
7. Stamp every awake body: displace, apply drag and buoyancy (applied to Box2D for the
   next step), write the cells. `tick.stamp_done`.

### Dependencies

- `box2d` (3.2.0 at the baseline; MIT) and `earcut-hpp` (3.2.5; ISC), both from vcpkg,
  both PRIVATE to the engine.
- `-ffp-contract=off` on the engine's sources (Clang and GCC).

### The sandbox

The brush panel gets "Box" and "Ball" tools that drop a body of the chosen solid material
(stone, wood) at the pointer, and a "Push" tool that pushes the body under it. The engine
panel gets the wireframe toggle and the body and particle counts.

### Tests

- A box dropped on a stone floor comes to rest on it, and sleeps; its cells are where its
  body is.
- A ball rolls down a slope.
- A wooden box dropped into water floats; a stone one sinks; the water's cell count is
  unchanged once the particles have landed.
- A box dropped on a sand pile rests on it.
- A plank carved through the middle becomes two bodies, each with its cells.
- A burning wooden box loses cells, and is gone when they are.
- Determinism: two worlds with the same seed and calls are identical, cell for cell and
  body for body, after 1,000 ticks.
- A turning body leaves no holes: the number of stamped cells equals its cell count, at
  every angle.
- Benchmark: a tick with 100 bodies falling into a pool.

## Implementation notes

From "Implement design 0005: rigid bodies made of pixels" (2026-12-27).

- **Where it lives.** The World's insides moved to `src/world_impl.h`, shared by
  `world.cpp` (the grid) and `bodies.cpp` (bodies, terrain and particles). The outlines
  (marching squares on the cells' edges, RDP, earcut) are in `src/outline.cpp`.
- **Buoyancy is measured, not counted from what is displaced (D6).** A body resting in
  water displaces nothing, so a force per displaced cell let floating wood sink. Instead,
  each row of a stamped body with liquid just beside it is pushed up by that liquid's
  weight, at the row's centre, so a tilted body rights itself. A body partly under
  liquid also gets Box2D damping in proportion, or it bobs for a long time. The drag per
  displaced cell is as decided: 0.998 for a liquid, 0.99 for a powder, multiplied rather
  than `std::pow`, which may differ between platforms (D9).
- **Displaced cells go up first (D6, D7).** A cell displaced deep in a pool has no free
  cell beside it, so it rises through liquids, gases and bodies to the first free cell
  above, and flies from there; a slow one, or a gas, is put there at once. Only with no
  free cell within 128 cells up or 8 round about is a cell lost. Water is conserved
  exactly in the tests and in the sandbox.
- **Terrain is kept near every body, asleep or not (D5).** D5 said near awake bodies;
  but dropping the chains under a sleeping body, then waking it, drops it through the
  floor. Box2D v3.2.0 doesn't wake a body when the static body it rests on is destroyed
  (`b2DestroyBody` destroys the contacts without waking), which answers the first open
  question: the engine wakes the bodies over a chunk whose chains it rebuilt. A chunk is
  rebuilt only when a cell became or stopped being terrain, and the new outline is
  compared with the old, so sand settling far from a body doesn't rebuild or wake
  anything. Box2D v3.2.0's chains make their contacts at once (its default shape
  definition sets `invokeContactCreation`).
- **The world's edges are a wall.** Cells can't leave the world, and in the sandbox a
  box sank through a pool that had replaced the floor, and fell for ever. The world gets
  a chain loop round its edges, facing in; a body wholly outside it (spawned there) is
  destroyed.
- **A body's cell that turns into another solid stays the body's (D1, D8).** Wood that
  catches becomes embers and stays in the body, burning as it falls; when the embers
  become smoke, the body loses the cell.
- **The stamp's count of cells varies as a body turns.** Inverse mapping leaves no holes,
  but at 45° a few more or fewer world cells' centres fall inside the body than it has
  cells. The design's test, "the number of stamped cells equals its cell count, at every
  angle", can't hold; the test checks instead that every cell well inside the turning
  body is the body's. The body's own grid is what counts, so no cells are made or lost.
- **Splitting keeps the slot as well as the id.** The old Box2D body is destroyed and
  each piece made anew, the biggest first, so it reuses the freed lowest slot.
- **Additions to the API.** `World::body_at(x, y)` and `BodyState::mass`, which the
  sandbox's Push tool needs; `awake_bodies()` and `shape_count()`, for the panel and
  Sonde; `push_body` returns false for a body that is gone. Ids are never reused.
  `sim_stats` makes `show_chunks` and `show_shapes` writable, so an agent can turn the
  overlays on.
- **Measured.** In the `release` build on the maintainer's arm64 Mac, 100 bodies falling into a
  pool cost 1.76 ms a tick over their first 600 ticks, and 0.12 ms once settled. The
  grid's own benchmark from 0003 went from 4.2 ms to 4.6 ms: the grid now notes when a
  cell becomes or stops being terrain. Through Sonde, in the `dev` (Debug) build, the
  body stages took 0.57 ms a tick at p50 with three bodies in a pool.
- **Not checked by eye.** The wireframe overlay was built and turned on through Sonde,
  but neither Sonde nor the screen tools could capture the sandbox's window; Sonde's
  frame capture, in its draft design 0158, will.
- **Left as it is.** The chains of neighbouring chunks meet at the chunk's edge, so a
  body sliding across that seam may catch on it (Box2D's ghost vertices work within one
  chain); not seen yet. A ball's outline, simplified to 1 cell, is a coarse polygon, so
  it rolls more slowly than a round one would. Two bodies that overlap by Box2D's slop:
  the later, by slot, skips the cell, as the third open question said.

## Open questions

- Whether destroying a chunk's chains wakes a sleeping body resting on them, or whether
  the engine must wake it (a body on a floor that was just carved away).
- The drag factor and the substep count: to be tuned in the sandbox.
- How to resolve a stamp that lands on another body's stamped cell, when Box2D lets two
  bodies overlap by its slop: the later body (by slot) skips that cell, for now.

## References

- The initial design document (not in the repository), sections 2.2 and 2.3.
- [0003](0003-the-pixel-grid.md): the cell, the tick, the chunks and determinism.
- Box2D v3.2 documentation, `docs/simulation.md`, `docs/overview.md`, `docs/questions.md`.
