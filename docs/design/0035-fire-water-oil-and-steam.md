# 0035: Fire, water, oil and steam

| | |
|---|---|
| **Status** | Implemented |
| **Implemented in** | "Implement design 0035: fire, water, oil and steam" (2026-12-29) |
| **Created** | 2026-12-29 |
| **Updated** | 2026-12-29 |
| **Updated by** | [0037](0037-steam-and-smoke-in-a-room.md) (D5: steam and smoke spread again, under a ceiling; fire leaves no smoke) |
| **Updates** | [0032](0032-a-showcase-scene.md) (the Burning bay: a trough of oil, added in the implementation), [0003](0003-the-pixel-grid.md) (D3: which cells a swap marks as moved), [0022](0022-how-gases-rise.md) (D4: steam's and smoke's numbers), [0027](0027-fire-that-holds-together.md) (how oil and wood burn) |
| **Related** | [0031](0031-liquids-and-gases-drawn-as-a-medium.md) (smoke still reads as specks), [0032](0032-a-showcase-scene.md) (the showcase), [0034](0034-falling-and-spreading.md) (the last of the maintainer's sandbox findings) |

## Summary

The maintainer played with the sandbox on 2026-12-29 and found four things wrong with
fire and what it meets. This document fixes all four:

- **Fire on water.** Fire painted into a pool sends tongues of flame up out of it.
  - Cause: water carries the fire up by swapping with it as it falls into it or flows
    across it. A cell that was swapped is marked as moved, so the fire never gets its
    turn to go out.
  - Fix: a gas moved aside by a liquid or powder keeps its turn that tick (D1), and fire
    goes out at once in water (D2).
- **Oil.** It burns all at once, or not at all.
  - Cause: oil that catches becomes fire, a gas, which leaves the pool.
  - Fix: it becomes **burning oil**, a liquid that floats on the oil and gives off flames
    (D3).
- **Wood.** It burns too fast: a block of 40 by 40 is gone in 16 seconds.
  - Fix: slower numbers, so it takes about 40 seconds (D4).
- **Steam.** It flutters apart into specks, like "a cloud of butterflies trying to
  escape".
  - Fix: steam and smoke no longer spread sideways while they wait to rise, and steam
    rises more steadily (D5).
  - Drawing a gas as a cloud rather than as cells goes in a design of its own.

## Motivation

The maintainer's words, from the session of 2026-12-29:

> If I create a pool of water and then hold down the fire tool mouse button over a part of
> the water to turn it into steam then that creates little spouts of flame all along the
> surface of the water, which doesn't really make physical sense. Steam has the
> appearance of a cloud of butterflies trying to escape.

They also found that wood burns "rather too quickly", and that oil "almost seems to
detonate". After designs 0033 and 0034 they found oil "much better", and later added: "I
think the problem with oil might be tied to its depth. A deeper pool didn't seem too
bad."

### What was measured

Each case was measured in a scratch test on the standard materials, in a basin 640 cells
wide, at 60 ticks a second. These are the numbers today, after 0034.

**Fire painted into a pool, a disc of radius 8 wholly under 4 rows of water:**

| | Most fire cells above the surface at once | Water lost |
|---|---|---|
| One dab of the brush | 47 | 197 |
| The brush held for 10 ticks | 224 | 563 |

**How the fire gets up.** Drawn tick by tick, rows of fire run right across the pool
between rows of water, two rows below the surface, within two ticks.

- Water swaps with what it moves into:
  - falling, it moves up to 8 rows a tick into the fire below it, and the fire is carried
    up those 8 rows;
  - flowing, it moves up to 15 cells along a row into fire, and the fire is carried 15
    cells across.
- `swap` marks both cells as moved, so the fire is skipped in the gas sweep that follows.
  Its rule, fire beside water becomes steam, never runs on it.
- Next tick, the water above falls into it again.

Water putting out the fire beside it, as a rule of its own, helps a little: 181 cells
above the surface rather than 224. Its rule sees only its four neighbours, but it falls
and flows much further than that.

**Oil.** Pools 200 cells wide and 4 to 32 deep, lit from above (fire painted on the
surface for 10 ticks) or from inside (a dab of fire in the middle):

| Depth | From above: burnt | From inside: burnt | From inside: peak fire cells |
|---|---|---|---|
| 4 | 1% | 33% | 60 |
| 8 | 0% | 33% | 199 |
| 16 | 0% | 52%, half of it within 133 ticks | 411 |
| 32 | 0% | 40% | 1168 |

- **Lit from above, oil never catches.**
  - Oil beside fire becomes fire, at 0.12 a tick. That new fire is a gas and rises off
    the pool before it can light the next cell.
  - The fire painted on the surface rises away in a few ticks.
- **Lit from inside, oil goes off in a flash, then goes out,** with most of the pool left
  unburnt.
  - The fire, rising through the oil, lights the oil it passes.
  - The deeper the pool, the more oil it passes on the way up. That is the dependence on
    depth the maintainer saw: a deep pool painted into burns longer, and looks better.

**Wood.** A block of 40 by 40, lit at its foot:
- half gone in 467 ticks, all of it in 965 (16 s);
- at most 300 cells of embers at once.

Wood catches from embers at 0.02 a tick, and embers live 90 to 180 ticks.

**Steam and smoke.** A puff of radius 10 in open air. The share of its cells with no
neighbour of their own gas, after 0.5, 1 and 2 seconds:

| | Steam | Smoke |
|---|---|---|
| Today (rise 0.6 and 0.5, spread 2) | 23%, 33%, 46% | 21%, 32%, 54% |
| Spread 0 | 15%, 21%, 32% | 9%, 23%, 38% |
| Spread 0, rise 0.9 | 9%, 17%, 19% | 12%, 14%, 17% |
| Spread 1, rise 0.9 | 11%, 19%, 27% | 11%, 17%, 25% |

- A cell that doesn't rise this tick (40% of ticks for steam) jumps 2 cells sideways.
  That is the flutter.
- Each cell rises by its own draw, so the cells drift apart up and down as well.
- Screenshots in the sandbox, at 60 ticks:
  - with spread 0 and rise 0.9, the puff is tighter and flutters less;
  - in both, it is still a scatter of single pale cells. The covering (design 0031)
    barely shows.

## Prior art

Read on 2026-12-29, through a subagent that opened each source. The line numbers are from
the current master branches.

- **The Powder Toy.**
  - Sources: [FIRE.cpp](https://github.com/The-Powder-Toy/The-Powder-Toy/blob/master/src/simulation/elements/FIRE.cpp),
    [OIL.cpp](https://github.com/The-Powder-Toy/The-Powder-Toy/blob/master/src/simulation/elements/OIL.cpp)
    and [WOOD.cpp](https://github.com/The-Powder-Toy/The-Powder-Toy/blob/master/src/simulation/elements/WOOD.cpp).
  - How it burns: fire lights a flammable neighbour (oil and wood both have flammability
    20) with a chance of about 2% a tick. It does so only when the burning cell has an
    empty neighbour. The neighbour becomes fire, a gas, that lives 3 to 4 seconds.
  - Water: it boils by temperature, into water vapour, from a heat field. Only the legacy
    mode has fire and water simply destroy each other.
  - *Not suitable* as it is: Mote has no temperature, and its reactions have no "only next
    to air". *Used* for D2: with no heat field, the legacy rule is the one that fits.
- **Sandspiel.**
  - Source: [species.rs](https://github.com/MaxBittker/sandspiel/blob/master/crate/src/species.rs).
  - Oil (`update_oil`) **stays oil, with a burning counter**: about 50 ticks, giving off
    fire into an empty neighbour on 3 ticks in 4. Wood (`update_wood`) does the same for
    90 ticks.
  - Fire beside water just goes out.
  - Gases merge into fewer, denser cells.
  - *Used* for D3 (burning oil as a material of its own with a lifetime) and D2.
  - Its gas merging is *not suitable*: it needs a count in each cell.
- **How The Powder Toy draws fire and smoke.**
  - Source: [Renderer.cpp](https://github.com/The-Powder-Toy/The-Powder-Toy/blob/master/src/graphics/Renderer.cpp)
    (`render_fire`).
  - Neither is drawn as pixels. Each adds its colour to a coarse buffer, 4 by 4 pixels a
    cell, which is splatted with a Gaussian, blurred, and faded a little each frame. That
    blur, kept over frames, is why its smoke is soft. Its water vapour has no such
    drawing, and shows as specks.
  - *Used* for D5's recommendation: a cloud is a matter of drawing, for a design of its
    own.
- **Sandspiel's smoke** is the density field of a separate GPU fluid solver
  ([fluid.js](https://github.com/MaxBittker/sandspiel/blob/master/js/fluid.js)), not
  cells. *Not suitable*: a fluid solver is far more than this needs.
- **Noita.** The [wiki's page on fire](https://noita.wiki.gg/wiki/Fire) says fuel is used
  up, burning gives smoke, and burning water gives steam. It doesn't say how. The [GDC
  talk](https://gdcvault.com/play/1025695/Exploring-the-Tech-and-Design) is a video for
  members, and wasn't watched. *Not used*: nothing could be checked.

## Decisions

### D1. Whose turn a moved-aside gas has

- **A (recommended): a gas moved aside by a liquid or a powder keeps its own turn that
  tick.**
  - `swap` marks the cell that moved, as now. It doesn't mark the cell it moved aside when
    that cell is a gas and the mover isn't.
  - Gases move in a sweep of their own after what falls (design 0033, D2), so the gas
    still moves at most once by itself. Its reactions then run where it has been put.
  - Measured, with D2:
    - one dab of fire under water puts no fire above the surface (47 today), and all of
      it comes up as steam;
    - held for 10 ticks, 37 cells (224 today). The rest comes up through a pit the brush
      has emptied of water.
  - It changes the tick. Air is a gas, but it has no rules and doesn't move, so only
    fire, steam, smoke and the roguelike's gases are affected. The engine's and the
    roguelike's tests all pass with it.
- B: water puts out the fire beside it, by a rule of its own. A change to the data only.
  Measured: 163 cells rather than 224. It fails wherever water moves into fire it isn't
  touching.
- C: a liquid may not move into fire. Fire under water would be a hole that water stands
  around; worse.

*Decided (2026-12-29):* A, as recommended.

### D2. Fire in water

- **A (recommended): fire beside water goes out at once, as steam.** The reaction's
  probability goes from 0.5 to 1. Measured with D1 in the table above. No boiling.
  - Fire painted into water makes steam, and the brush takes water away as it paints, so
    holding it there still turns that part of the pool into steam.
  - A flame above a pool doesn't boil it, which is right for a flame.
- B: as A, and water beside fire also boils, becoming steam at 0.3 a tick. Measured:
  2160 cells of water lost where A loses 1592, and more steam. A torch over a pool then
  slowly empties it, which is more than a flame should do.
- C: a heat field, as The Powder Toy has, from which water boils. Truer, but a field of
  its own, on the scale of the wind (design 0025). Not for this.

*Decided (2026-12-29):* A, as recommended.

### D3. How oil burns

- **A (recommended): oil that catches becomes burning oil, a liquid that floats on oil
  and gives off flames.** A new standard material, `burning oil`:
  - a liquid, at 0.78, lighter than oil (0.8), so it rises to the top of the pool and
    burns there;
  - spread 9, as oil;
  - it lives 180 to 240 ticks, then becomes smoke;
  - it glows, flickers and throws sparks, as embers do.

  Its reactions:
  - oil beside fire becomes burning oil, at 0.12;
  - oil beside burning oil becomes burning oil, at 0.01;
  - air beside burning oil becomes fire, at 0.1.

  Water sinks through it, as it does through oil, so it doesn't put it out; neither
  does water put out a real oil fire.

  Measured (90% of the pool burnt):

  | Depth | Lit from above | Lit from inside |
  |---|---|---|
  | 4 | 611 ticks | 571 |
  | 8 | 852 | 610 |
  | 16 | 1337 | 1085 |
  | 32 | 2392 | 2083 |

  - Every pool burns through, from above or from inside, at any depth.
  - Its flame is steady, about 500 fire cells across a pool 200 wide, because only the
    surface burns.
  - A deeper pool burns longer, not harder.
  - It needs no change to the engine. Its numbers are to be tuned by eye in the
    showcase's Burning bay.
- B: oil catches only beside air, as in The Powder Toy. Needs a new condition on a
  reaction, in the C++ and Lua API. The fire it makes would still be a gas that leaves.
- C: only tune oil's 0.12. No probability fixes both failures: too low and a lit pool
  goes out; too high and a flash goes through the whole pool.

*Decided (2026-12-29):* A, as recommended.

### D4. How fast wood burns

- **A (recommended): wood catches from embers at 0.008 a tick (from 0.02), and embers
  live 150 to 250 ticks (from 90 to 180).**
  - Measured on the 40 by 40 block: with 0.008 alone it is half gone in 1163 ticks and all
    gone in 2224 (37 s); with longer embers too, 2499 (42 s).
  - Fewer embers are alight at once (130 to 190, from 300), so it burns with a smaller,
    longer fire.
  - A lifetime is a byte, so 255 ticks is the most an ember can live.
- B: 0.005: 58 s, but a fire that spreads this slowly looks like it is going out.
- C: leave it, and tune it in the roguelike. The maintainer found it too fast; the
  sandbox and the showcase show the same numbers.

*Decided (2026-12-29):* A, as recommended.

### D5. Steam and smoke

- **A (recommended): steam and smoke don't spread sideways (spread 0, from 2), and steam
  rises at 0.9 (from 0.6).** Smoke keeps 0.5, so it still billows (design 0022, D4).
  - Measured: after 2 seconds, 19% of steam's cells are alone (46% today) and 38% of
    smoke's (54%). The flutter is gone.
  - Drawing a gas as a cloud, blurred and kept over frames as The Powder Toy draws its
    fire and smoke, is a design of its own. It needs a spike in the renderer, and touches
    what design 0031 left open for smoke.
- B: A, and draw gases as clouds in this design. One design for everything the
  maintainer found, but a renderer change, unmeasured, held up behind the rest.
- C: change nothing for steam here, and leave it all to the drawing design. Steam keeps
  fluttering until then.

*Decided (2026-12-29):* A, as recommended.

### D6. Tests and checks

- **A (recommended): a test for each finding, and one pull request.**
  - D1 and D2: one dab of fire under water puts no fire above the surface.
  - D3: pools 4 and 16 deep, lit from above, each burn more than 90% within a time
    limit. A pool lit from inside never has more than 800 cells of fire.
  - D4: the 40 by 40 block lasts between 30 and 60 seconds.
  - D5: a puff of steam after 2 seconds has fewer than 25% of its cells alone.
  - By eye, through Sonde: the showcase's Fire, Burning and Steam bays, the sandbox with
    fire painted into water and into oil, and the roguelike's oil pool.
- B: tests only, no look by eye. The faults were found by eye.

*Decided (2026-12-29):* A, as recommended.

## Design

The tick is unchanged, apart from one thing. When a liquid or a powder moves into a gas,
`swap` marks only the mover as moved. The gas, now where the mover was, takes its own
turn in the gas sweep: its lifetime, its reactions, then rising (D1).

The standard materials change:

| | Now | Then |
|---|---|---|
| fire beside water becomes steam | 0.5 | 1 (D2) |
| oil beside fire | becomes fire, 0.12 | becomes burning oil, 0.12 (D3) |
| oil beside burning oil | | becomes burning oil, 0.01 (D3) |
| air beside burning oil | | becomes fire, 0.1 (D3) |
| wood beside embers becomes embers | 0.02 | 0.008 (D4) |
| embers' lifetime | 90 to 180 | 150 to 250 (D4) |
| steam's spread, rise | 2, 0.6 | 0, 0.9 (D5) |
| smoke's spread | 2 | 0 (D5) |

`burning oil` is new: a liquid at 0.78, spread 9, living 180 to 240 ticks and then smoke,
glowing, flickering and throwing sparks as embers do.

The guide's tables of the standard materials gain it, and its numbers change.

## Alternatives considered

- **A brush that paints only into air and gases.** The Powder Toy's brush is often used
  so. It would stop fire being painted into water at all, but only in the sandbox; fire
  that falls or is carried into water in a game would still rise through it.
- **A burning state in the cell,** as Sandspiel's counter. A material of its own does the
  same with the cell as it is.

## Implementation notes

"Implement design 0035: fire, water, oil and steam" (2026-12-29):

- **D1 as first built froze fire on water.**
  - What happened: in the sandbox, fire cells sat on a pool for good, without ageing,
    reacting or rising.
  - Why: a reaction marks the cell it makes as moved. Burning oil makes fire in the air
    beside it, in the sweep of what falls. When water then moved into that fire, `swap`,
    as D1 had it, didn't mark the fire again where it went. The marks are cleared by where
    they were made, so the fire kept its mark for good.
  - The fix: `swap` marks a moved-aside gas again when it is already marked.
  - A test, "Burning oil beside water burns out, and leaves no fire behind", leaves 503
    fire cells without the fix, and none with it.
- **The showcase had no oil fire,** though this design meant burning oil to be judged in
  its Burning bay. That bay now has a trough of oil by its wall. The oil is lit a second
  after the trough is filled, and filled again every twenty seconds.
  - It is lit by fire held over it for 10 ticks. Fire over it for a single tick lit it
    once and not the next time: fire catches oil at 0.12 a tick, and rises off within a
    few ticks.
- **Burning oil is added after the other standard materials,** so theirs keep their ids.
- **The tests, before and after:**

  | Test | Before | After |
  |---|---|---|
  | Fire under water: cell-ticks of fire above the surface | 1026 | 0 |
  | Pools 4 and 16 deep, lit from above: ticks to burn nine tenths | never | 508 and 1257 |
  | A pool 32 deep, lit inside: most fire at once | 1124, and never burnt | 459, burnt in 1979 ticks |
  | The block of wood: ticks to burn | 1023 | 1968 |
  | A puff of steam after 2 s: cells alone | 137 of 317 | 50 of 317 |

  All 256 tests pass.
- **Checked by use, through Sonde:**
  - **Sandbox, fire under water:** with a brush of fire held 12 cells under a pool 40
    deep for 10 ticks, the fire glows under the water and only steam comes out. At tick
    40, one fire cell is above the water.
  - **Sandbox, oil:** a pool lit from above burns along its surface from where it was lit.
  - **Showcase:** the Burning bay's rack burns for about 40 seconds, down to stumps by
    tick 2700. Its trough relights after each refill. The Steam bay's steam rises in a
    thin column to its ceiling.
  - **Roguelike:** the first level's oil pool, lit from above, burns down steadily, about
    270 cells of oil every 270 ticks, with about 200 fire cells over it.
- **Steam still draws as specks,** as D5 expected. Drawing a gas as a cloud is for a
  design of its own.

## Open questions

- Burning oil's numbers by eye: how high its flames, how long a pool, and whether it
  should spread across a pool faster than into its depth. The showcase's trough is the
  place to judge them.

## References

- `src/world/world.cpp`: `swap`, `update`, `react`, `rise`, `spread`.
- `src/world/materials.cpp`: `standard_materials`, `add_gases`, `add_burning_oil`,
  `add_reactions`.
- `examples/sandbox/showcase/bays.lua`: the Burning bay.
- `examples/sandbox/main.cpp`: the brush.
- [Design 0003](0003-the-pixel-grid.md), D1 and D3; [design 0022](0022-how-gases-rise.md),
  D4; [design 0027](0027-fire-that-holds-together.md).
