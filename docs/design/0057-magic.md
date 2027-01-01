# 0057: Magic

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-31 |
| **Updated** | 2026-12-31 |
| **Implemented in** | "Implement design 0057: magic" (2026-12-31) |
| **Updated by** | [0058](0058-aiming-from-the-hands.md) (D10's bindings, and where a spell starts) |
| **Related** | [0040](0040-effects.md) (effects), [0041](0041-an-effects-editor.md) (the effects editor), [0012](0012-items-and-identification.md) (scrolls), [0017](0017-minds-goals-and-plans.md) (minds), [0052](0052-the-mountaintop-temple.md) (the temple), [0054](0054-risk-reward-and-retiring.md) (risk and reward), [0055](0055-equipment.md) (equipment) |

## Summary

The roguelike gets magic: spells an adventurer casts again and again, learnt by finding
places, not by grinding. The maintainer's idea is the core of it: a wizard's spells come
from a tome they carry, and new spells, or changes to old ones, come from travelling to
hidden temples and dungeons.

- **Spells live in a tome** the adventurer carries outside the pack, which can't be lost
  in a run (D1).
- **Every adventurer sets out with a tome** holding one spell, a bolt of fire (D2).
- **A spell is runes put together:** a form, an element, and modifiers. The game builds
  its effect (design 0040) from them, so a spell acts on the grid, as fire and water do
  (D3, D4).
- **Casting costs mana,** a meter that fills again in 20 seconds; worn iron makes spells
  dearer (D5).
- **Runes are found at the heart of hidden places,** a temple's shrine and a dungeon's
  amulet floor; a scroll's spell can be copied into the tome at a guild, for gold (D6).
- **The tome is written at a guild or a shrine,** places of rest, as Noita's wands are
  edited only in the Holy Mountain (D7).
- **A wizard grows by exploring,** not by casting: by the runes they have found (D8).
- **A goblin shaman casts** from the same runes, through the planner (D9).
- **C casts the open page toward the pointer,** X turns the page (D10).

## Motivation

The roadmap's entry asks how players and the world's people use magic, how a player
advances their knowledge of it, how spells are learnt and what they cost, and how their
look and effects are made. The game has the pieces, but no magic:

- **Spells exist, once each.** The scrolls of fire and of fire bolts (designs 0012,
  0040) play effects from the effects folder, and are used up.
- **The engine can make any effect.** Effects are Lua data (design 0040), which the game
  can define at run time with `world.define_effect`, and the effects editor (design
  0041) shapes them by eye.
- **The world simulates what a spell would touch.** Fire burns, water flows and douses
  it, acid eats, stone falls, and light changes what anyone sees (design 0020).
- **Places want a reason to visit.** The temple's shrine gives a blessing (design 0052,
  D5); the lost city and the necromancer's tower are next on the roadmap. A spell
  found at a place's heart is a reward a dungeon's floors don't give.
- **The game has no experience levels.** An adventurer grows by deeds (reputation,
  design 0054), gear (design 0055) and blessings. Magic should grow the same way.

The review guide's rule for the game's rules applies throughout: friction, not walls. A
wizard should never be left with nothing to cast, or lose all their magic to bad luck.

### Goals

- An adventurer can cast from the start, and finds more magic by exploring.
- Spells act on the world, not only on health: they burn, flood, build and light.
- A spell's look and effect come from its parts, without an effect file per spell.
- The world's creatures can cast, through the same parts.

### Non-goals

- Classes. Any adventurer may cast, as any may wear mail.
- Spells for the necromancer and the lost city's guardians: their places' designs.
- Temperature: frost and heat wait for the roadmap's temperature design.
- Sound for spells, beyond what effects already play.

## Prior art

- **NetHack** ([Spellcasting](https://nethackwiki.com/wiki/Spellcasting),
  [Spellbook](https://nethackwiki.com/wiki/Spellbook)): spells are learnt by reading
  spellbooks, with a chance of failing that depends on intelligence, experience level
  and the book's level; a failed reading can paralyse or harm. A spell costs energy, 5
  times its level, and nutrition. It is known for 20,000 turns, then forgotten.
  Casting fails by a chance that metal armour raises. *Used:* armour as a cost of
  magic (D5), but as a higher price, not a chance to fail. *Not used:* forgetting, and
  failure by chance, which take a spell from the player at random: walls.
- **Noita** ([Wands](https://noita.wiki.gg/wiki/Wands),
  [Spells](https://noita.wiki.gg/wiki/Spells)): spells are put in wands, which cast
  them in order; modifier spells change the next spell; each costs mana, which the wand
  refills over time. Spells come from wands found, chests, shops and special places.
  Wands can usually only be edited inside the Holy Mountain, between areas. *Used:*
  modifiers (D3), mana that refills (D5), spells found in special places (D6), editing
  only in certain places (D7). *Not used:* free sequences of any length, which make
  Noita's spells hard to predict.
- **Dungeon Crawl Stone Soup** ([Spellcasting](http://crawl.chaosforge.org/Spellcasting),
  [Spell success](http://crawl.chaosforge.org/Spell_success)): schools of magic, a
  skill that gives spell levels and mana, and a failure chance from skills,
  intelligence, the spell's level and armour's encumbrance. *Not used:* skills, which
  grow with use and experience, and the game has neither (D8).
- **Mote's own:** design 0040 left "wands and spell-building" to a game, and gave it
  effects as data (*used*, D3); design 0053's lift is a meter that drains and fills
  (*used* for mana, D5); design 0017's throw is the planner action a caster's spell
  follows (*used*, D9).

## Decisions

### D1. Where spells live

- **A (recommended): in a tome the adventurer carries, outside the pack.** The
  maintainer's idea. It holds up to five spells, a page each, and one page is open.
  Like worn gear (design 0055, D1), it takes no slot of the pack, and it can't be
  dropped, thrown, burnt or corroded: losing a wizard's magic to a pool of acid would be
  a wall. It goes with its adventurer when they die, and lies with their remains
  (design 0051, D5), where a later adventurer may read it (D6).
- B: spells known by the adventurer, learnt from spellbooks, as NetHack and Crawl do.
  No object to carry, but nothing to see, and the maintainer's idea has the tome.
- C: wands and staffs, each holding spells, as Noita's. Several things to find and
  swap; but a wand can be lost, and a spell is then lost with it.

*Decided (2026-12-31):* A, as recommended.

### D2. Who sets out with magic

- **A (recommended): every adventurer, with a tome holding a bolt of fire.** As every
  adventurer sets out with a sword (design 0055, D9), every one can cast from the start,
  so magic is something to grow, not to find first. A bolt of fire is a spell the game
  already has, as a scroll.
- B: a tome bought at a guild or found, so magic is a path chosen. Gives a choice; but
  an adventurer without one has no way to try magic before paying for it.
- C: an empty tome. Fills from the first place found; nothing to cast until then.

*Decided (2026-12-31):* A, as recommended.

### D3. What a spell is

- **A (recommended): runes put together: a form, an element, and up to two
  modifiers.** The form says how it goes (a bolt, a burst round the caster), the element
  what it is (fire, water), and modifiers change it (further, wider). The game builds an
  effect (design 0040) from them when the page is written, and defines it with
  `world.define_effect`, so any combination looks and acts as its parts say, without a
  file for each. Changing a spell is changing a rune.
- B: whole spells, each an effect file, as the scrolls are. Each looks exactly as made,
  in the effects editor; but every new spell is a file, and "changing a spell" has no
  meaning.
- C: Noita's: any sequence of spells and modifiers. The most to discover; but a page's
  outcome is hard to read, and hard to balance.

*Decided (2026-12-31):* A, as recommended.

### D4. The first runes

- **A (recommended): two forms, five elements, three modifiers.**
  - Forms: a **bolt**, which flies toward the pointer and acts where it hits; a
    **burst**, which acts all round the caster.
  - Elements, each something the grid already does: **fire** (fire cells, which burn),
    **water** (water cells, which douse and flow), **stone** (stone cells, which build
    a step or a wall), **acid** (acid cells, which eat), **light** (a light that
    lasts, for seeing in the dark, and harm to nothing).
  - Modifiers: **further** (a bolt flies twice as far), **wider** (twice as many cells,
    a burst twice the radius), **twice** (cast twice, a moment apart).

  Ten spells from the forms and elements, and more with modifiers. Stone and water
  make spells tools as well as weapons: a bridge over acid, a flood to put out a fire.
- B: forms and elements only, no modifiers. Simpler; but the maintainer's idea of
  modifying a spell has nothing to work with.
- C: more forms now (a rain from above, a touch). More to find; each needs its own
  effect template, and two are enough to try the system.

*Decided (2026-12-31):* A, as recommended.

### D5. What casting costs

- **A (recommended): mana, a meter of 100 that fills again in 20 seconds; worn iron
  makes spells dearer.** A spell's cost is its form's and element's, raised by each
  modifier: a bolt of fire costs 25, a burst 40, and each modifier multiplies the cost
  by 1.5. A spell that costs more than the meter holds can't be cast, and says so. Each
  piece of iron worn (mail, an iron weapon) multiplies costs by 1.25, so a wizard in
  mail with an axe pays about 1.56 times as much: a choice between armour and magic,
  without classes and without a chance to fail.
- B: charges per spell, refilled at rest. Like Noita's limited spells; but a page
  could be empty in a fight, and each needs its own count.
- C: health, as blood magic. Simple; but it ties magic to the one meter the player
  must guard.

*Decided (2026-12-31):* A, as recommended.

### D6. How runes and spells are gained

- **A (recommended): a rune from each hidden place's heart; a scroll's spell copied at a
  guild.**
  - At the temple's shrine (design 0052, D5) and on a dungeon's amulet floor, a
    tablet, drawn from the world's seed, teaches one rune when read (E). A place keeps
    its rune for each adventurer who comes, so a later one may learn it too.
  - A scroll of a spell the runes can make (fire, fire bolts) can be copied into an
    empty page at a guild, for 30 gold, using the scroll up.
  - A dead adventurer's tome, found with their remains, teaches the runes they knew.

  The far places give what nothing else does; the guild gives early magic within
  reach, for a price.
- B: places only, as the maintainer's idea has it. Purest; but early on, every new
  spell is a journey.
- C: buy runes at guilds as well. Quicker; but then exploring is one way of many.

*Decided (2026-12-31):* A, as recommended.

### D7. Where the tome is written

- **A (recommended): at a guild or at a temple's shrine.** There the adventurer writes a
  page from the runes they know, or changes one, for free. Both are places of rest,
  and there is a guild in every settlement: writing is a reason to go home, not a
  journey. Noita edits wands only in the Holy Mountain for the same reason: building
  spells is done between dangers.
- B: anywhere. No reason to return; and writing a page in a fight is a pause in a
  real-time game.
- C: only at shrines. Every change a long trip: a wall, for a rune already learnt.

*Decided (2026-12-31):* A, as recommended.

### D8. How a wizard grows

- **A (recommended): by the runes they have found, and nothing else.** Knowledge of
  magic is the set of runes an adventurer knows; each one found makes new spells
  possible. Casting more doesn't make a spell stronger, so there is no reason to cast
  at nothing. It fits a game without experience levels (design 0054).
- B: A, and practice: an element cast often grows cheaper. Rewards using magic; but
  rewards casting at walls too.
- C: experience levels with more mana. The usual way; but the game has no levels, and
  adding them is a design of its own.

*Decided (2026-12-31):* A, as recommended.

### D9. Who else casts

- **A (recommended): a goblin shaman, on a dungeon's deeper floors, from the same
  runes.** Its mind (design 0017) has a `cast` action, as it has `throw`: seeing its
  foe, with mana enough, it casts a bolt from its own short tome, drawn by depth. Its
  mana fills as the player's does. Slain, it drops a scroll of one of its spells,
  which a guild copies (D6). The necromancer and the lost city's guardians come with
  their places.
- B: casters with special attacks, not spells. Simpler per creature; but the player
  can't learn from them, and two kinds of magic to keep.
- C: none yet. Smaller; but magic only the player has is magic nobody sees used
  against them.

*Decided (2026-12-31):* A, as recommended.

### D10. How a spell is cast

- **A (recommended): C casts the open page toward the pointer, X turns the page; on a
  gamepad, the left trigger and the d-pad's down.** Toward the pointer, as Q throws.
  The HUD shows mana under health, and the open page's spell by name. The keys are
  free; a page is turned rather than chosen by number, because 1 to 6 are the pack's.
- B: cast with the pack's number keys, a spell as an item. One way for both; but
  spells and items would share six slots.
- C: a menu of spells. Clear; but a pause in a real-time fight.

*Decided (2026-12-31):* A, as recommended.

## Design

As recommended.

**The tome** is `game.tome`, kept with the adventurer: `{ pages = { spell, ... }, open
= n }`, five pages at most, and `game.runes`, the set of runes known. A spell is `{ form,
element, modifiers = { ... } }`. A new module, `magic.lua`, holds the runes, their
costs, and `magic.effect(spell)`, which builds the spell's effect from templates:

- a bolt is a projectile, as `effects/fire_bolt.lua`, its trail and hit the element's;
- a burst is a ring of the element's cells and light round the caster;
- an element gives a material to spawn, a light's colour, and sparks;
- further doubles a bolt's lifetime, wider doubles cells and radius, twice repeats the
  effect.

The effect is defined as `spell:<form>:<element>:<modifiers>`, once, the first time it
is needed. Harm is the element's, through the stains and the grid as now (fire burns,
acid eats), and a bolt's hit harms as a scroll's bolt does.

**Mana** is `game.mana`, 0 to 100, filling 5 a second, shown as a bar under health.
`magic.cost(game, spell)`: form and element costs, times 1.5 for each modifier, times
1.25 for each worn piece of iron. Casting (C) checks the cost, spends it, and plays the
effect from the player toward the pointer.

**Runes found:** each temple and dungeon draws one rune from the world's seed, not one
the starting tome has. A stone tablet stands by the shrine, and by the amulet; E reads
it. The history records the first time an adventurer learns each rune.

**Writing:** at a guild or shrine, the window gains a Tome tab: each page's form,
element and modifiers, chosen from the runes known; copying a scroll for 30 gold.

**The shaman:** a monster kind of `monsters.lua`, from floor 3, with a tome of one or
two bolts and a `cast` action in its mind; it drops a scroll when slain.

**Old saves:** an adventurer from before this design is given the starting tome and
full mana when the world opens, as 0055 gave the sword.

## Implementation notes

All in "Implement design 0057: magic" (2026-12-31).

- **The Tome tab is a part of the window, not a tab.** The scripts' `ui` has windows,
  text, bars and buttons, and no tabs, so the tome's pages and their buttons follow the
  guild's and the shrine's own, in the same window. Each page's form, element and
  modifiers are changed by a button each, which turns to the next one the runes known
  allow; the modifiers go through none, each alone, and each pair. A rough edge records
  the missing tabs.
- **Who cast a spell is kept by the game.** An effect event says which effect it came
  from, and not who played it, though the engine keeps that (`by`) for the projectile's
  own sake. The game keeps the caster of each spell it plays in `keep.casts`, by the
  effect's id, and forgets it when the effect ends. A rough edge records it.
- **The cost is a form's and an element's,** so that D5's two figures come out: a bolt
  15 and a burst 30; fire 10, water and light 5, stone and acid 15. `magic.cost(spell,
  worn)` takes what is worn rather than the game, so a shaman's spells cost the same way
  with nothing worn.
- **`magic.effects(spell)`, not `magic.effect`:** a spell is three effects, the spell, what
  its bolt does where it lands, and what each of a burst's flights does, all named after
  the spell. A burst is short flights all round the caster, as the scroll of fire's is,
  rather than a ring of cells: each flight stops at what it meets, so a burst doesn't
  fill a wall or a creature with its element. A burst of light is a light about the
  caster for 20 seconds. Twice plays the same parts again 15 ticks later.
- **A spell's bolt starts at the caster's middle,** where the pointer is aimed from.
  Started 6 cells higher, as the scroll of fire bolts' is, a bolt aimed at a rat passed
  over it. The engine lets an effect through its caster's own cells, so starting inside
  the caster is safe.
- **What a spell's bolt hits is hurt by its element:** fire 4, as the scroll's bolt; stone
  6; acid 2, as its acid goes on eating; water and light nothing. Each of a burst's
  flights harms what it hits, never the caster.
- **A tablet stands on the nearest floor with room for it,** searched outward from the
  shrine or the amulet: at least 22 cells from the shrine, beyond E's reach, so E at
  each does its own thing; at least 8 from the amulet. It is a body of stone, found by
  its id. A temple or an amulet's floor kept before this design
  gets its tablet when it is next entered. A place's rune is drawn from the world's seed
  and the place, so it is the same for every adventurer.
- **The history records each rune learnt,** from a tablet or a dead adventurer's tome,
  with no worth: learning is not a deed for the honours.
- **The shaman** has 24 health, flees at 8, and casts a bolt of fire, and from level 5
  (a deeper floor or a stronger dungeon) a bolt of acid too. It carries a scroll of fire
  bolts, which falls where it dies, as a creature's pack does. It looks like a goblin:
  it has no figure of its own yet.

- **A place's rune was the same draw as other places', fixed afterwards.** Each place's
  rune was a pick from `random.new(seed, key)`, which starts from the seed XOR a number
  from the key; xorshift is linear, so two keys' first picks differ by the same bits in
  every world. Dungeons 1 and 3 and the temple taught the same rune in every world. Found
  while implementing design 0071, and fixed in "Fix the rune draw: each place's rune a
  draw of its own" (2027-01-01): `random.mixed` hashes the seed and the key together
  first, with MurmurHash3's finaliser, and two places now agree in about one world in
  eight. A tablet already standing keeps the rune it had.

## Alternatives considered

- **Magic as consumables only,** more scrolls and wands: no system to learn; the
  roadmap asks for one.
- **Elements combining by contact,** as Magicka's: rich, but its own design, and the
  grid already combines materials (fire and water make steam).
- **Spells as gear,** a staff worn in the weapon slot: makes magic and swords exclusive
  by slot, where D5 makes it a cost.

## Open questions

- Which runes the necromancer's tower and the lost city teach, and whether the tower's
  blight is a spell.
- Whether the tome's pages should grow (a sixth page as a deed's reward).
- Frost and heat, once temperature is in the grid.
- Whether villagers and adventurers of the world cast, and whether a guild teaches
  them.

## References

- `examples/roguelike/scripts/scrolls.lua`: the scrolls of fire and fire bolts.
- `examples/roguelike/scripts/effects/`: the effects the scrolls play.
- `examples/roguelike/scripts/creatures.lua`: the planner's actions, `throw` among them.
- `examples/roguelike/scripts/temple.lua`, `guild.lua`: the shrine and the guild's
  window.
