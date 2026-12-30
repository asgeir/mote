# 0050: Settlements

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-30 |
| **Updated** | 2026-12-30 |
| **Implemented in** | "Implement design 0050: settlements" (2026-12-30) |
| **Related** | [0047](0047-a-world-to-explore.md) (the requirements: this is its step 3, and its D8 on goals that go on), [0049](0049-the-world-map-and-travel.md) (the map, the camps, the clock and the world's folder), [0018](0018-people-in-the-dungeon.md) (people: the shopkeeper and the lost adventurer), [0017](0017-minds-goals-and-plans.md) (minds), [0011](0011-the-dungeon-floor.md) (floors made from rooms) |

## Summary

Design 0047 settled that a world's settlements go on pursuing their goals while the
player is away, on a small summary stepped by the world's clock, and that those goals
give the world its news and an adventurers' guild its board of jobs (D8). Design 0049
gave the world its map, its clock and its folder, with camps to start from and dungeons
to enter. This is step 3 (0047, D9): settlements, their people, their goals, and the
guild's board. All of it is the roguelike's Lua, through the engine's public API; it
changes no engine API unless a decision below says so.

- **The camps become settlements:** places of their own, entered from their tile as a
  dungeon is, made from the world's seed: a street of buildings with a guild hall and a
  shop (D1, D2). A new adventurer starts in one.
- Each settlement, and each dungeon, has **a summary** in the world's index: a few
  numbers and some **clocks** of troubles, in the manner of Blades in the Dark (D3).
- **Once a game day** of the world's clock, the summaries are stepped by rules: a
  dungeon's threat grows, a settlement near it suffers, trade on the roads helps, and a
  trouble's clock fills (D4, D5).
- A trouble becomes **a job on the guild's board**: rescue someone, recover something,
  clear a floor. Doing it pays, and sets the trouble back (D6, D7).
- On entering a settlement, its people and board are **made to agree with its
  summary** (D8). Its people are design 0018's, with a guildmaster and villagers (D9).
- What happened is kept as **news**, a few lines a settlement, read at its board (D10).

## Motivation

Design 0049's world has a clock, but nothing happens on it. Days pass on the map, and
the dungeons wait as they were left. The camps are a choice at the start and a tile on
the map, nothing more. A player has no reason to travel but the dungeons' amulets, and
no reason to come back to a place they have left.

Design 0047 (D8) asked for a world that goes on without the player: a village needing
its well cleared, a bandit camp raiding a road, a lich gathering followers. Its
mechanism was settled there: a summary of each place with goals, in the index, stepped
at intervals of the clock without loading the place; what a step decides becomes the
world's; and when the player enters a place, the scripts make its cells agree. This
design fills that in.

### Goals

- Settlements the player can enter, with people to talk to, a shop, and a guild.
- Summaries of settlements and dungeons that change by day, by rules, whether or not
  the player is there, and that are cheap to step for every place in a world.
- Jobs that come from those summaries, that the player takes, does in a dungeon or on
  the map, and is paid for, and that change the summaries back.
- A world that is different after a few days away: a job gone, a new one, a settlement
  poorer or safer, and news that says why.

### Non-goals

- The world's history and what a dead adventurer leaves behind: step 4. The news here
  is a few recent lines a settlement, not a history.
- Encounters on the map (0049, D6). The threat that D5 gives a dungeon is where raids
  on a road could later come from.
- Changing a settlement's cells to show what happened: a burnt house, a new palisade.
  D8 keeps to its people and its board; the cells are an open question.
- Settlements that grow, move or are founded. The settlements are the map's, made with
  it.
- A game's own interface. The board and the jobs use the `ui` table.
- Pathfinding. Villagers in a settlement walk as design 0018's people do.

## Prior art

- **Blades in the Dark**, its [progress clocks](https://bladesinthedark.com/progress-clocks)
  and [faction game](https://bladesinthedark.com/faction-game): an obstacle or a
  faction's long-term goal is a clock of 4, 6 or 8 segments, ticked by what happens,
  "whether the players intended it or not"; clocks may race or pull against each other.
  Factions act when the players have downtime, not on a fixed schedule. *Used* for D3
  and D5: a trouble is a clock of a few segments, ticked by a day's step and set back
  by a job done. Not used: its tiers and status, which are for a table of players.
- **RimWorld's quests** ([RimWorld wiki: Quests](https://rimworldwiki.com/wiki/Quests)):
  offered mostly by factions, about one every ten days in the base game, each with a
  time to accept and a time to do it, failed if not done in time or if the giver turns
  hostile, and scaled by the colony's strength. Read partly second hand: the later
  sections came as a summary. *Used* for D6: a job has a deadline in days, and lapses.
  Not used: scaling by the player's strength; a job's difficulty here is its dungeon's
  and its floor's.
- **Caves of Qud's villages** ([wiki: Village](https://wiki.cavesofqud.com/wiki/Village),
  [wiki: Village Quest](https://wiki.cavesofqud.com/wiki/Village_Quest)): a generated
  village has a mayor, a tinker, an apothecary, a warden and a merchant, a quest-giver
  with a generated quest (recover a lost item, use an item, a shrine, a pilgrimage, find
  a place), and a couple of generated history events. The quest pays reputation and a
  choice of one of three rewards. The wiki says nothing of villages changing over time.
  Both pages are stubs. *Used* for D2 and D9: a settlement is made with a fixed set of
  roles, and for D6's kinds of job. Not used: rewards to choose from, for now.
- **Design 0047 (D8)**, decided by the maintainer: summaries in the index, stepped at
  intervals of the clock, made to agree on entering. *Used*: this is its design.
- **Designs 0017 and 0018**: the roguelike's minds, and its people. *Used* for the
  people in a settlement (D9), and *not suitable* for stepping a summary (D4, B): a
  mind plans over facts a creature senses in its place, many times a second.
- Not used, because their pages refused automated fetches (HTTP 402): the Mount & Blade
  and Elona wikis on settlements and quest boards, and the Stars Without Number wiki on
  faction turns. This design claims nothing from them.

## Decisions

### D1. What a settlement is

- **A (recommended): a place of its own,** entered from its tile on the map by E, as a
  dungeon is, and left by the road at either end of its street. It is a world of 10 × 4
  chunks, 640 × 256 cells: a street on the ground in daylight, with buildings of wood
  and stone along it. Its people stand and walk in it, the player talks to them with T
  as now, and the guild's board is in a building. It is written and read as any place
  is (0049, D8). The engine needs nothing new, and the settlement is where the game is:
  cells, light, people, fire.
- B: a tile on the map, and a window of the `ui` table: the shop, the board and the
  people as lists, as many roguelikes' towns are. Far less to make, but the settlement
  is a menu, not a place, and fights, thefts and fire in it are impossible.
- C: A, and a settlement as big as a dungeon's floor (10 × 6 chunks). Room for more,
  but a village is one street, and a smaller world is quicker to write.

*Decided (2026-12-30):* A, as recommended.

### D2. Which settlements, and where

- **A (recommended): the camps become settlements.** Design 0049's 3 to 5 camps, each
  of a different land and within reach of a dungeon by road, are the settlements: a
  meadow camp becomes a meadow village, with its name, and keeps the gift it gives a new
  adventurer. A new adventurer starts in the settlement chosen, not on the map. The map
  and its roads are unchanged, so worlds made by 0049 can be given settlements where
  their camps are.
- B: settlements as well as camps, 3 to 6 more, placed on grass, forest or sand by
  roads. More places, but the camps would stay tiles with nothing in them, and the map's
  rules would change for worlds already made.
- C: one town, in the middle of the map. Simple, but the journey between settlements,
  and settlements in trouble that are far from each other, are the point.

*Decided (2026-12-30):* A, as recommended.

### D3. What a summary holds

- **A (recommended): a few small numbers, and clocks.** A settlement's summary:
  `people` (how many live there, 3 to 12), `stores` (0 to 10: food and goods), `safety`
  (0 to 10), its named people (D9), its jobs (D6), its news (D10), and its `troubles`:
  each a clock of 4, 6 or 8 segments, with a kind and what it is about, as "rats in the
  well, 2 of 6". A dungeon's summary: `threat` (0 to 10), the floors' monsters slain
  since it was made, and whether its amulet is out. All of it plain data in the index,
  a few hundred bytes a place.
- B: a mind of design 0017 for each settlement, planning over its facts. The planner is
  there, but a settlement's goals are few and slow; a plan of actions is more than a day's
  step needs, and its facts would have to be invented for places no one is in.
- C: only clocks, with no numbers. Simplest, but nothing for a raid to take or trade to
  bring, and every effect would need a clock of its own.

*Decided (2026-12-30):* A, as recommended.

### D4. When and how a summary is stepped

- **A (recommended): once a game day, by rules in Lua, for every place.** When the clock
  crosses a day's end, at 06:00, every dungeon's and settlement's summary is stepped,
  in that order, by fixed rules with a random seeded from the world's seed, the day and
  the place: so a world steps the same whatever the player did between days, except
  through what the player did. Travel of several days steps each day crossed, up to 30;
  past 30, one step does the rest. A day in a place is 24 hours of play at a minute
  every 3,600 ticks (0049, D7), so days pass mostly on the map. Stepping every place
  is a few hundred small table changes: no world is loaded.
- B: one step on each change of place, by the time since the last. Fewer steps, but a
  step of ten days is not ten steps of one, and the results would depend on how the
  player broke up their travel.
- C: step a place only when the player enters it, by how long they were away. The
  cheapest, but a place the player never visits would never change, and could never
  send news or raid a neighbour.

*Decided (2026-12-30):* A, as recommended.

### D5. The rules of a day

- **A (recommended): a few rules, each a line in the code, tuned by playing:**
  - a dungeon's threat grows by 1 every few days, up to 10, until its amulet is out;
    the player's kills on its floors (counted while there) bring it down;
  - a settlement's safety falls by the threat of the dungeons within 2 days' travel,
    and rises by 1 a day otherwise; at 0, a trouble starts or fills by a segment;
  - stores rise by 1 a day for each road to another settlement that is safe (above 3),
    and fall by 1 a day while a raid trouble is open;
  - each open trouble fills a segment a day, with a chance; full, it has its cost
    (people lost, stores taken), it goes in the news, and it closes;
  - a settlement with fewer than three open troubles may start one, from its threats:
    monsters on its doorstep from a dungeon's threat, a lost villager, a lost thing.

  Each rule is in one table of numbers, so tuning is editing data, and a test steps a
  world for a hundred days and checks it stays in its ranges.
- B: a full economy: goods by kind, prices that move, caravans as things on the roads.
  Richer, but a design of its own, and nothing in the game yet buys or sells but one
  shop a floor.
- C: troubles only, at random, with no numbers behind them. Jobs would come and go, but
  nothing would connect a dungeon left alone to a village suffering for it.

*Decided (2026-12-30):* A, as recommended.

### D6. What a job is

- **A (recommended): a trouble on the board, of three kinds, each done in a dungeon:**
  - *rescue*: a villager is lost on floor N of dungeon K; they are placed there as
    design 0018's lost adventurer is, and the job is done when they come back to the
    settlement following the player;
  - *recover*: a thing is lost on floor N of dungeon K, an item of a kind of its own,
    "the miller's ledger"; done when it is brought to the guildmaster;
  - *clear*: monsters from dungeon K trouble the settlement; done when the player has
    slain M of them on its floors.

  Each job has a reward in gold, by the floor's depth, and a deadline of 5 to 15 days;
  past it, the job lapses, and the trouble's clock fills a segment. Done, it pays, and
  the trouble closes or falls back by half. A dungeon's floor not yet made is made with
  the job's villager or thing on it; one already made has them placed on it when the
  player next enters it.
- B: A, and delivery between settlements, on the map. It uses the roads, but a job that
  is only a walk adds little until the map has encounters.
- C: jobs made at random, not from troubles. Simpler, but the board would not say
  anything about the world.

*Decided (2026-12-30):* A, as recommended.

### D7. How the board and the jobs are shown

- **A (recommended): the guildmaster.** T to the guildmaster, in the guild hall, opens a
  window of the `ui` table: the settlement's jobs, each with its place, reward and
  deadline, and a button to take one; the settlement's news (D10); and a button to be
  paid for a job done. The HUD lists the jobs taken, with the days left. An adventurer
  holds at most three jobs; a death leaves them on the board, for the next.
- B: a board, a body in the guild hall, read with E. The same window, without a person;
  but the person is who pays, and design 0018's talking is already there.
- C: the board on the map's window, at the settlement's tile, without entering. Quick,
  but it skips the place D1 makes.

*Decided (2026-12-30):* A, as recommended.

### D8. Making a settlement agree with its summary

- **A (recommended): its people and its board, on entering.** When the player enters a
  settlement, the scripts compare its people in the world with its summary: one who died
  in a step is removed, one the summary has and the world hasn't is spawned at a house
  door, the guildmaster and the shopkeeper are always there unless killed by the player.
  The shop's wares are made again if its stores rose since. The cells are not changed.
- B: A, and its cells: a raid burns a house (fire, as the game has), a good year mends
  it. The game would show what happened, but which cells change is a design of its own,
  and a fire in a settlement left is hard to keep in step with the summary.
- C: nothing; the summary only shows on the board. Cheapest, but the villager the
  player rescued would not be at home.

*Decided (2026-12-30):* A, as recommended.

### D9. Who lives in a settlement

- **A (recommended): a guildmaster, a shopkeeper, and villagers.** The guildmaster
  stands in the guild hall and gives and pays the jobs (D7). The shopkeeper is design
  0018's, with a shop in a building. Villagers, `people` of them less the two, are a new
  kind of person with design 0017's mind: they walk between their house and the street,
  flee monsters, and say a line when talked to, from the settlement's news or troubles.
  Each named, so a lost villager in a dungeon is someone. Design 0018's lost adventurers
  stay in the dungeons; one rescued may stay in the settlement, to be hired.
- B: only the guildmaster and the shopkeeper. Less to make, but an empty street, and no
  one to lose or rescue.
- C: A, and a healer and an inn, where an adventurer may rest to pass days. Useful
  once the clock matters more; later.

*Decided (2026-12-30):* A, as recommended.

### D10. The news

- **A (recommended): a few lines a settlement, kept in its summary.** Each step that
  changes something a player would want to know adds a line with its day: "Day 12: the
  rats from the well took the winter stores." A settlement keeps its last ten. They are
  read in the guildmaster's window, and a villager may say one. The news of a
  settlement within a day's travel is copied to its neighbours a day later, so word
  travels on the roads.
- B: one list for the world, in the index. Simpler, but every settlement would know
  everything at once.
- C: no news; only the board. The world would change without saying so, and the board
  alone shows only what can be done about it.

*Decided (2026-12-30):* A, as recommended.

## Design

As recommended. All of it is the roguelike's: its Lua, and perhaps a material or two in
its `materials.cpp`.

**Settlements** (D1, D2, D9): `settlement.lua` makes one from the world's seed and its
number: a 10 × 4 chunk world, ground along the bottom, a street, and buildings placed
left to right from templates of tiles, as design 0011's rooms are: a guild hall, a shop,
and houses, one for each two or three villagers. The camps of design 0049 become
settlements: the map's places of kind `camp` become `settlement`, keep their land, name
(a meadow camp becomes its village's name, made from the seed) and gift, and the start
screen sets the adventurer out from the settlement chosen, in it, by the guild hall.
The road out at each end of the street leads to the map, at the settlement's tile.

**The summaries** (D3), in the index:

```lua
settlements = {
    [1] = {
        people = 7, stores = 6, safety = 8,
        named = { { name = "Ada the miller", kind = "villager", home = 2, alive = true }, ... },
        troubles = {
            { kind = "rescue", clock = 2, size = 6, who = "Ada the miller",
              dungeon = 2, floor = 3, job = 4 },
        },
        news = { { day = 12, text = "Ada the miller went missing near dungeon 2." } },
    },
},
dungeons = { [2] = { threat = 4, slain = 12 } },
jobs = { [4] = { kind = "rescue", settlement = 1, dungeon = 2, floor = 3, reward = 60,
                 due = 22, taken = true } },
day = 12, -- the last day stepped
```

**The day** (D4, D5): `world_day.lua` steps every dungeon, then every settlement, by
the rules' table, for each day the clock crossed since `index.day`. Its random is
`random.new(index.seed, day * 64 + place)`. It writes nothing; the index is written at
the next change of place or quit, as now (0049, D8).

**Jobs** (D6, D7): the guildmaster's window lists a settlement's open jobs; taking one
marks it taken by the adventurer. A rescue or a recovery places its villager or thing on
its floor when the floor is made, or when the player next enters it; a clear counts the
monsters slain on the dungeon's floors from when it was taken. The HUD lists the jobs
taken. Talking to the guildmaster with a job done pays it.

**Agreeing** (D8): `settlement.arrive(summary)` runs after a settlement is read or made:
it removes the named people who died, spawns those who are missing, and restocks the
shop.

**The news** (D10): a list of at most ten lines a settlement, in its summary, added by
the day's step and copied to neighbours a day's travel away.

## Alternatives considered

- **Running a settlement's cells while the player is away,** coarsely or for some
  ticks: design 0047 (D8, D) rejected it, as goals are about people, not cells.
- **Loading each settlement for its day's step** (0047, D8, B): a settlement's file
  would be about 2 MB (640 × 256 cells at the 12 bytes a cell design 0048 measured), and a step over five of them would stall travel for each day crossed.
- **A world of one town** and dungeons round it, as many roguelikes have. The map and
  its roads exist so that the journey matters; one town wastes them.

## Open questions

- How a raid shows in a settlement's cells, and how it is kept in step with the summary
  (D8, B).
- Whether dungeons should act on the map: monsters out on the roads, once encounters on
  the map are designed (0049, D6).
- Resting at an inn to pass time, and day and night (0049's non-goals).
- What a settlement whose people are all lost becomes: a ruin, a new place for step 5,
  or a settlement that recovers.
- How much of the news is the world's history (step 4).

## Implementation notes

All in "Implement design 0050: settlements" (2026-12-30).

- **The files are named differently from "Design".** The day's step is `days.lua`, not
  `world_day.lua`; making a settlement agree with its summary is `settlement.agree`, not
  `settlement.arrive`. The guildmaster, the villagers and the jobs are in `guild.lua`.
- **The buildings are drawn by one function, not from templates of tiles:** a back wall
  and a roof of wood, end walls with doorways, and a warm light. The street has the
  sandbox showcase's sky and far mountains behind it, copied into the roguelike's
  `scripts/backdrops/`.
- **Safety falls by a third of the threat near it, not all of it** (D5). Three dungeons
  near a settlement can have a threat of 30 between them, and safety only runs to 10:
  falling by the whole threat, every settlement was at 0 from the second day. A day's
  change is `1 - floor(threat / 3)`.
- **Stores rise by 1 a day for each safe settlement within 2 days' travel, at most 2,**
  not for each road, since a road isn't kept as a link between two places. They also
  fall by 1 a day, what the settlement eats, and never below 1: without that, stores
  only ever rose.
- **The news reaches settlements within a day's travel, as D10 says; trade within two.**
  Both lists are worked out once, when the summaries are made.
- **A dungeon whose amulet is out quietens:** its threat falls by 1 a day, where D5 only
  stops it growing.
- **Every monster slain on a dungeon's floors counts,** toward its threat and the
  clearing jobs, not only the player's kills: a death doesn't say who caused it. The
  game counts them through a new hook, `creatures.on_die`.
- **A job done closes its trouble;** it never falls back by half (D6). A clearing job
  done also takes 2 off its dungeon's threat.
- **A lost villager who dies in a dungeon is lost for good:** their job closes, and the
  news says so.
- **The guildmaster pays on being talked to,** as well as by the window's button.
- **Not done: a rescued lost adventurer staying in the settlement, to be hired** (D9).
  Villagers wander the street rather than walking between their house and it, and say
  the settlement's latest news.
- **Measured, in an optimised build with Sonde on an Apple M2 Max,** less a bare
  `lua.run` call's 100 ms (the scripts have no clock): 30 days of the world's step about
  1 ms, and 20 settlements' cells made about 14 ms. Their people and shop weren't
  measured apart.
- **An old world gets its settlements when it is opened:** its camps become
  settlements, named, and its index gets their summaries. Checked on a world made
  before this change.

## References

- `examples/roguelike/scripts/map.lua`: the camps, their gifts and the roads.
- `examples/roguelike/scripts/worlds.lua`: the world's folder and index.
- `examples/roguelike/scripts/main.lua`: the start screen, travel, the clock, `arrive`
  and `leave_here`.
- `examples/roguelike/scripts/people.lua`, `creatures.lua`, `mind.lua`: people, their
  minds and their talk.
- `examples/roguelike/scripts/rooms.lua`, `floor.lua`: floors made from templates of
  tiles.
- `docs/guide/scripting.md`: "Places: a world in a file of its own", the `ui` table.
