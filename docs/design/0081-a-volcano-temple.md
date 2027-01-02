# 0081: A volcano temple

| | |
|---|---|
| **Status** | Implemented |
| **Implemented in** | "Implement design 0081: the fire temple" (2027-01-02) |
| **Created** | 2027-01-02 |
| **Updated** | 2027-01-02 |
| **Updates** | [0080](0080-temperature-and-lava.md): its D10 left "a place of its own for lava, a volcano" for a later design; this is it |
| **Related** | [0052](0052-the-mountaintop-temple.md) (the temple: its structure, its shrine and blessings), [0071](0071-the-lost-city-in-the-jungle.md) (a place as a structure in a setting, D4), [0049](0049-the-world-map-and-travel.md) (the map and its places), [0009](0009-stains-weapons-and-potions.md) (stains and health) |

## Summary

Design 0080 gave Mote lava: a thick liquid that spreads by its depth, runs down steep
slopes, crusts over a hot core, and throws blobs. The maintainer asked to see how it works
with the engine's other systems, in a place of the roguelike, before it is tuned further.
This design puts lava in the temple. All of it is the roguelike's Lua and materials,
through Mote's public APIs.

- **The world's one temple stands on a volcano where its site is hills,** and on the snowy
  mountain where it is snow: the same rooms, in a new setting (D1).
- Its halls are of **basalt, with pools of lava in their hollows and vents that pour lava
  down** while the player is there, as much as a budget allows (D2).
- **Lava burns, and harms hard:** 30 health a second on top of burning. The temple's
  blessing of fire spares both, so it is worth more where it is won (D3).
- **Monsters keep out of lava** where they can see it (D4).
- The dungeons' deepest floors get their lava after this, as 0080's D10 decided (D5).

## Motivation

Lava has been checked only in the sandbox, on slopes drawn for it. In the game it meets
what the sandbox doesn't have: characters and monsters that walk into it, items that fall
in, wood and ice, braziers, the light and the sight, saving and reading a place, and a
level's script that feeds it. Each is a chance to find a rough edge. The timing in 0080's
implementation notes, 24 ms a tick in a Debug build with about 2,400 cells of lava
flowing, against 3.6 ms without, also says how much of it a place can have.

The temple is the place for it: it is climbed, so lava that falls and runs down meets the
player coming up; and one of its blessings is against fire.

Goals:

- Lava in a place of the game, as a danger to climb past, not a backdrop.
- Finding where lava and the engine's other systems don't fit, and recording it.
- A place whose cost stays within a tick, measured.

Non-goals:

- Tuning lava further: that comes from what this finds.
- A new kind of place on the map, or a new reward.
- The dungeons' lava (D5).

## Prior art

- **Noita's lava** ([Noita wiki: Lava](https://noita.wiki.gg/wiki/Lava)): contact does
  "massive" damage and sets the player on fire; immunity to fire doesn't stop the
  contact damage, and to be under it nearly always kills. Lava and water make rock and
  steam; it melts metals and lights what burns, and doesn't melt the hardest rocks. It
  lies in pools and lakes. *Used* for D3's heavy contact harm, and 0080 already has its
  water rule. *Not used:* its immunity not sparing contact, since here the blessing is
  the reward for the climb.
- **Terraria's lava** ([Terraria wiki: Lava](https://terraria.wiki.gg/wiki/Lava)):
  contact takes 80 of a player's health at once and sets them on fire; potions and
  charms give immunity for a while; most creatures of the underworld take no harm. It
  flows slower than water, gives off a flickering light and hides what is in it; water
  and lava make obsidian. *Used:* a blessing that protects, and monsters of fire that
  take no harm (D3). *Not suitable:* harm at once on touching, which in Mote would make
  a blob in flight a sudden loss; a rate a second suits the stains.
- **Spelunky 2's Volcana** (its wiki page was refused, HTTP 402) and **The Powder
  Toy's lava** (its wiki refused automated reading) were not read.
- **The mountaintop temple** ([0052](0052-the-mountaintop-temple.md)) and **settings**
  ([0071](0071-the-lost-city-in-the-jungle.md), D4): a place is a structure drawn in a
  setting, and `place.draw` draws any structure in any setting. *Used* for D1: the
  volcano is a setting for the temple's rooms.
- **Mote's lava** ([0080](0080-temperature-and-lava.md)): `lava`, `lava crust` and
  `basalt` are standard materials; a material's `hold` keeps its cells at their
  temperature, never setting or melting. *Used* for the pools (D2).

## Decisions

### D1. Where the lava is

- **A (recommended): the temple, on a volcano where its site is hills.** The world keeps
  one temple (0052, D2), on snow or hills beside a mountain. On snow it is the mountain
  temple as now; on hills it is drawn in a new setting, the volcano, and named "the fire
  temple". Same rooms, same shrine, same blessing; no change to the map's making. About
  half of the worlds get it, and `--start temple` with a seed that puts the temple on
  hills, or a `--start volcano` that makes it so, reaches it for checking.
- B: a second place, a volcano of its own on the map, with its own reward. More of a
  show, but a reward to design, and a second shrine would give a second blessing.
- C: lava in the mountain temple's upper halls, over its snowy flank. Lava and ice in
  one place, which 0080's D10 wanted; but every temple gets lava, and its snow and
  ice melt where it runs, which makes the climb change with time in ways the rooms
  weren't made for.

*Decided (2027-01-02):* A, as recommended.

### D2. What lava the temple has

- **A (recommended): pools that hold, and vents that pour.** The rooms' hollows (a new
  mark, `~`) are pools of lava that holds its heat: it lights the hall and never sets.
  A few vents in the walls, by a new mark `^` (`v` is a vault's), pour lava while the player is in the
  temple: a few cells a tick from a crack, by the level's script, which stops a vent
  when the lava it has poured and not yet set passes a budget (2,000 cells of lava in
  the place, from 0080's timing). The poured lava runs down, crusts and sets into
  basalt, and builds on the halls' floors over the player's visit. The temple is saved
  as it is when left, lava and all.
- B: pools only. Cheap and steady, but nothing flows, which is what is to be checked.
- C: vents only, no pools. The flows are the danger, but the halls are dark between
  them, and a pool is where the light comes from.

*Decided (2027-01-02):* A, as recommended.

### D3. What lava does to a creature

- **A (recommended): it burns, and harms 30 health a second by touching it, as the
  stains count.** Touching `lava` or `lava crust` sets the stain `burning`, as fire does,
  and while a creature touches lava it loses 30 health a second on top: three seconds to
  die from full health. Water on it cools the burning as now, but doesn't stop the
  contact harm. The blessing of fire spares both; warding halves both. Monsters of fire,
  if any are made, take none.
- B: burning only, as fire. 5 health a second: lava would be no worse than a brazier.
- C: death at once, as a pit. Clear, but a blob in flight or a leap (0080's "lava
  salmon") would kill with no warning, which a roguelike with one life shouldn't do.

*Decided (2027-01-02):* A, as recommended.

### D4. Whether monsters walk into lava

- **A (recommended): they keep out of it where they see it.** A monster's steps don't
  go onto a cell of lava or crust ahead of it, as they don't go off a ledge it can't
  climb back from. It still burns if lava comes to it.
- B: they don't know lava. They walk in and burn, which shows the lava off, but the
  halls empty themselves of monsters.

*Decided (2027-01-02):* A, as recommended.

### D5. When the dungeons get their lava

- **A (recommended): after this, as 0080's D10 decided.** The pool and fall on the
  deepest floors are the same pieces as D2's pools and vents, in a dungeon's setting.
  Doing the temple first finds the rough edges on one place.
- B: in this design's implementation too. One change, but a larger one, and the same
  rough edges found twice.
- C: not at all: lava only in the volcano. The dungeons stay as they are.

*Decided (2027-01-02):* A, as recommended.

## Design

### The volcano

A new setting, `place.settings.volcano`, for the temple's structure (0071, D4):

- The bottom row of rooms is the volcano's flank, outdoors, of basalt, with ash (a powder
  of the game's, grey) where the sky falls on it, as snow falls on the mountain's.
- Above it, the temple's halls, of basalt, with a back wall of basalt. Ledges (`=`) are
  basalt, not wood, so they don't catch fire; the braziers are as the mountain's.
- Pools (`~`) and vents (`^`), new marks of the temple's rooms. On the mountain a pool is
  ice and a vent nothing, so the mountain temple is as it was.

Which setting a temple gets is read from its tile on the map when the temple is made:
hills give the volcano, snow the mountain. A temple kept before this is read as it was.

### Pools and vents

A pool is filled with `held lava`, a material of the game's: the standard lava's fields
with `hold` set, so it keeps 1150 °C and lights the hall. What it touches heats and
melts as lava does: the basalt round it melts above 1200 °C, so it doesn't.

A vent is a crack in a wall with a cell of open air below it. While the player is in the
temple, the level's `on_tick` pours a few cells of lava there a tick, standard lava that
flows, crusts and sets. The script counts the lava in the place each second, and stops
every vent while it is over the budget. So the lava that is flowing stays bounded, and
what has set is basalt, which costs nothing.

### Harm

`stains.lua` gains lava to its hot materials and a contact harm: `lava = 30` a second
while touched, spared by the fireproof blessing and halved by warding, as burning is.
The HUD shows it as burning.

### Monsters

A monster's step checks the cells ahead of its feet: it doesn't step onto lava or crust,
as it doesn't step off a drop it can't climb. The check is the roguelike's, in its
movement, by `world.material_at`.

### Checking

- Through Sonde, in a world whose temple is a volcano: the pools' light, the vents'
  falls, the crust and basalt they build over a visit, screenshots at the start and
  after five minutes.
- What happens when the player and monsters touch lava, when an item falls in, when a
  wooden thing does, and when a potion of water breaks on it.
- Leaving and coming back: the lava is as it was, at its temperatures.
- The cost by timing marks, in a quiet window agreed with the other sessions: a tick
  with the vents pouring, against the budget.

## Alternatives considered

- **Lava that flows while the player is away.** A place left is kept as it was (0052,
  D7); working out what lava would have done meanwhile is a simulation of its own.
- **A new kind of lava for the game, thinner or thicker.** The point is to see the
  standard lava in a place before it is tuned.

## Open questions

- Whether a character floats, sinks or stands in lava: lava's density is 2.6 and flesh's
  0.9, so it should float, as on water, but lava is thick and may hold it up rather
  than close round it. To be checked by a spike before the harm is
  tuned.
- What an item's body does in lava: sinks, floats, burns. Wood burns by its `ignites`.
- Whether the poured lava, over a long visit, fills the climb's way up. The budget
  bounds what flows, not what sets; a way up blocked by basalt may need the vents to
  stop once the basalt near them passes a height.

## Implementation notes

- "Implement design 0081: the fire temple" (2027-01-02), with these differences.
- **A temple placed before this stays on the mountain,** even one nobody has been in. The
  map is written once, when the world is made, so a temple's setting is kept in its place
  on the map (`setting`), and `map.settle` gives one placed before it the mountain. A
  world's temple keeps one look and one name.
- **`quick_volcano()` and `--start volcano` change the world's map.** So the fire temple
  can be reached in any world for checking, they make the world's temple the fire temple,
  and write the map, if nobody has been in it; if somebody has, they answer false.
- **The pools' lava is `held lava`,** the standard lava with `hold` and no bursts: a held
  cell thrown as a blob would land as more held lava, which never sets. Water that meets
  it boils, by a reaction of its own, and the lava is unchanged.
- **The pools lie in the halls' floors, a tile wide,** in three of the five rooms, and
  vents in two. The floor's search reads a pool as a place to stand, so the path may cross
  one: a tile, 8 cells, is a jump.
- **A vent pours a cell every two ticks,** alternating between two columns, into free air
  only. The test world's temple has 13 vents; the lava reached the budget in about 30
  seconds, and the vents then stopped, with about 2,000 cells of lava and 650 of crust
  on the halls' floors.
- **The crust burns but doesn't harm by its touch;** only `lava` and `held lava` do. The
  braziers stay stone, as the mountain's.
- **A character stands on lava.** The first open question: through Sonde, the player put
  over a pool stood on its surface, touching it, not sunk in it, and lost 23 health in
  about two seconds, burning.
- **What the fire temple costs.** In a Debug build, timed with `sonde marks` in a quiet
  window after the vents had stopped: 40 ms a tick at the median, of which 28 ms from
  the grid to the specks, the light among them, with the pools and the lava glowing; the
  heat pass and the rest of the grid 8.8 ms; the sweeps 3.4 ms. That is slow for a Debug
  build, and the light is most of it, as in 0080's timing. A Release build wasn't timed.
- **A kept fire temple is read as it was left:** through Sonde, the lava, crust and held
  lava were within a few cells of their counts after leaving and coming back, and the lava
  was still hot.

## References

- [Noita wiki: Lava](https://noita.wiki.gg/wiki/Lava)
- [Terraria wiki: Lava](https://terraria.wiki.gg/wiki/Lava)
