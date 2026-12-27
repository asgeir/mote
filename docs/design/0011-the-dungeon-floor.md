# 0011: The dungeon floor

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-27 |
| **Updated** | 2026-12-27 |
| **Implemented in** | "Implement design 0011: the dungeon floor" (2026-12-27) |
| **Updated by** | [0016](0016-the-game-loop.md) (floors are kept, and the stairs go up) |
| **Related** | [0008](0008-the-player.md) (the player, and the first level), [0009](0009-stains-weapons-and-potions.md) (doors, the brazier, and the rules in Lua), [0010](0010-state-that-survives-a-reload.md) (`keep`) |

## Summary

Milestone 5 of the roadmap asks for procedural floors with doors, fountains and stairs,
unidentified items, and monster AI in Lua. That is three designs (D1). This one is the
floor.

A floor is one world, 640 × 384 cells, cut into a grid of 4 × 4 rooms, as in Spelunky
(D2). A path of rooms joins the entrance to the stairs, and the rooms off it are filled
in. Each room is a template of 20 × 12 tiles, of 8 × 8 cells: one tile is the most the
player can step up and jump, so the templates say what is reachable. The roguelike's
Lua draws the tiles with the calls it has, and roughens their edges, so the engine
gains nothing (D3).

The stairs take the player down: the world is cleared and the next floor is made from
its own seed, while the player's health and stains wait in `keep` (D4). Doors are
wooden bodies under a lintel; fountains pour a liquid chosen for the floor; the stairs
are an archway to stand in and press Down (D5). Tests check each floor's path and each
template's exits for many seeds (D6). The room of designs 0008 and 0009 stays, as
floor 0: the game starts there, and its tests are unchanged (D7).

## Motivation

The roguelike is one hand-made room. Milestone 5 makes it a game: floors to explore, one
after another, different on each run and the same for the same seed. The floor is what
the other two designs of the milestone stand on: items lie on it, and monsters walk it.

**Goals:**
- A floor is made from a seed and a depth, and is the same each time.
- The stairs can always be reached from the entrance, by walking and jumping, with
  doors to cut on the way.
- Doors, fountains and stairs are the roguelike's Lua, through the engine's public API.
- Going down keeps the player's health and stains.

**Non-goals:**
- Items, identification and monsters: designs 0012 and 0013 (D1). This design leaves
  marks in the templates where they will go.
- Caves, shops, traps and iron doors: later, once the floor works.
- A world bigger than the window, and a camera.

## Prior art

- **Spelunky's level generator**, as Darius Kazemi describes it in [Spelunky Generator
  Lessons](https://tinysubversions.com/spelunkyGen/). A 4 × 4 grid of rooms. A start
  room in the top row; a path that goes left or right at random, or drops a row, until
  it drops off the bottom into the exit room. Rooms on the path have the exits the path
  needs: type 1 left and right, type 2 also the bottom, type 3 also the top. Rooms off
  the path are type 0, with no exits promised. *Used:* the grid, the path and the room
  types, for a side view like Mote's. Its rooms' layouts, in the article's second part,
  weren't read.
- **Herringbone Wang tiles** ([Sean Barrett](https://nothings.org/gamedev/herringbone/)).
  Tiles laid in a herringbone pattern, so a map looks less like a grid, and is made in
  any order. *Not suitable* for now: it needs a set of tiles drawn to match each other's
  edges, and promises no path to an exit, which the room path does.
- **BSP rooms and cellular-automata caves**, the plan's suggestion. Both are top-down
  methods: they promise rooms joined by corridors, not a path that can be walked and
  jumped in a side view. The cave rule at
  [RogueBasin](https://www.roguebasin.com/index.php/Cellular_Automata_Method_for_Generating_Random_Cave-Like_Levels)
  didn't load (the site timed out), so it isn't summarised here. *Not suitable* for the
  first floors; caves are a non-goal.
- **The roguelike as it is.** Design 0009's door (a wooden box under a stone lintel)
  and brazier (fire spawned each few ticks by `level.tick()`). *Used:* doors and
  fountains are made the same way.

## Decisions

### D1. How milestone 5 is split

- **A (recommended): three designs.** 0011 the floor (this one); 0012 items and
  identification: items lying on the floor, picking them up, random appearances,
  scrolls; 0013 monsters: their AI in Lua, line of sight, and fighting. Each is a pull
  request of its own and can be played on its own, and each later one stands on the
  floor.
- B: one design for the milestone. One long discussion, one large change, and the
  floor waits for monsters to be designed.
- C: two: the floor with items, then monsters. Items and identification are a system
  of their own, with nothing to do with how a floor is laid out.

*Decided (2026-12-27):* A, as recommended.

### D2. How a floor is laid out

- **A (recommended): Spelunky's grid of rooms and a path.** The world is 4 × 4 rooms of
  160 × 96 cells. The entrance is in a room of the top row; the path goes left, right
  or down, and the stairs are in the room where it leaves the bottom row. Each room on
  the path is a template of the type the path needs (1, 2 or 3); the rest are type 0.
  The path is the promise that the stairs can be reached; the templates make it true.
- B: BSP rooms and cellular-automata caves, as the plan suggests. Made for top-down
  maps: in a side view, rooms joined by a corridor may need a climb the player can't
  make, and checking that needs a pathfinder over the cells.
- C: herringbone Wang tiles. A less grid-like look, but a tile set to draw, and no path
  promised.

*Decided (2026-12-27):* A, as recommended.

### D3. What a template is, and how it is drawn

- **A (recommended): tiles of 8 × 8 cells, drawn by Lua with the calls it has.** A
  template is 12 rows of 20 characters: `#` stone, `.` air, `=` a wooden platform,
  `~` water, and marks for doors, fountains, the entrance, the stairs, and the items
  and monsters of 0012 and 0013. 8 cells is one step: the player jumps 15 cells (design
  0008), so one tile is always climbable and two never are, and a template's author can
  see what is reachable. Lua fills each run of tiles with `fill_rect`, then roughens the
  stone's edges with small `carve_circle`s and `spawn_circle`s, from the floor's
  random numbers. About a thousand calls a floor, no call per cell, and no engine
  change.
- B: templates of cells, 96 rows of 160 characters, drawn by a new call,
  `world.paint(x, y, rows, legend)`, the terrain's `spawn_body`. Any detail, but each
  template is a screenful to draw by hand, and the rules of reach are hard to see.
- C: tiles, as A, each tile kind drawn from cells by `world.paint`. More detail than
  A's rectangles, for an engine call that A shows isn't needed yet. Worth doing when the
  floors' look needs it.

*Decided (2026-12-27):* A, as recommended.

### D4. Going down a floor

- **A (recommended): the same world, cleared and made again.** At the stairs, Lua calls
  `world.clear()`, which removes every cell, body and particle in flight, makes floor
  n + 1, and spawns the player at its entrance. Health,
  stains and the depth are in `keep.game` (design 0010), so they come along. A floor's
  random numbers come from a small generator in Lua, seeded from the world's seed and
  the depth, so floor 3 of seed 7 is the same however the player got there. A reload
  keeps the depth, and the floor as it is.
- B: floors stacked in one tall world, the camera following the player down. Mote has
  no camera: the world is drawn whole, in the window.
- C: a new `World` for each floor, made by the engine. The floor before could be kept
  and gone back to, but games can't make worlds, and the loop owns one.

*Decided (2026-12-27):* A, as recommended.

### D5. Doors, fountains and stairs

- **A (recommended): Lua content, made as design 0009 made the door and the brazier.**
  - A door is a wooden box, 6 × 23 cells, under a stone lintel, in a room's exit where
    the template marks one. The sword cuts it; fire burns it.
  - A fountain is a stone basin with a spout above it. Each few ticks, `level.tick()`
    pours the floor's liquid from the spout: water on most floors, and oil, acid or
    poison gas on some, chosen from the floor's random numbers.
  - The stairs are a stone archway. Standing in it and pressing Down or S goes down.
- B: stairs as a hole: falling off the bottom of the world goes down. Natural in a side
  view, but the player can't choose when to leave, and anything that falls (a crate, a
  bottle) would need to be told apart.

*Decided (2026-12-27):* A, as recommended.

### D6. How we know a floor is playable

- **A (recommended): checks of structure, for many seeds.** Every template is checked
  for the exits its type promises: open tiles at its edges, reachable by steps of one
  tile. Every floor of seeds 1 to 200 and depths 1 to 5 is checked for a path from the
  entrance to the stairs through rooms whose exits meet. These are fast and
  deterministic. Then the floor is played, through Sonde, to the stairs and down.
- B: also a bot that walks each floor to the stairs. It would catch a template that
  lies, but it needs a pathfinder that jumps, which is design 0013's work; worth adding
  then.

*Decided (2026-12-27):* A, as recommended.

### D7. The room of designs 0008 and 0009

- **A (recommended): it stays, as floor 0.** The game starts in it: it shows the moves,
  the sword and the potions. An archway at its right end goes down to floor 1. Its
  tests run as they are.
- B: it goes, and the game starts on floor 1. Its moves are on every floor anyway, but
  its 12 tests must be rewritten for floors that change with the seed.
- C: it stays for the tests only, out of the game. A level nobody plays, kept for tests
  that then test something the game doesn't do.

*Decided (2026-12-27):* A, as recommended.

## Design

This section is the design as decided.

### The floor

`examples/roguelike/scripts/` gains:
- `floor.lua`: `floor.make(depth, seed)`. It lays out the path (D2), picks a template
  for each room, draws them (D3), places the doors, the fountain and the stairs (D5),
  and returns where the entrance, the stairs and the fountain are, and the marks for
  items and monsters.
- `rooms.lua`: the templates, by type: a few of each to start with.
- `random.lua`: a small generator (xorshift, with LuaJIT's `bit`), seeded from the
  world's seed and the depth. `math.random` is left for the game's moment-to-moment
  randomness.

```lua
-- rooms.lua: a type 1 room, open left and right. 20 by 12 tiles of 8 cells.
rooms[1][1] = {
    "####################",
    "####################",
    "#..................#",
    "#..................#",
    "#.......====.......#",
    "#..................#",
    "....................",  -- the exits: open at both ends
    "....................",
    "......##....##......",
    "....######..######..",
    "####################",
    "####################",
}
```

### Going down

`main.lua` keeps `keep.game.depth`. At the stairs, it calls `world.clear()`,
`floor.make(depth + 1, ...)`, spawns the player at the entrance, and steers on. Floor 0
is `level.lua`, the first level, with an archway at its right end (D7).

### In the engine

Nothing. If the drawing in Lua turns out awkward or slow, that is a rough edge to
record, and D3's option C is the fix.

### Tests

- Every template has the exits of its type.
- For seeds 1 to 200 and depths 1 to 5, a floor has a path from the entrance to the
  stairs, and the same seed and depth make the same floor (the same cells).
- Going down clears the floor, makes the next one, and keeps health and stains.
- The tests of designs 0008 and 0009 pass as they are, on floor 0.

## Implementation notes

"Implement design 0011: the dungeon floor" (2026-12-27):
- **The engine did change: Lua gains `world.clear()`.** "In the engine" said nothing
  would. Lua had no way to clear the world: the roguelike's R, which design 0009 wrote,
  failed with "attempt to call field 'clear' (a nil value)", untested. It binds the
  public `World::clear()`; the maintainer agreed to it without a design of its own
  (2026-12-27). It is a rough edge, fixed.
- **Rooms aren't typed; the generator works out what each joins.** D2 and D6 had each
  template promise the exits of its type. Instead, `floor.lua` searches a template's
  tiles with the moves the player can always make (walk, step up one tile, fall), with
  its sides closed where they are the floor's wall, and uses it on the path only where
  it joins the way in to the way out. A template can't promise what it doesn't do.
  `floor.lint()` checks only that exits are where rooms meet. The first room is
  entered from where the player starts: where a fall from its top would land, or else
  in a side exit.
- **No dead ends, not only a path.** `floor.check()` searches the whole floor of 80 × 48
  tiles: the stairs can be reached from the start, and from every tile the player can
  get to, so falling into a room off the path can't trap them. Rooms off the path have
  their holes in the floor filled in, and rooms meet only through exits. A floor that
  failed would be laid out again, up to 50 times; for seeds 1 to 200 and depths 1 to 5,
  each was right the first time. The test takes about a second.
- **A character's `y` is its middle,** 8 cells above the player's feet: the stairs
  compare its feet with theirs. The first test of going down showed it.
- **Fountains top up their basins** to 120 cells of their liquid, so they don't flood
  the floor.
- **Twelve templates:** four through, two down, two in from above, two shafts, and two
  for off the path. Floors repeat their rooms; more templates are for when the floors
  are played.
- **Checked through Sonde 1.28.0,** with `sonde start --app roguelike`. `input_keys`
  holds one key at a time, so the walk across floor 0's pools and wall can't be driven
  by keys; `lua.run` put the player beside each stairs, and keys did the rest:
  - on floor 0, D walked them under the archway (x 624.7, on the ground), and Down took
    them to floor 1: "You go down to floor 1.", standing at its start (492, 72), with
    health 100, 2 fountains (137 cells of water after a few seconds) and 3 doors;
  - on floor 1, A walked them to its stairs at its left wall (x 11.0), and S took them
    to floor 2: start (76, 72), 4 fountains, 2 doors;
  - `lua.reload` on floor 2 kept the depth, the stairs and health, and the game ran
    on, with `errors` 0.

## Open questions

- **How many templates.** A few of each type to start; enough that floors don't look
  alike is a matter of playing them.

## References

- `examples/roguelike/scripts/level.lua`: the first level, the door and the brazier.
- Design 0008, "The defaults": the jump of 15 cells.
- `World::clear()`, in `src/world.cpp`.
