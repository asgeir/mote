# 0024: Coatings

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-28 |
| **Updated** | 2026-12-28 |
| **Implemented in** | "Implement design 0024: coatings" (2026-12-28) |
| **Updates** | [0003](0003-the-pixel-grid.md) (D1, the cell: its spare flags; the tick, a step for growth) |
| **Related** | [0023](0023-how-materials-look.md) (surfaces, the first half of "How materials look"), [0020](0020-light-sight-and-memory.md) (glow), the [roadmap](../roadmap.md#next)'s renderer, of which this is the fourth document |

## Summary

A coating is a thin layer on a cell, such as moss on bricks, or a fungus that glows on
stone. It isn't a material of its own: the cell stays brick, and a coating takes no
space, so a character walks over it. A coating:
- grows slowly over the faces it can reach, from cell to cell, even in a quiet room;
- burns, washes off or is eaten, by reactions of the same form as a material's;
- goes with its cell when the cell falls or is carried by a body, and goes when the
  cell's material changes;
- is drawn over its cell's colour, patchy where it is thin, and may glow.

## Motivation

The requirements were settled with the maintainer (2026-12-28) and are in the roadmap's
table: "Coatings in the simulation (moss, fungus) that grow, burn and glow, drawn by
splatting." Design 0023 gave materials their surfaces and left coatings to this
document, since they change the simulation.

Today:
- a cell is one material; there is no way to put something on a wall without making a
  new material, or filling the air in front of it;
- a chunk sleeps when nothing in it changes (design 0003, D5), so nothing grows in a
  quiet room: a reaction runs only in a chunk that is awake;
- the cell is 8 bytes (design 0003, D1). Its `flags` byte uses two bits, `moved_flag`
  and `body_flag` (`src/cell.h`); six are free.

Goals:
- a wall can be mossy, and the moss spreads, slowly, over the wall's open faces;
- fire burns moss off, and spreads along it faster than along bare stone;
- a fungus can light a cave faintly;
- a coating stays on its cell through everything that moves or keeps a cell: falling,
  bodies, saving;
- the cost is bounded: growth doesn't keep chunks awake, and a world with no coatings
  does no extra work.

Non-goals:
- **Coatings made by other things,** such as soot where fire licks a wall, or blood
  where something died: an open question. The reactions here coat nothing that wasn't
  coated.
- **A coating that moves on its own,** such as slime that drips: a material, as now.
- **Growth that follows the light,** such as moss only where it is lit: see D4.

## Prior art

- **Minecraft's random ticks** ([Tick](https://minecraft.wiki/w/Tick), "Random tick"):
  *used.* Each game tick, a few blocks are picked at random from each 16 × 16 × 16
  section, 3 by default in Java Edition; a section with no block that reacts to random
  ticks is skipped, and the same block can be picked twice. Crops, grass, mycelium,
  vines and leaves grow or decay on them. A given block is picked every 68 seconds on
  average. D3 picks cells the same way, a few for each chunk with a coating.
- **Terraria's moss** ([Moss](https://terraria.wiki.gg/wiki/Moss)): *used.* Moss "slowly
  spreads across exposed Stone Blocks and Gray Bricks", and goes when its stone turns
  into another. The page doesn't say what "exposed" means, nor how slow. D4 spreads to
  a neighbour with an open face; D6 takes the coating away when the cell's material
  changes.
- **The Powder Toy's plant** (`PLNT`, in its source,
  [`src/simulation/elements/PLNT.cpp`](https://github.com/The-Powder-Toy/The-Powder-Toy/blob/master/src/simulation/elements/PLNT.cpp);
  the wiki refuses automated reading): *not suitable.* A plant is a particle of its own,
  a solid that "drinks water and grows": a water particle beside it becomes plant. It is
  flammable, and turns to fire when hot. It takes cells, which a coating mustn't (D1).
- **Texture splatting** ([Texture splatting](https://en.wikipedia.org/wiki/Texture_splatting)):
  *used in part.* A map of weights says how much of each texture shows at each pixel,
  blended. At one cell a pixel, a blend of moss and brick is a muddy colour; D7 shows
  one or the other, by the coating's amount against a hash of the cell's place.
- **Noita:** *not checked.* Its moss and fungi are known to be materials of their own;
  no written account was found here, and nothing rests on it.

## Decisions

### D1. What a coating is

- **A (recommended): a layer on a cell, beside its material.** The cell stays brick for
  everything that asks its material: acid, digging, bodies, light, collision. A coating
  takes no space, so it doesn't block a corridor or the light, and a character walks on
  the mossy floor rather than on the moss. It needs its own storage (D2), growth (D3)
  and drawing (D7).
- B: a material of its own, in the air beside the wall, as The Powder Toy's plant.
  Everything already works for it (reactions, glow, saving), but it takes the cells in
  front of the wall: a character stands on it, it fills narrow corridors, and it casts
  shadows. And it still needs growth that runs in a sleeping chunk.
- C: a material for each host and coating ("mossy brick"), made by reactions. No new
  data, but the materials multiply (each host by each coating, each with its own
  pattern and reactions), and growth needs to know that the face is open, which a
  reaction can't ask.

*Decided (2026-12-28):* A, as recommended.

### D2. Where a cell keeps its coating

- **A (recommended): in the six spare bits of `flags`,** three for which coating (1 to
  7, 0 for none) and three for how much (1 to 7). It travels with everything that
  moves, stamps or saves a cell, with no new code: `swap`, the bodies' stamped cells,
  the saved world. The cell stays 8 bytes. The cost: at most 7 coatings in a table, 7
  amounts, and no spare flags left. A future flag would take a bit back (6 coatings),
  or move the coating to B.
- B: a byte a cell in an array beside the cells: 15 coatings, 15 amounts, 1 byte a cell
  (245 KB for a 640 × 384 world). Every move, stamp, lift, save and load must carry it,
  and one that is missed is a silent bug: a coating left behind where a cell fell.
- C: in the cell's `life` byte, which only a material with a lifetime uses: a burning
  cell would lose its coating's amount, and the two would have to be told apart.

*Decided (2026-12-28):* A, as recommended.

### D3. When a coating grows

- **A (recommended): on random picks, as Minecraft's random ticks.** Each tick, after
  the grid's update, a few cells are picked from each chunk that holds a coating, 4 by
  default (a world setting), from the world's draws, so a seed replays the same. A
  picked cell with a coating may grow (D4). It doesn't wake its chunk: a grown cell is
  marked for drawing only. The cost is bounded by the chunks with coatings, not their
  cells. At 60 ticks a second, a cell of a 64 × 64 chunk is picked every 17 seconds on
  average; a coating's chance sets how slow it is from there.
- B: in the grid's update, as a reaction: moss in a quiet room, in a sleeping chunk,
  never grows.
- C: B, with every chunk with a coating kept awake: each of those chunks is updated
  whole every tick, and for most ticks nothing happens.

*Decided (2026-12-28):* A, as recommended.

### D4. Where a coating grows to

- **A (recommended): to a neighbour it may grow on, with an open face.** A coating names
  the materials it grows on. A picked cell spreads its coating, with the coating's
  chance, to one of its four neighbours, picked at random, that is of such a material,
  isn't coated, and has a neighbour that is air or a gas. Otherwise it thickens, with
  the same chance, up to its most. So moss creeps over a wall's face and around its
  corners, and not into it.
- B: to any neighbour it may grow on, open or not: moss would grow through a wall,
  out of sight, and come out of its other side.
- C: A, and only where it is lit (moss) or dark (fungus). The light is worked out round
  the view, so growth would depend on where the camera is, and a world would grow
  differently with a different window. If it is wanted, it needs light worked out
  everywhere first.

*Decided (2026-12-28):* A, as recommended.

### D5. How a coating burns, washes off and is eaten

- **A (recommended): coating reactions, of the same form as a material's.** A reaction
  names a coating and a neighbouring material, what the coating becomes (none, or
  another coating) and what the neighbour becomes, with a chance a tick. They run when
  the coated cell is updated, so only in a chunk that is awake: fire, water and acid
  move, and keep their chunks awake. Moss beside fire: the moss goes, and the air in
  front of it becomes fire, so fire runs along mossy stone. A fungus that dies in the
  wet becomes another coating.
- B: burning only, fixed in the engine: a coating that burns, by a chance, beside a
  material that burns things. Simpler, but no washing off, and no acid.

*Decided (2026-12-28):* A, as recommended.

### D6. When a cell moves or changes

- **A (recommended): the coating goes with the cell, and goes when its material
  changes.** A cell that falls or is carried by a body keeps its coating (D2 makes that
  free). `make`, which every change of material goes through, clears it, so a brick
  eaten by acid or turned to fire takes its moss with it, as Terraria's moss.
- B: the coating stays where it was, in the world: a falling brick would leave its moss
  hanging in the air, on the cell that came after it.

*Decided (2026-12-28):* A, as recommended.

### D7. How a coating is drawn

- **A (recommended): over the cell's colour, patchy where it is thin.** A cell shows its
  coating's colour where a hash of its place in the world is below its amount, out of
  7, and its own colour elsewhere: thin moss is a few specks, and thick moss covers the
  wall, with a ragged edge, in the colours a pixel artist would use, not a blend. The
  coating's colour is one of its colours, picked by the same hash. The cell's rim
  (design 0023, D3) tints it, and its relief shades it, so moss on bricks still shows
  the courses. A coating's glow, scaled by its amount, adds to its cell's glow.
- B: blended over the cell's colour by its amount: smooth at a distance, but at one
  cell a pixel a muddy colour between moss and brick.

*Decided (2026-12-28):* A, as recommended.

### D8. Lua and Sonde

- **A (recommended): placing and asking in C++ and Lua, and both in Sonde.** In C++,
  `Materials::add(CoatingDef)` and `add(CoatingReaction)` define them, as materials are;
  `World::coat(x, y, name, amount)` and `World::coating(x, y)` place and ask. In Lua,
  `world.coat(x, y, name, amount)`, `world.coat_rect(...)` and `world.coating(x, y)`, so
  a floor's script can put moss beside its water. In Sonde, `world_debug.material_at`
  names a cell's coating and amount too, a method `coat` places one, and `sim_stats`
  counts the cells picked and grown. Coatings are defined in C++ only, as materials
  are.
- B: C++ only. The roguelike's floors are written in Lua (`floor.lua`), and couldn't
  place any.

*Decided (2026-12-28):* A, as recommended.

### D9. What the roguelike uses

- **A (recommended): moss and glowcaps.** Moss: green, on brick and stone, slow, and
  quick to burn. The floor scripts seed it beside water, and it spreads from there.
  Glowcaps: a pale blue fungus on stone, below floor 1, with a faint glow; water drowns
  them into moss. Both burn.
- B: moss only. The glow of a coating would be untried in the game.

*Decided (2026-12-28):* A, as recommended.

## Design

### The material table

`include/mote/materials.h` gains:

```cpp
struct CoatingDef
{
    std::string name;
    std::vector<Colour> colours;      // picked by a hash of the cell's place (D7)
    std::vector<std::string> grows_on; // materials (D4)
    float growth = 0;                 // chance, when picked, to spread or thicken (D3)
    std::uint8_t most = 7;            // its thickest, 1 to 7
    Colour glow = {};                 // at its most, scaled by its amount (D7)
};

struct CoatingReaction
{
    std::string coating;
    std::string neighbour;
    std::string coating_becomes;  // "" for none
    std::string neighbour_becomes; // "" for unchanged
    float probability = 1.0f;
};
```

`Materials::add` refuses an eighth coating, a name already used by a coating, and a
`most` outside 1 to 7. `CompiledMaterials` resolves the names, keeps for each material
the coatings that grow on it, and for each coating its reactions.

### The cell

`src/cell.h`: bits 2 to 4 of `flags` are the coating, 1 to 7, and bits 5 to 7 its
amount, 1 to 7; `coating_of(cell)`, `amount_of(cell)` and `set_coating(cell, coating,
amount)`. `make` keeps only `moved_flag` and the body's slot, as now, so it clears the
coating (D6). The clearing of `moved_flag` at the end of the tick leaves the other bits.

### The tick

After `step_grid`, `grow_coatings`:

1. For each chunk with a coated cell, a count of them kept per chunk, 4 picks (the
   world's `coating_picks`), each a cell of the chunk from `draw(chunk, tick, k,
   Purpose::coating)`.
2. A picked cell with a coating draws against its coating's `growth`. If it wins, it
   picks one of its four neighbours from the same draw; a neighbour it grows on, with
   no coating and an open face (a neighbour that is air or a gas), gets the coating at
   amount 1. Otherwise the cell's amount grows by 1, up to `most`.
3. A grown cell is marked to be drawn again, without waking its chunk.

In `update`, a coated cell's coating reactions are tried before its material's
reactions, as `react` tries the material's: the first that fires with one of its four
neighbours. A possible reaction keeps the cell awake, as `react` does.

### Drawing

`World::colour`: for a coated cell, `h = hash(x, y) mod 7`; if `h < amount`, the cell's
colour is the coating's colour `hash(x, y) / 7 mod colours`, and otherwise its own. The
rim's tint follows, as now. The relief (design 0023, D4) is the host's. The glow:
`find_glow` treats a cell whose coating glows as glowing, with the coating's glow times
`amount / most`, added to its material's.

### Lua and Sonde

- `world.coat(x, y, name, amount)`, `world.coat_rect(x, y, w, h, name, amount)`, which
  coats only cells it grows on, and `world.coating(x, y)`, which returns the name and
  amount, or nil. Their errors are of the form of `world.fill_rect`'s.
- `world_debug.material_at` gives the cell's coating and amount too, and
  `world_debug.coat(x, y, coating, amount)` places one, for an agent to try growth.
- `sim_stats` gains `coating.picked` and `coating.grown`, for the last tick.

### The roguelike

`examples/roguelike/materials.cpp` gains `moss` (on brick and stone; growth 0.05; moss
and fire make none and fire) and `glowcap` (on stone; growth 0.02; a faint blue glow;
glowcap and water make moss). `floor.lua` seeds moss on the wall cells within a few
cells of water, and glowcaps on floors below the first.

### Testing

- A coated cell keeps its coating when it falls as a powder, when it is carried by a
  body, and through a save and load; `make` clears it.
- Moss grows only onto cells it grows on, and only to those with an open face: a wall
  with moss on its face is bare inside after many ticks.
- Growth replays the same from the same seed, and happens in a chunk that is asleep,
  without waking it.
- A chunk with no coating is never picked: a world with none picks nothing
  (`coating.picked` is 0).
- Moss beside fire burns: the moss goes, and the fire spreads along it.
- A thin coating shows on some of its cells and a thick one on all; the drawn colour is
  one of the coating's or the cell's own, never a blend.
- A glowing coating lights its cell's neighbours.
- Lua's `world.coat` and `world.coating`, and their errors.

### Cost

Per tick: 4 picks for each chunk with a coating, each a few reads; a 640 × 384 world is
60 chunks, so at most 240 picks, against about 250,000 cells. The coating reactions run
only for coated cells in awake chunks. Drawing: a hash and a compare for each coated
cell in view. A world with no coatings skips all of it.

## Alternatives considered

- **A second layer of cells,** a whole grid for what lies on the first: the general form
  of D1's A, at 8 bytes a cell more, for a layer that is mostly empty.
- **Growth on the GPU,** as a shader over a coating texture: growth is part of the
  simulation, which runs on the CPU and replays from a seed.

## Implementation notes

All in "Implement design 0024: coatings" (2026-12-28).

- **D2 wasn't quite free.** Four places in `src/bodies.cpp` cleared a cell's flags whole
  (a cell thrown as a particle, put back still, stamped from a body, and shaken loose),
  and a body read back only its cells' material, variant and life from the grid. Each
  now keeps the coating's bits, as `detail::coating_bits`.
- **`Materials::add_coating`, not an overload of `add`.** A braced
  `{ .name = …, .colours = … }` fits both `MaterialDef` and `CoatingDef`, so every
  existing `add` of a material became ambiguous. A coating's colours are `rgb()` bytes,
  as a material's are, rather than the design's `Colour`.
- **A coating reaction's `coating_becomes`:** empty leaves it as it is, as an empty name
  does in a `Reaction`, and `"none"` takes it off. The design had empty for none, which
  left no way to keep the coating while the neighbour changes.
- **Which chunks to pick from** is a flag a chunk, not a count: set when a cell in it is
  coated, and found again by a scan of one chunk a tick, so a coated cell that falls
  into another chunk is found within as many ticks as there are chunks. A stale flag
  costs only picks.
- **A glowing coating gave off no light** at first: the fill let a cell give off its
  glow only if its material glowed, and stone blocks light. `World::Impl::glows` asks
  both. A chunk that gains a glowing coating is looked at for glows again, since a
  sleeping one is looked at only if it glowed last tick.
- **`World::coat` wakes the cell,** as `fill_rect` does. Without it, a coating placed in
  a sleeping chunk never tried its reactions: smoulder placed by hand, in the game,
  never burnt.
- **Fire runs up mossy walls, not along floors.** The design's moss beside fire, gone,
  with fire in front of it, took one tick of contact: a flame rises away from the face
  at once. The roguelike has a third coating, `smoulder`: moss and glowcaps beside fire
  or embers smoulder, which glows and gives off flames into the air beside it, and
  burns out in about 3 seconds (0.005 a tick). In the game, through Sonde: fire at the
  foot of a pillar of brick with moss up one face climbed its 32 cells in about 40
  ticks. Along the top of a floor, it spreads only as far as the breeze carries a
  flame.
- **Growth is faster than the design's numbers.** On floor 1, with moss at 0.05, 146
  cells of moss grew 21 times in 50 seconds, 2 of them onto new cells, as the design's
  sums say: too slow to see while on a floor. The roguelike's moss is 0.25, and its
  glowcaps 0.1.
- **Glowcaps grow on brick too,** since the floors' walls are brick.
- **Sonde:** `world_debug` gains a method, `coating_at`, rather than `material_at`
  saying both, so `material_at` still returns a material's name and nothing else.
- **The cost:** on floor 1, in debug, a tick's grid step, growth included, took 141 µs
  at the median; `sim_stats` showed 52 cells picked a tick, from 13 chunks.
- **In the game, through Sonde,** floor 1 had 144 coated cells when made, along the
  faces near its pool and fountain and none inside the walls. A row of them, as
  `world.coating` printed it, was `###########1#1###54#45~~~`: the amounts seeded, 1
  to 4, and some grown to 5.

## Open questions

- Should a material's reactions be able to coat their neighbour, so fire leaves soot on
  a wall, and a body leaves blood on the floor?
- Should coatings grow by the light, once light is worked out everywhere (D4, C)?
- Is 7 coatings enough, and if not, should the coating move to its own byte (D2, B)?

## References

- [Tick](https://minecraft.wiki/w/Tick), Minecraft Wiki, "Random tick".
- [Moss](https://terraria.wiki.gg/wiki/Moss), Terraria Wiki.
- [PLNT.cpp](https://github.com/The-Powder-Toy/The-Powder-Toy/blob/master/src/simulation/elements/PLNT.cpp),
  The Powder Toy.
- [Texture splatting](https://en.wikipedia.org/wiki/Texture_splatting), Wikipedia.
