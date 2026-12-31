# 0063: Light where it can be seen

| | |
|---|---|
| **Status** | Implemented |
| **Implemented in** | "Implement design 0063: light where it can be seen" (2026-12-31) |
| **Created** | 2026-12-31 |
| **Updated** | 2026-12-31 |
| **Updates** | [0020](0020-light-sight-and-memory.md) (D2, D3: which lights and glows a tick spreads), [0021](0021-firelight-and-the-edges-of-sight.md) (D7: what "dimmed" shows) |
| **Related** | [0052](0052-the-mountaintop-temple.md) (the temple, where it was measured), [0017](0017-minds-goals-and-plans.md) (creatures that look for foes) |

## Summary

Each tick the light spreads every glowing cell and every light in the world, wherever
the player is. This design spreads only those that can reach what the sight can see: the
cells within its range of its eye, and of its viewpoints, and a glow's reach beyond.
Inside that area the light is the same as now, cell for cell. Outside it, a cell has the
ambient light, as where no light reaches. A world whose sight sees nothing lights
everything, as now.

## Motivation

From `docs/rough-edges.md`, "The light spreads every glow in the world each tick, also
those far out of view" (2026-12-31). Measured in the optimised build in design 0052's
temple, `sim_stats`' `light_ms` was 2.5 to 2.8 with its 24 braziers lit, and 0.9 with
their coals turned to stone: about 0.075 ms a brazier. It was the same at the temple's
foot as at its shrine, 700 cells above, so a place of many lights pays for all of them,
seen or not.

The light can't simply follow the camera. It is part of the tick, not the frame (design
0020, D1), because the game depends on it: `world.sees` answers whether a creature sees
another by the light where the other stands, and the roguelike's creatures look for
foes this way wherever they are (`creatures.lua`, `creatures.sees`). The light must come
from the world's state, the same with a window or without one.

## Prior art

- **Mote's own sleeping chunks** (design 0020, D3): glowing cells are looked for only in
  chunks that changed, or that had one last tick. *Used*: the same bookkeeping lets a
  chunk out of the area be skipped and looked at again when it comes back.
- **Noita** (Nolla Games): the world is "divided into 512x512 chunks", and the game
  "tries to keep 12 of these going at any point", the rest saved to disk
  ([developer's answer, quoted](https://benlau6.github.io/notes/noita)); simulation
  chunks of 64×64 keep a dirty rectangle
  ([80.lv interview](https://80.lv/articles/noita-a-game-based-on-falling-sand-simulation/)).
  Neither source says how Noita lights the world. *Not suitable* as it is: Mote keeps a
  place's whole world in memory and simulates it; only the light is limited here.
- **Terraria's lighting** ([Terraria wiki, Lighting
  mode](https://terraria.wiki.gg/wiki/Lighting_settings)) is known to be costly; I found
  no source saying what area it lights, so nothing is taken from it.
- **The roguelike's sight range**, `ceil(sqrt(160² + 96²)) + 4` = 191 cells
  (`main.lua`), was chosen to reach the corners of the camera's view. *Used*: an area
  from the sight's range covers what the roguelike draws.

## Decisions

### D1. Which glows and lights a tick spreads

- **A (recommended): those that can reach the sight's area.** The area is the cells
  within the sight's `range` of its eye, and within each viewpoint's radius of it; a
  glow or light is spread if its reach touches it. It comes from the world's state
  only, so the light is the same in a test as in a window, and the same on every run.
  A sight that is off (no body followed, no viewpoint) has no area, and everything is
  spread, as now: the engine's own tests and the sandbox are unchanged.
- B: an area the game sets, `world.set_light_area(x0, y0, x1, y1)`. Most control, and
  deterministic if the game sets it from the world; but each game must keep it up to
  date, and one that forgets pays for everything, or lights the wrong place.
- C: the camera's view, from the renderer. Cheapest, and it breaks design 0020's D1: the
  light, and so what creatures see, would depend on the window's size, and a headless
  test would have none.

*Decided (2026-12-31):* A, as recommended.

### D2. What lies outside the area

- **A (recommended): the ambient light, as where no light reaches.** `world.light_at`
  gives it there, and `world.sees` judges by it: a creature far from the player sees
  another there by its darkvision, or by the ambient light (outdoors, the daylight).
  The guide says so. Inside the area nothing changes.
- B: `world.sees` lights its target's cell on demand when it lies outside: a small fill
  from the glows and lights within reach of it. Exact everywhere, and each such
  question costs a fill of a few thousand cells, which a floor of awake creatures asks
  many times a tick.
- C: as A, with a setting to light everything for a game that needs the light far away.
  Nothing needs it yet; it can be added when something does.

*Decided (2026-12-31):* A, as recommended.

## Design

**The area.** At the start of `light_step`, from `sight`: a circle for the eye, at the
followed body's eye with radius `range`, and one for each viewpoint, at its place with
its radius. With none, there is no area, and nothing is skipped.

**The reach.** A glow fades by 0.9 a cell less 1/64 (design 0021, D2), and its seed is
at most `glow_top` (6.4), so no glow reaches further than 36 cells: 6.4 falls to 0 in
36 such steps. A light reaches its `radius`. The bound is worked out from the constants
in the code, not written in.

**Skipping, by chunk.** A chunk is looked at for glowing cells only if it lies within the
greatest reach of the area. A chunk skipped keeps `chunk_glows` set, so it is looked at
again when it comes back into the area, as after a load. A body's glowing cells are
tested the same way, by their chunk. A light is shone only if its circle touches the
area. Every glow or light that could reach a cell in the area is spread, so the light
there is as it would be with everything spread; the crowd of a tile (design 0021, D1)
is counted whole, since a chunk is skipped whole.

**What changes for a game.** `world.light_at` and `world.sees` give the ambient light
outside the area. With `sight.outside = "dimmed"` (design 0021, D7), what is drawn out
of the eye's view is lit as far as the area reaches, and ambient beyond: the roguelike's
range covers its view, and the guide tells a game to keep its range at least that far.

**Seeing it.** `sim_stats` gains `light_skipped`, the chunks skipped this tick, beside
`light_ms`.

**Tests:** with the sight on, the light in the area is the same, cell for cell, as with
the sight's area made to cover the world; a glow beyond the reach leaves the cells near
it ambient; a light whose circle misses the area is not shone; a chunk that comes back
into the area is lit again in that tick; with the sight off, everything is lit.

**Measured:** the temple's `light_ms` at its foot and at its shrine, before and after,
in the optimised build, as the rough edge was measured.

**Docs:** `scripting.md`'s light and sight sections; the changelog; the rough edge moves
to "Fixed".

## Alternatives considered

- **Keep each glow's fill from the last tick while its chunks sleep.** A fire flickers
  every tick (design 0021, D5), so its fill changes every tick; and glows meet by the
  brightest of each channel, so one can't be scaled on its own.
- **A cheaper glow fill.** Worth doing too, but it makes a glow out of view cheaper, not
  free.

## Implementation notes

From "Implement design 0063: light where it can be seen" (2026-12-31):

- **A glow's seed is not capped at `glow_top`.** A flame's age, a coating and the flicker
  can each lift it above 6.4, so "no glow reaches further than 36 cells" is not a sound
  bound. Each glowing cell is tested instead by its own reach, from its seed: the cells
  until `(v + s) × 0.9^d − s` is 0, with `s = (1/64) / (1 − 0.9)`, and one more.
- **Skipped by glowing cell, not by chunk.** Glowing cells are still found everywhere,
  which is cheap, so a tile's crowd is counted whole and `chunk_glows` needs nothing new;
  only the fill from a cell out of reach is left out, and the fill is the cost. A light
  is left out if its radius, and one cell, doesn't reach the area.
- **The area is a cell wider** than the range and each viewpoint's radius, for the field
  of view's rounding.
- **`glowing_cells` counts every glowing cell**, left out or not; `light_skipped` counts
  the glowing cells and lights left out.
- **The tests compare with a world whose sight is off.** With an eye, the sight writes
  the light it sees on a wall's face into the wall's cells (design 0021, D6), so the
  test of the eye compares the open cells only; the test of a viewpoint, which doesn't
  see into walls, compares every cell. Both found no cell that differs.
- **Measured** in the optimised build (`build/measure`, Release) on an Apple M2 Max, in
  the temple of a new world, 40 ticks stepped one at a time through Sonde, the median of
  `sim_stats`' `light_ms`: at the foot 2.77 ms before and 0.97 after, with 378 glowing
  cells and lights left out, of 422 glowing cells and 3 lights; at the shrine 2.54
  before and 1.05 after, with 321 left out. The window drawn at the foot
  showed the braziers' glow as before.

## References

- `docs/rough-edges.md`: the entry.
- `src/light/light.cpp`: `light_step`, `glow_fill`, `seed_glows`, `shine`.
- `include/mote/sight.h`: the sight's range and viewpoints.
- `examples/roguelike/scripts/creatures.lua`: `creatures.sees`.
