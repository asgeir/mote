# 0080: Temperature and lava

| | |
|---|---|
| **Status** | Accepted; heat and lava implemented |
| **Created** | 2027-01-01 |
| **Updated** | 2027-01-02 |
| **Implemented in** | "Implement design 0080, part 1: heat" (2027-01-02), "Implement design 0080, part 2: lava" (2027-01-02) |
| **Updated by** | [0081](0081-a-volcano-temple.md) (D10: the place of its own for lava, a volcano) |
| **Related** | [0003](0003-the-pixel-grid.md) (the grid and its tick), [0028](0028-liquids-that-settle.md) (liquids that settle), [0034](0034-falling-and-spreading.md) (falling and spreading), [0035](0035-fire-water-oil-and-steam.md) (fire, water, oil and steam), [0020](0020-light-sight-and-memory.md) (light), [0046](0046-saving-to-disk.md) (saves) |

## Summary

Each cell gets a temperature. Heat spreads between neighbouring cells by how well their
materials conduct it, moves with a cell that moves, and leaks away into the open air.
A material can change when it gets hot or cold enough: ice melts, water freezes and
boils, iron melts, lava sets into rock. A hot cell glows by its temperature, in the
picture and as light, so metal glows and lava darkens as it cools.

Lava is the reason to do it now, and it isn't orange water. It moves as a thick fluid
with a yield strength: it holds a mound and a slope, moves when the weight behind it or
the drop in front is enough, and stops when it isn't. So it is slow on the flat and fast
down a steep slope. Cooling raises its yield strength, so a flow slows as it cools. Its
surface sets into a dark crust of loose blocks that rides on top, tumbles off the front
and cracks to show the glow beneath. While it is hot, gas escaping from it now and then
throws a blob of it through the air.

## Motivation

The roadmap's "Temperature" entry: materials change now only by reactions with the cells
beside them, so ice can't melt in a warm room and lava can't cool. Heat is what Mote's
fire, steam and light already suggest and don't have.

The maintainer asked for lava that moves as real lava does: "ponderously slow and still
faster than you think it should be", sticky and globby like honey, so that a real-time
video looks like slow motion. They gave two videos they filmed, `lava_river.mov` (25 s)
and `lava_waterfall.mov` (93 s), 1280 × 720 at 59.94 frames a second. Frames from them,
as contact sheets and runs 0.25 to 0.3 s apart, show:

- **A crust over a glowing core.** The river is a field of dark, broken slabs. The glow
  shows only in the cracks between them, in channels, and where a lobe breaks out.
- **The front advances in lobes.** At the river's front (from 5.5 s), a glowing tongue
  squeezes out from under the crust and stretches down over about 2 s, carrying slabs on
  top of it. It doesn't spread as a sheet.
- **It keeps its shape while it runs.** The waterfall's stream is blinding white-orange
  and keeps one path down the slope. In eight frames 0.25 s apart, its outline barely
  changes. Over eight frames 1 s apart, a side branch slowly grows and sags. The
  material runs fast inside a shape that changes slowly.
- **It smokes.** Steam and fumes rise from the whole waterfall and from the river's
  channels.
- **It throws blobs.** At the crater, in the river video's frames at 0, 15 and 21 s,
  glowing spatter flies up and falls back. The maintainer has also seen escaping gas
  carry blobs of lava off the flow itself, which they call "lava flying fish".

The camera moves in the river video, so speeds can't be measured from it reliably.

The numbers agree. Basaltic lava's viscosity is "around … 10 to 100 Pa⋅s", against water's
0.001 ([Lava](https://en.wikipedia.org/wiki/Lava)); honey's is about 2 to 10 Pa·s
([Viscosity](https://en.wikipedia.org/wiki/Viscosity)). So lava is thicker than honey.
Lava is a Bingham fluid: it "will not flow until a certain value, the yield stress, is
reached" ([Bingham plastic](https://en.wikipedia.org/wiki/Bingham_plastic)). Hawaiian
flows move at about 0.4 km/h on average, and at 10 to 48 km/h down steep slopes
([Lava](https://en.wikipedia.org/wiki/Lava)).

Mote's scale is 10 cells a metre ([design 0005](0005-rigid-bodies.md)) at 60 ticks a
second. So 0.4 km/h is about 1 cell a second, and 10 km/h about 28. On the flat, lava
should creep a cell a second or so; down a steep slope, tens of cells a second. That is
the "slow, and faster than you think" the maintainer describes: its speed depends on the
slope far more than water's does.

Mote's liquids can't do this now. A liquid falls, runs sideways up to its `spread` a
tick, and settles level ([design 0028](0028-liquids-that-settle.md)). A low `spread`
makes it slow, but it still levels: it can't hold a mound.

## Prior art

- **The Powder Toy**
  ([LAVA.cpp](https://github.com/The-Powder-Toy/The-Powder-Toy/blob/master/src/simulation/elements/LAVA.cpp),
  [WATR.cpp](https://github.com/The-Powder-Toy/The-Powder-Toy/blob/master/src/simulation/elements/WATR.cpp),
  [Simulation.cpp](https://raw.githubusercontent.com/The-Powder-Toy/The-Powder-Toy/refs/heads/master/src/simulation/Simulation.cpp),
  read 2027-01-01):
  - Each particle has a temperature in kelvin, a float.
  - Each element has a `HeatConduct` from 0 to 255: water's is 29, lava's 60. A particle
    conducts with its neighbours by a chance from it, taking their average.
  - A coarse ambient heat grid, one value a block of cells, exchanges heat with the
    particles in it.
  - An element changes at a `LowTemperature` and a `HighTemperature`, to a named element:
    water to ice at 273.15 K, and to steam at 373 K.
  - Lava carries a `ctype`, the element it melted from, and checks for setting at every
    temperature.
  - It has no viscosity field. Lava differs from water in its fields for moving with the
    air (`Advection` 0.3 against 0.6, `Loss` 0.80 against 0.95) and a higher `Gravity`;
    the Simulation.cpp text read said nothing of a skip for cells with no heat activity.
  - *Used:* a temperature a cell, a conductivity a material, thresholds that change one
    material into another, and the open air as a sink. *Not used:* the `ctype`, which
    needs room in a cell Mote doesn't have (named molten materials instead, D3); and its
    way of moving lava, which is for its air simulation and gives no yield strength.
- **Noita** ([Lava](https://noita.wiki.gg/wiki/Lava),
  [Making a custom material](https://noita.wiki.gg/wiki/Modding:_Making_a_custom_material),
  read 2027-01-01):
  - It has no temperature that spreads. Materials have an `autoignition_temperature` and
    a `temperature_of_fire`, for catching fire.
  - Lava sets fire to what burns and melts what melts, by contact. It cools into rock only
    by contact, with water for instance, not by giving its heat away.
  - The wiki says lava "flows about as quickly as water". A material has a
    `liquid_viscosity` from 0 to 150, which the wiki notes with "no noticeable
    difference?".
  - *Not suitable:* its lava is the orange water the maintainer doesn't want, and it has
    no heat to cool by.
- **Sandspiel** ([species.rs](https://github.com/MaxBittker/sandspiel/blob/master/crate/src/species.rs),
  1000 of its 1294 lines read, 2027-01-01): lava moves as a liquid, lights gas and dust,
  and turns water it touches into stone. No temperature in what was read. *Not suitable,*
  for the same reasons as Noita.
- **MAGFLOW**, a cellular automaton for lava flows used on Etna
  ([Bull. Volcanol. abstract](https://link.springer.com/doi/10.1007/s00445-007-0168-8);
  [EGU2008 abstract](https://meetings.copernicus.org/www.cosis.net/abstracts/EGU2008/02644/EGU2008-A-02644.pdf);
  [EGU06 abstract](https://meetings.copernicus.org/www.cosis.net/abstracts/EGU06/11006/EGU06-J-11006-1.pdf),
  found 2027-01-01). Lava is treated as a Bingham fluid, whose yield stress rises as it
  cools. A crust forms at the surface as heat radiates away. Its early versions counted
  only the heat lost from the surface, not conduction. A volume-limited flow spreads
  until its thickness reaches a critical one set by its yield strength
  ([Modeling Volcanic Processes, "Lava flows"](https://www.cambridge.org/core/books/modeling-volcanic-processes/lava-flows/208A866F93462EB1273B8ED337614D5D)).
  *Used:* the idea that a cell passes lava on only when the difference in height is past a
  critical one, which rises as it cools (D5). *Not found:* MAGFLOW's formula; the paper
  that gives it (Vicari et al. 2007) wasn't readable. D5's rule is Mote's own, in its
  spirit.
- **Mote's own:** the grid's sweeps and dirty rectangles
  ([design 0003](0003-the-pixel-grid.md), [0033](0033-the-order-of-the-chunks.md));
  liquids' restlessness and reach ([design 0028](0028-liquids-that-settle.md)); powders'
  friction and angle of repose ([design 0034](0034-falling-and-spreading.md)); materials'
  `glow` and the light's fill from glowing cells
  ([design 0020](0020-light-sight-and-memory.md), [0021](0021-firelight-and-the-edges-of-sight.md));
  `heat`, which lifts the wind over a fire ([design 0025](0025-visual-particles-and-wind.md)).
  *Used* throughout; `heat` keeps its name and meaning, and D7 says how it relates.

## Decisions

### D1. Where a cell's temperature is kept

- **A (recommended): an array of its own beside the cells, a float a cell, in degrees
  Celsius.** It moves with a cell in `swap()`. A float doesn't lose small exchanges to
  rounding, which a 16-bit value would, so heat spreading slowly still spreads. It costs
  4 bytes a cell: 2.3 MB for the lost city's 565,248 cells, against 4.5 MB for its cells.
  Celsius, because the scripts and the thresholds are written in it (water freezes at 0).
- B: 16 bits a cell, in tenths of a degree, with rounding by a draw so small exchanges
  still add up on average. Half the memory; the rounding is a cost on every exchange,
  and a source of noise.
- C: in the cell, which grows from 8 bytes to 12 or 16. One place for everything; but
  every sweep reads the wider cells, the move code copies them, and the cell's layout is
  assumed in several places (`static_assert(sizeof(Cell) == 8)`).
- D: a coarse grid, one temperature a block of 4 × 4 cells, as The Powder Toy's ambient
  heat. Cheap; but a lava cell can't carry its heat when it moves, and lava is the point.

*Decided (2027-01-01):* A, as recommended.

### D2. How heat moves, and what it costs

- **A (recommended): conduction between the four neighbours each tick, only where
  something is warm, in a pass after the sweeps.** Each pair exchanges a fraction of the
  difference, by the lesser of their materials' `conduction`, from 0 to 1. Air relaxes
  towards the place's ambient temperature, `world.ambient_temperature` (20 °C by
  default), so a fire heats a room and the room cools again. Each chunk keeps a
  rectangle of cells that differ from the ambient by more than a degree, as it keeps
  one of cells that may move; a world at the ambient costs nothing. A chunk with heat in
  it is awake.
- B: The Powder Toy's way: each cell, by a chance from its conductivity, takes the
  average of its neighbours. Fewer operations, but the averaging isn't conservative, so
  heat appears and vanishes, and by chance it is noisy.
- C: a coarse grid that the cells exchange with, as D1's D. Cheap, with the same fault.

*Decided (2027-01-01):* A, as recommended.

### D3. How temperature changes a material

- **A (recommended): a material may have `melts` and `freezes`, each a temperature and a
  material, and changes past it by a chance a tick that grows with how far past it is.**
  So ice at 1 °C melts slowly and at 50 °C at once, a stand-in for the heat a change
  takes, with no bookkeeping. A change keeps the cell's temperature. Thresholds a little
  apart (water freezes at −1, ice melts at 0) stop a cell flickering at one. What melts
  names what it becomes: stone melts into lava, iron into molten iron, each a material
  of its own, so lava knows to set back into stone.
- B: reactions with a temperature range: a reaction fires only when the cell is hotter or
  colder than a value. More general, but a melt isn't a reaction with a neighbour, and a
  rule for every pair is heavier to write and to run.
- C: The Powder Toy's `ctype`: one "molten" material that remembers what it was. Fewer
  materials; but it needs 16 bits in a cell for the material, which the cell hasn't got.

*Decided (2027-01-01):* A, as recommended.

### D4. How a hot cell looks

- **A (recommended): anything hot glows by its temperature, from dull red at about 500 °C
  through orange and yellow to white, in its colour and as light.** The engine draws a
  cell's colour towards its glow colour, and adds that glow to the light's fill from
  glowing cells (design 0021), for every material, with a `glows_when_hot` to turn it off
  (for water, say, whose steam never gets that hot anyway). So iron glows, and lava is
  bright while hot and darkens to red and then to its rock's own colour as it cools,
  which is the crust with glowing cracks of the videos, for free.
- B: only materials that ask for it glow, by a colour ramp of their own. More control;
  but each hot material needs one, and one left out looks wrong at 1000 °C.
- C: no glow by temperature; lava glows by its material's `glow`, as fire does now. Its
  crust then can't darken as it cools.

*Decided (2027-01-01):* A, as recommended.

### D5. How lava flows

- **A (recommended): a liquid may have a `yield`, in cells, that its temperature raises,
  and then moves sideways only when it must.** A cell of it moves sideways when the drop
  beyond is at least its yield, so it holds a slope of about one cell across for each
  `yield` − 1 down, as a powder holds an angle of repose; or when at least its yield of
  its own cells stand on it, so the weight of a mound squeezes its foot out in lobes.
  Otherwise it stays, and rests. It falls as any liquid does, but a cell with a solid
  beside it holds by a chance, its `stickiness`, so it clings to walls and drips.
  - Its yield and stickiness go from their hot values at its `hot` temperature to their
    cold ones at its `cold`, and it sets into its `freezes` material below that.
  - So a mound stands until the weight on its foot is enough, then a lobe slumps out: the
    surges and lobes of the videos. On a steep slope every cell has its drop and runs
    fast; on the flat it creeps. A cooling flow thickens and stops.
  - Its restlessness (design 0028) still gives a moving cell its moves, so a lobe that has
    started keeps going a while: slow to start, then quicker than expected.
- B: a height field: each tick, work out the depth of each column of lava and move lava
  between columns by the difference in height, as MAGFLOW does between cells. Closer to
  the physics; but it is a second model of a liquid beside the grid's, and the columns
  break wherever anything else is in them.
- C: only slow it: a low `spread` and a chance to move at all. Honey-slow, but it still
  levels out flat, and is as slow down a cliff as on the flat.

*Decided (2027-01-01):* A, as recommended.

### D6. Lava's crust

- **A (recommended): lava's surface sets into a crust, a hot powder of dark blocks, and
  the crust sets into rock once it is cold and still.** Lava below its `cold` becomes
  `lava crust` (its `freezes`), a powder, so it rides on lava that moves under it,
  slides and tumbles off the front, and falls into a gap. It glows by its temperature
  (D4), so a fresh crack is bright and the crust darkens as it cools. The surface cools
  first, because air takes its heat (D2), and the core stays hot under it. Cold crust at
  rest becomes `basalt`, a solid. It is the ʻaʻā of the videos: slabs riding a hot core.
- B: the crust is a solid at once. Simpler; but a solid can't ride on a flow beneath it,
  so the flow would be roofed and stopped by its first crust, or leave a shell in the air.
- C: no crust: lava sets straight into rock. The front then can't tumble, and the glowing
  cracks go.

*Decided (2027-01-01):* A, as recommended.

### D7. Lava thrown by escaping gas

- **A (recommended): hot lava at the open surface, by a chance a tick, its `bursts`,
  throws a blob of itself into the air with a puff of gas.** A few of its cells leave as
  cells in flight ([design 0005](0005-rigid-bodies.md), D7), up and to a side at a speed
  from a draw, keeping their temperature; a puff of the material's `bursts_gas` (smoke,
  or steam) is left where they were. They glow in flight (D4), cool as they go, and land
  as ordinary cells, lava that sticks where it lands, or crust if it cooled on the way.
  Only lava hotter than its `hot` bursts, so a cooling flow goes quiet. These are the
  maintainer's "lava flying fish": blobs carried off by the gas escaping from the flow.
- B: visual particles only (design 0025): glowing specks thrown up, which land as
  nothing. Cheap and pretty; but nothing is left where they land, and a blob that lands
  on wood should set it alight.
- C: none now; a later design. The flow would lack the spatter the videos show at the
  crater, and the maintainer has seen it from the flow itself.

*Decided (2027-01-01):* A, as recommended.

### D8. What is hot, and how it meets fire and steam

- **A (recommended): a material has a `temperature` it is made at, and fire, lava and
  steam start hot.** Fire is made at 800 °C, lava at 1150 °C and steam at 100 °C; the
  rest at the ambient. Hot cells set fire to what burns beside them when they are past
  its `ignites` temperature, beside the existing reactions, so lava lights wood without
  a reaction for each pair. `heat`, which lifts the wind over a fire (design 0025), stays
  as it is, a separate thing.
- B: keep fire and steam as they are, with no temperature; only lava and what melts use
  heat. Smaller; but lava can't boil water by heating it, and fire can't melt ice.
- C: replace the reactions fire, water and oil have now (design 0035) with temperature
  alone. Tidier in the end; but a large change to what works, for a first design.

*Decided (2027-01-01):* A, as recommended.

### D9. The scripts' API, and Sonde

- **A (recommended):**
  - Materials gain `conduction`, `temperature`, `melts` and `freezes` (`{ at, becomes }`),
    `ignites`, `glows_when_hot`, and for a liquid `yield`, `stickiness`, `hot` and `cold`
    (`{ at, yield, stickiness }`), `bursts` and `bursts_gas`, and `hold`.
  - `world.temperature(x, y)` reads a cell's, `world.heat(x, y, radius, degrees)` adds to
    the cells round a place, and `world.ambient_temperature` is the open air's.
  - Sonde: `world_debug` gains `temperature_at`, `sim_stats` the count of warm cells, and
    a surface `render.temperature` shows the cells in view by their temperature.
  - A saved world keeps the temperatures that differ from the ambient.
- B: the same, without Sonde's surface; its `temperature_at` reads one cell at a time.
  Less to build, but checking a flow's cooling by single cells is the probe AGENTS.md
  says becomes a tool.

*Decided (2027-01-01):* A, as recommended.

### D10. How the roguelike uses it

- **A (recommended): lava on the dungeon's deepest floors, a pool and a fall from a
  crack, with water that boils where it meets it; and ice that melts near fire.** The
  standard materials gain what the game needs: water, ice and steam; stone, lava,
  lava crust and basalt; iron and molten iron. A place of its own for lava, a volcano,
  is for a later design.
- B: a volcano now, as a new place. More of a show, but a place is a design of its own,
  and it would wait on this one anyway.
- C: nothing in the roguelike yet; lava only in the sandbox. Keeps the change in the
  engine, but the game is where Mote is used.

*Decided (2027-01-01):* A, as recommended. With it, the maintainer asked for materials
that hold a temperature, as the brazier's coals, so a place can have lasting features
that neither set nor melt: the Design's "Materials that hold their temperature".

## Design

### The engine

A cell's temperature is a float in degrees Celsius, in an array beside the cells (D1). It
moves with the cell in `swap()`, and a cell that is made takes its material's
`temperature`, or the ambient.

After the two sweeps, a heat pass visits each chunk's warm rectangle (D2). Each pair of
neighbours exchanges `k × (t₂ − t₁)`, where `k` is the lesser of their `conduction`
values times a rate that keeps the pass stable (at most ¼ with four neighbours). Air and
other gases relax towards the ambient by their `conduction` too, so the open air is the
sink. A cell past a threshold changes by a chance (D3). The chunk's rectangle for the next
tick holds the cells still more than a degree from the ambient; a chunk with one is
awake.

A liquid with a `yield` moves by D5's rule in place of `flow()`'s: sideways only towards a
drop of at least its yield, or when its yield of its own cells stand on it. Its yield and
stickiness are read from its temperature, between its `hot` and `cold`.

Hot lava at the open surface bursts by its `bursts` chance (D7): a blob of a few of its
cells leaves as cells in flight, which carry their temperature, and a puff of gas is left
in their place.

A hot cell's glow comes from its temperature (D4): nothing below 500 °C, then from a dull
red to white at 1500 °C, in light's units. The colour pass draws the cell's colour towards
it, and the light's fill takes it as it takes a material's `glow`.

### Materials that hold their temperature

A material may `hold` its temperature: after each heat pass, its cells are set back to
their material's `temperature`, and they never melt or freeze. So a held material gives
heat away, or takes it, for ever, at the rate its `conduction` allows, and it is a
lasting feature of a place:

- the brazier's `coals` hold about 600 °C, so the brazier warms what is round it, melts
  ice set beside it, and lights what burns, and never burns out;
- a pool of held lava stays molten and glowing, a permanent feature of a level, while
  lava that runs from it is ordinary lava, which cools and sets;
- held ice stays frozen by a fire, for a glacier or an enchanted door.

A held cell still moves as its material does. A held cell that is made to change by a
reaction or a script changes; only temperature leaves it alone.

### The standard materials

Their conduction is in proportion as in the world, not to scale:

- **Rock conducts heat poorly,** as the maintainer points out, so a pool of lava warms
  the stone round it only a little way in, and a small pool can't heat a whole level.
  Stone, basalt and lava crust conduct little; lava a little more, so its core stays hot
  under its crust.
- **Metals conduct well,** so iron heated at one end glows along its length.
- **Water conducts moderately,** and **air poorly,** though air also relaxes to the
  ambient (D2), which is what cools the surface of a flow first.

Stone melts at a higher temperature than lava is made at, so lava warms the stone it
runs over and doesn't melt it; only something hotter, such as a spell, melts stone into
lava. The values are set in the implementation, and checked in use.

### The scripts

```lua
world.ambient_temperature = 12
local t = world.temperature(x, y)
world.heat(x, y, 4, 300) -- 300 degrees more, within 4 cells
```

Each new material field is checked when the material is added, with errors that say what
is wrong, as the rest are.

### Sonde

`world_debug.temperature_at(x, y)`; `sim_stats`'s `warm_cells`; `render.temperature`,
the cells in view by temperature, blue at the ambient or below, through red to white at
1500 °C.

### The roguelike

The dungeon's deepest floors get a lava pool and a lava fall (D10): the pool is held lava,
and the fall runs from a crack the level's script keeps feeding, as ordinary lava that
crusts where it spreads. The braziers' coals hold their heat. Water that meets lava
boils and the lava there crusts; ice near a fire melts.

### Testing

- Unit tests: heat is conserved between two cells with no air; a hot cell in air cools to
  the ambient; ice melts above 0 and water freezes below −1, faster the further past; lava
  cools into crust and crust into basalt; a held material keeps its temperature and
  neither melts nor freezes, while heating its neighbours; a mound of lava with a yield of 4 holds a slope
  and a mound of water doesn't; hot lava throws blobs that land as lava, and cool lava
  none; lava runs faster down a steep slope than along a gentle
  one; a cell carries its temperature when it moves; a saved world keeps temperatures.
- Checked in the sandbox and the roguelike through Sonde: a lava fall, measured for how
  fast its front moves on the flat and down a slope, in cells a second; screenshots of
  the crust and its cracks; and the cost of the heat pass by timing marks, in a quiet
  window agreed with the other sessions.

## Alternatives considered

- **Heat as a reaction input only** (Noita's way): no temperature, only contact. It can't
  cool lava or melt ice in a warm room, which is what was asked for.
- **Lava as a slow powder.** It would hold a slope, but it couldn't flow round a body or
  pool, and it would fall as sand does, not droop.

## Open questions

- Whether the heat pass can run at a lower rate than the tick, say every other tick, if
  its cost is high in a large hot place. The first version runs it every tick and
  measures.
- Whether a body (a crate, a character) takes heat. Not in this design: bodies have no
  cells of their own that keep a temperature. A character harmed by lava is the game's,
  by what it stands in.

## References

- [Lava](https://en.wikipedia.org/wiki/Lava), [Viscosity](https://en.wikipedia.org/wiki/Viscosity),
  [Bingham plastic](https://en.wikipedia.org/wiki/Bingham_plastic): Wikipedia, read
  2027-01-01.
- The maintainer's videos, `lava_river.mov` and `lava_waterfall.mov`.

## Implementation notes

- "Implement design 0080, part 1: heat" (2027-01-02): the heat (D1 to D4, D8, D9 and the
  held materials), with these differences. Lava (D5 to D7) and the roguelike (D10) come
  next.
- **Everything cools slowly, not only the gases.** As designed, the heat pass conserved
  heat, and only the open air lost it. In the roguelike's lost city, the braziers' flames
  then warmed their brick farther and farther: the heat pass visited 27,000 cells a tick
  at the start and 142,000 after 75 seconds, still rising, taking 12 ms of a 27 ms tick
  (a Debug build, timed in a quiet window). The brick touching a flame swung between
  360 and 580 °C, so brazier alcoves glowed red on and off. With the maintainer
  (2027-01-02), every cell that isn't held and isn't a gas now goes a ten-thousandth of
  the way to the ambient a tick, about half in two minutes, in the cells the pass visits.
  A held coal at 600 °C in rock then settles about 50 cells across, at about 8,500 cells
  visited, after about 16,000 ticks. A lava pool left alone will cool over minutes.
- **Cells closer than 2 °C pass no heat.** The design's warm rectangle held the cells
  more than a degree off the ambient. It holds instead the cells whose heat moved that
  tick, a pending change and gases off the ambient, so a warm place at rest goes to sleep.
  Below a 2 °C difference no heat passes, so the fringe of a warm place doesn't creep
  outwards a fraction of a degree a tick.
- **Fire conducts 0.01,** so a brazier warms its alcove without making it glow. In the
  city its brick now tops out at about 244 °C. After these two changes the city's heat
  pass visits about 68,000 cells a tick, level from tick 8,000 to 14,000, and takes
  6.7 ms of a 20 ms tick (a Debug build, in a quiet window).
- **A change of state happens by a chance** of 0.02, plus a twenty-fifth for each degree
  past the point, at most 1 a tick.
- **A cell in flight, or pushed aside by a body, lands at its material's temperature.**
  Cells in flight carry their temperature with D7, in the lava part. A body's cells take
  no part in heat, and the air a body leaves is at the ambient.
- **The standard stone doesn't melt yet.** It needs lava to become, which is the next
  part's.
- **Materials are defined in C++ only,** so the fields of D9 are `MaterialDef`'s. Lua
  has the world's functions.
- **A world's bytes end with the ambient temperature and the cells that differ from it,**
  in format 1: a world written before has none, and reads as all at the ambient, as the
  sections NEXT and EFCT were added.
- **The chaos test has a sound of its own,** `tests/chaos/sounds/hit.wav`. Its
  `sound.load` had only succeeded when a wrong call gave it an empty list; the new
  functions moved its seeded calls, and none did.
- "Implement design 0080, part 2: lava" (2027-01-02): lava, its crust and basalt (D5 to
  D7), with these differences, found by pouring it in the sandbox and tuned with the
  maintainer there. The roguelike (D10) comes next.
- **A flow moves by its depth as well as its drop.** D5's rule alone, a move only towards
  a drop of at least the yield, holds one slope at any size, as sand does, so a flow fed
  from above built a spire to its source. A cell of it now also moves when the depth of
  the flow through it, the liquids and powders over and under it, times the drop beside
  it is at least its yield squared, as the stress at the foot of a Bingham fluid grows
  with its depth and its slope. So a deep flow spreads and its foot squeezes out first,
  under the cooler top, as the maintainer suggested; its edge stops when it is thinner than
  its yield; and D5's rule still lets a thin film run down a steep slope. The weight rule
  of D5, a move when the yield's worth of cells stand on it, is part of the same rule.
- **A moving cell goes on along the surface.** Only the cells at a flow's surface can
  move, one cell a tick, so a thick flow on a gentle slope piled up at its source faster
  than it spread. A cell that moves goes on down the open surface, along the flat only to
  where it can go down again, up to its `spread` across (10 for lava) and three cells
  down, so a steep run carries it several cells a tick and a smooth top carries it from
  one step to the next. Lava crosses the sandbox's steep slope (1.6 cells down for each
  across) at about 40 cells a second across, and its gentle one (a cell down for each four
  across) at about 8, slowing as it thins.
- **The hot core is carried to the front.** A cell with no room to move, under enough
  weight, may swap with a cell of its own at least 30 °C cooler towards the shallower
  side, so hot lava reaches the foot of the flow under its cooled edge.
- **Stickiness depends on what bears on it.** A cell clings only to solids, not to its own
  crust, and pushes lighter powder, its crust, aside. A cell with its own flow on it clings
  by its stickiness over the drop beside it, or, falling, by 0.3 of it, so a stream runs
  down a steep slope; a film with nothing on it clings by all of it, so the slope keeps a
  coat when the flow peters out, as the maintainer asked.
- **Lava's core doesn't cool by itself, and a glowing surface radiates.** With the slow
  cooling of every cell from the first part, a whole pour set in about 100 seconds and its
  crust insulated nothing. A liquid with a yield now cools only through its neighbours.
  And a cell hotter than 500 °C that glows by its heat and has a gas beside it loses
  0.0015 of its difference from the ambient a tick, times its hotness (D4): about a degree
  a tick at 1100 °C. So a flow's surface sets in seconds, over a core that keeps its heat,
  as the maintainer pointed out it does. Lava conducts 0.002, a fifth of stone's 0.01.
- **Flowing lava melts its old floor.** Hot lava that moves melts the crust or basalt
  under it back into lava at its own temperature, by a chance of 0.05 a tick, as the
  maintainer suggested, so a fresh flow cuts through what an earlier one left rather than
  only building on it. The heat it takes is not counted.
- **Crust sets into basalt only where it rests** on a solid or a powder, so it doesn't
  roof over a flow.
- **Hot lava that lands hard leaps.** A cell that lands after falling at 4 cells a tick or
  more may splash up and on as a cell in flight, by a chance of 0.25, as fast as a burst
  throws one: the maintainer's "lava salmon", where lava catches in a gully.
- **Bursts come from fresh lava,** above its `hot` of 1100 °C, by a chance of 0.01 a
  tick; radiation takes a surface below that in a second or so, so they come from a vent
  or a source. A vent in the sandbox built a broad shield 40 cells high, not a spatter
  cone: at 10 cells a metre one would be hundreds of cells high, built over hours.
- **Cells in flight carry their temperature,** in a new field of the particle, cooling
  as the heat pass would with one neighbour of air; a file keeps them after the heat list,
  and one written before has them at their materials' temperatures.
- **What lava costs.** Timed with `sonde marks` in the sandbox's 1024 by 512 world, in a
  Debug build, with about 2,400 cells of lava fed and flowing: a tick took 24 ms at the
  median, against 3.6 ms for the same scene with the lava cleared. The sweeps, where lava
  moves, took 8.7 ms against 73 µs; the heat pass and the rest of the grid after them,
  2.2 ms against 1.4; and the steps from there to the specks, the light among them, 13 ms
  against 2.2, with the glowing cells lighting the scene. A Release build wasn't timed.
