# 0071: The lost city in the jungle

| | |
|---|---|
| **Status** | Implemented |
| **Implemented in** | "Implement design 0071: the lost city in the jungle" (2027-01-01) |
| **Created** | 2027-01-01 |
| **Updated** | 2027-01-01 |
| **Related** | [0047](0047-a-world-to-explore.md) (the requirements: this is its step 5, and its D2 on a place's size), [0052](0052-the-mountaintop-temple.md) (the first kind of place after the dungeon; its open question on structure and setting), [0011](0011-the-dungeon-floor.md) (floors made from rooms on a path), [0054](0054-risk-reward-and-retiring.md) (risk, reward, the chief and deeds), [0057](0057-magic.md) (runes found at a place's heart; its open question on the city's), [0055](0055-equipment.md) (gear as a reward), [0024](0024-coatings.md) (moss, a coating) |

## Summary

Design 0047 settled that the world has more kinds of place than dungeons and
settlements, "one at a time: a mountaintop temple, a lost city in a jungle" (D9, step
5). The temple is in (design 0052). This is the second: a ruined city in the jungle, a
place wider than it is tall, crossed from its edge to a sanctum at its far side. All of
it is the roguelike's Lua, with one new material and one new backdrop, through the
engine's public API.

- **One city a world,** on a jungle tile far from the dungeons (D1).
- It is **one wide place:** 9 rooms across and 4 down, under the jungle's canopy,
  crossed from its edge to its sanctum and left the way the player came (D2).
- It is **made as a floor is,** with a path that runs across, and more ways than one
  between its rows (D3).
- **A place is a structure in a setting:** the temple's mountain and the city's jungle
  become two settings, as design 0052 left room for (D4).
- Its dangers are **its growth and its holders:** moss on every brick, vines that burn
  and can be cut, pools, and a warband of goblins with a chief (D5).
- At its heart is **a sanctum with a rune and a vault** (D6).
- It is **kept** as any place: its vault is emptied once, its tablet teaches every
  adventurer (D7).

## Motivation

A world has three dungeons, its settlements and a mountaintop temple. The map has
jungle, and nothing in it but jungle villages. Measured on the 40 maps design 0052 used
(seeds 7919 × 1 to 40), every map has jungle: 237 to 1,115 tiles of 8,192, median 545,
and its largest patch 50 to 512 tiles. Every one has a jungle tile with no place on it
at least 24 tiles from each dungeon.

The temple measured 0047's cap in height: 12 chunks of 16. Nothing has measured it in
width. Every place is 10 chunks wide or less; the cap is 24.

Design 0052 left an open question from the maintainer: a temple as a kind of structure,
set in an environment that changes it, on a mountaintop, in a jungle, in a volcano. Its
implementation kept the mountain's part in one table, `temple.mountain`, so that a later
design could make it one setting of several. A second kind of place is when that
becomes real or doesn't.

Design 0057 left another: which runes the lost city teaches.

Goals:

- A third kind of place, unlike the dungeon and the temple in shape and in what it asks
  of the player: crossing and choosing a way, rather than going down or climbing.
- A place at a width near 0047's cap, measured.
- A reward worth the crossing, that leaves the adventurer playing (design 0054).

Non-goals:

- The necromancer's tower: its own design.
- New monster kinds: a new creature needs figures and a mind, and the city's holders
  are goblins (D5).
- Traps: a trap is a new kind of thing in the world, for a design of its own (D5, C).
- The day's step acting on the city: it stands still while left, as the temple does
  (D7).

## Prior art

- **Spelunky's level generator**, as Darius Kazemi walks through it
  ([Spelunky Generator Lessons](https://tinysubversions.com/spelunkyGen/)), as checked
  for design 0052: a grid of rooms, a path of rooms through it, templates that join the
  exits the path needs. The model of design 0011's floors and 0052's temple. *Used* for
  D3: the same generator, with a path that runs across. The Spelunky wiki's page on its
  jungle, which might say how its areas differ, was refused again (HTTP 402).
- **Unexplored's cyclic generation**, as Boris the Brave describes it ([Dungeon
  Generation in Unexplored](https://www.boristhebrave.com/2021/04/10/dungeon-generation-in-unexplored/)):
  a start, a goal and a large loop between them, rewritten by graph rules into rooms,
  with locks and keys on the loop's arcs. It gives a level "a meaningful arc of progress
  and pacing", but rests on about 5,000 hand-written rewrite rules and set pieces.
  *Used* for D3 as the idea: more than one way between the edge and the heart. *Not
  suitable* as the generator: a rule system larger than the game. *Watched* for the
  lock and key (D6, C).
- **Dead Cells' hybrid levels** ([Sébastien Bénard: Building the level design of a
  procedurally generated
  Metroidvania](https://www.gamedeveloper.com/design/building-the-level-design-of-a-procedurally-generated-metroidvania-a-hybrid-approach-)):
  hand-made room tiles, a set for each biome, picked to fit a graph of entrances, exits
  and purposes, inside a hand-made frame. *Used* for D3 and D4: a set of rooms of the
  city's own, as the temple has, picked by the same generator.
- **Herringbone Wang tiles** ([Sean Barrett: Herringbone Wang
  Tiles](https://nothings.org/gamedev/herringbone/herringbone_tiles.html)): design 0052
  watched them for the city. A complete set for two kinds of edge is 128 hand-made
  tiles; the page itself calls the result "extremely incoherent" with no planning, and
  connectivity sometimes takes roundabout paths. *Not suitable:* a city is exactly where
  structure matters, a way from the edge to a heart.
- **Wave Function Collapse** ([mxgmn/WaveFunctionCollapse](https://github.com/mxgmn/WaveFunctionCollapse)):
  output in which every small pattern comes from an example, with constrained synthesis
  to keep hand-placed parts. The README calls the problem NP-hard; it can stop on a
  contradiction, and says nothing of global structure. *Not suitable* for the layout.
  *Watched* for dressing a room's detail, later.
- **Noita's Underground Jungle** ([Noita wiki: Underground
  Jungle](https://noita.wiki.gg/wiki/Underground_Jungle)): soil with patches of barren
  soil that burn and open new passages; trees in the background that become bodies and
  block the way when damaged; plants that sprout when approached and pop with poison.
  *Used* for D5: growth that burns and opens ways, in the city's moss and vines. *Not
  used:* trees as bodies, and plants that react, each a mechanism of its own.
- **Terraria's Jungle Temple** ([Terraria wiki: Jungle
  Temple](https://terraria.wiki.gg/wiki/Jungle_Temple)): a structure of hard brick in
  the jungle, locked by a key a boss elsewhere drops; a winding corridor of traps fired
  by pressure plates, down to an altar; since version 1.4.5 its bricks grow vines and
  moss. *Used* for D5: brick overgrown. *Not used:* traps (D5, C). *Watched* for D6, C:
  a place opened by something found elsewhere.
- **Terraria's Underground Jungle** ([Terraria wiki: Underground
  Jungle](https://terraria.wiki.gg/wiki/Underground_Jungle)): "a dense network of small
  caverns" of mud, with pools of water and thorny bushes, its creatures the main hazard.
  *Used* for D5: pools, and the holders as the danger. *Not used:* mud, a material the
  game lacks and the city doesn't need.

## Decisions

### D1. Where cities are on the map

- **A (recommended): one a world, on a jungle tile at least 24 tiles from each dungeon,
  that the settlements can reach on foot.** Placed as the temple is (design 0052, D2),
  when the map is settled, by a random of its own, so the map's other draws are as they
  were and a world made before gets the same city when opened. Drawn in a colour of its
  own. Every one of the 40 maps measured has such a tile; the reach on foot is checked
  when it is built.
- B: one in each large patch of jungle, up to three. More to find, but each is the same
  place with another seed until there is more than one kind of heart.
- C: one a world, hidden until found: not drawn on the map until the player is beside
  it, or told of by a guild's news. A discovery; but a guild's news of a place is a part
  of design 0050 to extend, and can come later without changing A.

*Decided (2027-01-01):* A, as recommended, to start with. The maintainer: at some point,
consider history and legacy generation as Dwarf Fortress does it, where the world is
ticked at a very high level before play to make places like these, so a city is where
it is because of what happened there, not by a rule of the map's.

### D2. What the place is

- **A (recommended): one wide place, crossed.** The adventurer comes in at its left
  edge, from the jungle floor, and crosses the ruins to a sanctum at the far right. They
  leave the way they came. 9 rooms across and 4 down, 1,440 × 384 cells, in a world of
  23 × 6 chunks: 0047's cap is 24 wide, so this measures it. The top row of rooms is the
  canopy, open to a green sky through the trees; the three below are the ruins, dark,
  under it.
- B: the temple's structure in a jungle setting: the same climb, in brick and moss. The
  maintainer's idea of structure and setting at its simplest (D4), and the least to
  build; but a second temple, nothing wide, and 0047's cap unmeasured in width.
- C: several places: a ruined district of the city, each entered from a map of the city.
  More of a city, but a map within a place is a new kind of travel.

*Decided (2027-01-01):* A, as recommended.

### D3. How it is made

The floor's generator (design 0011, extended by 0052) lays a path of rooms from the top
row to the bottom, or the bottom to the top, picks for each room a template that joins
its way in to its way out, and searches the whole floor to prove the end can be reached.
Rooms already open into their neighbours sideways where their templates do; between
rows, a hole is open only where the path goes through.

- **A (recommended): the floor's generator, with a path that runs across, and more
  holes.** A shape gains `across_path`: the path starts in a room of the left column and
  goes up, down or right until it leaves the right column, where the sanctum is. The
  city's rooms are a set of their own, `city_rooms.lua`: streets, plazas, halls and
  fallen towers. Then, as Unexplored makes loops, a room off the path has the hole in its
  floor opened with a chance of 1 in 3, so there is more than one way across. The search
  proves the sanctum can be reached from the edge, and the edge from everywhere, as the
  temple's does, since the city is left the way the player came. The dungeon's and the
  temple's floors are made as before.
- B: cyclic generation, as Unexplored's: a loop from the edge to the heart, rewritten
  into rooms. The best shape for a city of ways round, but a graph-rewriting system of
  its own, and rules to write for it.
- C: herringbone Wang tiles. Watched for this by design 0052; 128 tiles to make, and,
  as their author says, no structure.

*Decided (2027-01-01):* A, as recommended.

### D4. Structure and setting

Design 0052's open question: a temple as a structure, set in an environment that
changes it. The temple's `temple.make` draws its structure (the layout's tiles) and its
setting (which material each tile is, the flank outdoors, the snow, the back wall, the
braziers) in one function, with the setting's numbers in `temple.mountain`.

- **A (recommended): make the split now, and small.** A place is a structure (a shape:
  its grid, its rooms, its path) and a setting. A setting is a table: the material of
  each tile by zone (outdoors, inside), the back wall, the backdrops, the light, and a
  function that dresses the drawn floor (snow on the flank; moss, vines and pools in
  the jungle). One function, `place.draw(layout, setting)`, draws any structure in any
  setting. The temple's mountain becomes the first setting and the jungle the second.
  The temple is drawn as before, cell for cell: checked by comparing the cells of its
  floor for many seeds before and after.
- B: the city on its own: `city.make` written beside `temple.make`, much of it copied,
  and the split left for a third place. Less now; but the copy is the thing the split
  would remove, and the third place (the tower) would find two to untangle.
- C: the whole idea now: any structure in any setting, chosen for each place on the
  map, so a world may have a temple in the jungle and a city on a mountain. More worlds
  from the same parts; but nothing yet needs a setting chosen at random, and A doesn't
  stop it.

*Decided (2027-01-01):* A, as recommended.

### D5. What makes it dangerous

- **A (recommended): its growth, its water and its holders.**
  - **Moss on every brick.** The ruins are brick (the game's material), and the moss
    coating (design 0024) is seeded over them thickly. Moss burns quickly: a spark
    runs through a street, which is the danger and, as Noita's burning soil, a way to
    clear one.
  - **Vines,** one new material: a solid of thin green strands, hanging from the
    canopy and from the ruins' ceilings, that burns as moss does. Curtains of it block
    ways. A swing of a weapon cuts the vine cells it sweeps, as it cuts bodies now; it
    cuts no other terrain.
  - **Pools of water** in the low rooms, and the acid slimes the floors have, in the
    dark corners.
  - **A warband of goblins holds the city:** goblins and shamans at the rooms' marks, as
    a dungeon's floor of depth 3 has them, and a chief (design 0054, D4) asleep in the
    sanctum, its health as a dungeon's of threat 3.
- B: the growth and water only, with a dungeon's monsters by depth. No new material,
  and no one who holds the place.
- C: traps, as Terraria's temple has: darts, spears and falling stones fired by plates.
  A trap is a new kind of thing in the world, with its own timing and state; a design of
  its own.

*Decided (2027-01-01):* A, as recommended.

### D6. What is at the heart

Design 0057 gives a rune at the heart of each hidden place, drawn from the world's seed,
and asks which runes the city teaches. Design 0054 makes a reward worth risk, and its
deeds a reputation.

- **A (recommended): a sanctum with a tablet and a vault.** The tablet teaches a rune,
  drawn as the temple's and the dungeons' are, one that the world's temple and dungeons
  don't teach where there is one left. The vault holds gold and gear as a dungeon's
  floor of threat 3 and depth 5 gives them (designs 0054, D5; 0055, D9), more of it: the
  city is a risk chosen. Reaching the sanctum is a deed, worth 150 as the temple's
  blessing is (0051, D2), "found the lost city"; slaying the chief is a deed as a
  dungeon's is. No new runes: what the city teaches is what the world hasn't taught yet.
- B: a rune only the city teaches, a new element or modifier. A reward nowhere else
  gives; but new magic, for a design of its own, as 0057 left spells for the
  necromancer.
- C: the sanctum sealed by a key found elsewhere, a dungeon's chief carrying it, as
  Terraria's temple is locked. A journey across places, but it ties the city to a
  dungeon being won, and design 0054 made dungeons a choice.

*Decided (2027-01-01):* A, as recommended.

### D7. How it lasts

- **A (recommended): kept as any place; its vault is emptied once, its tablet teaches
  every adventurer.** The city is written when left, as places are (0049), as `city 1`,
  cell for cell: gold taken is gone, a chief slain stays dead, a street burnt stays
  burnt. Each adventurer who reaches the sanctum is recorded in the index's summary of
  the city, `index.cities[1] = { found = { [run] = true } }`, so the deed is theirs once;
  the tablet teaches each one who reads it. The day's step leaves the city alone.
- B: the warband returns: the day's step gives the city a threat, as a dungeon's
  (design 0050, D5), and refills its goblins. More life in the world, but a second kind
  of threat to balance, and nothing yet for the city's goblins to do in the world.
- C: made again for each adventurer. A fresh crossing each time, but the world forgets
  what happened there, against 0047's D6.

*Decided (2027-01-01):* A, as recommended.

## Design

As decided: every decision as recommended. All of it is the roguelike's Lua, except one material, in
the game's `materials.cpp`, and one backdrop, made by `tools/make_backdrops.py`.

**On the map** (D1): `map.settle` places one city, `{ kind = "city", x, y, number = 1,
name }`, on a jungle tile with no place on it, at least 24 tiles from each dungeon, that
the settlements can reach on foot, by a random of its own; drawn in a new tile material,
`map city`. E on its tile enters it.

**The structure** (D2, D3): `floor.layout(seed, depth, shape)` with the city's shape, `{
across = 9, down = 4, rooms = city_rooms, path = "across", loops = 1/3, rise = 8 }`; the
dungeon's and the temple's shapes take `path = "down"` and `path = "up"`, as their `up`
says now. With `path = "across"` the path starts in the left column at the canopy's
foot, moves up, down or right, and ends in the right column, where the sanctum is. After
the path, each room off it has its floor's hole opened with the shape's `loops` chance.
`floor.check` proves both ways, as for the temple. The world is 23 × 6 chunks:
1,440 × 384 cells of rooms, and rock to their right.

**The setting** (D4): `place.lua` holds `place.draw(layout, setting)`, taken out of
`temple.make`: tiles to materials by zone, rough rock where it meets the air, the back
wall, the marks for items and monsters, then `setting.dress(info, layout, r)`. A setting
is `{ zones, tiles, back, backdrops, light, dress }`. `temple.mountain` becomes
`settings.mountain`, drawing the temple as today; `settings.jungle` is the city's. The
temple's cells for 40 seeds are compared before and after the split.

**The jungle** (D5): the canopy row is outdoors, with a backdrop of green canopy and
trunks, made by `tools/make_backdrops.py`, and a dim green daylight; the ruins below are
dark, lit by what the player carries and a few braziers. Brick for walls, wood for
platforms, moss seeded thick on brick, vines hanging where a ceiling meets air, pools of
water in the bottom row's hollows. Vine: a solid, green, that burns as moss does, in the
game's `materials.cpp`; `sword.lua` cuts vine cells on its arc, with `world.material_at`
and `world.carve_circle`.

**The holders** (D5): goblins and shamans at the marks, drawn as a dungeon's floor of
depth 3, with its acid slimes; a chief asleep in the sanctum, of health 60 + 10 × 3.

**The sanctum** (D6): a tablet that teaches a rune (0057, D6), drawn from the world's
seed among those the temple and dungeons don't teach, if any are left, else any the
adventurer doesn't know; and a vault of gold and gear, drawn as a floor of threat 3 and
depth 5, twice. History: `{ kind = "found", worth = 150, text = "<name> found the lost
city." }`; the chief's deed as a dungeon's.

**What is kept** (D7): the place's file, and `index.cities[n].found`.

**Measured in the implementation:** the tick and memory of the city's 23 × 6 chunks,
against the temple's 8 × 12 and the dungeon floor's 10 × 6, in the optimised build; and
how many layouts need more than one attempt, with the loops.

## Implementation notes

All in "Implement design 0071: the lost city in the jungle" (2027-01-01).

- **The settings are `place.settings.mountain` and `place.settings.jungle`,** in
  `place.lua` with `place.draw`, not a module `settings`: the game already has a global
  `settings`, its saved settings. `temple.mountain` names the mountain's.
- **The temple is drawn cell for cell as before.** Its cells were fingerprinted, a hash
  of every cell's material, for the seeds 104729 × 1 to 40, through Sonde, before the
  split and after it: all 40 were the same.
- **A shape says which way its path goes with `path`,** "down", "up" or "across", in
  place of `up`. The dungeon's and the temple's paths are laid with the same random
  numbers as before. The city's last room is drawn from `city_rooms.ends`, the
  sanctum's rooms, so that its vault and chief have marks of their own, "v" and "c".
- **Layouts:** all 200 seeds of the test lay out, in at most 3 attempts, with the chance
  of 1 / 3 that a room off the path is open below.
- **The canopy's top is open.** Drawn as the rooms have it, the canopy was a band of rock
  under a stone ceiling, not "open to a green sky through the trees" as D2 has it. A
  setting may leave rows of tiles at the top of its outdoors open (`open`, 3 for the
  jungle): not drawn, roughened or dressed. The search only gains air from it. Vines hang
  there from the trees, from the world's top edge.
- **Vines let light and sight through** (a clarity of 0.8). Opaque, curtains of strands a
  cell apart hid almost everything beyond them.
- **The sanctum is a low plinth, with the idol beside it.** An idol on the plinth filled
  the sanctum's trigger, so the player standing on it was never in it.
- **The deed at the sanctum is of the kind "sanctum",** not "found": "found" is the
  history's kind for a place first found, with no worth, which entering the city records
  too.
- **The tablet's rune, when every rune is taught elsewhere, is drawn as it would be
  without them,** not one the adventurer doesn't know: the tablet is the world's, the
  same for every adventurer.
- **A defect found in design 0057's draw, not fixed here.** `random.new` seeds xorshift32
  by XOR of the world's seed and the key's part, and xorshift is linear, so a place's
  first pick is the seed's part XOR the key's. Keys whose parts agree in their top bits
  draw the same rune in every world: dungeons 1 and 3 and the temple always teach the same
  one. The city's key never agrees with theirs, so with today's keys its tablet teaches
  another rune without the avoiding (D6) coming into play; a test checks the avoiding
  with the temple's key against dungeon 1's. Fixed afterwards in "Fix the rune draw: each
  place's rune a draw of its own" (2027-01-01), as design 0057's notes say.
- **The vault** is an item drawn at level 6, a floor of depth 5 in a dungeon of threat 3,
  at each of the sanctum room's four marks, and 70 gold at the first, twice a chief's of
  threat 3. The holders are `monsters.place` at depth 3, which is rats too, as a dungeon's
  floor of depth 3 has.
- **Measured** in the optimised build with Sonde (`build/measure`, Release) on an Apple
  M2 Max, 600 ticks stepped through Sonde after 60 to settle, less the time of a bare
  call (about 0.1 s), in a new world:
  - dungeon 1's first level, 10 × 6 chunks: 0.78 ms a tick;
  - the temple, 8 × 12 chunks: 1.2 ms at its foot, 1.4 at its shrine;
  - the city, 23 × 6 chunks: 1.6 ms at its edge, 2.5 in the middle of the ruins, 2.1 at
    its sanctum; the light, in the last tick of each, 0.7 to 1.4 ms;
  - the process at 268 MB throughout.

## Alternatives considered

- **The city as a settlement's ruin,** a street of the jungle village. Nothing to cross,
  and the jungle still empty.
- **An open jungle with ruins in it,** carved from noise as a cave is, rather than rooms.
  More like a jungle; but the floor's search proves the rooms joined, and noise would
  need a proof of its own.
- **Wave Function Collapse** for the layout: see Prior art.

## Open questions

- A guild's news of the city, so it is heard of before it is found (D1, C).
- A history generated before play, as Dwarf Fortress makes one: the world ticked at a
  very high level, placing cities and ruins by what happened (D1's decision). Design
  [0051](0051-history-and-the-dead.md) left it out: its history starts when the world is
  made.
- A lock and a key across places, as Terraria's temple has (D6, C).
- Traps, as a design of their own (D5, C).
- The warband's return, once goblins have something to do in the world (D7, B).
- A setting chosen at random, so a temple may stand in the jungle (D4, C).
- Runes of the city's own, once magic has more to give (D6, B).

## References

- `examples/roguelike/scripts/floor.lua`, `rooms.lua`, `temple_rooms.lua`: the
  generator and its rooms.
- `examples/roguelike/scripts/temple.lua`: the temple, whose drawing becomes
  `place.draw`.
- `examples/roguelike/scripts/map.lua`: the map's places.
- `examples/roguelike/scripts/main.lua`: entering and leaving places.
- `examples/roguelike/scripts/magic.lua`: runes.
- `examples/roguelike/scripts/sword.lua`: the swing.
- `examples/roguelike/materials.cpp`: the game's materials.
- `tools/make_backdrops.py`: the backdrops.
