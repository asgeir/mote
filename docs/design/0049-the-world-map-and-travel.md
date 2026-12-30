# 0049: The world map and travel

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-30 |
| **Updated** | 2026-12-30 |
| **Implemented in** | "Implement design 0049: the world map and travel" (2026-12-30) |
| **Related** | [0047](0047-a-world-to-explore.md) (the requirements: this is its step 2), [0048](0048-places-in-the-engine.md) (places in the engine, which this builds on), [0016](0016-the-game-loop.md) (floors kept, the amulet, a new run), [0018](0018-people-in-the-dungeon.md) (followers), [0020](0020-light-sight-and-memory.md) (sight and memory), [0046](0046-saving-to-disk.md) (the run's save) |

## Summary

Design 0047 settled that the roguelike becomes a journey across a world: a map of
tiles, made from the world's seed before the first run, with places on it entered at
full detail; a world that outlives a run; places left kept in a file each. Design 0048
gave the engine what that needs. This is the second step (0047, D9): the map, the start
chosen on it, travel and the world's clock, and the world's folder, with the dungeon as
the first kind of place on the map. All of it is the roguelike's Lua, through the
engine's public API; it changes no engine API unless a decision below says so.

- The map is **a world of its own**, drawn by the engine: each tile a small block of
  cells of a map material, the unexplored dark through the sight's memory (D1, D2).
- The land is made by the scripts **from noise**: height and wetness, a kind of land
  from the two, then places and roads by rules (D3). The tiles are written once, as
  plain data (D4).
- The player **chooses a start** among a few camps the map offers, each with its own
  benefit (D5).
- The player **travels a tile at a time**, each step costing time by the land, less on
  a road, and enters a place on its tile (D6). The **world's clock** counts minutes, on
  the map and in places (D7).
- A world lives in **a folder of its own**: its index, its map, its places, and the
  adventurer, written at each change of place and at quit, the index last (D8). Several
  worlds may be kept (D9).
- **Dungeons are places** on the map, each with its own floors and amulet, kept from
  one adventurer to the next (D10).

## Motivation

Today the roguelike is one dungeon. A run starts on the first level, a room outdoors
that tries the player's moves, and goes down five floors for an amulet; every floor is
640 × 384 cells, kept in memory as a saved world (`world.save`, design 0016), and the
whole run is one save, written at quit (design 0046). A new run is a new dungeon.

Design 0047 wants a world instead, and design 0048 made the engine ready for it: worlds
of any size, one world written to a file of its own and back, plain data for an index,
and folders. None of it is used by the game yet; only the sandbox's P key travels. This
step puts it to use, which is also how its rough edges will be found ("Use Mote on
Mote").

### Goals

- A world made from a seed, before the first run, that the player looks round and
  chooses a start on.
- Travel on the map, with time that passes, and places entered from it and left back
  to it.
- The world on disk, a folder of files, that outlives the adventurer and survives a
  crash at any moment, as design 0048 (D4) shows how.
- The dungeon as it is now, as a kind of place on the map.

### Non-goals

- Settlements, their people's goals, and the guild's board: step 3.
- The world's history and what a dead adventurer leaves behind: step 4. This step keeps
  the places as left, which is the start of it, and nothing more.
- Encounters while travelling: the bandits on the road and the unknown in the wilds that
  the maintainer noted (0047, D3). They need the factions of step 3; this step leaves
  room for them (D6).
- A game's own interface. The map uses what the engine has: the renderer, the camera
  and the `ui` table.
- Day and night. The clock (D7) is what they will need.

## Prior art

- **Red Blob Games, ["Making maps with noise
  functions"](https://www.redblobgames.com/maps/terrain-from-noise/)** (Amit Patel):
  elevation from octaves of noise, sampled at the map's coordinates, summed with halving
  amplitudes and normalised, then raised to a power to flatten valleys and sharpen
  peaks; a second noise field, with another seed, for moisture; and a biome from the two
  by a table in the manner of Whittaker's diagram (ocean, beach, desert, grassland,
  forest, rainforest, tundra, snow). Its pitfalls: noise libraries differ in range, the
  two fields must not share a seed, the thresholds need tuning per game, and noise alone
  gives no global shape, such as rivers that run to the sea. *Used* for D3.
- **Caves of Qud, [World map](https://wiki.cavesofqud.com/wiki/Map)** (the wiki): a map
  of 80 × 25 tiles (parasangs), each entered as zones. A step on the map costs time by
  the land, from 300 turns on flower fields to 900 in deep jungle; each step has a
  chance of getting lost, which drops the player into the zone they are in. Hidden
  places are found by a roll on each tile. Its terrain is the same every game, and its
  villages and lairs random. The wiki doesn't say that its roads are quicker. *Used* for
  D6's time by the land; the getting lost and the finding are *watched*, for the
  encounters this step leaves out. The wiki has no page on starting places, which I
  looked for.
- **Dwarf Fortress** (second hand: the [wiki](https://dwarffortresswiki.org/) refused
  automated fetches, with HTTP 429, so this is from search results that quote it).
  Before a fortress, a world is generated and looked round: the embark screen shows a
  site's biomes, and a site finder searches the world for the best fit to the player's
  wishes, marking the candidates on the map ([Finder](https://dwarffortresswiki.org/index.php/Finder)).
  In adventure mode, fast travel moves across the [travel
  map](https://dwarffortresswiki.org/index.php/Travel_map), time passes as it would on
  foot, and an [ambush](https://dwarffortresswiki.org/index.php/Ambush) drops the
  player onto the local map with the ambushers. *Used* for D5: a world shown before the
  start, its candidate sites marked; and for D6, where encounters come later.
- **ADOM's wilderness and Elona's travel**: both have an overworld with random
  encounters. Their wikis refused automated fetches (HTTP 403 and 402), so I have
  nothing first hand from them, and claim nothing.
- **Mote itself.** Design 0048's sandbox travels between two places by its D4: the place
  left to a new file, the index naming it, the old file removed. The sight's memory
  (design 0020) already draws what was seen and dims it when out of view. *Used* for D1,
  D8.

## Decisions

### D1. How the map is shown

The map is a grid of tiles the player looks round and moves on. The engine draws
worlds of cells, and the `ui` table has windows, text, bars and buttons.

- **A (recommended): as a world of its own, a place like any other.** Each tile is a
  small square of cells of a map material (grass, forest, hills, mountain, snow, sand,
  jungle, marsh, water, road), defined in the roguelike's materials as solids that
  neither fall nor react. A place on a tile is marked by a few cells of its own material
  (a dungeon's mouth, a camp). The player's party is a marker of cells that the scripts
  move from tile to tile. The camera follows the marker, zooms and pans, as in a place.
  The sight shows the tiles near the marker and remembers them: the unexplored stays
  dark and the explored is dimmed when out of view, with nothing new in the engine. The
  map is a world file, kept and read like a place (D8). What it costs: the map materials
  in the game's C++, and a map that looks like cells, not drawn tiles, until a game's
  own interface comes.
- B: drawn by a new `ui` call, a grid of coloured squares in an ImGui window. Quick to
  draw, but an engine API to design and keep, which a game's own interface will replace;
  and it has no camera, sight or memory without writing them again.
- C: text and buttons only: the tile's name and arrows. Nothing to look round, so no
  choosing a start by looking (0047, D4).

*Decided (2026-12-30):* A, as recommended.

### D2. The map's size, and a tile's

- **A (recommended): 128 × 64 tiles, each 4 × 4 cells: a map world of 512 × 256 cells,
  8 × 4 chunks.** 8,192 tiles: room for a few dungeons, camps and, in step 3,
  settlements, with days of travel between them. The world is about half of today's
  floor in cells, and nothing in it moves, so it costs little beside a place. At 4 cells a tile, a
  marker and a place's mark can be told apart; at the camera's usual 320 × 192 cells,
  80 × 48 tiles show at once, and zooming out shows the whole map.
- B: 64 × 32 tiles of 8 × 8 cells. The same world, with room to draw each tile's kind
  in more detail, but a quarter of the tiles: places would be crowded or few.
- C: 256 × 128 tiles of 4 × 4. A world four times as large, 16 × 8 chunks; more than
  this step's handful of places can fill, and the time to cross it grows with it.

*Decided (2026-12-30):* A, as recommended.

### D3. How the land is made

0047 (D4) settled that the scripts make the map from the world's seed. This decides
how.

- **A (recommended): noise for height and wetness, the land's kind from the two, then
  places and roads by rules, all in the roguelike's Lua.** As Red Blob's article does:
  two fields of value noise, a few octaves each, with seeds drawn from the world's;
  height raised to a power, and lowered towards the map's edge so the world is an
  island in a sea. Each tile's kind comes from a table of height against wetness: water,
  sand, grass, forest, jungle, marsh, hills, mountain, snow. Then the places, by rules
  on the land: dungeons in hills and mountains (D10), camps on open land a few days'
  travel from a dungeon (D5), none in water. Then roads: the cheapest path between each
  camp and its nearest dungeon, over the land's travel costs (D6), marked on the tiles
  they cross. A generator that fails its rules (a dungeon no camp can reach) tries the
  next seed drawn from the world's, so a world is always playable. Noise is a small
  module of its own, `noise.lua`; `math.random`, seeded from the world's seed, makes it
  the same for the same seed.
- B: an engine noise function for Lua, as Mote's wavering lights use in C++. Faster,
  but a new API for a generator run once per world, on 8,192 tiles. Measure A first:
  if it takes more than a second, B is the fix, and a rough edge to record.
- C: the map hand-made, from a picture. Every world the same, which 0047 (D4) ruled
  out.

*Decided (2026-12-30):* A, as recommended.

### D4. What is kept of the map

- **A (recommended): the tiles written once, as plain data, when the world is made; what
  changes, in the index.** The file `map` holds each tile's land, road and place, about
  8,000 small entries, written once (`saves.write_data`). The index (D8) holds what
  changes: which places are found and their state. The map's cells, and its sight's
  memory of what was explored, are the map's world file, written as any place's is. A
  world keeps its own map, whatever later code would make from its seed.
- B: made again from the seed at each start, keeping only what changed. Nothing to
  write, but a world outlives a run (0047, D6), and the generator will change while the
  game is developed: a world made yesterday would get another map today, with its places
  on the wrong tiles.
- C: the tiles in the index. One file fewer, but the index is rewritten at every change
  of place (D8), and the tiles never change.

*Decided (2026-12-30):* A, as recommended.

### D5. How the start is chosen

0047 (D4) settled that the player looks round the world and chooses where the
adventurer starts, each start with its own benefits and challenges. Settlements, the
natural starts, come in step 3.

- **A (recommended): among a few camps the generator places, each of a kind with its
  own benefit.** Before a run, the map is shown with its camps marked: three to five, on
  different land, at different distances from a dungeon. A `ui` window lists them, each
  with a line on what it gives (a forest camp: more torches; a desert camp: potions of
  water; a mountain camp: next to a dungeon, with less gold), and the camera pans to the
  one the player points at; a button starts there. The adventurer appears on the map at
  that camp, with that pack. In step 3, settlements join the list as starts, with
  benefits of their own.
- B: any tile the player picks. Freer, but nothing to choose between until settlements
  give tiles their character.
- C: one start, the same each world. Nothing to choose, which 0047 asked for.

*Decided (2026-12-30):* A, as recommended.

### D6. How the player travels

- **A (recommended): a tile at a time, each step costing time by the land.** The walk
  action moves the marker left and right, and climb and dive move it up and down, as the
  roguelike's actions already bind them (design 0045). A step costs the land's time, and
  half on a road; water and mountains can't be crossed on foot. Costs to start from, in
  minutes: grass and sand 60, forest and hills 120, jungle, marsh and snow 180. On a tile with a place, the use action enters it. Followers (design
  0018) travel with the player, kept as records while on the map, as they are on the
  stairs. No encounters yet: a step costs only time, so the roads and wilds that
  0047 (D3) wants differ only in speed until step 3 adds the risk; the step is where a
  roll for an encounter will go.
- B: travel by route: the player picks a tile and the party walks there, a step at a
  time, stopping on anything new. Better to play on a large map, but it is A plus a
  path search; it can come on top of A.
- C: encounters now: a roll each step, and a small place made for the meeting. Without
  factions, it would be monsters out of nowhere, which step 3 would redo.

*Decided (2026-12-30):* A, as recommended.

### D7. The world's clock

0047 (D8) gives the world a clock, which runs from one adventurer to the next and steps
the summaries' goals in step 3.

- **A (recommended): minutes, kept in the index.** Travel adds a step's minutes (D6).
  In a place, the clock moves with the ticks: a minute every 3,600 ticks, 60 seconds of
  play, so time in a place passes as it is played. The clock is shown in the `ui`
  window: the day and the time. Day and night, and the steps of goals in step 3, read
  it.
- B: ticks only, as now. The map would need ticks per step, and days in ticks are
  numbers no one reads.
- C: whole days. Too coarse for travel of hours.

*Decided (2026-12-30):* A, as recommended.

### D8. The world's folder, and the adventurer in it

0047 (D7) settled a folder per world, a file per place, and an index written last.
Today the run is one save, `run`, written at quit: the world in play, the floors kept
in memory, and `keep`.

- **A (recommended): the adventurer kept in the index, and the place they are in written
  as any place left, at each change of place and at quit; no save of the run.** The
  folder `worlds/<name>/` holds:
  - `map`: the tiles (D4);
  - `index`: the clock, the places' files by place, the map's file, where the party is
    (on the map, or in which place), and the adventurer (the `game` table that `keep`
    holds now: health, stains, pack, gold, followers), or none between adventurers;
  - `places/`: a world file a place, the map's among them.

  At a change of place, and at quit: the place left is written to a new file, then the
  index, naming it, then the old file is removed (design 0048, D4). At start: the
  index is read, `saves.tidy` removes the files it doesn't name, and the place the party
  is in is read. A crash at any moment loses at most what happened since the last change
  of place. The adventurer's death writes the place, and the index with no adventurer;
  the next one chooses a start (D5). Nothing is ever only in memory: `world.save` and
  the saved worlds of design 0016 are no longer used by the game.
- B: keep `saves.write("run")` at quit for the adventurer and the place they are in,
  with places left in the world's folder. Two ways of keeping state, which a crash can
  leave out of step: a run saved at quit names places that later travel has replaced.
- C: write the run's save at each change of place too. The two kept in step, but
  every change of place writes the place twice.

*Decided (2026-12-30):* A, as recommended.

### D9. How many worlds

- **A (recommended): several, a folder each, chosen at start.** The start screen lists
  the worlds in `worlds/` (`saves.list`), each with its name, its clock and its
  adventurer, if any, and offers a new one. A world's name is made from its seed by the
  generator, so it has one to show; the player doesn't type it, as the `ui` table has no
  text field. A world is removed by a button, asked twice. It is little more than one
  world, since design 0048 lists and removes folders, and a world outlives a run (0047,
  D6), so a player who wants a fresh world shouldn't have to destroy the last.
- B: one world, `worlds/world`, made at the first start. Simpler, but a new world
  removes the old, and its history with it.

*Decided (2026-12-30):* A, as recommended.

### D10. The dungeon as a place

Today the dungeon is the game: floor 0, the first level outdoors, which tries the
player's moves and has the stairs down; floors 1 to 5 below; the amulet on floor 5,
won by carrying it up to floor 0; a new dungeon each run, from the run's seed.

- **A (recommended): a few dungeons on the map, each a place of floors, kept from one
  adventurer to the next.** The generator places three dungeons (D3). Each is entered
  from its tile at its floor 0, the first level as now, outdoors; walking out of its
  left edge returns to the map. Its floors are places of their own, each in its own
  file, named `dungeon N floor M` in the world's `places/` folder (design 0048 allows
  four parts to a name, and `worlds/<world>/places/<place>` uses them all), made from the world's seed and the dungeon's number
  when first entered. Each dungeon has its amulet on its last floor; carrying it up to
  floor 0 wins the adventurer's run, who retires to the history (step 4). The dungeon
  stays as they left it, its amulet gone, for the next adventurer to find; the next goal
  is one of the other dungeons. When all are won, the world has nothing left to win
  until step 3's jobs: a world's open question, below.
- B: one dungeon on the map, as today's. Simpler, but the first win ends the world's
  purpose.
- C: a dungeon's floors made again for each adventurer. Every run fresh, but what the
  last adventurer did is gone, which 0047 (D5, D6) ruled out.

*Decided (2026-12-30):* A, as recommended.

## Design

As recommended. All of it is the roguelike's: its Lua, and map materials in its
`materials.cpp`.

**The world's folder** (D8, D9): `worlds/<name>/`, with `map` (the tiles, plain data),
`index` (plain data, written last) and `places/` (world files). The index:

```lua
{
    version = 1,
    name = "The Amber Reach", -- from the seed (D9)
    seed = 7340021,
    clock = 4210, -- minutes (D7)
    map = "worlds/The Amber Reach/places/map.12", -- the map's world file
    places = { -- each place's world file, by place
        ["dungeon 1 floor 0"] = "worlds/The Amber Reach/places/dungeon 1 floor 0.3",
    },
    found = { ["dungeon 1"] = true }, -- what changes on the map (D4)
    won = { }, -- the dungeons whose amulet is out (D10)
    party = { at = "map", x = 41, y = 22 }, -- or { at = "dungeon 1 floor 2" }
    adventurer = { ... }, -- today's game table, or nil between adventurers
}
```

**Making a world** (D3): `noise.lua`, value noise with octaves; `map.lua` makes the
tiles from the seed (height, wetness, the land's kind), places three dungeons and three
to five camps by rules, and runs roads from each camp to its nearest dungeon by the
cheapest path over the travel costs. It checks that every camp reaches a dungeon, and
tries again with the next seed if not. Then the map's world is drawn from the tiles, at
4 × 4 cells a tile (D2), and written; then `map`, then the index.

**The start** (D5): the map's world, all of it remembered (`sight:reveal()`) so the
player can look round; a window lists the camps and the camera pans to each; a button
starts there, with the camp's pack. Then the sight forgets what it revealed, and
remembers only what the party has seen.

**Travel** (D6, D7): on the map, the actions move the marker a tile; the clock adds the
tile's minutes; the sight follows the marker. On a place's tile, use enters it: the
map's world is written as a place left, the place read or made, the clock running with
its ticks. Leaving a place (the left edge of a dungeon's floor 0) writes it and returns
to the map at its tile.

**The dungeon** (D10): `floor.make` and `level.build` as now, seeded from the world's
seed and the dungeon's number, not the run's. `go(depth)` writes the floor left as a
place, by D8's order, rather than `world.save`.

**Start and quit**: `on_start` lists the worlds (D9); a world chosen is read by its
index, tidied, and the party's place read; with no adventurer, the start screen (D5).
`on_quit` writes the place the party is in, then the index. `saves.write("run")` and
`on_load` are no longer used by the roguelike, but stay in the engine.

## Alternatives considered

- **The map as the first level.** Floor 0, the outdoor room, could become the map
  itself, walked in real time. It would be a world of cells too large to be a map, and
  travel of days would be walks of minutes.
- **Keeping saved worlds in memory for the dungeon's floors**, as now, and only the
  places between dungeons on disk. Two ways of keeping places; 0047 (D7) settled one.

## Open questions

- What the world offers once every dungeon is won: more dungeons, found later on the
  map, or step 3's jobs. For step 3.
- Encounters on the map, and getting lost, as Caves of Qud has: where the roll goes is
  settled (D6), what it makes is step 3's.
- Whether the map should be bigger, with fast travel by route (D6, B), once settlements
  fill it.
- How the start screen and the list of worlds look in a game's own interface.

## Implementation notes

All in "Implement design 0049: the world map and travel" (2026-12-30).

- **The index is not quite the one in "Design".** Each place's entry is `{ file, kept }`:
  its world file, and what of it lives in Lua (the items, the creatures, the stairs),
  which design 0016 kept in `game.floors`. The map is a place like the others, named
  `map`, so there is no separate `map` key. `party` holds the player's cell, `x` and
  `y`, in a place as well as on the map, so a quit and a start put them back where they
  stood. The index also counts `adventurers`, and keeps the clock's leftover `ticks`.
- **The way out of a dungeon is the archway where its first level starts,** by Up or W
  as on the floors below, not the left edge. The first level's start is already an
  archway, and the stairs up of every other floor work the same way; the HUD says "The
  way out: press Up or W." there.
- **Four new actions move the party on the map,** `west`, `east`, `north` and `south`
  (A, D, W, S, the arrows, the pad's stick and buttons), not walk, climb and dive as D6
  says. `walk` is an axis, and a tap of it gave no clean step: a step needs a press. A
  tap is one tile; held, the party goes on, a tile every 6 ticks after 15. The same
  actions choose on the screens before play.
- **What a camp gives** (D5): a meadow camp 80 gold, a forest camp two torches, a desert
  camp two potions of water, a marsh camp two of oil, a jungle camp a potion of acid
  and 30 gold, a hill camp 20 gold and a dungeon close by, a snow camp 50 gold. The
  potions are labelled. The gifts go in the pack after every adventurer's own four
  potions.
- **`quick_start()`** begins a new adventurer at the world's first camp, with nothing
  from it, and goes straight into dungeon 1's first level: for the tests, which need a
  pack the same in every world, and for agents through Sonde. An adventurer already in
  play is written out first, as a death would be.
- **The party sees 24 cells round it on the map,** 6 tiles, through anything. The map is
  drawn in plain light (an ambient of 1), and what was seen stays remembered.
- **Measured, in an optimised build with Sonde on an Apple M2 Max:** making a world, the
  map, its drawing and its files, takes about 50 ms, `map.make` alone about 25 ms
  (each the best of three `lua.run` calls through Sonde, less a bare call's 100 ms; the
  scripts have no clock). D3's limit was 1 s, so there is no noise function in the
  engine. Going into a dungeon, the map written and its first level made, took about
  16 ms more than a bare call. A new world's files: the map's world 1,574,554 bytes, the
  tiles 19,393 and the index 289. In the Debug `dev` build, writing a first level takes
  about 0.55 s, so a change of place there has a visible pause.
- **The roguelike's tests take longer:** each `Game` makes a world in a folder of its
  own. The suite of 85 cases ran in 4 min 22 s in the Debug build, against 3 min 15 s
  for 77 cases before.
- **Three rough edges** are in [rough-edges.md](../rough-edges.md): a script can't time
  anything; Sonde's reply doesn't say how long a call took; and `world.spawn_character`
  refuses a character's own position, which is fractional.

## References

- `examples/roguelike/scripts/main.lua`: `new_run`, `go`, `on_start`, `on_quit`: the
  run, the stairs, and the save.
- `examples/roguelike/scripts/level.lua`, `floor.lua`: the first level and the floors.
- `examples/roguelike/materials.cpp`: the roguelike's materials, where the map's go.
- `examples/sandbox/scripts/main.lua`: `travel`, design 0048's places in use.
- `docs/guide/scripting.md`: "Places: a world in a file of its own", the `ui` table,
  the camera, sight.
