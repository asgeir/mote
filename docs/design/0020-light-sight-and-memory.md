# 0020: Light, sight and memory

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-28 |
| **Updated** | 2026-12-28 |
| **Implemented in** | "Implement design 0020: light, sight and memory" (2026-12-28) |
| **Updates** | [0003](0003-the-pixel-grid.md) (the material table, the tick), [0013](0013-monsters.md) (D3, what a monster sees), [0019](0019-the-gpu-renderer-and-the-camera.md) (the composite) |
| **Updated by** | [0021](0021-firelight-and-the-edges-of-sight.md) (D3, D4, D5 and D8), [0023](0023-how-materials-look.md) (D8: relief shades the light), [0025](0025-visual-particles-and-wind.md) (D5 and D8: the sight keeps what its view reached, and particles' glow is in the look only), [0061](0061-pointing-the-sight-from-sonde.md) (the `sight` object's `follow`), [0063](0063-light-where-it-can-be-seen.md) (D2, D3: only the lights and glows that can reach the sight's area) |
| **Related** | The [roadmap](../roadmap.md#next)'s requirements for the production renderer |

## Summary

The second of the production renderer's five documents. It makes light part of the
game:

- **Light** is computed on the CPU, a colour and a direction for each cell, from two
  kinds of source: **lights** (a torch, a glowstick, a creature's glow, a spell), placed
  by scripts or carried by bodies, and **glowing materials** (fire, embers, later lava
  and fungus). Solid cells and bodies cast hard shadows; smoke and water dim light that
  passes through them (D1 to D4).
- **Sight** is what a viewer sees: what is in its line of sight and either lit or within
  its darkvision. The player's sight is a full field of view, with extra viewpoints for
  farvision and clairvoyance. A creature's sight is a question: "does it see that?"
  (D5, D6).
- **Memory** is what the player has seen: each cell's material as last seen, drawn
  dimmed where it isn't seen now, and black where it never was (D7).
- The renderer draws the cells lit, the remembered cells dimmed, and the rest black, in
  the composite of design 0019 (D8).

Light is computed in the tick, from the tick's state, so the game can depend on it and
stays deterministic.

## Motivation

The maintainer put it this way on 2026-12-28: "The thrill of discovery and the fear of
the unknown both come from not knowing what is around the next corner." Today the whole
floor is visible from the start. Nothing hides a goblin, so nothing surprises the player,
and the camera of design 0019 has nothing to reveal.

The requirements were settled in that discussion and are in the roadmap. This document
takes them as given:

- Light, sight and memory are separate.
- The player sees what is in line of sight and lit, plus a darkvision radius, and
  remembers the rest, dimmed, as last seen.
- Monsters and people see the same way, each with its own darkvision.
- Effects (potions, items, spells) change anyone's darkvision.
- The player's sight takes extra viewpoints (farvision, clairvoyance).
- Light is computed on the CPU, per cell, in colour, with the direction it comes from.
- Light that matters for play rides on bodies: a thrown torch or glowstick lights the
  room it lands in.

### Goals

- Light the game can depend on: deterministic, in the tick, readable from Lua.
- A player who sees only what the light and their eyes allow, and remembers the rest.
- Creatures that see by the same rules, so that darkness hides the player too.
- Enough in the light for the next documents: a direction for normal maps (materials),
  and values above 1 for glow (post-processing).

### Non-goals

- How materials look: their patterns, normal maps and coatings are the next document.
  This one gives them light to shade with.
- Particles that glow are the fourth document's. Light from particles is visual only, by
  the requirements, so it doesn't belong in the tick's light.
- Glow, bloom, tone mapping and the look of memory beyond "dimmed" are post-processing,
  the fifth document.
- Sound. It is under "Later" in the roadmap.

## Prior art

- **Symmetric shadowcasting**, Albert Ford
  ([article](https://www.albertford.com/shadowcasting/)): *used* for every field of view
  (D2, D5). It scans eight octants row by row, nearer rows first, narrowing a pair of
  slopes at each wall. It visits only the cells it reveals and their edges, so a field of
  view costs about its visible area. It is symmetric: if A sees B, B sees A. It agrees
  exactly with Bresenham's line, so a field of view and a line cast give the same answer,
  which `world.cast` doesn't promise today (it rounds along the longer axis). Exact
  rational slopes avoid rounding artefacts. It gives visibility only: no light, colour
  or radius.
- **Recursive shadowcasting**, Björn Bergström
  ([RogueBasin](https://www.roguebasin.com/index.php/FOV_using_recursive_shadowcasting)):
  *not suitable*, as Ford's version replaces it. It is the same scan without the symmetry
  or the careful rounding.
- **Brogue CE's lighting**
  ([`Light.c`](https://github.com/tmewett/BrogueCE/blob/master/src/brogue/Light.c)):
  *used* as the model for lights (D2). Each light paints into a per-cell colour, three
  channels added together, over a field of view from the light limited to its radius.
  Its brightness falls linearly with distance, down to a per-light percentage at the edge.
  Every update clears the map and repaints every light: glowing cells, creatures' own
  lights, and the player's "miner's light". It records which cells are in shadow, but not
  where light comes from. Remembered cells are not in this file.
- **Flood-fill lighting**, Nebli Games' *Vespertales*
  ([Unity blog](https://unity.com/blog/vespertales-flood-fill-light)): *used* for glowing
  materials (D3). A breadth-first fill from each light over eight neighbours, diagonal
  steps costing 1.41, brightness `1 - distance / radius`, stopped by solid tiles, all
  lights added into one map in half floats (so values above 1 are kept). It ran on a
  worker thread over a window of 48 × 48 tiles around the player, in about 1 ms for the
  fill. A fill bends round corners, which suits a glow and not a torch: their hard
  shadows come from a separate pass.
- **Terraria's lighting modes**
  ([wiki](https://terraria.wiki.gg/wiki/Lighting_mode)): *watched* for the look only.
  The page gives no algorithm. It confirms that light set per tile looks blocky, and that
  version 1.1 moved to coloured light, smoothed below a tile, at a real cost. Mote's
  cells are already about a pixel each, so light per cell is fine-grained enough.
- **2D visibility by angular sweep**, Red Blob Games
  ([article](https://www.redblobgames.com/articles/visibility/)): *not suitable.* It
  sweeps a ray round sorted wall segments, in O(n log n), and builds light maps by
  running it once per light and combining the results. Mote's walls are cells, not
  segments, and the shadowcasting above is built for cells.
- **Radiance cascades**, Alexander Sannikov
  ([explainer](https://tlegoc.github.io/blogs/radiance-cascade),
  [paper](https://arxiv.org/abs/2505.02041)): *not suitable now.* Global illumination
  in 2D from probes at several resolutions, raymarched over a distance field, one GPU
  dispatch per level. It gives soft, bounced light, but the requirements put light on
  the CPU, where the game can read it, and no source gives a CPU cost. It could light
  the look later, on the GPU, as post-processing.
- **Noita** ([GDC 2019 talk](https://gdcvault.com/play/1025695/Exploring-the-Tech-and-Design)):
  *not checked.* The talk is a video; no summary found mentions its lighting or fog of
  war.
- **RogueBasin's comparison of field-of-view algorithms**
  ([page](https://www.roguebasin.com/index.php/Comparative_study_of_field_of_view_algorithms_for_2D_grid_based_worlds)):
  *not read:* the site didn't answer, twice. Ford's article cites it for speed.

## Decisions

### D1. When light is computed

- **A (recommended): in the tick, after the bodies are stamped and before the scripts.**
  The game depends on light: a creature sees the player only if the player is lit or
  near. So light must come from the tick's state, deterministically, and be the same in
  a test without a window. Scripts read this tick's light in `on_tick`. Cost: light's
  time is in every tick; it is measured by a new mark, `tick.light_done`.
- B: once a frame, for drawing only, and scripts compute what they need. Cheaper when
  the frame rate is below 60, but the light the player sees and the light the game uses
  could differ, and a headless test would have none.
- C: on demand, cell by cell, when asked. Cheap for a few questions, but the renderer
  asks for every visible cell, every frame.

*Decided (2026-12-28):* A, as recommended.

### D2. How a light reaches a cell

A light here is a point that shines: a torch, a glowstick, a creature's glow, a spell.

- **A (recommended): a field of view from the light, then a fill inside it.** Symmetric
  shadowcasting from the light, out to its radius, finds the cells it can reach in a
  straight line; solid cells and bodies block it and are lit on their faces. Then a
  breadth-first fill from the light, through those cells only, carries the brightness
  out, multiplied at each step by what the cell lets through (D4). Hard shadows from
  walls, soft dimming through smoke and water. Brightness falls linearly to 0 at the
  radius, as in Brogue and Vespertales. Cost: about twice the lit area per light.
- B: field of view only, as Brogue does. Hard shadows, but smoke and water would be as
  clear as air, and "how much light a material blocks" (a requirement) would be all or
  nothing.
- C: a fill only, as Vespertales does before its shadow pass. Light would bend round
  every corner like a gas, so a torch round a corner would still light the corridor.
- D: a ray to every cell in the radius, multiplying through what it crosses. Exact, and
  cost the radius cubed: 64 cells of radius would be over 250,000 steps per light.

*Decided (2026-12-28):* A, as recommended.

### D3. Glowing materials

Fire, embers, later lava and glowing fungus: a fire can be hundreds of cells, each a
source. Hundreds of lights of D2 a tick is too many.

- **A (recommended): one fill from all glowing cells together.** Each glowing cell seeds
  a breadth-first fill with its material's glow colour; the fill spreads through cells
  that let light through, multiplied by them (D4), and falling by a fixed amount a cell,
  so a glow reaches a few cells to a few dozen. The fill does bend round corners, which
  for a glow looks right: a lava pool lights the cave's walls. Cost: about the area the
  glows reach, once a tick, whatever the number of glowing cells.
- B: each glowing cell a light of D2. Exact, and hundreds of fields of view a tick.
- C: glowing cells lit only themselves: they show bright but light nothing. Cheap, and a
  fire in a dark cave wouldn't light the cave.

*Decided (2026-12-28):* A, as recommended.

### D4. What a material does to light

- **A (recommended): two new fields in `MaterialDef`: `glow`, a colour (0 for none), and
  `clarity`, the fraction of light a cell passes on, from 0 to 1.** Air is 1. Smoke is
  about 0.9, water about 0.95, steam 0.9, fire and embers 1. Solid materials are 0: they
  stop light and are lit on the face it reaches. Bodies are their cells' material. Lua's
  materials take the same fields. The glow colour can go above 1 for a bright source, so
  post-processing has something to bloom.
- B: a single "opaque" flag. Simpler, and smoke would hide nothing until it hid
  everything.
- C: colour filtering: `clarity` as a colour, so green water tints light green. Nice,
  and three times the multiplies in every fill. It can be added later as a widening of
  A's single number.

*Decided (2026-12-28):* A′: A, and a glow can flicker. The maintainer: "it should
probably be possible to animate a modulation of the glow in colour and intensity. Fire,
for example, is usually not static in its output." So `MaterialDef` gains a third
field, `flicker`:

- `amount`, from 0 to 1: how far the brightness dips, at most. 0, the default, is a
  steady glow.
- `colour`: what the glow's colour moves towards as it dips (a fire's goes from yellow
  towards deep red). By default it keeps its colour.
- `rate`: how fast, in changes a second.
- `size`: how many cells across a patch that flickers together. Each cell of a fire
  flickering on its own would average out across the fire; patches of a few cells make
  its light waver.

The modulation is smooth noise in time and space, a function of the tick, the cell's
position and the world's seed only, so light stays deterministic (D1). Lights of D2 take
the same `flicker`, so a torch wavers too.

### D5. What a viewer sees

- **A (recommended): a cell is seen if it is in the viewer's field of view, and either
  lit above a threshold or within the viewer's darkvision.** The field of view is
  symmetric shadowcasting (as D2), out to the viewer's sight range, with solid cells and
  bodies blocking and seen on their faces. Darkvision is a radius in cells: inside it,
  everything in the field of view is seen, lit or not, as a cat sees. Smoke dims what is
  seen through it, by the same clarity as light (D4): a cell is seen if its light, times
  what lies between, is above the threshold. Effects change darkvision through Lua.
- B: line of sight only, and darkness merely drawn dark. Simple, and darkness would hide
  nothing from the game: monsters would see in the dark.
- C: light alone, with no darkvision: the player sees nothing in the dark at all, even
  their own feet, unless they carry a light. The requirements ask for darkvision.

*Decided (2026-12-28):* A, as recommended.

### D6. How creatures see

The player's sight is a field of view each tick, since it is drawn. A creature's sight
is a question the game asks: does this goblin see the player?

- **A (recommended): a query, `world.sees(from, to, options)`, that answers by the rules
  of D5 for one cell.** It walks the same line the field of view uses (symmetric
  shadowcasting agrees with Bresenham, so the answer matches the player's view: if the
  player sees the goblin, the goblin, with the same sight, sees the player), then tests
  the target cell's light against the threshold, or its distance against the creature's
  darkvision. `options` carries the range, the darkvision and the category mask, as
  `world.cast` does. `creatures.sees` in the roguelike becomes a call to it. Cost: a line
  per question.
- B: a field of view for every creature, every tick. Monsters' sight ranges are 80 to 200
  cells: that is up to 125,000 cells each, for answers about a handful of targets.
- C: leave creatures on `world.cast`, with no light. Then darkness hides the player only
  from the player's own eyes, which is half the requirement.

*Decided (2026-12-28):* A, as recommended.

### D7. Memory

- **A (recommended): each cell's material and variant as last seen, and a "seen" bit, in
  an image owned by the player's sight.** A cell the player sees now is copied into it;
  a cell out of view keeps what it held. Drawn from the material's colour, dimmed. It
  takes 4 bytes a cell, under 1 MB for a 640 × 384 floor, and is saved with the world
  (`world.save` and `world.load`), so a floor the player comes back to is remembered as
  left. Storing the material, not the colour, lets the next document draw memory with
  patterns too.
- B: the colour as last seen. Simple to draw, but memory would keep the light of the
  moment it was seen, and wouldn't take the next document's looks.
- C: a "seen" bit only, drawing the world as it is now where seen before. Cheap, and it
  cheats: a door that opened out of sight would show open.

*Decided (2026-12-28):* A, as recommended.

### D8. How it is drawn

- **A (recommended): a second image, the light, at one pixel a cell, uploaded beside the
  cell image of design 0019, and combined in the composite.** Its colour is the light
  (half floats, so above 1 is kept for glow); its alpha says how the cell is drawn: seen
  (lit), remembered (dimmed and greyed), or unknown (black). The cell image takes
  remembered cells' colours from memory. The composite multiplies, per cell, so the light
  is as crisp as the cells; smoothing it is post-processing's choice. The light image is
  a Sonde surface, `render.light`, as design 0019 asked of each pass.
- B: light the colours on the CPU, in `World::colour`, and upload one image. No new
  texture, but values above 1 are lost before the GPU sees them, so no glow later.
- C: compute the light on the GPU. The requirements put it on the CPU, where the game
  reads it.

*Decided (2026-12-28):* A, as recommended.

## Design

### The tick

After the bodies are stamped (`tick.stamp_done`), before the scripts:

1. **Light.** Clear the light buffer to the world's ambient light (a colour, 0 by
   default; the roguelike's first level, outdoors, sets it bright). Run the glow fill
   from every glowing cell (D3), each seeded with its glow as this tick's flicker
   modulates it (D4). Then each light: a field of view from it, a fill inside
   that (D2). Each cell's light is added together, in colour.
2. **Direction.** Each light adds, at each cell it reaches, its brightness times the
   unit vector towards it; the glow fill adds the direction it came from. The sum's
   direction is where the light comes from, and its length against the brightness says
   how directional it is (1 for one light, near 0 for light from all sides). The next
   document's normal maps use it.
3. **The player's sight.** A field of view from each of the player's viewpoints (D5),
   the seen cells marked, and memory updated from them (D7).
4. Mark `tick.light_done`.

### The API

In C++, `mote::World` gains:

| | |
|---|---|
| `LightId add_light(Light)`, `move_light`, `remove_light` | A light: position or a body to ride on (with an offset), colour, radius, flicker. A body's light moves with it and goes when it does. |
| `ambient` | The light everywhere, before any source. |
| `light_at(x, y)` | The light at a cell: colour and direction. |
| `sees(x0, y0, x1, y1, SeeFilter)` | D6's query. |
| `Sight &sight()` | The player's sight: viewpoints, darkvision, range, memory. |

`mote::Sight` holds the viewpoints (the player's eye, and extra ones with a radius and a
lifetime, for farvision and clairvoyance), the darkvision, and the memory.

In Lua, the same: `world.add_light{ x, y, colour, radius }` or `{ body = id, ... }`,
`world.remove_light(id)`, `world.light_at(x, y)`, `world.sees(x0, y0, x1, y1, options)`,
and a `sight` table: `sight.follow = game.player`, `sight.darkvision`, `sight.range`,
`sight:viewpoint{ x, y, radius, seconds }`, `sight:seen(x, y)`, `sight:forget()`.
Materials take `glow`, `clarity` and `flicker` (D4); lights take `flicker` too.

### Sonde

- `light`, an object: the light buffer's statistics (lit cells, lights, glowing cells),
  `light_at(x, y)`, and a writable ambient.
- `sight`: the darkvision, the range, the viewpoints, the count of cells seen and
  remembered; `reveal()` remembers the whole floor, for debugging.
- `render.light`, a surface: the light image (D8).
- `sim_stats` gains the light's time a tick, from the new mark.

### The roguelike

- The dungeon floors are dark (ambient 0); the first level, outdoors, is lit.
- The player carries no light at first, with a darkvision of about 12 cells: enough to
  see their own surroundings, not the far side of a cave. Torches are an item: lit, held
  or thrown, a light riding on its body. A potion of darkvision widens it for a while.
- Fire and embers glow, and flicker, so a burning room lights itself unsteadily, and a
  fire potion thrown into a dark cave shows it.
- Monsters and people get a darkvision each: a goblin's is wide, a person's narrow.
  `creatures.sees` calls `world.sees`, so the player in the dark is hidden from people
  but not from goblins.
- A scroll of magic mapping fills the memory with the floor; a scroll of clairvoyance
  adds a viewpoint for a few seconds.

### Seeing it

- `sonde --app roguelike call window_screenshot '{"window":"window"}'`: what the player
  sees: lit cells, remembered cells dimmed, the rest black.
- `'{"window":"render.light"}'`: the light alone.
- `'{"window":"world"}'` stays the whole world, unlit, as an agent's map.
- `lua.run("return world.light_at(x, y)")` and `world.sees(...)` answer the game's
  questions directly.

## Implementation notes

All in "Implement design 0020: light, sight and memory" (2026-12-28).

- **The ambient light is white by default,** not 0, so that a game that sets no light,
  the sandbox among them, looks as it did. The roguelike sets it: white on the first
  level, 0 below.
- **Characters don't block light or sight,** by default (`SeeFilter::mask` is terrain
  and bodies), as the roguelike's creatures already saw past each other (design 0018).
- **Materials are defined in C++ only,** so "Lua's materials take the same fields" (D4)
  has nothing to apply to: Lua has no materials. Lights take a flicker in Lua.
- **`world.sees` walks a symmetric Bresenham line** from the lesser end, so it is the
  same both ways, but it may differ from the field of view's by a cell at a corner.
  `world.cast` is unchanged, so the open question about it stays open.
- **A glow loses 1/12 a cell,** so fire, at 1.6, reaches about 19 cells. The fill goes
  brightest first, in buckets of what is left, so a cell is filled about once however
  many glows reach it; the first version, a plain queue, filled cells again each time
  more reached them, and took most of a debug test run. Glowing cells are looked for
  only in chunks that are awake, chunks that glowed at the last look, and bodies.
- **Light costs what is lit, not the floor's size:** the light and the seen marks carry
  the tick's number instead of being cleared each tick.
- **The cost, measured.** The player's sight is most of it: its field of view and fill
  visit every cell in view, about 25,000 on the first level, which is lit everywhere.
  There, in the release build, a tick takes about 0.7 ms in all, against 0.33 ms
  with the sight off; in the debug build, `light_ms` is about 6 ms. The roguelike limits the
  player's range to what the camera shows (191 cells). The fill for the eye, with eight
  neighbours a cell, is the obvious thing to make cheaper.
- **The eye is an offset** from the followed body's centre (`Sight::eye_x`, `eye_y`), and
  a viewpoint lasts a count of ticks in C++, seconds in Lua.
- **Remembered cells** are drawn at their light of 1, and the composite greys them (60 %
  of the way to their luminance) and dims them to 35 %.
- **Walls are seen one cell deep.** The field of view reveals a wall's face, not what is
  behind it, so the rock of a floor is black where not remembered, and a floor's
  ground shows as a line of cells.
- **Two fixes, found checking this through Sonde:** a key sent to the `world` surface
  was refused when the camera didn't show cell 0, 0; and the scripts' `print` reached
  `sonde log` only once 4 KB had built up, as standard output to a file is buffered.

## Open questions

- **Cost.** A floor of 640 × 384 is 245,760 cells. The glow fill and a dozen lights of
  radius 64 should be well under a millisecond each, but that is a guess until
  `tick.light_done` measures it. If it is too slow, the first step is recomputing only
  near what changed, by chunks, since most of a floor's light is still from tick to tick.
- **`world.cast` and the field of view.** D6 needs the line a creature sees along to match
  the field of view's. `world.cast` rounds along the longer axis today; it may need to
  walk Bresenham's line instead, which changes which cells it stops at by a cell now and
  then.
- **Sound** as a second sense, so that a creature can hear what it can't see, is in
  "Later" in the roadmap.

## References

- The [roadmap](../roadmap.md#next)'s requirements, 2026-12-28.
- [Design 0019](0019-the-gpu-renderer-and-the-camera.md): the cell image and the
  composite this document adds the light to.
- [Design 0013](0013-monsters.md), D3: how monsters see today.
