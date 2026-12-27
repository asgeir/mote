# 0012: Items and identification

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-27 |
| **Updated** | 2026-12-27 |
| **Implemented in** | "Implement design 0012: items and identification" (2026-12-27) |
| **Related** | [0009](0009-stains-weapons-and-potions.md) (potions, thrown and drunk), [0010](0010-state-that-survives-a-reload.md) (`keep`), [0011](0011-the-dungeon-floor.md) (the floors, and their marks for items) |

## Summary

The second of milestone 5's three designs (design 0011, D1). Today the player has
endless potions of four known kinds, chosen with 1 to 4. With this design, items lie
on the floors and are picked up, the player carries a few, and what an unknown one is
must be found out.

An item on a floor is a small body, a bottle of glass or a scroll of paper, at the
places the floor's templates mark (D1, D6). It can be knocked, burnt or broken like
any other body. G picks up the one nearest, into a pack of nine (D2). E uses what is
chosen, drinking or reading it, and Q throws it.

Each run gives the potions and scrolls appearances at random, from the world's seed:
"a murky potion", "a scroll labelled XOR ANDU" (D3). A kind becomes known when the
player sees what it does: drinking any potion, a bottle breaking where they can see it,
reading a scroll (D4). Three scrolls come first: fire, teleportation and identify (D5).
The first level gives the player one known potion of each of today's four kinds, so it
plays as it does now (D7). The engine doesn't change.

## Motivation

The roguelike's floors (design 0011) are empty. Milestone 5 asks for unidentified
items: in NetHack, finding out what a potion does, by trying it on yourself or on the
world, is half the game. In a world of cells there are more ways to try it: throw it
and see what spills.

**Goals:**
- Items lie on the floors, as bodies, and the player picks them up and uses them.
- Unknown potions and scrolls look alike by kind and differ by run; using one shows
  what it is.
- The tests of designs 0008 to 0011 pass as they are.

**Non-goals:**
- Monsters, and items they carry or use: design 0013.
- Weapons and armour as items, curses, shops, prices, weight.
- Dipping, naming ("call"), and mixing potions.

## Prior art

- **NetHack** ([Identification](https://nethackwiki.com/wiki/Identification),
  [Potion](https://nethackwiki.com/wiki/Potion),
  [Scroll](https://nethackwiki.com/wiki/Scroll), NetHack Wiki). Potions and scrolls have
  random appearances, most often different between games: 25 of 28 potion kinds, and
  23 kinds of scroll. Many potions are identified when drunk; scrolls of fire,
  identify and others always are when read, teleportation only sometimes. Formal ways
  to identify include the scroll of identify. *Used:* random appearances per run,
  identifying by use, and a scroll of identify. *Not used:* naming a kind by hand, and
  the cases where use doesn't identify: every effect here can be seen.
- **Noita's potions** ([Potions](https://noita.wiki.gg/wiki/Potions), Noita Wiki).
  Flasks are named by their contents; thrown or dropped, a flask usually shatters and
  releases part of what it holds. Nothing is unknown. *Used:* a bottle that breaks
  spills its contents, which design 0009 does already. *Not suitable:* named contents,
  which leave nothing to find out.
- **Brogue.** Its wiki's pages on identification answered with HTTP 402, so they
  weren't read, and Brogue isn't summarised here.
- **The roguelike as it is.** Design 0009's bottles: a glass body, watched for hits,
  that shatters and spills its material. *Used:* every bottle, on the floor or thrown,
  is one.

## Decisions

### D1. What an item on the floor is

- **A (recommended): a small body.** A potion is design 0009's bottle of glass, upright;
  a scroll is a roll of a new material, paper: solid, light and quick to burn. Both are
  watched for hits (design 0009, D3), so a bottle breaks if it falls or is struck hard,
  and a scroll burns in fire. The sword cuts them. An item is the world's to wreck,
  like anything else in it.
- B: a picture only, drawn over the world, not in it. Simpler, and nothing can break it
  before it is picked up; but then fire, acid and falling crates pass through it, which
  is against what the game is for.

*Decided (2026-12-27):* A, as recommended.

### D2. What the player carries

- **A (recommended): a pack of nine, chosen with 1 to 9.** Each slot holds one item.
  G picks up the item body nearest the player, within reach, if a slot is free. E uses
  the chosen item, and Q throws it: a potion is thrown as today; a scroll is thrown as
  a light body that lands. Using or throwing empties the slot. The endless potions go.
- B: the pack, and the endless potions of design 0009 as well. Items would then matter
  little: why try an unknown potion with a known one at hand?
- C: stacks: one slot per kind, with a count. Fewer slots to manage, but a pile of
  unknown potions of one appearance would be one slot, which is less to find out; worth
  doing when packs grow.

*Decided (2026-12-27):* A, as recommended.

### D3. How unknown items look

- **A (recommended): by name, in the HUD; the bodies look alike.** At the start of a
  run, each kind of potion gets an appearance, "murky", "fizzy", "milky", "smoky", and
  each kind of scroll a label of random syllables, "XOR ANDU", from the world's seed.
  They are kept in `keep.game` (design 0010). Every bottle is glass, every scroll paper.
- B: tinted bottles, a glass material for each appearance. The world would show which
  bottles match, but each appearance is a material for the game to define.
- C: as Noita: the bottle shows its contents, a cell of its liquid inside. Nothing left
  to identify.

*Decided (2026-12-27):* A, as recommended.

### D4. When a kind becomes known

- **A (recommended): when its effect is seen.** Drinking a potion identifies it: each
  of today's four stains the drinker, which the HUD shows. A bottle that breaks
  identifies its kind, wherever it is, since what it spills is in the world for the
  player to see; the message says "The murky potion was oil." Reading a scroll
  identifies it. A scroll of identify makes one unknown kind in the pack known. Once
  known, every item of the kind is shown by its name.
- B: as A, but a bottle breaking identifies only within sight of the player. Needs line
  of sight, which design 0013 brings; until then it would be guesswork.
- C: only the scroll of identify. Slow, and it wastes what the world shows.

*Decided (2026-12-27):* A, as recommended.

### D5. The first scrolls

- **A (recommended): fire, teleportation and identify.**
  - Fire: fire in a ring of 12 cells around the reader, who is not spared if oiled.
  - Teleportation: to a tile of the floor the player can stand on and reach the stairs
    from, chosen at random; design 0011's search knows them.
  - Identify: as D4.
  Each is a function in `scrolls.lua`, as potions are in `potions.lua`.
- B: fire and identify only. Teleportation is the one that uses the floor's layout; it
  could wait, but it is the one that makes reading an unknown scroll a gamble.
- C: more of the plan's list: earth (boulders above), light. Each is small; add them as
  the game asks for them.

*Decided (2026-12-27):* A, as recommended.

### D6. Where items lie

- **A (recommended): at the floor templates' `i` marks,** each kind chosen by the
  floor's random numbers (design 0011, D4): seven in ten a potion, three a scroll.
  Floors made from the same seed and depth hold the same items. The marks are where
  their authors put them: on a floor, reachable.
- B: at random tiles the player can reach. More spread, but a template's author can't
  place a scroll by a fountain, or a potion in a cave off the path.

*Decided (2026-12-27):* A, as recommended.

### D7. The first level

- **A (recommended): the player starts with one known potion of each of today's four
  kinds,** in slots 1 to 4: water, oil, acid and poison. Floor 0 shows them as now, and
  the tests of design 0009, which press 1 to 4 and use each potion once, pass as they
  are. Below, every item is unknown until found out.
- B: an empty pack, and items on floor 0 to pick up. The first level teaches G, but its
  tests must pick up before they drink or throw.

*Decided (2026-12-27):* A, as recommended.

## Design

This section is the design as decided.

### Items

`examples/roguelike/scripts/` gains:
- `items.lua`: the kinds of item, by class (`potion`, `scroll`), each with its use; the
  run's appearances and which kinds are known; `items.name(item)`, the name to show;
  spawning an item's body, picking it up, and throwing it.
- `scrolls.lua`: fire, teleportation and identify.
- `potions.lua` keeps its kinds and drinking; its bottle becomes an item's body.

`keep.game` gains:
- `pack`: up to nine items, each `{ class = "potion", kind = "oil" }`;
- `chosen`: the slot 1 to 9;
- `lying`: the items on the floor, by body id;
- `appearances` and `known`: by kind.

The roguelike's materials gain `paper`: solid, density 0.8, burns quickly.

### Keys

| Key | What it does |
|-----|--------------|
| 1 to 9 | Chooses a slot of the pack |
| G | Picks up the item nearest, within reach |
| E | Uses the chosen item: drinks a potion, reads a scroll |
| Q | Throws the chosen item toward the pointer |

The HUD lists the pack, each item by its name ("a murky potion", "a potion of oil"),
the chosen one marked.

### In the engine

Nothing. Items are bodies, watched for hits; picking up is `world.bodies_in` and
`world.remove_body`; teleportation is a new character where the old one was removed.

### Tests

- Appearances are the same for the same seed, differ between kinds, and two seeds give
  different ones.
- G picks up an item within reach, not one beyond; a full pack refuses.
- Drinking an unknown potion identifies its kind; so does a bottle breaking.
- Each scroll: fire sets fire around the reader; teleportation moves them to a tile
  from which the stairs can be reached; identify makes an unknown kind in the pack
  known.
- A floor's items are where its marks are, the same for the same seed and depth.
- A scroll in fire burns, and is gone from `lying`.
- The tests of designs 0008 to 0011 pass as they are.

## Implementation notes

"Implement design 0012: items and identification" (2026-12-27):
- **The first level's potions are labelled, not known.** D7 gave the player "one known
  potion of each" of the four kinds. There are only four kinds, so knowing them would
  leave no potion to identify. Each of the four is an item marked `labelled`: it shows
  its kind, but its kind stays unknown, and an unknown bottle of it found below is still
  "a murky potion". Using a labelled item identifies nothing.
- **Bottles and scrolls in the world are in `game.bottles` and `game.scrolls`,** by
  body id, whether lying or flying. A bottle cut by the sword loses cells, and breaks as
  if hit; a body that burns away or dissolves leaves its list. Both are tidied every
  10 ticks.
- **`game.potion` is now `game.chosen`,** the slot from 1 to 9. The test of design
  0010's reload checked `game.potion`; it checks `game.chosen` now. Every other test of
  designs 0008 to 0011 passes as it was.
- **Marks must stand on something.** The first floor test found a potion that broke
  as it appeared: its template's `i` was over air, so the bottle fell. `floor.lint()`
  now refuses an `i` or `m` with nothing solid under it, which found three monster
  marks over air too; all four moved.
- **The scroll of fire's ring is 12 cells out,** so a reader in an open room isn't
  touched by it; in a narrow corridor it is mostly stone, and burns out in under a
  second. Its danger is in what it sets alight.
- **Checked through Sonde 1.28.0,** with `sonde start --app roguelike`. `lua.run` put the
  player by floor 0's stairs and by an item, since `input_keys` can't hold one key while
  pressing another (a new [rough edge](../rough-edges.md)). Then, with keys:
  - Down went to floor 1, whose four marks held two potions (water, acid) and two
    scrolls (fire, identify);
  - A walked to the scroll at (292, 72), and G gave "You pick up a scroll labelled ANDU
    NU (5).";
  - 5 and E gave "You read a scroll labelled ANDU NU. Flames burst out around you!",
    with health 100, and `errors` stayed 0.
  The HUD wasn't seen: Mote doesn't yet give its frames to Sonde's screenshots (a rough
  edge).

## Open questions

- **Teleporting a character.** Removing the player's body and spawning a new one
  moves them, but loses their velocity and makes a new id. If that is awkward in
  practice, a `world.move_character` is the engine change to propose, as a rough edge.

## References

- `examples/roguelike/scripts/potions.lua`: the bottle, thrown and drunk.
- `examples/roguelike/scripts/floor.lua`: the marks, and `floor.check()`'s search.
- `examples/roguelike/materials.cpp`: the roguelike's materials.
