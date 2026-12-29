# 0037: Steam and smoke in a room

| | |
|---|---|
| **Status** | Implemented |
| **Implemented in** | "Implement design 0037: steam and smoke in a room" (2026-12-29) |
| **Created** | 2026-12-29 |
| **Updated** | 2026-12-29 |
| **Updates** | [0035](0035-fire-water-oil-and-steam.md) (D5: steam and smoke spread again, but only under a ceiling), [0036](0036-gases-drawn-as-clouds.md) (a cloud churns; smoke's colour), [0003](0003-the-pixel-grid.md) (how a cell's lifetime counts down) |
| **Related** | [0022](0022-how-gases-rise.md) (how gases rise and sway), [0027](0027-fire-that-holds-together.md) (fire, and the smoke it leaves) |

## Summary

Design 0036 drew steam and smoke as clouds. The maintainer tried them on 2026-12-29 and
found five things to improve:

1. **A cloud is too still inside.** It could churn, as if it had swirls inside it.
2. **Steam heaps under a ceiling like a snowdrift.** It should spread out under it, as a
   liquid spreads over a floor.
3. **Steam turns back into water too soon.**
4. **Smoke is hard to see** against the dark air behind it.
5. **Smoke should gather under a ceiling,** but how much depends on where it came from: a
   brazier shouldn't fill a room with smoke.

This document does all five:
- a gas spreads sideways only when it can't rise;
- a material's lifetime can count down more slowly than a tick at a time, so steam and
  smoke can live longer than 255 ticks;
- fire no longer leaves smoke: what burns gives it off, as much as its own material says;
- smoke is a lighter grey;
- a gas carries a noise value in each cell, so a cloud's density varies in patches that
  move with it.

## Motivation

What was measured, in the sandbox through Sonde, with the spikes below:

- **The snowdrift.** A puff of steam (1009 cells) rising under a stone ceiling, after 300
  ticks:

  | Gases spread sideways | Width touching the ceiling | Deepest |
  |---|---|---|
  | Never: today (design 0035, D5) | 78 cells | 20 cells |
  | Up to 4, only when they can't rise | 215 cells | 11 cells |
  | Up to 9, only when they can't rise | 358 cells | 5 cells |

  Today a gas can't move sideways at all, so under a ceiling it can only climb diagonally
  into a heap: sand, upside down. Design 0035 stopped gases spreading because they
  spread on every tick they *waited* to rise, which scattered a puff in open air into
  specks. Spreading only when there is no room above doesn't do that.
- **Steam's life.** Steam lives 180 to 240 ticks, 3 to 4 seconds, then becomes water. A
  cell's life is a byte, so no material can live longer than 255 ticks: the lifetime
  can't simply be raised.
- **Smoke's source.** All smoke comes from fire: every fire cell becomes smoke when it
  dies, after 16 to 32 ticks. A brazier, which makes fire all the time, makes as much
  smoke as a burning house. The smoke can't tell them apart: fire is one material.
- **Smoke's colour** is `rgb(40, 40, 40)`, about the colour of the air behind it once lit.
  At `rgb(84, 84, 86)`, in the spike, it shows clearly as a rising column and a layer
  under a roof.

### Goals

- Steam and smoke spread under a ceiling as a layer, and keep together in open air.
- Steam lasts long enough to fill the top of a room, then rains back down slowly.
- A fire of burning wood or oil fills the top of a room with smoke over time; a brazier
  gives off a wisp.
- A cloud churns from within as it is shown.
- Smoke shows against dark air.

### Non-goals

- Heat. Steam condenses by time, not by temperature: Mote has no temperature field.
- Moving gas by real swirls in the simulation (D6 says why).
- Smoke drawn by what lights it: it is lit as any cloud is.

## Prior art

- **The Powder Toy** ([WTRV.cpp](https://raw.githubusercontent.com/The-Powder-Toy/The-Powder-Toy/master/src/simulation/elements/WTRV.cpp),
  [SMKE.cpp](https://raw.githubusercontent.com/The-Powder-Toy/The-Powder-Toy/master/src/simulation/elements/SMKE.cpp),
  [FIRE.cpp](https://raw.githubusercontent.com/The-Powder-Toy/The-Powder-Toy/master/src/simulation/elements/FIRE.cpp)):
  - Its steam has no lifetime. It turns back into water only when it cools below its
    `LowTemperature`, 371 K. Its gases move on an air simulation, with a `Diffusion` of
    0.75 for steam and none for smoke.
  - Its fire always leaves smoke when it dies, unless it is hot, and the smoke lives 250
    to 269 frames. Nothing depends on what burnt.
  - *Not suitable:* condensing by temperature needs a heat field Mote doesn't have.
    Smoke's lifetime is about ours, so it doesn't fill a room either.
- **Sandspiel** ([species.rs](https://raw.githubusercontent.com/MaxBittker/sandspiel/master/crate/src/species.rs)):
  its gas has no rise at all. Each tick it steps one cell in a random direction, and
  splits or merges with gas beside it. Its fire leaves no smoke. *Not suitable*: a random
  walk spreads a puff in open air, which design 0035 took away.
- **Noita** ([80.lv interview](https://80.lv/articles/noita-a-game-based-on-falling-sand-simulation/)):
  its gases follow the rules of a liquid upside down. *Used*: D1 is that. A liquid flows
  sideways only when it can't fall; a gas spreads sideways only when it can't rise.
- **Ken Perlin, ["Applying Noise to Particle Clouds"](https://cs.nyu.edu/~perlin/experiments/puff/)**:
  noise added to a blurred cloud makes it look like a real one. Design 0036 used his blur
  and gain. *Used*, changed: his noise is fixed in space; D6 carries it with the gas, as
  a fixed noise looked like a window onto a pattern behind the world.

## Decisions

### D1. How a gas moves under a ceiling

- **A (recommended): it spreads sideways only when it can't rise.** A gas whose three
  cells above are all closed spreads up to its `spread`, as a liquid on a floor flows. One
  that only waits its turn to rise stays where it is, as now, so a puff keeps together.
  Steam and smoke spread 4. This is design 0035's spread, put back where it can't flutter.
- B: as before design 0035: it spreads on any tick it doesn't rise. Simplest, and it
  spreads under a ceiling, but a puff in open air scatters into specks again.
- C: a random walk in any direction, as Sandspiel's gas. It fills a room evenly, but
  doesn't rise as a column, and a puff spreads out in open air.

*Decided (2026-12-29):* A, as recommended.

### D2. How a gas lives longer than 255 ticks

- **A (recommended): a lifetime that counts down by chance.** A material gains
  `ageing`, from 0 to 1, 1 if not set: the chance each tick that its cell's life counts
  down. Steam at a lifetime of 200 and `ageing` 0.25 lives 800 ticks on average. The cell
  stays the same size, and a flame, which keeps `ageing` 1, still goes along its colours
  tick by tick. A cell's life varies more, which suits a gas.
- B: a life of 16 bits. Exact, but every cell grows, for the few materials that live
  long.
- C: a lifetime in steps of a material's number of ticks. As exact as B on average, but
  every cell of the material counts down on the same ticks, so they turn together.

*Decided (2026-12-29):* A, as recommended.

### D3. When steam turns back into water

- **A (recommended): when its life runs out, later.** Steam lives about 15 seconds:
  lifetime 200, variation 60, `ageing` 0.25. Under a ceiling, a layer builds up and rains
  back down slowly as its cells run out. In the sandbox's spike, at 0.3, a puff lasted
  past 300 ticks and spread under the roof.
- B: when it touches something solid, by a reaction: steam beside stone becomes water at
  a small chance, with a long lifetime as a fallback. It condenses on a ceiling and drips,
  as steam does. But a layer under a ceiling touches it all along, so it would turn back
  sooner than in open air, the opposite of what was asked.

*Decided (2026-12-29):* A, as recommended.

### D4. Where smoke comes from

- **A (recommended): from what burns, not from fire.** Fire becomes air when it dies, not
  smoke. Embers and burning oil give off smoke into the air beside them, by a reaction, at
  a chance the material sets. A wood fire or a pool of burning oil fills the top of a room
  over time. A brazier's coals give off as much as the game says: the roguelike gives
  them a small chance. Smoke lives longer, as steam does: lifetime 200, `ageing` 0.4, about
  8 seconds.
- B: fire leaves smoke, as now, at a chance set on its `becomes`. Less smoke everywhere,
  but still the same from a brazier as from a house: fire doesn't know what lit it.
- C: two smokes: a short-lived wisp that fire leaves, and a long-lived smoke that embers
  and burning oil give off. As A, but fire's own wisp stays, and there are two materials
  that look alike for a game to name.

*Decided (2026-12-29):* A, as recommended.

### D5. Smoke's colour

- **A (recommended): a lighter grey,** `rgb(84, 84, 86)`, `rgb(96, 96, 98)` and
  `rgb(74, 74, 76)`, from `rgb(40, 40, 40)` and its neighbours. In the spike it shows as a
  column and a layer against dark air. A dark stone wall behind it still shows through,
  since its covering is 0.6.
- B: as dark as now, with more covering. It hides more of what is behind, but over dark
  air it is still dark on dark.

*Decided (2026-12-29):* A, as recommended.

### D6. How a cloud churns

The first spike, a noise fixed to the world, was rejected by the maintainer on
2026-12-29: a cloud moving through it looked like a window onto a pattern behind the
world. The texture must move with the gas.

- **A (recommended): noise carried by the gas.** A gas cell takes a value from smooth
  noise, 6 cells across, where it is first updated, and keeps it in its `vx` byte, which a
  gas doesn't use. The value moves with the cell. The cloud image weights each cell's
  covering by a pulse of that value and the tick, from about 0.15 to 1.85, so the
  cloud's density varies in patches that move with it, and change over time. As the gas
  moves, its cells mix, so the patches stretch and break up, as stirred smoke does. In
  the spike, a fresh puff of steam showed coherent light and dark patches; 30 ticks later
  they had broken into a finer mottle, all moving with the cloud. Nothing about how the
  gas moves changes.
- B: a pulse from each cell's `life`, which also moves with it and counts down. No new
  use of a byte, but each cell's phase is random, so the blur averages it into a fine,
  grainy mottle, without patches.
- C: a noise fixed to the world, drifting upward, as first spiked. Large, smooth swirls,
  but the cloud looks cut out of the world over it, as the maintainer saw.
- D: none.

*Decided (2026-12-29):* A, as recommended, after the maintainer rejected the first spike's noise fixed to the world.

## Design

Assuming the recommendations.

**The tick.** `World::Impl::rise` says whether the gas could have risen at all: any of
its three cells above open. `update` spreads a gas only when it couldn't, not when it
only waited. A gas's `spread` means "under a ceiling" from now on.

**Lifetimes.** `MaterialDef` gains `float ageing = 1`, checked to be from 0 to 1 by
`Materials::add`. A cell with a lifetime counts its life down with that chance each tick,
from the tick's random draw, so a run is still the same from the same seed.

**The standard table:**

| Material | Change |
|---|---|
| steam | `spread` 4 (from 0); `ageing` 0.25; lifetime 200 (from 180) |
| smoke | `spread` 4 (from 0); `ageing` 0.4; lifetime 200 (from 120); lighter colours |
| fire | becomes air (from smoke) |
| embers | beside air, gives off smoke at a chance, beside the fire it already gives off |
| burning oil | the same |

The roguelike's coals get a small chance of smoke of their own. Their numbers are tuned
in the sandbox and the showcase, as design 0035's were.

**The churn.** A gas cell's `vx` holds its churn, from 1 to 126, 0 until the tick
first updates it, when it is set from smooth noise 6 cells across at its place. `World::
shown` weights the cell's covering in the cloud image by `0.15 + 1.7 p`, where `p` is a
pulse of its churn and the tick, so the blur (design 0036) turns the weights into patches
of denser and thinner cloud. The renderer is unchanged.

**Cost.** One more random draw a tick for each cell with a lifetime and `ageing` under 1.
A noise lookup the first time a gas cell is updated, and a sine for each gas cell in
view as the cloud image is made.

## Implementation notes

"Implement design 0037: steam and smoke in a room" (2026-12-29):

- **Two reactions with one neighbour shared a draw.** D4 gives embers and burning oil a
  second reaction with air, beside the fire they give off. The tick drew one number for
  each neighbour and tried every rule against it, so a rarer rule after a likelier one
  could never fire. Each rule now has a draw of its own, the first rule keeping the
  draw it had. Reactions were documented as having a chance each, so this is a fix.
- **The churn is set when a cell is made,** not when it is first updated: in
  `new_cell`, from noise at its place and the tick. A gas a reaction makes is marked as
  moved and isn't updated that tick, so it would have shown no churn for its first
  frame.
- **`ageing` must be above 0,** not from 0: a cell that never ages would keep its chunk
  awake for ever.
- **Steam's and smoke's lifetimes vary by 55, not 60.** A lifetime of 200 and 60 more is
  past the 255 a cell's life holds; it was clamped.
- **The smoke chances are 0.03** for embers and burning oil, and 0.002 for the
  roguelike's coals, tuned in the sandbox through Sonde. At 0.01 and 0.02 a wood fire
  under a roof kept about 500 cells of smoke, a thin column and a line under the roof;
  at 0.03 a wood fire and a pool of burning oil kept 1900 to 3000, gathering in a layer
  under it. The showcase's burning house fills the top of its bay, and under each
  floor. A roguelike brazier keeps 0 to 3 cells of smoke.
- **Steam under a ceiling.** In the sandbox, a puff of 1009 cells under a roof was all
  still steam after 600 ticks, spread in a thin layer along it, and had all rained back
  down as water by 1200. In the
  unit test, a puff under a ceiling makes a layer 204 columns wide and 4 deep; with no
  spread it made one 57 wide and 14 deep.
- **The roguelike's poison cloud** spread 2 in open air, and now spreads only under a
  ceiling: in open air it rises and keeps together, 13 cells wide at first and 25 to 28
  over the next three seconds.
- **The tests** of the cloud image no longer pin a cell's covering, which now pulses.
  They check that its colour over its covering is still the lit colour, that over a
  pulse it averages exactly its covering, that cells side by side pulse more alike than
  ones far apart, and that a cell rising up a shaft pulses as one held where it was made.
  The renderer's test computes the cloud it expects from the world's cloud image.

## Alternatives considered

- **A temperature for each cell,** so steam condenses where it is cool and smoke rises
  with the heat. Real, and what The Powder Toy does, but it is a second field the whole
  simulation would have to keep.
- **Smoke that remembers what made it**, in a cell's spare bits. A cell has none to
  spare.

## Open questions

- Burning oil's and embers' smoke chances: tuned once the smoke lasts longer, so a room
  fills, but not at once.
- Whether a dense layer of gas under a ceiling needs to level, as a liquid's surface does
  (design 0028). In the spike, a spread of 4 left the layer a little deeper in the middle.

## References

- [Design 0003: The pixel grid](0003-the-pixel-grid.md)
- [Design 0022: How gases rise](0022-how-gases-rise.md)
- [Design 0027: Fire that holds together](0027-fire-that-holds-together.md)
- [Design 0028: Liquids that settle](0028-liquids-that-settle.md)
- [Design 0035: Fire, water, oil and steam](0035-fire-water-oil-and-steam.md)
- [Design 0036: Gases drawn as clouds](0036-gases-drawn-as-clouds.md)
- [The Powder Toy: WTRV.cpp](https://raw.githubusercontent.com/The-Powder-Toy/The-Powder-Toy/master/src/simulation/elements/WTRV.cpp)
- [The Powder Toy: SMKE.cpp](https://raw.githubusercontent.com/The-Powder-Toy/The-Powder-Toy/master/src/simulation/elements/SMKE.cpp)
- [The Powder Toy: FIRE.cpp](https://raw.githubusercontent.com/The-Powder-Toy/The-Powder-Toy/master/src/simulation/elements/FIRE.cpp)
- [Sandspiel: species.rs](https://raw.githubusercontent.com/MaxBittker/sandspiel/master/crate/src/species.rs)
- [80.lv: Noita, a game based on falling sand simulation](https://80.lv/articles/noita-a-game-based-on-falling-sand-simulation/)
- [Ken Perlin: Applying Noise to Particle Clouds](https://cs.nyu.edu/~perlin/experiments/puff/)
