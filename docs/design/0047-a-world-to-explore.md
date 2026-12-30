# 0047: A world to explore

| | |
|---|---|
| **Status** | Accepted |
| **Created** | 2026-12-30 |
| **Updated** | 2026-12-30 |
| **Related** | [0011](0011-the-dungeon-floor.md) (floors), [0016](0016-the-game-loop.md) (floors kept, standing still once left, and a new dungeon each run), [0018](0018-people-in-the-dungeon.md) (people, for settlements), [0020](0020-light-sight-and-memory.md) (light and memory, a cell's cost), [0046](0046-saving-to-disk.md) (saves, and its open question on a file per place) |

## Summary

The roguelike is one dungeon, five floors deep. The [roadmap](../roadmap.md#later)
makes it a journey across a world: a generated world map with places on it, such as
dungeons, mountaintop temples, lost cities in the jungle, and settlements. This is the
first of the steps the roadmap lists: the requirements, settled before any of the
designs that build them, as the production renderer's were. It decides no API. It
decides what the later documents are bound by:

- A place is a **world of its own**, loaded whole when the player enters it and standing
  still once they leave, as floors are now. Not one large world streamed round the
  player (D1).
- Places may be of **different sizes**, up to a cap, which the engine needs a world of a
  new size for (D2).
- The player travels on a **world map** of tiles, a screen of its own, generated from
  the world's seed, and chooses where to start on it (D3, D4).
- **A world outlives a run.** One adventurer after another plays it, and what each did
  stays, with a history to read, as in Dwarf Fortress's legends mode (D6).
- A place left is **kept whole**, cell for cell, and written to disk in a file of its own
  in the world's folder (D5, D7).
- A place left stands still, cell for cell, but its people's and factions' **goals go
  on**, on a summary, and give the world its news and an adventurers' guild its jobs.
  On return the scripts make the cells agree with what happened (D8).
- The dungeon becomes the **first kind of place**, entered from the map; settlements and
  the rest follow, one design each (D9).

## Motivation

Mote's point is a world simulated cell by cell, which remembers what the player did to
it. Today that world is one dungeon: every floor the same size (10 × 6 chunks, 640 ×
384 cells, `RunConfig`'s default), all held in memory as saved worlds, and the run
ends five floors down. The roadmap wants more to explore, and two of its later items
lean on how that is done:

- **Temperature** puts heat in every cell. Whether far-off cells are asleep, streamed out
  or standing still in a saved place changes what it has to do.
- **Pathfinding** answers routes across a world. Whether that world is a place of a
  fixed size or an endless one loaded near the player changes what it searches.

Saving to disk (design 0046) left one question for this document: how big a save a
world to explore makes, and whether it wants a file per place.

### What a cell costs now

Counted from the types, not measured: a cell is 8 bytes (`src/world/cell.h`), its back
cell 4, the sight's memory 4, and the light's buffers about 44 (`src/light/light.h`:
colour, direction, glow and the marks, each sized to the whole world). That is about 60
bytes a cell of the live world, whatever is in it. Today's floor is 245,760 cells, so
about 15 MB live. A saved world holds the cells, the back layer, the memory and the
bodies, so about 4 MB a floor; the roguelike's save, one floor visited, was 3,956,947
bytes on disk (design 0046's implementation notes).

The tick is cheap today: the first floor ticks in 1.1 ms in an optimised build, of which
the light is 0.94 ms (the roadmap's "Threads for the tick", measured 2026-12-29). The
light's cost grows with what is lit, not with the world's size.

### Goals

- Requirements that the later steps' designs (the map, the dungeon as a place,
  settlements, more kinds of place) can each be checked against.
- An answer to design 0046's open question: the shape of a save with many places.
- A clear statement of what is engine and what is game, so Temperature and Pathfinding
  can be designed after it without guessing.

### Non-goals

- Any API, file layout or generator. Each step's own design decides those.
- A game's own interface for the map. The map is drawn as the engine draws now, until
  that design comes.
- Worlds shared between players, or travel between worlds.

## Prior art

Several of these are known only at second hand, from wikis and players' notes; each says
so.

- **Noita** (Petri Purho, [GDC 2019, "Exploring the Tech and Design of
  Noita"](https://gdcvault.com/play/1025695/Exploring-the-Tech-and-Design)): one large
  continuous world, in streamed chunks of 512 × 512 pixels. A [developer's
  notes](https://benlau6.github.io/notes/noita) say the game keeps about 12 of them
  going, generates new ones as the player moves, and writes old ones to disk; the
  [wiki](https://noita.wiki.gg/wiki/Parallel_Worlds) says a picture of the biomes, a
  pixel a chunk, lays out the world, and that it repeats sideways as "parallel worlds".
  Second hand: I haven't confirmed the numbers in the talk itself. *Not suitable* for
  D1: it is the one game closest to Mote's simulation, and it streams, but its world is
  one long descent, not places on a map, and streaming would change most of Mote (D1, B).
  *Used* for the idea that a world is laid out by a coarse picture of what goes where
  (D4).
- **Caves of Qud** ([wiki: Map](https://wiki.cavesofqud.com/wiki/Map), [Zones and
  Worlds](https://wiki.cavesofqud.com/wiki/Modding:Intro_-_Zones_and_Worlds)): a world
  map 80 × 25 parasangs, each a grid of 3 × 3 zones; a zone is a screen the player
  enters. Zones left are "frozen" and kept on disk ([a bug
  report](https://bitbucket.org/bbucklew/cavesofqud-public-issue-tracker/issues/1629/beta-bugs-the-zone-cache-for-frozen-zones)
  says apart from the character's save, which once left them out of step after a
  crash). *Used*: the closest shape to the roadmap's: a map of tiles, places entered
  from it, places left kept on disk (D1, D3, D5, D7). The crash it had is D7's reason
  for writing the world's index last.
- **Cataclysm: Dark Days Ahead** ([the reality
  bubble](https://srgnis.github.io/cdda-wiki/cdda_wiki/Reality_bubble.html), [the forum
  on its files](https://discourse.cataclysmdda.org/t/maps-coordinate-systems-and-files/24935/7)):
  a large overmap, generated on demand, and a "reality bubble" of 11 × 11 submaps round
  the player, the only part simulated; submaps are written to files by overmap tile.
  Second hand, from a wiki that may be old. *Not suitable* for D1, for the same reason as
  Noita; *used* for D7's file per place.
- **Terraria** ([wiki: World size](https://terraria.wiki.gg/wiki/World_size)): one world
  of a fixed size, chosen when it is made: 4200 × 1200 tiles for a small one, 8400 ×
  2400 for a large, held whole. *Used* as a measure for D2: a small Terraria world is 5
  million tiles, which at Mote's 60 bytes a cell would be 300 MB live. Mote's places
  have to be far smaller than that.
- **Dwarf Fortress**, adventure mode ([wiki: Travel
  map](https://dwarffortresswiki.org/index.php/Travel_map)): a world map, a region map
  travelled at speed, and sites entered at full detail. *Used* for D3's travel on a map
  between places, and D8's time passing on it.
- **NetHack's bones files** ([NetHack wiki](https://nethackwiki.com/wiki/Bones)): when a
  hero dies, the level may be saved, and a later game may load it in place of a new one,
  with the dead hero's ghost asleep on their belongings. *Used* for D6: a dead
  adventurer's remains stay where they fell. Mote's places are kept anyway, so there is
  no chance to roll: the place is there when the next adventurer comes.
- **Dwarf Fortress's legends mode** ([wiki: Legends](https://dwarffortresswiki.org/index.php/Legend)):
  a world survives a fortress or an adventurer retired or lost, and can be played again;
  everyone who lived in it is in its history, which legends mode shows. *Used* for D6:
  the maintainer's model for a world that outlives a run. Second hand, from the wiki.
- **Mote itself**: floors kept as saved worlds, standing still once left (design 0016,
  D2 and D4), and saved to disk by design 0046. *Used*: a place is a floor generalised.

## Decisions

### D1. What a place is

The roadmap's first question: is a place a world of its own, or part of a larger world
loaded near the player?

- **A (recommended): a world of its own.** Each place is one `World`, loaded whole when
  the player enters it, saved whole when they leave, as floors are now. Light, sight,
  bodies, triggers and the tick all work as today, over the whole place. Every later
  design (Temperature, Pathfinding, Hearing) works on a bounded world, all in memory. A
  roguelike's places are separate scenes anyway, as Caves of Qud's zones and Dwarf
  Fortress's sites are, so little is lost. What it costs: no walking off one edge into
  the next place without a load, and the place's size is capped by what a whole world
  costs (D2).
- B: one large world, streamed in chunks round the player and asleep or on disk
  elsewhere, as Noita and Cataclysm do. Places would flow into each other, and a world
  could be any size. But it changes most of the engine: the light's buffers, the sight's
  memory and the renderer's images are sized to the world; Box2D's world would need
  bodies moved in and out as chunks stream; saves become a chunk store; and every
  coordinate in the C++ and Lua APIs becomes relative to a moving origin. That is an
  architecture change larger than anything since design 0003, for a game whose design
  doesn't call for it.
- C: a world of its own now, built so that B can follow. Nothing concrete to build for
  yet; it would cost the same as A plus guesses.

*Decided (2026-12-30):* A, as recommended. The maintainer had Dwarf Fortress's sites in
mind as something to borrow: a place entered from the map at full detail.

### D2. How large a place may be

Today every world is the size `RunConfig` gives at start, and `World::load` refuses a
world of another size.

- **A (recommended): each place picks its size, in chunks, up to 24 × 16 chunks (1536 ×
  1024 cells).** That is 1.57 million cells, 6.4 times today's floor, about 95 MB live
  by the count above. A mountaintop temple can be tall and a lost city wide. The engine
  needs a world of a new size when a place is entered, and saved worlds of different
  sizes; that is the first engine change this brings. The cap is a requirement to
  measure against, not a guess to keep: the design that builds it measures the tick and
  the memory of a place at the cap, and changes the cap if they say so.
- B: every place the size of today's floor. No engine change, but a city or a cavern
  is no larger than a dungeon floor.
- C: no cap. Nothing then says when a place is too big, and 60 bytes a cell makes a
  Terraria-sized place 300 MB.

*Decided (2026-12-30):* A, as recommended.

### D3. How the player travels

- **A (recommended): on a world map of tiles, a screen of its own.** The map is a grid,
  each tile a kind of land (grass, forest, mountain, jungle, water, desert) and perhaps
  a place. The player moves a tile at a time, each move taking time (D8). On a tile with
  a place, they can enter it. Leaving a place by its edge, or by the way they came in,
  returns them to the map. The map is not a falling-sand world: it is a small grid of
  tiles the scripts draw, as Caves of Qud's and Dwarf Fortress's are.
- B: every map tile can be entered, as a wilderness place generated for it, as in Caves
  of Qud. A forest or a desert to walk through is the engine at its best, but each tile
  is a place to generate, keep and save. That can come later, as one more kind of place
  (D9), without changing A.
- C: no map: places joined edge to edge, side to side, like a platformer's screens. It
  hides the world's shape from the player and makes every journey a walk through every
  place between.

*Decided (2026-12-30):* A, as recommended. The maintainer noted what it leaves room
for: roads, quicker to travel but with more bandits, and wilds, slower but with a chance
of meeting something unknown.

### D4. How the map is made

- **A (recommended): generated from the world's seed, by the scripts, and kept as the
  tiles and what changed.** The roguelike's Lua makes it: a coarse picture of the land
  from noise (height and wetness, in the manner of a biome map, as Noita lays its world
  out), then rules that place places on it (temples on peaks, cities in jungle, a
  dungeon somewhere it can be reached), and roads between the settlements, which D3's
  decision makes part of what a tile is. It is small (a map of 128 × 64 tiles is 8,192
  tiles), so it is kept whole, with what the player has done to it: places found, places
  cleared. The engine gives no generator; it already gives the seed, `math.random` and
  noise is a few lines of Lua.
- B: an engine generator for maps. Nothing yet says what another game would want of
  one; Mote's rule is to build what the example game needs, through its public APIs,
  and see what generalises.
- C: a hand-made map. Fewer surprises, but the run is the same each time, which the
  roguelike has never been.

*Decided (2026-12-30):* A, as recommended. The maintainer pointed to Dwarf Fortress as
the example of this generation, where players often make a world and look round it, and
what it offers, before they choose where to embark. In the same way, the player chooses
where the adventurer starts, and each starting place gives its own benefits and
challenges. So the map is made before the run begins, and shown to the player to choose
from.

### D5. What is kept of a place once left

- **A (recommended): all of it, cell for cell,** as floors are now (design 0016, D2).
  What the player did to a place (a wall cut, a pool drained, a monster left wounded) is
  there when they come back. It is what makes Mote worth playing.
- B: only a summary (what was taken, who died), and the cells made again from the seed
  on return. Small, but it forgets exactly what the engine is for.
- C: all of it, but forgotten after a while away, and made again. Worth having for
  wilderness tiles, if B of D3 comes, and a choice for that design; not a rule for
  every place.

*Decided (2026-12-30):* A, as recommended.

### D6. Whether a world outlives a run

Raised by the maintainer after D4, not in the first draft, which left it out of its
goals. Today each run is a new dungeon (design 0016, D6), and design 0046's roguelike
removes its save when the player dies or wins.

- **A (the maintainer's choice): the world outlives the run.** A world is made once (D4)
  and played by one adventurer after another. A run is one adventurer's life in it: a
  death or a win ends the run, not the world. What the adventurer did stays: the places
  as they left them (D5), their remains and belongings where they fell, as NetHack's
  bones files leave them, and a history of what happened, which the player can read,
  as Dwarf Fortress's legends mode shows it. It gives a sense of continuity, and of a
  lasting mark on the world. What it costs: a world's folder grows with every place
  visited by every adventurer (D7 keeps it on disk, not in memory), and the save
  becomes two things, the world and the adventurer in it, with the world surviving the
  adventurer's end.
- B: a world a run, made new each time, as now. Simpler, and a fresh world each death,
  but nothing the player did outlasts the run.

*Decided (2026-12-30):* A. The maintainer wants a world to outlive a run, for something
like Dwarf Fortress's legends mode: a sense of continuity, and of making a lasting mark
on the world.

### D7. Where kept places live

Today the roguelike keeps every floor it left in memory, as saved worlds, and design
0046 writes them all into one save. With a world of places, played by one adventurer
after another (D6), there may be hundreds.

- **A (recommended): on disk, a file a place, in a folder for the world** (D6). A place
  left is written to its own file and dropped from memory. The world's index holds the
  map, its history and the names of the places' files; the adventurer's save holds the
  current place and the adventurer, and names the world. So memory holds one place, and
  a save's write is as quick as one place's, however long the world has been played.
  The index is written last and names only place files already written, so a crash
  leaves either the old index or the new one, both complete: the mistake Caves of Qud's
  bug report shows. When an adventurer dies, the place they died in is written to the
  world like any place left, and their save is removed; the world stays.
  The format is design 0046's, a section per place; the engine gives the scripts a way
  to save a world to a file and back, not just into memory.
- B: in memory, all in one save, as now. Simple, but memory and the save's write time
  grow with every place left: at about 4 MB a floor, 30 places is 120 MB,
  rewritten on every save.
- C: in memory, written to files only at a save. Halfway: the write is quick, but memory
  still grows.

*Decided (2026-12-30):* A, as recommended. The maintainer noted what it leaves room for:
settlements, and some of the antagonists' places, brought up from time to time for a
step of their high-level goals, so that they become the source of the notices on an
adventurers' guild's board of jobs. D8 was revised for it.

### D8. Time in a place left, and on the map

Design 0016 (D4) decided a floor left stands still. With travel on a map, time passes
between places. After D7, the maintainer asked for more than that: settlements, and some
of the antagonists, should go on pursuing their goals while the player is away, so that
they give the world its news and the guild's board its jobs (a bandit camp raiding a
road, a village needing its well cleared, a lich gathering followers).

- **A (recommended): a place's cells stand still; its people's and factions' goals go on,
  on a summary.** The world keeps, in its index, a small summary of each place that has
  goals: who lives there, what they want, what they have (the minds of design 0017, at a
  coarse scale: a settlement's needs, a bandit camp's strength). The world has a clock,
  and at intervals of it (a game day, say) the scripts step those summaries' goals,
  without loading any place. What a step decides becomes the world's: a notice on the
  guild's board, a caravan on a road, a raid, a line in the history (D6). When the player
  enters a place, the scripts are told how long they were away and what its summary did
  meanwhile, and make the cells agree: the burnt farm, the new palisade, the bandits'
  loot. Cheap enough for hundreds of places, since a summary is small and the cells are
  never touched. The clock is the world's, so it runs on from one adventurer to the next
  (D6).
- B: load a place, cells and all, for each step of its goals, as the maintainer first
  put it. The goals would see the real place, and could act on its cells. But a place at
  the cap is about 95 MB live, a load costs tens of milliseconds, and the scripts that
  run a place expect a player in it; a step over many places would stall travel. It
  stays possible for a rare, deep update of one place, on top of A.
- C: everything stands still; on return, the scripts are told only how long the player
  was away. The cheapest, and what the first draft recommended, but nothing happens in
  the world that the player doesn't see, so there is no news and no board of jobs.
- D: places left run in the background, coarsely, or for some ticks on return. A day
  away is millions of ticks, and coarse cells are still a guess; goals are about people,
  not cells.

*Decided (2026-12-30):* A, as recommended.

### D9. The order of the steps

The roadmap lists four after this one; D6 and D8 add a fifth, the world's history, and
give settlements their goals. This decides what each delivers, so each is a design of
its own with something to show.

- **A (recommended):**
  1. **Places in the engine:** worlds of different sizes (D2), and a world saved to a
     file and back (D7). Tested in the sandbox, with Sonde.
  2. **The map and travel:** the map generated (D4), the start chosen on it, drawn
     with what the engine has (the `ui` table, or a world drawn as tiles), travel and
     its clock (D3, D8), and the world's folder (D7), which outlives the run (D6). The
     dungeon is one place on it, with its floors as places of their own.
  3. **Settlements,** with the people of design 0018, their summaries and goals stepped
     on the world's clock, and an adventurers' guild's board of jobs from them (D8).
  4. **The world's history:** what adventurers did, kept and read, and what a dead
     adventurer leaves behind (D6).
  5. **More kinds of place,** one at a time: a mountaintop temple, a lost city in a
     jungle.

  The engine's part comes first, so the game is built on it rather than around it, as
  "Use Mote on Mote" asks.
- B: the map first, with the dungeon on it at today's size, and the engine's places
  after. Something to play sooner, but built on floors in memory that D7 then changes.

*Decided (2026-12-30):* A, as recommended.

## Design

As decided, for the steps that follow to build:

- **A place** is a `World` of its own, of a size it picks in chunks, up to 24 × 16
  (D1, D2). Its kind (dungeon floor, settlement, temple) and its generator are the
  game's.
- **A world** is made once and played by one adventurer after another. A run is one
  adventurer's life in it; its end is not the world's. The world keeps its places, the
  remains of its dead adventurers, and a history the player can read (D6).
- **The world map** is a grid of tiles, made by the roguelike's scripts from the world's
  seed and kept whole, with what has changed (D3, D4). It is not simulated. It is made
  before the first run begins: the player looks round it and chooses where the adventurer
  starts, each starting place with its own benefits and challenges (D4).
- **Travel:** the player moves on the map a tile at a time, enters a place on its tile,
  and leaves it back to the map (D3). The game's clock moves on the map and in places
  (D8).
- **Places left** are kept whole, each in a file of its own in the world's folder, and
  dropped from memory (D5, D7). The world's index holds the map, the history and the
  names of the places' files, and is written last. The adventurer's save holds the
  current place and the adventurer.
- **Time:** a place's cells stand still once it is left. Its people's and factions'
  goals go on, on a summary kept in the world's index, stepped by the scripts at
  intervals of the world's clock, and give the world its news, its history and the
  guild's board of jobs. On return, the scripts are told how long the player was away
  and what the summary did, and make the cells agree (D8).
- **Engine and game:** the engine gives worlds of different sizes and saving a world to
  a file. Everything else here is the roguelike's Lua: the map, its generation, travel,
  the clock, the places' summaries and their goals, what time away does, and the
  history.

What this means for the later items on the roadmap:

- **Temperature** works on one place at a time, all in memory. A place left keeps its
  heat as it was; time away is the scripts' to apply.
- **Pathfinding** works within one place, of a bounded size. Routes across the map are
  the game's, on a small grid of tiles.
- **Threads for the tick** may come sooner: a place at the cap is 6.4 times today's
  floor.

## Alternatives considered

- **Noita's continuous world.** The one game nearest to Mote does it, which makes it
  tempting. It is D1's B, and its cost is in D1.
- **Many places live at once,** so monsters can follow the player from one to another in
  real time. Each live place costs its whole size in memory and its tick; nothing in the
  game needs it. Followers already travel with the player between floors (design 0018).

## Open questions

- Encounters on the map: meeting monsters or people while travelling. Perhaps a small
  place made for the meeting; for the map's own design. The maintainer's example (D3):
  roads are quicker to travel and draw bandits; wilds are slower, with a chance of
  something unknown. So the cost of a tile, in time and in risk, is the land's and the
  road's on it.
- What a world's history holds, and how the player reads it before the game has its own
  interface. For the history's design (D9, step 4).
- Whether more than one world can be kept, and played in turn. Dwarf Fortress keeps
  several; nothing here needs it, and the folder per world (D7) allows it.
- How the map is drawn until a game's own interface exists: the `ui` table, or a world
  of its own drawn as tiles. For the map's design.
- Whether a place's sight memory should be kept when it is left. It is a quarter of a
  saved place (4 bytes a cell, of 16 with the cells and the back layer), and the
  player's map of a place is part of the game.
- Does the save want compression (design 0046's open question) once a run has dozens of
  place files? A place is mostly long runs of the same material.

## References

- `include/mote/world.h`: `World`, `World::Saved`, and `World::load`, which refuses a
  world of another size.
- `include/mote/game.h`: `RunConfig::chunks_x` and `chunks_y`.
- `src/world/cell.h`, `src/light/light.h`: what a cell costs.
- `src/world/saved.cpp`: `World::Saved::bytes`.
- `src/scripting/save_file.cpp`: the save's sections.
- `examples/roguelike/scripts/main.lua`: the stairs, which save and load floors.
