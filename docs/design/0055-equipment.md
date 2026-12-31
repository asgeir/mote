# 0055: Equipment

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-31 |
| **Updated** | 2026-12-31 |
| **Implemented in** | "Implement design 0055: equipment" (2026-12-31) |
| **Related** | [0054](0054-risk-reward-and-retiring.md) (D5: enchanted gear left for this design, and the level a floor is drawn at), [0009](0009-stains-weapons-and-potions.md) (stains and the sword), [0012](0012-items-and-identification.md) (items, unknown until seen), [0043](0043-animated-characters.md) (figures), [0013](0013-monsters.md) (harm), [0018](0018-people-in-the-dungeon.md) (shops) |

## Summary

The roguelike's adventurer has one sword and no armour. Design 0054 made deeper floors
and stronger dungeons richer, but left their best reward, enchanted gear, for this
design (0054, D5). This design adds equipment: what an adventurer wears and wields, how
it protects them and how it wears out in a world of fire and acid, how it is found,
known and shown. Most of it is the roguelike's Lua; one small engine change lets a
character's figure change, so gear can be seen.

- **Three slots:** a weapon, body armour and a cloak, worn outside the pack (D1).
- **Three weapons:** a dagger, a sword and an axe, each a swing of its own (D2).
- **Armour takes a flat amount off each blow** (D3); **a cloak slows stains** and
  shields the armour beneath (D4).
- **Enchantment** from −1 to +3, and at most one **property**, likelier deeper (D5).
- **Unknown until worn** for a minute, or read by a scroll of identify (D6).
- **Gear wears:** acid corrodes iron and fire burns leather and cloth, which eats a
  piece's enchantment down to +0, never the piece; a cloak burns away; a guild mends
  what is worn (D7).
- **Gear is seen:** `world.set_figure(id, name)` gives a character a new figure, and
  the player's is made from what they wear (D8).
- **Found** on floors, carried by the chief, and sold in shops (D9).

## Motivation

The dungeon's rewards (0054) are reputation, gold, and potions and scrolls. None of them
lasts past a few fights, so nothing an adventurer finds makes the next dive safer. Gear
does: a good axe or a coat of mail is a reason to go deeper, and losing it to acid is a
risk the world itself makes.

The world gives gear more to do than most roguelikes do. Harm here comes as blows from
monsters, and as stains from what the player touches: burning, acid, poison (design
0009). Gear can answer both, and can suffer from both.

### Goals

- Gear that changes fights: what is wielded and worn decides how hard a blow lands and
  how much one hurts.
- Gear that meets the cell world: a cloak against stains; acid and fire that ruin gear.
- Better gear deeper and in stronger dungeons, and unknown until learnt.
- Gear seen on the player.

### Non-goals

- More slots: helms, gloves, boots, shields, rings (Open questions).
- Curses that stop gear being taken off.
- Monsters wearing gear.
- Enchanting gear with scrolls (Open questions).

## Prior art

Most game wikis refused automated reads for design 0054; NetHack's and Crawl's loaded for
this one.

- **NetHack's enchantment**
  ([NetHack wiki: Enchantment](https://nethackwiki.com/wiki/Enchantment)): a weapon's
  enchantment adds to its hits and harm, armour's to its armour class. It is learnt
  exactly by a scroll of identify, and roughly from how fights go or from prices.
  *Used* for D5 and D6: a small +N on each piece, learnt by a scroll. *Not used:*
  enchanting with scrolls, a non-goal.
- **NetHack's erosion** ([wiki: Erosion](https://nethackwiki.com/wiki/Erosion)): fire
  burns wood, leather and cloth; acid corrodes iron and copper; water rusts iron. Each
  is up to three levels, each costing 1 of armour or of a weapon's harm, and they stack;
  a worn cloak protects the armour under it from erosion; erodeproof gear is spared.
  *Used* for D4 and D7, almost as it is: here the stains are already in the world, so a
  piece erodes while the player wears the stain. *Not used:* rust from water. A wet
  stain is common and harmless here, and rust from it would make water a punishment.
- **NetHack's armour** ([wiki: Armor](https://nethackwiki.com/wiki/Armor)): seven
  slots, each piece adding its base protection, enchantment on top. *Not used* as seven
  slots: three are enough for the choices this design wants (D1).
- **Dungeon Crawl Stone Soup's armour and egos**
  ([CrawlWiki: Armour](https://crawl.chaosforge.org/Armour);
  [Ego](https://crawl.chaosforge.org/Ego)): six slots; body armour and shields slow the
  wearer; an ego is a named property of a piece ("of poison resistance"), and some
  kinds never have one. *Used* for D5: a piece has at most one property, named in its
  name. *Not used:* armour that slows its wearer, since how fast the player moves is
  their character's, in the engine (design 0008).
- **Design 0012's identification** (D4: a kind is known once what it does is seen).
  *Used* for D6, adapted: a piece's enchantment and property are its own, not its
  kind's, so each piece is learnt by wearing it.
- **Design 0052's blessings,** fireproof and poisonproof. *Used* for D5's properties,
  which do for one piece what a blessing does for a life.

## Decisions

### D1. Which slots

- **A (recommended): three, a weapon, body armour and a cloak, worn outside the pack.**
  Each a choice that matters: the weapon decides blows, the armour how much a blow
  hurts, the cloak how stains reach the player (D4). Worn gear is out of the pack's nine
  slots, so wearing doesn't cost carrying. E on a piece in the pack wears it, and what
  was worn there goes into the pack, or onto the floor if the pack is full.
- B: NetHack's seven. More to find; but helm, gloves and boots would each be a little
  more protection, the same choice again.
- C: a weapon only. Least to build; but armour is where the cell world's harm meets gear.

*Decided (2026-12-31):* A, as recommended.

### D2. What weapons there are

- **A (recommended): three kinds, each a swing of its own: a dagger, a sword and an axe.**
  The sword's swing (design 0009, D5) is a quarter circle with a reach, a cut's width, a
  length in ticks and a push; each kind sets them, and its harm:

  | Kind | Reach | Cut | Ticks | Harm | Push |
  |---|---|---|---|---|---|
  | dagger | 6 | 1 | 5 | 12 | 25 |
  | sword | 8 | 2 | 8 | 20 | 40 |
  | axe | 9 | 3 | 12 | 30 | 60 |

  The sword is as now. A dagger is quick and short, an axe slow, wide and heavy, and it
  cuts more of a door. An enchantment adds 4 harm a point (D5).
- B: the sword only, enchanted. One swing to tune; but nothing to choose between.
- C: weapons that throw or shoot. A bow wants arrows as bodies in flight, aiming and
  ammunition: a design of its own.

*Decided (2026-12-31):* A, as recommended.

### D3. What armour does against blows

- **A (recommended): each piece takes a flat amount off each blow, and a blow always
  does at least 1.** Body armour of leather takes 2, of mail 4; a cloak takes 0, unless
  enchanted; each point of enchantment takes 1 more, and each level of erosion 1 less
  (D7). A goblin's 8 against mail +1 is 3. A flat amount suits few, sizeable blows: a
  rat's 3 is nearly stopped by mail, a chief's 12 is not.
- B: a share off each blow, a tenth a point. Even against every monster; but a rat's
  bite and a chief's blow are cut alike, so armour never makes weak monsters harmless.
- C: a chance to turn a blow aside. Exciting, but the player can't see their armour at
  work, and a run of luck decides a fight.

*Decided (2026-12-31):* A, as recommended.

### D4. A cloak and the stains

- **A (recommended): a cloak slows the stains from what the player touches, and keeps
  the armour beneath from eroding.** While worn, a stain from touching fills in two
  seconds rather than one (design 0009: a second to fill), so a dash through fire or
  acid costs half as much. A cloak erodes in the armour's place (D7), and a cloak of
  cloth or leather, burnt through, is gone. Water, oil and darkvision fill as before.
- B: a cloak is armour of 1. Simple, but the same choice as body armour.
- C: a cloak keeps a stain off entirely, while it lasts. Strong, and every cloak then
  burns away in the first fire.

*Decided (2026-12-31):* A, as recommended.

### D5. Enchantment and properties

- **A (recommended): enchantment from −1 to +3, and at most one property, both likelier
  at a deeper level.** At design 0054's level L, a piece is +0 most often, +1 from level
  2, +2 from 4 and +3 from 7, and −1 with a chance of a tenth at any level. A piece has a
  property with a chance of L / 20, at most a half. The properties:
  - a weapon's: *of fire*, which sets what it hits burning; *of venom*, which poisons it;
  - armour's or a cloak's: *of warding*, whose wearer's burning does half its harm;
    *of the healthy*, poison half; *proofed*, which never erodes.

  Properties stay inside what the game does now: stains it already has.
- B: enchantment only. Fewer rules; but every piece is a number, and none meets the
  world.
- C: properties of any kind (speed, light, levitation). Fuller; each needs its own rule,
  and some (speed) the engine's.

*Decided (2026-12-31):* A, as recommended.

### D6. How gear becomes known

- **A (recommended): a piece is unknown until worn or wielded for a minute, or until a
  scroll of identify is read on it.** Unknown, it shows its kind and material, "a
  sword", "a coat of mail"; known, "a +2 sword of fire". A minute is 3,600 ticks of
  play worn, counted on the piece, so a piece half-learnt keeps its count. A shop's
  price is by kind and material, not enchantment (design 0018, D6), so it tells
  nothing. A −1 piece can be taken off, unlike NetHack's cursed ones.
- B: known when its effect is seen, as potions are (design 0012, D4): a weapon when it
  hits, armour when it is hit. Quick and natural, but a +1 is learnt from one blow, so
  nothing is ever unknown for long.
- C: known when picked up. Simplest, and no gamble in wearing what was found.

*Decided (2026-12-31):* A, as recommended.

### D7. Gear wearing out

- **A (recommended): acid corrodes iron, fire burns leather and cloth, three levels
  each.** While the player is burning, the outermost piece that burns erodes a level
  every 5 seconds: the cloak, else leather armour; while acid is on them, the outermost
  iron piece: mail, else the weapon. Each level is 1 less protection or 4 less harm.
  At the third, a cloak is gone; armour and weapons stay, worn out. A proofed piece
  (D5) never erodes. The name says it: "a burnt cloak", "a very corroded axe".
- B: no erosion. Gear only gets better; but fire and acid, the world's own dangers,
  touch everything but what the player wears.
- C: gear breaks after so many blows. A clock with no story; and no other game rule
  counts uses.

*Decided (2026-12-31):* A′: wear eats a piece's bonus, never the piece, and a guild
mends it. The maintainer's reason: destroying gear is only fun if the player can
recover. Falling into acid on the deepest floor and climbing out with a weapon as good
as a toothpick means the run was lost in the acid, and the rest only rubs it in. So:
- each level of wear takes 1 off the piece's enchantment as it counts in fights (D3,
  D2's 4 harm a point), but never below +0: a +2 sword worn three levels fights as a
  plain sword, and a +0 piece loses nothing. Its name still says how worn it is;
- a cloak still burns away at the third level: it is the layer meant to be lost, and
  costs protection from stains, not the means to fight;
- any guildmaster's window offers to mend what the adventurer wears, 15 gold a level,
  so mending is on the way home, where deeds are recorded (design 0054, D7).

This changes how D2's and D3's "a level of erosion" counts: against the enchantment,
to +0 at the least.

### D8. How gear is seen

- **A (recommended): the engine gains `world.set_figure(id, name)`, and the player's
  figure is made from what they wear.** A character keeps the figure it was spawned
  with: `World::define_figure` says so, and `CharacterDef::figure` is read once, at the
  spawn. `set_figure` changes it, keeping the animation playing if the new figure has
  it, else starting the engine's choice; `""` takes it away. In the roguelike, the
  player's figure gains a letter for the torso, whose material is the armour's (cloth,
  leather or iron), and cells for a cloak on the back, air without one. Wearing
  something defines `"player:<torso>:<cloak>"`, once each, and sets it.
- B: the game respawns the player in the new figure where they stand. No engine change;
  but a respawn loses the body's speed and contacts mid-fight, and its id, which the
  game's tables key by.
- C: gear isn't drawn. Nothing to build; the HUD says what is worn.

*Decided (2026-12-31):* A, as recommended.

### D9. Where gear comes from

- **A (recommended): floors, the chief and shops, by design 0054's level; and every
  adventurer sets out with a sword.** A fifth of a floor's items are gear: a weapon,
  armour or a cloak, a third each, its material by level (mail from level 3), its
  enchantment and property by D5. The goblin chief (0054, D4) carries a piece drawn two
  levels deeper, which falls where it dies. A shop sells gear at prices by kind and
  material: a dagger 15, a sword 40, an axe 60, leather 30, mail 90, a cloak 20. A new
  adventurer has a +0 sword, known, and no armour.
- B: shops only. A player buys their way to safety, and the deep floors give nothing new.
- C: the chief only. A goal for each dungeon, and nothing to find on the way.

*Decided (2026-12-31):* A, as recommended.

## Design

As recommended, with D7's floor on wear and mending at a guild.

**Gear** (D1, D2, D5): an item of class `weapon`, `armour` or `cloak`:
`{ class, kind, material, enchant, property, erosion, worn_ticks, known }`. Kinds:
weapons `dagger`, `sword`, `axe`; armour `leather`, `mail`; a cloak `cloak`, of cloth
or leather. `gear.lua` holds the kinds' numbers, `gear.draw(r, level)`,
`gear.name(game, item)`, `gear.protection(game)`, `gear.harm(item)` and the swing's
numbers for `sword.lua`, which takes them in place of its constants. `game.worn` is
`{ weapon, armour, cloak }`, items or nil, kept with the adventurer as the pack is. A
piece lies on a floor as a small body of its material, as an item does.

**Blows** (D3): `creatures.hurt` of the player takes `gear.protection(game)` off `harm`,
to at least 1. A weapon of fire or venom sets the stain on the creature it hits, as a
slime's bite does on its target.

**Stains** (D4, D5, D7): `stains.update(s, touching, blessing, worn)` fills a stain
from touching at half the rate under a cloak, and halves burning's or poison's harm for
warding or the healthy. `gear.erode(game)`, each tick, counts the seconds of burning or
acid and erodes the piece D7 names every 5. A piece's enchantment in fights is
`math.max(0, enchant - erosion)` for one above +0, and `enchant` for a −1 piece.

**Mending** (D7): `guild.window` gains "Mend what you wear", priced at 15 gold a level
of wear on the pieces worn, which sets their `erosion` to 0.

**Knowing** (D6): each tick, each worn piece's `worn_ticks` grows; at 3,600, `known`.
The scroll of identify (design 0012, D5) makes one unknown thing known, as now: a kind
of potion or scroll, or a piece of gear worn or in the pack.

**The figure** (D8): `World::set_figure(BodyId, std::string_view)` and Lua's
`world.set_figure(id, name)`; Sonde's characters table, which shows a figure's
animation and frame, gains a column for its name.
`figures/player.lua` gains `t` for the torso and `k` for the cloak's cells, and
`gear.figure(game)` defines and sets the player's.

**Finding** (D9): `items.draw` gives gear a fifth of the time, by level; the chief's
piece; shop stock; a new adventurer's sword. A new material, iron, a solid, for mail,
blades and axe heads.

**Saves:** a world made before this design has no `game.worn`: its adventurer is given a
+0 sword, known, when the world is opened.

## Alternatives considered

- **Gear in the pack's slots,** worn where it lies. No new rows on the HUD; but nine
  slots then hold gear as well as potions, and wearing costs carrying.
- **Gear as the engine's,** a character's equipment in `CharacterDef`. Monsters could
  wear it too; but what gear does is the game's rules, and the engine knows no harm.

## Open questions

- More slots: helms, boots, gloves, shields, rings.
- Enchanting: scrolls of enchant weapon or armour, a smith in a settlement.
- Mending away from a guild (D7): oil on rust or corrosion, as NetHack's, once oil has
  a use worth its risk.
- Monsters that wear gear, and drop it.
- A bow, and weapons thrown (D2, C).
- Rust from water (D7), if wet ever needs a cost.

## References

- `examples/roguelike/scripts/sword.lua`: the swing.
- `examples/roguelike/scripts/creatures.lua`: `creatures.hurt` and `creatures.bite`.
- `examples/roguelike/scripts/stains.lua`: stains and their harm.
- `examples/roguelike/scripts/items.lua`: items, `items.draw`, names and prices.
- `examples/roguelike/scripts/figures/player.lua`: the player's figure.
- `src/bodies/figures.cpp`: `World::define_figure`, and a character's figure.
- `include/mote/world.h`: `CharacterDef::figure`.

## Implementation notes

All in "Implement design 0055: equipment" (2026-12-31).

- **A cloak halves a stain by halving how much of it there is.** A stain's harm is the
  same while it is on, whatever its amount (design 0009), so filling it at half the rate
  alone would cost a dash through acid as much as before. Half the stain wears off in
  half the time, so the harm after the dash is halved. Fire catches at once, so under a
  cloak it catches at half, and goes out in half the time.
- **Acid corrodes mail unless a cloak covers it, and then the weapon.** D7 named mail,
  else the weapon; D4 says a cloak keeps the armour beneath from wearing. Both hold: a
  cloak isn't iron, so acid passes it by, and the weapon, held outside it, corrodes. A
  proofed cloak doesn't burn, and spares the armour beneath from fire too.
- **`set_figure` fits the body the character was made with.** A character's cells are a
  box as big as its capsule and its first figure, fixed at the spawn (design 0043, D7).
  A new figure must fit that box, and be as odd or even in width; one that doesn't is
  refused, and `set_figure` returns false. A figure taken away leaves the capsule's
  cells, as a character made without one has. The player's figures are all its own
  size, 8 by 16.
- **The player's figures are made from `figures/player.lua`** by `gear.lua`: its tunic,
  rows 6 to 10, in the armour's material (cloth without armour), and a cloak in the cells
  its arms leave free down its back. Each is defined the first time it is worn, named
  `player:<torso>:<cloak>`, such as `player:iron:leather`.
- **Pieces lie flat:** a blade on its grip one cell high, an axe, a coat and a cloak two.
  An axe first stood up, its iron head on top, and toppled and rolled; the test of a
  floor left and come back to counted its wood differently, since it was still moving
  when the floor was left.
- **Names in `gear.lua`:** the Design section's `gear.erode` is `gear.tick`, which also
  counts the minute worn, and `gear.figure` is `gear.dress`.
- **Leather armour is "a leather coat",** as mail is "a coat of mail".
- **A shop's piece is paid for before it is worn:** wearing it would take it out of the
  pack, where what is owed is counted (design 0018, D7).
- **Items are drawn** almost half potions, a fifth scrolls, an eighth torches and a fifth
  gear, so floors and shops hold fewer potions than before.
- **The goblin chief's party moved** (design 0054, D4). Through Sonde, a floor whose
  amulet lay at x 12 had its chief at x 0, inside the wall, and a goblin at x -12: the
  chief sank through 24 cells of brick, and the dagger it dropped at its death lay
  inside the brick, out of reach. The chief and its goblins now stand 12, 24 and 36
  cells from the amulet, on its side toward the floor's middle, and an item dropped by
  the world's edge lies inside it. That anything made in rock sinks through it unseen is
  in [docs/rough-edges.md](../rough-edges.md).
- **The roguelike's tests shared folders.** With this design's tests, two tests failed
  at once in `check.py pre-push`, one with `remove_all: Directory not empty`. Each test
  case runs in a process of its own, several at once, and the temporary saves folder was
  named by a count and an object's address, the same in each process. It now has a
  random number of the process's in its name; the problem is a row of
  [reviewing.md](../guide/reviewing.md#problems-we-have-actually-hit)'s table.
- **Tried** in the `dev` build through Sonde:
  - a coat of mail and a leather cloak of warding, put on with E, showed on the HUD, and
    the player's cells were iron on the torso and leather down the back;
  - fire at the player's feet for six seconds, under that cloak, caught at 0.5 and did
    2.5 health a second, 15 in all, and the cloak was "a burnt leather cloak" at five;
  - a new world's dungeon 1 had a cloth cloak on floor 1, none on floor 2, an axe and a
    coat of mail on floor 3, four pieces on floor 4 and one on floor 5, all lying still,
    and the chief there carried a dagger;
  - a +1 dagger of venom took a rat from 100 to 83 in one swing (16, and its poison),
    a swing of 5 ticks at reach 6;
  - a new adventurer at their guild, in a very corroded +2 coat of mail with a corroded
    sword, was offered "Mend what you wear, 45 gold"; mended, the mail was "a +2 coat of
    mail", protecting 6.
