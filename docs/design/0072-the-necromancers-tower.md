# 0072: The necromancer's tower

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2027-01-01 |
| **Updated** | 2027-01-01 |
| **Implemented in** | "Implement design 0072: the necromancer's tower" (2027-01-01) |
| **Related** | [0047](0047-a-world-to-explore.md) (the requirements: this is the last kind of place its step 5 names), [0050](0050-settlements.md) (the day's step, safety, trade and jobs), [0051](0051-history-and-the-dead.md) (deeds, and the bone of the dead), [0052](0052-the-mountaintop-temple.md) (a place climbed; its open question on the tower), [0053](0053-levitation.md) (the climb's reach), [0054](0054-risk-reward-and-retiring.md) (risk, reward and deeds), [0057](0057-magic.md) (casters, runes, and its open question on the tower), [0071](0071-the-lost-city-in-the-jungle.md) (places as a structure in a setting), [0013](0013-monsters.md) and [0017](0017-minds-goals-and-plans.md) (monster kinds and their minds) |

## Summary

Design 0047 settled that the world has more kinds of place, "one at a time: a mountaintop
temple, a lost city in a jungle, and a necromancer's tower that spreads blight to the
land and settlements near it" (the maintainer's idea, 2026-12-31). The temple and the
city are in. This is the third, and the first place that acts on the world while the
player is away. All of it is the roguelike's Lua, with two map materials, two figures
and a backdrop, through the engine's public API.

- **One tower a world,** on marsh or forest, a few days from a settlement (D1).
- It is **a tower climbed,** as the temple is: 2 rooms across and 10 up, the tallest
  place yet (D2).
- It is **a new setting,** the blighted marsh, drawn by `place.draw` (D3).
- Its holders are **the dead:** skeletons, and the necromancer at the top, who raises
  more from the bone that lies about (D4).
- **Its blight spreads across the map,** a tile's edge at a time, each day the
  necromancer lives, after a grace that ends when an adventurer is renowned enough or
  the world is old enough (D5).
- **A blighted settlement suffers** through the rules it already has: its safety falls,
  its neighbours stop trading with it, and its guild posts a job to lift the blight (D6).
- **Slaying the necromancer lifts the blight,** which recedes over the following days;
  it is a deed, and the top of the tower holds a rune (D7).

## Motivation

A world's dangers now keep to their places. A dungeon's threat grows each day and costs
the settlements near it safety (design 0050, D5), but nothing on the map shows it, and
the temple and the city stand still while the player is away (designs 0052 and 0071,
D7). The maintainer's tower is a danger the player can see spreading, and a reason to
go somewhere other than where a job sends them.

Design 0052 left it as an open question: unlike the temple, the tower would act on the
world, "through the day's step (design 0050), as a dungeon's threat does". Design 0057
left another: which runes the tower teaches, and whether its blight is a spell.

Measured on the 40 maps designs 0052 and 0071 used (seeds 7919 × 1 to 40), with a
LuaJIT script over `map.make`:

- A marsh or forest tile 8 to 16 tiles from the nearest settlement, and at least 24
  from each dungeon, the temple and the city, is on every map: 2 to 86 such tiles,
  median 18. Marsh alone fits 36 maps of 40, and forest alone 38.
- On 39 of the 40 there is such a tile from which land the blight can spread over (not
  water or mountain) joins a settlement within 16 tiles.

Goals:

- A place whose danger reaches past its walls, shown on the map, and felt in the
  settlements the player knows.
- A reason to go now rather than later: the longer the necromancer lives, the more it
  costs.
- The tallest place yet, near design 0047's cap of 16 chunks in height.

Non-goals:

- Blight as a spell, or new magic: the tower teaches a rune as the other places do (D7).
- Settlements lost for good: a blighted settlement suffers, but keeps its people, shop
  and guild (D6, B).
- The necromancer's return, or a phylactery to destroy first (D7, C).
- Blight inside the dungeons, the temple or the city.
- A history made before play (the roadmap's "Later"): the tower is placed by a rule of
  the map's, as the city is.

## Prior art

- **Terraria's biome spread** ([Terraria wiki: Biome
  spread](https://terraria.wiki.gg/wiki/Biome_spread)): the Corruption, the Crimson and
  the Hallow are the only biomes that spread, converting pure blocks near their own,
  from the world's making. A tile is updated at random, on the surface about once every
  140 seconds; in Hardmode a spreading tile converts pure tiles within 3 tiles of it,
  and defeating a boss (Plantera) halves the speed. Sunflowers, gaps of air or of
  blocks that don't convert, and Chlorophyte stop it. *Used* for D5: spread from blighted
  tiles to clean ones beside them, at random, at a rate tuned in one place, stopped by
  land it can't take. *Not used:* its speed changing with the game's stage.
- **Terraria's Clentaminator** ([Terraria wiki:
  Clentaminator](https://terraria.wiki.gg/wiki/Clentaminator)): a tool that sprays a
  solution 60 tiles, through blocks, the fastest way to undo spread; nothing on the
  page says spread undoes itself. *Not suitable* for D7: a tool that undoes blight
  makes the necromancer optional; here slaying him is what undoes it.
- **The Eden growth model** ([Wikipedia: Eden growth
  model](https://en.wikipedia.org/wiki/Eden_growth_model)): a cluster grown by adding
  cells at random on its boundary, a model of biological growth from 1961. *Not used as
  such* for D5: simulated on the 40 maps, with each blighted tile trying one neighbour
  a day, the blight grows too slowly to matter (D5, C), because the tiles inside waste
  their tries. The frontier rule of D5 is the same idea counted from the clean side.
- **Dwarf Fortress's necromancers and their towers**
  ([DF2014:Necromancer](https://dwarffortresswiki.org/index.php/DF2014:Necromancer)):
  the model the maintainer's idea and the roadmap's history-before-play point to. *Not
  checked:* the wiki refused each of three tries on 2027-01-01 (HTTP 429), and this
  document takes nothing from memory of it. To read before D4 and D5 are settled, if the
  wiki answers.
- **Warcraft III's blight**, the ground the Undead build on: *not checked.* The Warcraft
  wiki's page is a disambiguation with nothing on it, Wowpedia refused (HTTP 402),
  Liquipedia refused (HTTP 403), and Blizzard's old guide at classic.battle.net no
  longer resolves.
- **The dungeon's threat** (design 0050, D5): a number that grows each day and costs
  the settlements near it safety, which starts troubles and stops trade. *Used* for D6:
  blight acts through the same safety and trade, so the troubles, jobs and news that
  follow are the ones the game has.
- **The temple's climb** (design 0052, D3 and D4): the floor's generator with a path
  that goes up, and a rise the guild's levitation reaches. *Used* for D2.
- **The lost city's structure and setting** (design 0071, D4): `place.draw(layout,
  setting)`. *Used* for D3: the tower is a third setting.

## Decisions

### D1. Where the tower is on the map

- **A (recommended): one a world, on a marsh or forest tile 8 to 16 tiles from the
  nearest settlement, at least 24 from each dungeon, the temple and the city, and
  reached from the settlements on foot; a tile from which the blight can reach a
  settlement over land, within 16 tiles, is taken first.** Placed as the temple and the
  city are, when the map is settled, by a random of its own (`random.mixed`, key
  `0x72001`), so the map's other draws are as they were and a world made before gets
  the same tower when opened. Measured: every one of the 40 maps has such a tile, and
  39 have one whose blight can reach a settlement. Near enough that its blight matters
  (D5); far enough that it doesn't start at a settlement's door.
- B: at least 24 tiles from every settlement, as far as from the dungeons. The blight
  would seldom reach one (D5's cap is 16), and would be only a mark on the map.
- C: one in each large marsh. More to find, but each is the same tower with another
  seed, and two blights at once are harder to tune.

*Decided (2027-01-01):* A, as recommended.

### D2. What the place is

- **A (recommended): a tower climbed from its foot, as the temple is: 2 rooms across and
  10 up, of a set of the tower's own rooms, with the floor's generator and the path
  `"up"`; the necromancer's room at the top.** 320 cells of rooms with rock to their
  right, and 960 cells up: 6 × 15 chunks, within design 0047's cap of 24 × 16, and the
  tallest place yet. Narrower than the temple (3 rooms across), so it reads as a tower.
  Its rise is the temple's, 8 tiles, which the guild's levitation reaches (design 0053,
  D6). The generator, the path and the checks are the temple's; the rooms are new.
- B: crypts under the tower, going down: the path `"down"`, as a dungeon's floor. As
  little new; but it is another dungeon, and the tower is the thing the map shows.
- C: a tower and its crypt, two places, up then down. More to explore; twice the work,
  and a way between places that no place has yet.

*Decided (2027-01-01):* A, as recommended.

### D3. What the tower is made of

- **A (recommended): a setting of its own, the blighted marsh, drawn by `place.draw`:
  outdoors, a row of rooms at the foot, of dead marsh, grey ground and still pools;
  indoors, dark stone and brick, lit by few braziers; heaps of bone in its rooms, from
  marks `o` in the rooms' templates; and a backdrop of a dead marsh, made by
  `tools/make_backdrops.py`.** No new material: bone is design 0051's, the ground and
  walls are stone and brick in darker colours by the setting's tiles, and the pools are
  water. The bone is what the necromancer raises from (D4).
- B: the mountain's or the jungle's setting, recoloured. Less work; but a setting is
  what makes a place look like itself.
- C: a new material for the blighted ground, one that spreads in the grid, as the
  blight does on the map. A blight the player sees creep; but spreading terrain is a
  reaction to tune and to bound, inside a place nobody stays in long.

*Decided (2027-01-01):* A, as recommended.

### D4. Who holds the tower

- **A (recommended): the dead. Skeletons, a new kind: made of bone, so a slain one
  shatters into bone; slow, steady, awake (they don't sleep), seeing in the dark,
  untouched by poison. And the necromancer at the top: a caster, as the goblin shaman
  is (design 0057, D9), with a new action, raise: with mana enough, and 40 cells of bone
  within sight, it turns them to air and makes a skeleton there; at most 6 of its
  raised walk at once.** Two new figures (a skeleton and a robed necromancer) and one
  new action. The bone in the rooms, and every skeleton slain near him, is what he
  raises from, so a fight at the top is a race, and acid that eats bone (a new
  reaction) or keeping a skeleton's bone from him are choices the player has.
- B: goblins, shamans and slimes, as the city has, and the necromancer alone as the
  new kind. Less work; but a necromancer's tower held by goblins is not one.
- C: zombies as well, of flesh, whose bite poisons. More to meet; a third figure and a
  stain to tune, for a place that already has its two.

*Decided (2027-01-01):* A, as recommended.

### D5. How the blight spreads on the map

- **A (recommended): from the tower's tile, each day the necromancer lives, every clean
  tile of land beside a blighted one (not water or mountain), within 16 tiles of the
  tower, turns blighted with a chance of 0.3; judged on the day's start, so the order
  of tiles doesn't matter.** Kept in the world's index, `index.tower.blight`, as the
  day each tile was blighted; the map's file stays as it was written (design 0049, D4).
  Drawn over the tile's land in a colour of its own when the map is shown. Stepped in
  the day's step, after the dungeons and before the settlements, by `random.mixed(seed,
  day)`, so a day's step is the same however the days are caught up. Simulated on the
  40 maps, with the tower placed by D1: a settlement is blighted on 38 of the 40 within
  60 days, first on day 13, 23 and 55 (least, median, most); the blight covers 91 to
  366 tiles by day 30, and no more than 3 settlements by day 60. 0.3 and 16 are
  `days.rules`, to tune.
- B: a disc whose radius grows by one tile every 2 days, up to 16. As predictable as a
  clock, and it reaches a settlement on all 40 maps (day 16 to 32); but it counts
  distance as the crow flies, crossing sea and mountain, and its edge is a diamond.
- C: Eden's growth, each blighted tile trying one neighbour a day with a chance. Its
  edge is ragged; but it is slow: with a chance of 0.25 a settlement is reached on 3
  maps of 40 in 60 days.
- D: no blight on the map; a threat number, as a dungeon's. The least work; but nothing
  the player sees, which is the point of the tower.

*Decided (2027-01-01):* A′: A, after a grace period in which the blight doesn't spread,
so a player has time to prepare, and preparing doesn't leave a spread that can't be
beaten. The grace ends when the adventurer's reputation (design 0054, D6) reaches a
level, or when a number of days have passed since the world was made, whichever comes
first; once ended it stays ended, so a later adventurer in the same world has a shorter
grace, or none. The blight then spreads from the tower's tile alone, as if from day 0:
the days of grace are not caught up. The maintainer's change. The levels chosen are in
the Design: reputation 300, the title "a veteran", and 30 days.

### D6. What the blight does to a settlement

- **A (recommended): a settlement on a blighted tile loses 1 more safety each day, and
  its neighbours don't trade with it, as with a settlement of safety 3 or less; the
  rest follows from the rules design 0050 has, troubles starting and filling faster as
  its safety falls. The day it is blighted, its news says so, and the first time any
  settlement is blighted, its guild posts a job, "Lift the blight: slay the
  necromancer", for 200 gold, with no deadline. Entered, its street's light is greyer.**
  Nothing new in the settlement's summary but the news, the job and the look.
- B: its people flee: after 10 days blighted, the settlement is empty, its shop and
  guild shut, until the blight lifts. Stark; but it can shut the guild an adventurer
  retires at (design 0054), and empties a settlement the player may call home.
- C: its news only. Nothing to lose; so nothing for the player to hurry for.

*Decided (2027-01-01):* A, as recommended.

### D7. The top of the tower, and what slaying the necromancer does

- **A (recommended): the necromancer's room at the top holds a tablet, as the temple and
  the city have, teaching a rune the world's other places don't (`magic.place_rune`,
  key 401, avoiding the others'), and the necromancer carries a scroll of a spell he
  casts. Slain, he is gone for this world: the blight stops spreading, and from the next
  day it recedes, each blighted tile beside a clean one clearing with a chance of 0.6 a
  day, so it takes about half as long to go as it took to come. Slaying him is a deed
  worth 150, as the temple's and the city's hearts are, "lifted the blight of the
  necromancer's tower"; and the guild's job, if it was posted, pays. The tower is kept,
  as any place: its tablet teaches every adventurer, and it stands empty once he is
  gone.** A settlement healed recovers its safety by the ordinary rule, one a day.
- B: the blight lifts at once, the day he dies. A reward seen at once on the map; but
  the world doesn't heal that fast, and the settlements' troubles, already open, don't
  either.
- C: he returns, unless his phylactery, hidden in another place, is broken first. A
  journey across places; but it ties the tower to another place being won, as design
  0071 turned down for the city's key (D6, C), and the game has no lock and key yet.

*Decided (2027-01-01):* A, as recommended.

## Design

The recommendations, as one whole.

### On the map

`map.settle` places the tower after the city: `place_tower(t)` finds, in a random order
of marsh and forest tiles drawn by `random.mixed(t.seed, 0x72001)`, the first that is
reached from the settlements on foot, has no place on it, is at least 24 tiles from
each dungeon, the temple and the city, and is 8 to 16 tiles from the nearest
settlement; it takes the first such tile from which land the blight spreads over
joins a settlement within 16 tiles, and otherwise the first that fits the rest. The
place is `{ kind = "tower", x, y, number = 1, name = "the necromancer's tower" }`, drawn
in the map material "map tower". A world made before this gets its tower when opened,
as it got the city.

### The blight

The world's index gains `tower = { blight = { [tile] = day }, woke = day or nil, slain =
day or nil }`, made when the world is made or opened.

The blight starts with a grace (D5, A′). `woke` is nil until the first day's step at
which either the adventurer's reputation is at least `days.rules.blight_renown` (300,
the title "a veteran") or the day is at least `days.rules.blight_grace` (30) days after
the world was made (its clock starts on day 0). That day's step sets `woke`, blights
the tower's own tile, and tells the nearest settlement's news "Something stirs in the
necromancer's tower." `woke` is never unset: a later adventurer in the world finds the
blight already spreading, or the grace nearer its end. Slaying the necromancer during
the grace sets `slain`, and the blight never starts.

Each day's step (`days.lua`), after the dungeons and before the settlements:

- while `woke` is set and `slain` is nil, every clean tile within 16 tiles of the tower (by steps across
  and down), not water or mountain, with a blighted neighbour, turns blighted with
  chance `days.rules.blight_spread` (0.3);
- once `slain`, every blighted tile with a clean neighbour, or the tower's own, clears
  with chance `days.rules.blight_clear` (0.6);

each judged on the day's start, by `random.mixed(index.seed, 0x72100 + day)`. The
reputation is read when the day's step runs: the day's step is caught up when the
player arrives somewhere (design 0050), and the adventurer's deeds are counted once a
guild records them (design 0054, D7), so the grace ends at the first day's step after a
guild records the deed that carries them past 300. The tiles
that turn or clear in a day are listed, so the history can say when a settlement was
blighted or healed.

`show_map` draws each blighted tile in "map blight", over its land, and redraws a
cleared one as its land, as it draws the temple and the city on a map made before them.
A blighted road is drawn as a road. A step onto blight costs what the land does.

### Settlements

A settlement is blighted when its tile is. In `step_settlement`, a blighted settlement's
safety falls by one more a day, and a blighted neighbour counts as unsafe for trade.
The day a settlement is blighted, its news says "The blight has reached <name>.", and
the day it clears, "The blight has left <name>.". The first blighted settlement's
guild posts a job of the new kind `"lift"`, with the reward 200 and no `due`, so it
never lapses; slaying the necromancer marks it done. A blighted settlement is drawn
with its light greyer.

### The tower

`tower.lua`, as `temple.lua` and `city.lua` are:

- `tower.shape = { across = 2, down = 10, rooms = tower_rooms, path = "up", rise = 8 }`;
  `tower.chunks = { x = 6, y = 15 }`; its own stream for the layout.
- `tower_rooms.lua`: the rooms, with marks for items, monsters, bone (`o`) and braziers;
  and the top room, with the necromancer's mark and the tablet's.
- `place.settings.blight`: outdoors, one row at the bottom, of dark stone ground and
  still water; indoors, dark stone and brick; bone heaps at the `o` marks; few braziers.
  The backdrop `backdrops/blight.png`, made by `tools/make_backdrops.py`.
- Its threat is the temple's, for the items placed; its monsters are skeletons (D4).

### The dead

- **Skeleton** (`monsters.kinds.skeleton`): material bone, 6 × 14; health 20, harm 6,
  slow (max speed 35), sight 140 with darkvision 140; doesn't sleep, doesn't flee;
  ignores poison. Its figure, `figures/skeleton.lua`.
- **Necromancer** (`monsters.kinds.necromancer`): health 60, a caster with a tome of a
  bolt of acid and a burst of stone, mana as a shaman's; actions chase, cast, raise,
  flee and wander. Its figure, `figures/necromancer.lua`: robed, as a person's is.
- **Raise** (a new action in `creatures.lua`): needs mana of 30 and 40 cells of bone
  within 48 cells that it sees (`world.count`); turns those cells to air and spawns a
  skeleton where they were, at most 6 of its own alive.
- Acid eats bone, as it eats vines (a new reaction, chance 0.04), so a heap can be
  taken from him.

### The top, the deed, and keeping

The top room holds the tablet (`magic.place_rune(seed, 401, taught_elsewhere())`) and
the necromancer, asleep until the player is in the room. His death, through
`creatures.on_die`, sets `index.tower.slain`, records the deed (history kind `"lifted"`,
worth 150, once per world), and marks the `"lift"` job done if there is one. The tower
is kept as any place; re-entered, it holds what was left, and no necromancer.

### Starting there

`quick_tower()` and `--start tower`, as for the other places.

## Alternatives considered

- **Blight as a reaction in the grid, everywhere.** A blighted material spreading cell
  by cell in every place: a blight the player sees creep in the settlement's street.
  But the map is the world's one view of everywhere, and the places are drawn only when
  entered; the blight on a place's cells would be a second rule to keep in step with
  the map's.
- **A settlement that falls.** Design 0050's rules never empty a settlement: its stores
  stop at one ("a settlement scrapes by"). A settlement the blight empties would be the
  first, with its guild, shop and the adventurers who call it home to deal with (D6,
  B).

## Open questions

- What Dwarf Fortress's necromancers do, once its wiki answers: whether it changes D4
  or D5.
- Whether a blighted tile should cost more to step on, or hide what is on it.
- Whether the grace's two levels, 300 and 30 days, are right: to judge in play. A
  world's first adventurer reaching 300 takes a won dungeon of threat 3, or two hearts
  of places.
- Whether the dead adventurers of the world's history (design 0051) rise in the tower,
  named: "the bones of Ada, once an adventurer".
- Whether the blight reaches a dungeon, and what it would do there.

## Implementation notes

All in "Implement design 0072: the necromancer's tower" (2027-01-01).

- **The necromancer's tome is a bolt of acid and a bolt of fire,** not the Design's bolt
  of acid and burst of stone. The scroll he carries (D7) is to be of a spell he casts, and
  fire is the one of his two that a scroll can hold. His figure wears a new cloth
  material, `robe`.
- **The walls are stone and brick as they are,** not in darker colours: the grey-violet
  light of the foot, and the dark above it, were enough. No new terrain material was
  needed, as D3 said.
- **Raising takes only loose bone.** `world.count` and `world.material_at` read the cells
  of bodies too, and a skeleton's body is bone, so at first he counted, and took from,
  the skeletons he had raised. A cell now counts only if `world.body_at` is 0 there, and
  the count takes off the cells of the skeletons near: a rough edge of Mote's, recorded.
  A raising takes all 40 cells or none, and after one that falls short he waits two
  seconds before trying again, so his mind doesn't choose a raise that can't be done
  every tick.
- **The blight is redrawn on the map when the day turns** while the party travels, and
  when the map is shown; each tile it can reach is drawn blighted or as its land. The
  tower's own tile recedes as any other does: no special case.
- **The tablet's others include the city's key,** 300 and its number, as the Design's
  401 avoids it; before, the temple's and the dungeons' were all a place's tablet left
  out.
- **Measured** in the release build, 600 ticks each, with the Sonde session agreeing a
  quiet window: the dungeon's first level 0.76–0.79 ms a tick; the tower's foot 1.12–1.14
  ms; its middle 2.04 ms; its top, with the necromancer awake and fighting, 1.70 ms.
  173 MB resident at most.

## References

- `examples/roguelike/scripts/map.lua`: `map.settle`, `place_temple`, `place_city`,
  `draw_tile`.
- `examples/roguelike/scripts/days.lua`: the day's step, `days.rules`.
- `examples/roguelike/scripts/settlement.lua`, `guild.lua`: settlements' summaries and
  jobs.
- `examples/roguelike/scripts/temple.lua`, `city.lua`, `place.lua`, `floor.lua`: places,
  settings and the generator.
- `examples/roguelike/scripts/monsters.lua`, `creatures.lua`: kinds and actions.
- `examples/roguelike/scripts/magic.lua`: `place_rune`.
- `examples/roguelike/materials.cpp`: bone, and the map's materials.
