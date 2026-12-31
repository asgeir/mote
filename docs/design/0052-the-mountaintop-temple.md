# 0052: The mountaintop temple

| | |
|---|---|
| **Status** | Implemented |
| **Implemented in** | "Implement design 0052: the mountaintop temple" (2026-12-31) |
| **Created** | 2026-12-31 |
| **Updated** | 2026-12-31 |
| **Updated by** | [0053](0053-levitation.md): the climb (D4) needs levitation, which the player didn't have |
| **Related** | [0047](0047-a-world-to-explore.md) (the requirements: this is its step 5, and its D2 on a place's size), [0049](0049-the-world-map-and-travel.md) (the map, its places and the world's folder), [0011](0011-the-dungeon-floor.md) (floors made from rooms on a path), [0051](0051-history-and-the-dead.md) (the history and its honours), [0050](0050-settlements.md) (the world's summaries) |

## Summary

Design 0047 settled that the world has more kinds of place than dungeons and
settlements, "one at a time: a mountaintop temple, a lost city in a jungle" (D9, step
5). This is the first of them: a temple on a mountain, a place taller than it is wide,
climbed from its foot to a shrine at its top. All of it is the roguelike's Lua, with
two new materials, through the engine's public API.

- **The temple comes first,** before the lost city, which gets a design of its own
  (D1).
- **One temple a world,** on snow or hills beside the mountains (D2).
- It is **one tall place:** the mountain's snowy flank at its foot, the temple's halls
  above, the shrine at its top. The adventurer climbs it and comes back down (D3).
- It is **made as a floor is,** from rooms on a path, with the floor's generator taking
  a grid, a set of rooms and a direction, so the temple's path climbs (D4).
- At the shrine, the adventurer **chooses one of three blessings,** which lasts their
  life, and the deed goes in the history. It does not end the run (D5).
- Its dangers are **snow and ice,** two new materials, and the monsters there are (D6).
- It is **kept** as any place; its shrine blesses each adventurer once (D7).

## Motivation

A world of design 0049 has three dungeons and its settlements. Every dungeon is the
same kind of place: four by four rooms, going down, an amulet at the bottom. The map
has mountains, snow and jungle, and nothing in them. The engine can make a place of
any size up to 24 × 16 chunks (0047, D2; design 0048), but every place made so far is
10 × 6 chunks or less.

The maintainer has also raised (on the roadmap, 2026-12-31) that a run which ends when
a dungeon is won gives a player who enjoys the game a reason not to win: a place should
be a risk for a reward, and the reward should not end the run. A new kind of place is a
chance to try that on a small scale, before a design changes the dungeons.

Goals:

- A second kind of place, unlike a dungeon in shape and in what it asks of the player:
  climbing rather than going down.
- A place at a size near 0047's cap, measured.
- A reward that is worth the climb and leaves the adventurer playing.

Non-goals:

- The lost city (D1): its own design.
- Changing the dungeons or how a run is won: the roadmap's "dungeons as risk for
  reward" is a design of its own.
- New monster kinds. New movement (climbing walls, ladders, ropes): the temple is
  climbed with the moves the player has.

## Prior art

- **Spelunky's level generator**, as Darius Kazemi walks through it
  ([Spelunky Generator Lessons](https://tinysubversions.com/spelunkyGen/), part 1):
  sixteen rooms in a four by four grid, a path from a room of the top row to one of the
  bottom row, rooms of a type that guarantees the exits the path needs, and any room off
  the path. Already the model of design 0011's floors. The page doesn't say whether
  Spelunky's areas (jungle, ice caves, temple) use other rules; the wiki page that
  would was refused (HTTP 402). *Used* for D4: the temple is the same generator, with
  a grid, rooms and a direction of its own.
- **Herringbone Wang tiles** ([Sean Barrett: Herringbone Wang
  Tiles](https://nothings.org/gamedev/herringbone/herringbone_tiles.html)): rectangles
  of 1:2 and 2:1, laid in a herringbone so the seams don't line up, each edge carrying
  a constraint its neighbour must match; a complete set for two kinds of edge is 128
  hand-made tiles, and connectivity needs a pass of its own. *Not suitable* now: a
  generator and a set of tiles to make, where the floor's generator already proves its
  rooms joined. *Watched* for the lost city, which is wide and less a path than a
  maze.
- **Noita's Holy Mountain** ([Noita wiki: Holy
  Mountain](https://noita.wiki.gg/wiki/Holy_Mountain)): between each pair of biomes, a
  safe place with healing, a shop, and an altar of three perks, of which the player
  takes one, for the run; damaging its brickwork angers the gods. *Used* for D5: a
  shrine of three blessings, one taken. *Not used:* its anger, and its collapse behind
  the player; the temple is left the way the player came.
- **Noita's biomes** ([Noita wiki: Biomes](https://noita.wiki.gg/wiki/Biomes)): the world
  in biomes, each of its own, generated from Wang tiles and hand-drawn pixel scenes; the
  Snowy Depths among them. The page names them but doesn't describe each one's
  materials or generator. *Used* for D6, as the idea: a kind of place has its own
  materials.
- **Terraria's Jungle Temple** ([Terraria wiki: Jungle
  Temple](https://terraria.wiki.gg/wiki/Jungle_Temple)): a structure of hard bricks,
  locked until a key from a boss elsewhere, its winding corridor full of traps, an altar
  and a boss at the bottom, chests of its own. *Not used* here: a key and a boss for the
  temple wait on the roadmap's risk and reward. *Watched* for the lost city: a place
  opened by something found elsewhere.

## Decisions

### D1. Which kind of place first

- **A (recommended): the mountaintop temple.** It is the most unlike a dungeon: tall,
  outdoors at its foot, climbed rather than descended. It measures 0047's cap in height,
  and its snow and ice are new materials the engine suits. The map already has snow
  beside its mountains, with nothing on it.
- B: the lost city in the jungle. Wide, overgrown, perhaps a maze; it needs a generator
  other than the floor's (herringbone tiles, or a maze), more to build at once.
- C: both, in one design. One document for two places of different shapes; it would
  delay both.

*Decided (2026-12-31):* A, as recommended. The maintainer added a later kind of place
to the roadmap: a necromancer's tower that spreads blight to the regions near it.

### D2. Where temples are on the map

- **A (recommended): one a world, on a snow or hills tile beside a mountain, far from
  the dungeons.** Placed by the map's rules with the dungeons and settlements, drawn
  in a colour of its own. A world made before this gets one when it is opened, where a
  tile fits, as design 0050's camps became settlements; or none, if no tile does.
- B: one to three, by the mountains there are. More to find; but each is the same
  place with another seed until there are more kinds of reward.
- C: on a mountain tile itself, entered from beside it. Truer to "mountaintop", but a
  mountain can't be walked onto, and the map's travel would need a tile entered from its
  neighbour.

*Decided (2026-12-31):* A, as recommended.

### D3. What the place is

- **A (recommended): one tall place, climbed.** The adventurer comes in at its foot, a
  snowy slope in daylight, and climbs through the temple's halls to the shrine at the
  top. They leave the way they came, at the foot. One place, so its height is the
  point: about 8 × 12 chunks (D4), against the dungeon floor's 10 × 6.
- B: several places, a floor each, going up, as a dungeon goes down. Each is the
  floor's size; nothing tall is made, and 0047's cap goes unmeasured.
- C: one hand-made temple, the same in every world. Simplest to make well, but every
  world's temple is the same.

*Decided (2026-12-31):* A, as recommended.

### D4. How it is made

The floor's generator (design 0011) lays a path of rooms from the top row to the
bottom, picks for each room a template whose tiles join the way in to the way out, and
searches the whole floor to prove the stairs can be reached. Its grid (4 × 4), its rooms
(`rooms.lua`) and its direction (down) are fixed in `floor.lua`.

- **A (recommended): the floor's generator, given a shape.** `floor.layout` takes the
  grid, the set of rooms and the direction of the path, from the kind of place. The
  temple is 3 rooms across and 8 up, 480 × 768 cells in rooms of 160 × 96, in a world of
  8 × 12 chunks with a margin of rock. Its path runs from a room of the bottom row to
  one of the top. Its rooms are a set of their own, `temple_rooms.lua`, whose climbs are
  steps of one tile and platforms, the moves the search already knows; the same search
  proves the shrine can be reached from the foot. The dungeon's floors are made as
  before, by the same code with their own shape.
- B: herringbone Wang tiles, a generator of its own. Less grid-like, but a set of
  pieces to make and its own proof of a way through.
- C: a generator of its own for the temple, written for its shape. Freedom to shape it,
  at the cost of a second generator to keep, and to prove.

*Decided (2026-12-31):* A, as recommended.

### D5. What is at the top

- **A (recommended): a shrine, where the adventurer chooses one of three blessings.**
  Each lasts the adventurer's life: fire doesn't harm them; poison doesn't harm them;
  they see further in the dark. The three are those the game can give with what it has
  (design 0009's stains, design 0020's darkvision); more come with more kinds of harm.
  The deed goes in the history, worth 150 in the honours (0051, D2). The run goes on: it
  is the risk for a reward the roadmap asks of places, tried on one.
- B: an amulet, as a dungeon's: carried out, it wins. The same reward as a dungeon's,
  and another place that ends a run.
- C: gold and items, as a floor's. Nothing a dungeon doesn't give, so no reason for the
  climb.

*Decided (2026-12-31):* A, as recommended.

### D6. What makes it dangerous

- **A (recommended): snow and ice, and the monsters there are.** Two new materials:
  snow, a powder that piles and slides, and melts to water by fire; ice, a solid that
  melts to water by fire. The flank is snow over rock, with ice on its ledges; the
  temple's halls are stone, with snow blown in. The monsters are those of a dungeon's
  floor of depth 2, at its rooms' marks. A torch, or a potion of oil set alight, melts a
  way through, and the melt runs down onto whoever is below.
- B: the climb alone, and the monsters. Nothing new to make, and nothing new to play.
- C: new monster kinds, guardians of the temple. A creature of the temple's own is the
  natural next step, but a monster balanced against a reward needs the roadmap's
  design of risk and reward.

*Decided (2026-12-31):* A′: A, with snow that settles. The maintainer: snow shouldn't
slide much. It is loose when it falls, then holds once it has sat still a little while,
as snow compacts; and it sticks to other snow a little more than to other things, so
that it can overhang. The engine's powders have a friction (design 0034, D4), a chance a
tick to hold, but a grain that holds stays awake and slides later; nothing makes a grain
hold for good, or hold beside its own kind with nothing under it. So the game makes it
from what the engine has, and measures it:

- **Loose snow** is a powder that falls and piles, with some friction.
- **Packed snow** is a solid of the same look. Loose snow beside packed snow, stone or
  ice becomes packed snow, by a reaction with a small chance a tick. A pile packs from
  the ground up, over a few seconds, as each layer lies beside the one packed below it;
  snow that lands on packed snow, or against it, sticks there, and so overhangs grow out
  from a packed edge.
- Both melt to water beside fire or embers.

Grains falling past packed snow may stick to it in the air, as snow plastered on a
wall; the chance is chosen so that it is rare. If the reactions don't look right, a
powder that settles and holds beside its own kind is an engine change, for a design of
its own (it would touch the cell's data, design 0003).

### D7. How it lasts

- **A (recommended): kept as any place, and its shrine blesses each adventurer once.**
  The temple is written when left, as places are (0049), as `temple 1`. Each blessing
  given is recorded in the index's summary of the temple, `index.temples[1] = { blessed =
  { [run] = true } }`, so an adventurer who comes back is not blessed again, and the next
  one may be. The temple has no threat, troubles or jobs: the day's step leaves it alone.
- B: blessed once in the world's life: the first to climb takes it. A reward that is
  gone after one adventurer leaves a place with nothing in it.
- C: made again for each adventurer. A fresh climb each time, but the world forgets what
  happened there, against 0047's D6.

*Decided (2026-12-31):* A, as recommended.

## Design

As decided: as recommended, with D6's settling snow. All of it is the roguelike's Lua, except two materials.

**On the map** (D2): `map.make` places one temple, `{ kind = "temple", x, y, number = 1,
name }`, on a snow or hills tile with a mountain beside it, at least 24 tiles from each
dungeon, before the camps; drawn in a new tile material, `map temple`. A world without
one gets it when opened (`map.settle`), where a tile fits. E on its tile enters it.

**The place** (D3, D4): `game.at = "temple 1"`, in a world of 8 × 12 chunks.
`floor.layout(seed, shape)` takes `shape = { across, down, rooms, up }`, the dungeon's
`{ 4, 4, rooms, false }` and the temple's `{ 3, 8, temple_rooms, true }`. With `up`,
the path starts in the bottom row and ends in the top, the start is where the first
room is stood in, and the shrine is in the last room in place of the stairs. The foot
is open to the sky, in daylight; the halls are dark, lit by braziers. The way out is an archway at the foot, as a dungeon's first level has.

**The shrine** (D5): standing at it, E opens a `ui` window of the three blessings; one
chosen is `game.blessing`, read by the stains (no harm from burning, or from poison) and
by the sight (darkvision). History: `{ kind = "blessed", worth = 150, text = "<name>
climbed to the temple and was blessed: <blessing>." }`.

**Snow and ice** (D6): in the game's `materials.cpp`. Snow: a powder, white, light,
with some friction. Packed snow: a solid of the same colours; loose snow beside packed
snow, stone or ice becomes it, by a reaction of small probability. Ice: a solid, pale
blue. All three become water beside fire or embers. The reactions' chances are tuned
by looking, through Sonde, and measured against the tick in the implementation.

**What is kept** (D7): the place's file, and `index.temples[n].blessed`.

**Measured in the implementation:** the tick and memory of the temple's 8 × 12 chunks,
against the dungeon floor's 10 × 6, in the optimised build.

## Implementation notes

All in "Implement design 0052: the mountaintop temple" (2026-12-31).

- **The climb is by levitation.** As D4 was written, its climbs were steps and platforms.
  Implementing it showed that a climb of single steps can't turn back, so a place can't
  be climbed higher than it is wide, and design 0053 gave the player a limited
  levitation, and the search a rise. The temple's search rises 8 tiles. Its rooms,
  `temple_rooms.lua`, are left through the top from a ledge no more than 4 tiles under
  the hole, and entered through the bottom onto a tile no more than 4 tiles above it,
  so that a rise between rooms never needs more than the 8. A test checks that between
  them they join every way the path can go.
- **`floor.layout(seed, depth, shape)`** takes the shape as a third argument, and the
  dungeon's is `floor.dungeon`, the default. A shape is `{ across, down, rooms, up,
  rise, shops }`: D4's four, the search's rise, and whether a floor may have a shop.
  The dungeon's floors are as they were. Their draws are taken in the same order, and
  600 layouts, 120 seeds at 5 depths each, came out the same before and after, with
  their shops and safe places.
- **A floor whose path goes up is checked both ways.** `floor.check` also asks that the
  start be reached from every tile, since the temple is left the way the player came.
  Its path starts at the first room's left or right exit, at the foot, rather than where
  a fall from its top would land.
- **The foot is the bottom row of rooms,** drawn as the mountain's flank: rock with 3
  cells of loose snow on it, ice for platforms, no back wall, and the sky and mountains
  behind. The light follows the player. Below the flank's top the ambient is daylight
  and out of view is dimmed; above it, in the halls, it is dark and remembered.
- **The temple's place on the map is chosen when the map is settled,** after the camps
  rather than before them, by a random of its own. So the map's other draws are as they
  were, and a world made before the temple gets the same one when opened. It is drawn in
  purple, `map temple`, each time the map is shown, since a world made before has the
  tile only in memory. 35 of 40 maps made from seeds 7919 to 316760 had one; the other
  5 had no tile that fits, and have none.
- **The shrine's window** opens with E at the shrine. Its buttons ask through
  `keep.shrine_asked`, as the guild's board does. The blessing is `game.blessing`.
  - Fire or poison: `stains.update` takes a third argument and skips that stain's harm.
  - Darkvision: 36 cells more, as a potion's 48 is for a minute.
- **The halls' light is braziers,** a mark `b` in the rooms, one at most a room, and
  none outdoors on the flank. `quick_temple()` goes straight to the temple, as
  `quick_start()` goes to a dungeon, for tests and agents.
- **Snow, measured.**
  - Loose snow is a powder of density 0.4 and friction 0.5.
  - It packs beside packed snow, stone or ice with a chance of 0.004 a tick. On the
    flank, 1,416 cells of loose snow were 66 after 630 ticks, the rest packed.
  - Snow, packed snow and ice become water beside fire (0.2), embers or coals (0.1),
    and a torch's pitch (0.05).
- **Measured** in the optimised build with Sonde (`build/measure`, Release) on an Apple
  M2 Max, 600 ticks stepped through Sonde, less the 0.18 s of six bare calls:
  - a dungeon floor of 10 × 6 chunks: 0.67 ms a tick; the process at 162 MB;
  - the temple, 8 × 12 chunks, with 21 braziers: about 3.0 ms a tick at its foot and 2.8
    at its shrine, of which the light is 2.3 to 2.6 ms; the process at 177 to 201 MB,
    after the dungeon and an earlier temple.
  - The light is most of it, and the braziers most of the light: about 0.075 ms each,
    wherever the player is. With no coals, the light was 0.9 ms. The engine spreads
    every glow in the world each tick, also out of view: a rough edge, in
    `docs/rough-edges.md`.

## Alternatives considered

- **A temple as a settlement's building,** a door off a street. Nothing to climb, and
  nothing on the map's snow.
- **Ladders or ropes to climb,** as Spelunky's. They are a change to the player's
  movement (design 0008), for a design of its own; steps and platforms do here.

## Open questions

- The lost city in the jungle: its own design, with herringbone tiles or a maze, and
  perhaps a key found elsewhere, as Terraria's temple has.
- A temple as a kind of structure, set in an environment that changes it: on a
  mountaintop, in a jungle, in a volcano, a city buried underground. The maintainer's
  idea, raised after this was accepted. D4's generator already separates the structure
  (its rooms) from the place's shape; the setting (the materials of its flank and halls,
  its light, its monsters) would be a second part a temple is made from. The
  implementation keeps the mountain's part in one table, so that a later design can
  make it one setting of several.
- A necromancer's tower that spreads blight to the regions near it: the maintainer's
  idea for a later kind of place. Unlike the temple, it would act on the world, through
  the day's step (design 0050), as a dungeon's threat does.
- Guardians of the temple, and a key or a boss, once the roadmap's risk and reward has
  a design.
- More blessings, as more kinds of harm and help come.
- Whether a dungeon's floors should use their own sets of rooms by depth, now the
  generator takes a set.

## References

- `examples/roguelike/scripts/floor.lua`, `rooms.lua`: the floor's generator and rooms.
- `examples/roguelike/scripts/map.lua`: the map's places.
- `examples/roguelike/scripts/main.lua`: entering and leaving places.
- `examples/roguelike/scripts/stains.lua`: the harm a blessing takes away.
- `examples/roguelike/materials.cpp`: the game's materials.
