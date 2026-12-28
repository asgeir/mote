# 0018: People in the dungeon

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-27 |
| **Updated** | 2026-12-28 |
| **Implemented in** | "Implement design 0018: people in the dungeon" (2026-12-28) |
| **Updates** | [0013](0013-monsters.md) (monsters as one kind of creature), [0017](0017-minds-goals-and-plans.md) (facts about a foe, not the player) |
| **Related** | [0012](0012-items-and-identification.md) (items, and learning what they are), [0016](0016-the-game-loop.md) (kept floors) |

## Summary

The dungeon has only monsters, and everything in it wants the player dead. This design
adds people: a **shopkeeper**, who sells and buys and is angered by theft, and a **lost
adventurer**, who follows the player once asked and fights beside them. They think with
the mind of design 0017, which so far only monsters use; making it serve both is half
the point.

- Monsters, people and the player are all **creatures**, on **sides**. A creature also
  keeps **grudges** against those who wronged it (D2, D9).
- A mind's facts are about **a foe it chose**, not about the player, so a monster can
  fight a follower and a shopkeeper a thief (D3).
- The player **talks** to a person with one key. What that does depends on who they
  are: paying a shopkeeper, or asking an adventurer to follow or wait (D5).
- Gold coins are an item. A shop's prices go by an item's kind, so a price tells you
  something about an unknown potion (D6, D7).
- Followers near the player when they take the stairs come with them (D8).

## Motivation

Design 0017 gave monsters goals, a planner and hierarchical states, and said they would
be "shared with people later". Until something other than a monster uses the mind,
that claim is untested. Its facts name the player (`sees_player`, `near_player`), its
bite hurts only the player, and its goals assume the player is the enemy.

People are also where emergence comes from. A goblin that throws oil into a shop, which
catches fire, angers a shopkeeper who then fights the goblin. A follower who picks up a
potion and throws it at a goblin. A shopkeeper who blocks the door while the player holds
unpaid goods. None of these is written down anywhere: they come from creatures with
goals, sides and grudges sharing one simulation.

### Goals

- Two kinds of people: a shopkeeper and a lost adventurer (D1).
- Sides and grudges, so that anyone can be anyone's foe (D2, D9).
- The mind's facts and actions about a chosen foe (D3).
- One module for every creature's body, senses and actions (D4).
- Talking, gold and shops (D5, D6, D7).
- Followers that come down and up the stairs (D8).

### Non-goals

- **Conversation.** People say a line in the message bar; there is no dialogue tree.
- **Needs** such as hunger or sleep (The Sims' kind). An open question.
- **Followers that level up**, as NetHack's pets do.
- **Other adventurers after the amulet,** as rivals. Option C of D1, for later.
- **Reputation by numbers** across a faction (Caves of Qud's). Option B of D2.

## Prior art

- **NetHack's shopkeepers** ([Shopkeeper](https://nethackwiki.com/wiki/Shopkeeper) and
  [Price identification](https://nethackwiki.com/wiki/Price_identification), NetHack
  wiki). A shopkeeper is always peaceful and stays near the shop's door. Picking up an
  item gets a quote, and items used up or broken in the shop are added to what you owe.
  A shopkeeper is angered only by the player: by being attacked, by damage to the shop
  not paid for, or by the player leaving with unpaid goods while it watches. Angry, it
  hits hard and blocks the door, but doesn't chase the player out of the shop. Paying
  calms it. Prices follow an item's kind, so they identify items; buying adds a random
  surcharge to some unidentified items, so selling prices are the surer guide. *Used:*
  quoting on pick-up, a bill, breakage added to it, anger at theft and at harm, and
  prices by kind (D6, D7, D9). *Not used:* the surcharge, as one more number to learn;
  and the Keystone Kops.
- **NetHack's pets** ([Pet](https://nethackwiki.com/wiki/Pet), NetHack wiki). A pet
  comes to the next level only if it is next to the player when they go, or leashed. It
  stays near the player, fights other monsters, and won't attack one too strong for
  its health. A pet abused by the player may turn hostile. *Used:* coming along only
  when near (D8); turning on the player when hurt by them (D9); not fighting when badly
  hurt, by the goal to survive that monsters have already.
- **Caves of Qud's reputation**
  ([Reputation](https://wiki.cavesofqud.com/wiki/Reputation), Caves of Qud wiki). Each
  creature has a feeling toward each faction: hostile, neutral or friendly. The
  player's reputation with a faction, from −600 to 600, sets that feeling together with
  the creature's own demeanour. A neutral creature turns hostile when struck on
  purpose; a friendly one turns on whoever attacks it. *Used:* a creature turning on
  whoever struck it, as a grudge against that one, not against a whole side (D9). *Not
  used:* the numbers, which earn their keep with many factions and things that change
  them; this dungeon has three sides. Option B of D2.
- **The Sims** ([The Sims](https://en.wikipedia.org/wiki/The_Sims), Wikipedia). The
  article says only that Sims have wants and fears from their aspiration and
  personality, and that the AI drew on Maslow's hierarchy of needs. *Not used:* needs,
  for now; an open question.
- **Brogue's allies.** *Not checked:* the [Brogue wiki's
  page](https://brogue.fandom.com/wiki/Allies) refused the request (HTTP 402). From
  memory only, and so not relied on: Brogue's captives are shackled monsters the player
  may free, who then follow as allies.
- **Design 0017's mind.** *Kept:* goals, the planner and hierarchical states. *Changed:*
  facts about a chosen foe in place of the player (D3), and actions that act on that
  foe (D4).

## Decisions

### D1. Which people come first

- **A (recommended): a shopkeeper and a lost adventurer.** Each tests a different half
  of sharing the mind. The adventurer follows and fights beside the player, so a mind's
  foe must stop being "the player" (D3). The shopkeeper keeps to a place and owns things,
  and turns hostile on a wrong done to it (D9), which gives emergent consequences: oil
  thrown in a shop. The cost is gold and shops (D6, D7), the largest part of the design.
- B: the lost adventurer only. It tests a foe that isn't the player, and following,
  without gold or shops. Smaller, by about half; people would then mean only
  followers.
- C: rival adventurers, after the amulet too. The most emergent: they gather, fight
  monsters and may fight the player. But a rival needs most of what A builds and more
  (its own route down and up), and is better on top of A.

*Decided (2026-12-27):* A, as recommended.

### D2. Who is against whom

- **A (recommended): sides, and grudges.** Each creature is on a side: `"player"` (the
  player and followers), `"monsters"` or `"people"`. A small table says which sides are
  foes: the player's and the monsters' are, both ways. A grudge, against one creature
  by its id, makes that one a foe whatever its side (D9). Few rules, and a creature can
  turn on one other without its side doing so.
- B: reputation numbers per side, as Caves of Qud's. Expressive, but with three sides
  and nothing that changes reputation it has nothing to express yet.
- C: by kind only: monsters attack the player and followers; people never attack.
  Simplest, but a shopkeeper couldn't turn on a thief.

*Decided (2026-12-27):* A, as recommended.

### D3. What a mind knows about others

- **A (recommended): facts about one foe, chosen as it senses.** Each think, a creature
  picks its foe: whoever it holds a grudge against and sees, else the nearest foe it
  sees, else the one it last saw. The facts become `sees_foe`, `knows_foe`, `near_foe`;
  the actions `chase`, `bite` and `throw` act on the chosen foe. The planner is
  unchanged: it still plans over named true-or-false facts.
- B: parameterised facts and actions, `sees(x)`, with the planner choosing what to bind
  `x` to. What full GOAP planners do; it multiplies the search by the creatures in
  sight, and design 0017's bounds were set without it.
- C: keep the player's facts and add a second set for followers (`sees_follower`, …).
  No change to what exists, but every other foe needs its own set.

*Decided (2026-12-27):* A, as recommended.

### D4. Where the shared parts live

- **A (recommended): one module, `creatures.lua`, for every creature; a kind is data.**
  Spawning, sight, moving, the senses, the goals and actions, harm and death move from
  `monsters.lua` into it. `monsters.lua` and `people.lua` keep only their kinds, and
  where they are placed. `game.monsters` becomes `game.creatures`, each with its `kind`
  and `side`. The player stays apart, in `main.lua`: it is driven by keys, not a mind.
- B: `people.lua` beside `monsters.lua`, using the actions `monsters.lua` exports. Less
  moved now, but two lists of creatures to walk, and harm, sight and death in two
  places.

*Decided (2026-12-27):* A, as recommended.

### D5. How the player deals with a person

- **A (recommended): T talks to the nearest person within reach.** What it does depends
  on who they are and how things stand. To a lost adventurer: "Follow me" or "Wait
  here", in turn. To a shopkeeper: paying what the player owes, if they can, or the
  price of what is in hand. The answer goes in the message bar. One key, and nothing
  to choose from.
- B: a window with a button per thing to say (`ui.button`). Clearer as the things to
  say grow, but the game is played with the keyboard, and a window in front of the
  world is a pause the game doesn't have.
- C: bumping into a person, as NetHack's paying by walking into the shopkeeper. In a
  platformer the player brushes against people all the time.

*Decided (2026-12-27):* A, as recommended.

### D6. Money

- **A (recommended): gold coins are an item; prices go by kind.** Coins are a small body
  of gold. Picked up with G, they are counted in `game.gold`, not held in a slot. Some
  lie on floors; monsters and adventurers carry a few and drop them when they die. A
  price goes by an item's kind, not its appearance: a potion of acid costs the same
  under any appearance. So a price tells the player something about what they haven't
  learned, as in NetHack. Selling pays half.
- B: coins, with one price per class. Simpler, and price tells nothing.
- C: barter: an item for an item. No money to keep, but no way to put a value on things
  without one.

*Decided (2026-12-27):* A, as recommended.

### D7. Shops

- **A (recommended): a shop is a room, with its keeper at the door.** On some floors (a
  chance that grows with depth, never the first level or the last floor), one room is
  laid out as a shop. Its items are the shopkeeper's: picking one up gives a quote, and
  it goes on the bill; one broken in the shop goes on the bill too. The shopkeeper
  stands by the door. If the player owes something and is inside, it stands in the
  doorway; if they get out with unpaid goods while it sees them, that is a grudge (D9).
  Selling: an item put down in the shop, then T.
- B: a merchant who carries goods and walks the floor. No change to the floors, and no
  theft, as goods are only in its pack; but then also no shop to break things in.

*Decided (2026-12-27):* A, as recommended.

### D8. Followers on the stairs

- **A (recommended): followers near the player come along.** Taking the stairs, each
  follower within 24 cells comes, standing beside the player on the next floor. Others
  stay with the floor, kept with it (design 0016), and are there again when the player
  comes back. As NetHack's pets, which must be adjacent.
- B: every follower comes, wherever it is. Simpler, but a follower on the far side of
  the floor appears by magic.
- C: none come. Followers would be only for one floor.

*Decided (2026-12-27):* A, as recommended.

### D9. What turns a creature against another

- **A (recommended): harm from one it knows did it, and for a shopkeeper theft.** A
  creature hurt by a sword's swing, a bite, or a thrown bottle that hits it keeps a
  grudge against whoever swung, bit or threw. A shopkeeper also keeps one against a
  thief (D7). A follower with a grudge against the player stops following and is a
  foe. A grudge lasts until the one it is against dies, or, for a shopkeeper, until the
  bill is paid. Harm with no one behind it, such as fire spreading or a stain, angers no
  one: the game doesn't know who did it.
- B: any harm while the player is near counts as the player's. Easy, and wrong when a
  goblin's oil burns the shop.
- C: grudges also cool with time, as Caves of Qud's do if you wait. An open question,
  rather than part of this design.

*Decided (2026-12-27):* A, as recommended.

## Design

### Creatures

```lua
-- game.creatures, by character id: every creature but the player.
game.creatures[id] = {
    kind = "shopkeeper", side = "people", state = "awake", health = 60,
    stains = {...}, pack = {...}, gold = 120,
    grudges = { [player_id] = true },  -- D9
    foe = player_id,                   -- D3: chosen each think
    goal = "kill", plan = { "chase", "strike" }, path = { "awake", "chase", "walking" },
    -- people only:
    leader = player_id,  -- a follower's
    shop = 3,            -- a shopkeeper's: game.shops[3]
}

creatures.foes = { player = { monsters = true }, monsters = { player = true } }
```

A kind in `monsters.lua` or `people.lua` gives its side as well as what it gives now:

```lua
people.kinds.adventurer = {
    name = "adventurer", side = "people", -- "player" once following
    def = { material = "flesh", width = 6, height = 14, step = 4, max_speed = 55 },
    health = 40, reach = 3, harm = 10, sight = 160, flee = 12, drop = 14, gathers = true,
    mind = {
        goals = { "kill", "survive", "follow", "gather", "rest" },
        actions = { "chase", "strike", "throw", "flee", "keep_up", "goto_item",
                    "pick_up", "wait", "wander" },
    },
}
```

### What is new to the mind

- **Facts:** `sees_foe`, `knows_foe`, `near_foe` replace the player's. New: `has_leader`
  and `near_leader` (a follower), `at_post` (a shopkeeper at its door), `owed` (a
  shopkeeper the player owes, the player inside).
- **Goals:** *follow* (`near_leader`), when it has a leader and no foe; *keep shop*
  (`at_post`); *guard the door* (`door_blocked`), when owed.
- **Actions:** `strike` (as a bite, for people: harm and a push); `keep_up` (go to the
  leader); `wait`; `go_to_post`; `block_door`.
- **Harm** goes through one `creatures.hurt(game, id, harm, by)`, where `by` is who did
  it, or nil. The player's harm goes through it too, so a bite on the player and a bite
  on a follower are the same code.

### Talking (D5)

T finds the nearest person within reach of the player, and calls its kind's `talk`:

| Who | How things stand | What happens |
|---|---|---|
| Adventurer | not following | Follows: side `"player"`, leader the player. "I'll come with you." |
| Adventurer | following | Waits where it is. "I'll wait here." |
| Shopkeeper | the player owes | Pays, if `game.gold` covers it. "Thank you." Or "You owe 120 gold." |
| Shopkeeper | an item of the player's lies in the shop | Buys it for half its price. |
| Either | it holds a grudge | "Get away from me!" |

### Gold and prices (D6)

`items.prices[kind]`, by kind: a potion of water 5, of oil 20, of poison 25, of acid
30; scrolls by kind likewise. The amulet is not for sale. A shop's items carry `owner`, the shopkeeper's
id, and `price`. The bill is `game.creatures[shopkeeper].bill`, a list of items and
prices.

### Shops (D7)

`floor.make` lays out one room as a shop, from its own random numbers, so the same seed
gives the same shop. `info.shop = { x0, y0, x1, y1, door = {x, y}, items = {...} }`; the
shopkeeper is placed at the door when the floor is first made. A shop is kept with its
floor.

### On the stairs (D8)

`go(depth)` takes followers within 24 cells out of the world, and their records out of
`game.creatures`, before saving the floor; after the new floor is loaded or made, it
spawns them beside the player and puts their records back, with new ids.

### Seeing it

The M window lists people as well as monsters, with their side, their foe and, for a
follower, its leader. An agent reads `game.creatures` through `lua.run`.

## Implementation notes

In "Implement design 0018: people in the dungeon" (2026-12-28):

- **Sight passes characters.** Design 0013's sight stopped at the first body or
  character on the line. With people, a follower beside the player couldn't see the
  goblin behind them, nor the goblin the player. Sight now stops only at the terrain and
  bodies (a cast's `mask` of 3); a door or a crate still hides.
- **A creature jumps a character in its way** that isn't the one it goes to. Characters
  collide, and `go` treated a character as no wall, so a follower behind the player
  pushed against them for good.
- **A shop's inside runs to its door,** the shopkeeper's place included. Drawn first as
  only the room beyond the shopkeeper, the player walking to the shopkeeper to pay had
  already left the shop, and was a thief. `test_people.cpp` checks that the
  shopkeeper's place is inside.
- **A shop is placed after the floor checks,** by random numbers of its own (stream
  `depth + 0x50000`), in place of a room off the path that opens on a room beside it, so
  a floor without a shop is the floor it was. A floor where no such room works has no
  shop. A shop's items carry the depth with their shopkeeper's id, as an id is only a
  floor's. The shop rooms are `rooms.shops`, apart from the templates the path draws
  from.
- **What isn't billed.** An item of the shop broken by someone other than the player,
  or by the player's sword where it lies, goes on no bill: the game doesn't know who did
  it (D9). Used, or thrown by the player and broken, it is billed.
- **The shopkeeper chases a thief** out of the shop, unlike NetHack's, which keeps to
  its shop; its mind has no goal that keeps it in.
- **A rough edge in the engine** (docs/rough-edges.md, 2026-12-28): a character can
  wedge in a notch of rough floor, or stay on another character's head, because the
  controller finds the ground with one ray down the middle. Monsters had it already;
  people walk more, and show it.
- **What it costs.** As for design 0017: 600 ticks of the first level in the `ci`
  preset's Debug build took 0.51 ms a tick with no creatures, 2.23 ms with twenty
  goblins asleep, and 3.12 ms with them awake.
- **Through Sonde,** on floor 2 of run 1: a murky potion picked up in the shop was
  quoted "For you, 30 gold.", the price of acid; the shopkeeper went to its doorway;
  walking to it and pressing T paid ("30 gold. Thank you."), after which it went back to
  its place. Walking out owing, past it, made it a foe, and it hit the player until
  their health was 3. An adventurer asked on floor 1 came down the stairs to floor 2
  beside the player, and went after a goblin set on them.

## Open questions

- **Needs.** Hunger, tiredness or greed, as The Sims' needs, would let goals rise and
  fall by themselves. Later, if the goals feel flat.
- **Grudges that cool** (D9, option C).
- **Rivals** (D1, option C).
- **How people look.** They are flesh, as monsters are; a person may want a colour of
  its own so the player can tell them apart.

## References

- `examples/roguelike/scripts/monsters.lua`: kinds, senses, actions, harm and death.
- `examples/roguelike/scripts/mind.lua`: the planner and hierarchical states.
- `examples/roguelike/scripts/main.lua`: keys, the player, and `go(depth)`.
- `examples/roguelike/scripts/items.lua`, `floor.lua`, `rooms.lua`: items, floors and
  rooms.
- `examples/roguelike/tests/test_monsters.cpp`, `test_minds.cpp`.
