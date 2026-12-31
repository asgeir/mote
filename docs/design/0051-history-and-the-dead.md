# 0051: History and the dead

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-31 |
| **Updated** | 2026-12-31 |
| **Implemented in** | "Implement design 0051: history and the dead" (2026-12-31) |
| **Updated by** | [0054](0054-risk-reward-and-retiring.md) (D1: an adventurer retires when the player chooses, at any guild) |
| **Related** | [0047](0047-a-world-to-explore.md) (the requirements: this is its step 4, and its D6 on a world that outlives a run), [0050](0050-settlements.md) (settlements, their news and the guild's jobs), [0049](0049-the-world-map-and-travel.md) (the world's folder, its index and the adventurers), [0018](0018-people-in-the-dungeon.md) (people: the lost adventurer), [0046](0046-saving-to-disk.md) (plain data on disk) |

## Summary

Design 0047 settled that a world outlives its adventurers, and that what one did stays:
where they fell, what they carried, and a history the player can read (D6). Designs 0049
and 0050 built the world that outlives them, with its places, clock, settlements and
news. This is step 4 (0047, D9): the world's history, and what a dead adventurer leaves
behind. All of it is the roguelike's Lua, through the engine's public API.

- Each adventurer has **a name**, and a home: the settlement they set out from (D1).
- The world keeps **a history**: a line for each thing worth remembering, with its day,
  in a file of its own beside the index (D2, D3). It is read in **a chronicle**, a
  window from the worlds screen and from the guildmaster (D4).
- An adventurer who dies leaves **their remains** where they fell, with everything they
  carried, for the next to find (D5). No ghost, yet (D6).
- Their home **hears of it**, and its guild posts **a job to bring their remains home**
  (D7).
- An adventurer who wins **retires to their home**, where the next can meet them (D8).

## Motivation

A world outlives its adventurers (0047, D6), but only its places show it. When an
adventurer dies, the floor they died on is written as it was, without them; their pack
goes with them; and nothing says who they were, what they did, or how they died. The
next adventurer starts in a settlement that doesn't know the last one existed. A win
leaves `index.won`, a flag. The settlements' news (0050, D10) keeps ten lines each, and
forgets the rest.

Goals:

- A dead adventurer's things stay in the world, where they fell, to be found.
- The world remembers who did what, in order, for as long as it lasts, and the player
  can read it in the game.
- Adventurers are people with names, whom the world and its settlements talk about.
- Each run makes the next one's world different in a way the player can see: a body to
  find, a job about the last adventurer, a retired hero in the street.

Non-goals:

- Bones shared between players or worlds: a world is one player's (0047).
- A history made before the first adventurer, as Dwarf Fortress makes one: the world's
  history starts when it is made.
- A screen of the game's own look: the chronicle is a `ui` window, as the guild's board
  is, until a game's own interface (the roadmap's Later).
- Undead adventurers (D6).

## Prior art

- **NetHack's bones files** ([NetHack wiki: Bones](https://nethackwiki.com/wiki/Bones)):
  a hero who dies on an eligible level, with a chance that grows with depth and none
  above level 4, leaves the level as it was, with a headstone on the spot, their
  inventory there, and a named ghost or an undead of the kind that killed them. Most of
  the items are cursed, names are cleared, and artifacts become ordinary. A later game
  that reaches that level loads the bones with a chance of 1 in 3, and the file is used
  up. *Used* for D5: the remains, with all they carried, where they fell. *Not used:*
  the chance, the cursing and the file used up. They stop a player farming their own
  deaths across games, and keep bones a surprise in a game of their own; here a world
  is one player's, its floors are kept already, and the dead adventurer is the player's
  own last run. The ghost is D6.
- **Dungeon Crawl Stone Soup's player ghosts**
  ([CrawlWiki: Player ghost](https://crawl.chaosforge.org/Player_ghost)): a dead
  character, not on the first two levels, becomes a ghost with its health, defences,
  speed, resistances and most of its spells, met later in vaults made for them, used up
  when killed. Strong ghosts are as strong as the depth's uniques. *Watched*, for D6:
  a ghost made from the adventurer is a monster balanced by what they were, which this
  game's monsters aren't yet.
- **Dwarf Fortress's legends mode**
  ([wiki: Legends](https://dwarffortresswiki.org/index.php/Legend)): the history of a
  world and of everyone who lived in it, read in a mode of its own. Read for design 0047
  (D6), which chose it as the model; its page refused to load for this document (HTTP
  429), so nothing more is taken from it here. *Used*, as in 0047, for D2 and D4: a
  world's history kept and read.
- **Caves of Qud's sultans** ([wiki: Sultan](https://wiki.cavesofqud.com/wiki/Sultan)):
  a world's past rulers have generated histories, learned piece by piece from statues
  and engraved items, each piece noted in the player's journal. *Not used* now: history
  learned from things in the world needs a journal and things to learn from. The
  remains (D5) could later carry their owner's story this way.
- **Design 0050's news** (D10): ten lines a settlement, with their day, passed to its
  neighbours. *Used* for D7: a death is news at home. The history is not the news: the
  news forgets, and the history doesn't.

Measured for D3, in the `dev` build through Sonde, each the best of three `lua.run`
calls less a bare call's: 10,000 lines of history, of the size D2 gives them, are
1,810,050 bytes of plain data; `saves.write_data` takes about 110 ms for them, and
`saves.read_data` about 30 ms.

## Decisions

### D1. Who an adventurer is

Today an adventurer is a number, `game.run`, and the HUD says "adventurer 3". The
history needs someone to be about.

- **A (recommended): a name and a home.** A name made from the world's seed and their
  number, as the villagers' are (0050), "Ada of Oakmere", their home the settlement
  they set out from. The HUD, the history and the news use it. Cheap, and the rest of
  this design needs it.
- B: the player types a name. Personal, but the `ui` table's text field is the engine's
  look, and the start would wait on typing; a later screen of the game's own may offer
  it, with A's name filled in.
- C: the number, as now. Nothing to make, but "adventurer 7 died" is not a story.

*Decided (2026-12-31):* A, as recommended.

### D2. What the history records

- **A (recommended): a short list of kinds, each a line.** An adventurer set out, from
  where; found a place; did a job, or let one lapse; was killed, where and by what; won,
  carrying which dungeon's amulet out; retired. And the world's own: a settlement's
  trouble that had its cost (a villager lost, a raid), from 0050's day step. Each line
  is `{ day, kind, who, place, text }`, plain data, its text written when it happens.
  What killed an adventurer is the last thing that hurt them: a kind of monster, a
  stain (burning, acid, poison), a potion, or a fall. Enough to tell each life, and
  small: a life makes ten to thirty lines.
- B: the settlements' news, every line, kept rather than dropped. Nothing new to write,
  but the news is the settlements', copied between neighbours: the same event many
  times, and no line for what happened in a dungeon.
- C: everything: every kill, every item picked up. The fullest record, and the largest;
  a chronicle that lists every rat is not read.

*Decided (2026-12-31):* A′: A, and the world also keeps its greatest deeds. The
maintainer wants the latest or the most impressive achievements kept, and suggested
that how impressive one is relates to what the guild pays for it. The latest are the
history's own last lines. For the greatest, each line of a deed has a `worth`: a job
done is worth the gold the guild paid for it; a win is worth 100 for each point of the
dungeon's threat when its amulet came out, so a dungeon left to grow strong is the
greater win; other lines are worth nothing. The world keeps its ten worthiest deeds in
the index, `index.honours`, a few hundred bytes, so the guildmaster can show them
without reading the history (D4), and each adventurer's total worth is the sum of
theirs.

### D3. Where the history is kept

The index is written at every change of place (0049, D8). The measurement above puts a
long history at about 110 ms a write in the `dev` build.

- **A (recommended): a file of its own, `history`, in the world's folder,** written
  when it has new lines, at a change of place or a quit, before the index, as a place's
  file is (0049). Kept whole, never trimmed: at ten to thirty lines a life, a world of
  three hundred adventurers is under 10,000 lines, which the measurement puts at about
  110 ms to write, only when something new happened. A crash between the two writes
  loses nothing the index names.
- B: in the index, all of it. One file to write, but every change of place pays for the
  whole history.
- C: in the index, the last few hundred lines. Cheap, but it forgets, and the history
  is what doesn't forget.

*Decided (2026-12-31):* A, as recommended.

### D4. How the player reads it

- **A (recommended): a chronicle window,** opened from the worlds screen for each world
  ("History"), and from the guildmaster's window ("The guild's records"). It lists the
  adventurers, newest first, each with their home, days lived and how it ended; one
  chosen shows their lines in order. Another tab lists the world's own lines by day,
  and a third its honours, the ten worthiest deeds (D2). The guildmaster's window shows
  the honours too, from the index. The `ui` table, as the board is (0050, D7).
- B: from the worlds screen only. Read between runs, but not while playing, when the
  name of a dead adventurer's killer matters most.
- C: a book in the guild hall, read with E. In the world, as Caves of Qud's statues
  are, but the same window behind it, and harder to find.

*Decided (2026-12-31):* A, as recommended, with the honours tab from D2.

### D5. What a dead adventurer leaves where they fell

- **A (recommended): their remains, with all they carried, always.** Where they fell:
  a body of bone, an item named for them ("the remains of Ada of Oakmere"), and their
  pack's items and gold scattered beside it, as a thrown item lands. The place is kept
  already (0049), so the next adventurer finds them there, with whatever killed them
  likely still about. Unowned, uncursed. It is the run's mark on the world that 0047
  asked for.
- B: NetHack's bones: with a chance, by depth, and most items cursed. A surprise, and
  no farming; but a world is the player's alone, and its floors are kept anyway, so
  the chance only hides the player's own past.
- C: their gold only, or nothing. A clean slate for each adventurer, as now.

*Decided (2026-12-31):* A, as recommended.

### D6. A ghost

- **A (recommended): not now.** The remains are enough to find; a ghost needs a monster
  balanced by what the adventurer was, and this game's monsters are three kinds with
  fixed numbers. Left as an open question, with Crawl's ghosts as the model.
- B: on floor 2 and below, a restless dead with the adventurer's name, guarding their
  remains, with health and harm by the floor's depth. A danger and a story; but it
  makes every death a harder floor, and a balance this design can't test.

*Decided (2026-12-31):* A, as recommended.

### D7. What home hears

- **A (recommended): news, and a job to bring the remains home.** The adventurer's
  home settlement gets a line of news, passed on as any is (0050, D10). Its guild posts
  a *recover* job of 0050's kind for their remains, on the floor where they fell, with
  0050's reward by depth and no deadline while the remains are there. Bringing them to
  the guildmaster pays, and is a line in the history; the pack's items are the finder's
  to keep. It ties a death to the next run.
- B: news only. Simpler, but nothing leads the next adventurer to the remains.
- C: a grave in the settlement, as well. Something to see, but it needs a place in the
  street's cells, which the settlement's agreeing (0050, D8) doesn't change.

*Decided (2026-12-31):* A, as recommended.

### D8. What a winner leaves

- **A (recommended): they retire home.** An adventurer who carries an amulet out
  retires to their home settlement, as a named villager of 0050's kind who, talked to,
  says what they did, from their lines in the history. A villager is already made to
  agree with the summary on entering (0050, D8), so they appear by being added to
  `named`. The next adventurer meets them.
- B: a line in the history only. Nothing to make, but a win leaves nothing to see.
- C: they can be hired, as 0050 left for a rescued adventurer. A fine reward, but a
  follower with a hero's pack; for a design that does hiring.

*Decided (2026-12-31):* A, as recommended.

## Design

As decided: as recommended, with D2's honours. All of it is the roguelike's Lua.

**Adventurers** (D1): `begin_at` gives `game.name`, from
`random.new(index.seed, 0x51000 + game.run)` and 0050's name lists, and `game.home`, the
settlement's number. Each creature's harm to the player sets `game.hurt_by` (a kind's
name, a stain, a potion, a fall), and `end_run` reads it.

**The history** (D2, D3): `history.lua` keeps `w.history`, a list of
`{ day, kind, who, place, text, worth }`, read from `worlds/<name>/history` when a world is
opened (none, for a world made before this design), and `history.add(w, kind, fields)`
appends a line and marks it unwritten. `leave_here` writes it, if marked, before the
index. Lines come from `begin_at` (set out), the map (found), `guild.pay` and the day's
lapse (jobs), `end_run` (killed, won), the day's step (a trouble's cost) and D8
(retired). A line with a `worth` above 0 also goes in `index.honours`, which keeps the
ten worthiest, ties to the earlier.

**The chronicle** (D4): `history.window(w)`, for `on_ui`, with an adventurer chosen in
`keep.chronicle`; a button for it on the worlds screen and in the guild's window.

**The remains** (D5): `end_run`, for a death, spawns the remains item at the player's
feet and the pack's items and gold around it, before `leave_here` writes the place; the
pack is emptied, so it isn't kept with the index's adventurer.

**Home** (D7): `end_run` adds the news line and a job
`{ kind = "recover", thing = "the remains of <name>", dungeon, floor, placed = true }`
with no `due`. The remains item carries the job's id, as 0050's keepsakes do, and
`guild.pay` takes it.

**Retiring** (D8): for a win, `end_run` adds `{ name, home, alive = true, retired =
<run> }` to the home settlement's `named`; their talk is their last lines in the
history.

## Alternatives considered

- **A history made at world creation,** with past wars and heroes, as Dwarf Fortress
  makes. Rich, but a generator of its own, and the goal here is the player's runs
  remembered.
- **The adventurer's save kept after death,** to look back on as it was. The history's
  lines tell it in less, and a save of a dead adventurer has nothing to resume.

## Implementation notes

All in "Implement design 0051: history and the dead" (2026-12-31).

- **A line also has its adventurer's number, `run`,** besides `who`: the chronicle groups
  a life's lines by it, since two adventurers of a world may have the same name. A line
  of the world's own has none.
- **The history is written by `worlds.leave`,** before the place's file and the index,
  rather than by `leave_here`: a world's first write, when it is made, goes the same
  way.
- **The day's step tells the history through a function given to `days.catch_up`,**
  which keeps `days.lua` free of the world's folder. Its lines carry the day they
  happened, not the day the step ran, for a step that catches up many days. A job that
  lapses in an adventurer's hands is a line of theirs too.
- **What killed an adventurer is a creature, fire, acid, poison or a potion,** as D2
  says, but not a fall: the game has no harm from falling.
- **The remains are a keepsake of design 0050, of a new material, bone.** They carry the
  job's id when the adventurer died in a dungeon; one who died in a settlement leaves
  remains in the street, with news at home but no job. A job's keepsake the adventurer
  carried lies with their remains, and its job now names that floor. Unpaid goods
  become the finder's: the dead owe nothing.
- **A remains job on a dungeon's first level, floor 0, pays as floor 1,** 35 gold, and
  the board and the news say "the first level" for it.
- **An adventurer who set out before this design** has no name; they go on as
  "Adventurer" and their number.
- **The chronicle is one window** with a button for each tab, since the `ui` table has
  no tabs.
- **Checked through Sonde** in the `dev` build: in a new world, Ned of Oakmere was killed
  by a goblin on dungeon 1's first level; his remains, four potions and 50 gold lay
  there, Oakmere's news said so, and its board offered 35 gold for the remains, with no
  deadline. The next adventurer, Sela of Oakmere, took the job, found the remains by the
  same goblin, brought them home and was paid 35. With an amulet carried out of dungeon
  1 at threat 2, her win was worth 200, above the job's 35 in the honours; she retired to
  Oakmere, where the next adventurer, Pia, heard from her: "On day 1 I carried the
  amulet of dungeon 1 out. I did 1 job for the guild, too. Now I rest." After a restart,
  the worlds screen's history showed both deeds, read from the world's files.

## Open questions

- A ghost or undead made from a dead adventurer (D6), once monsters can be balanced by
  what made them.
- History learned from things in the world, as Caves of Qud's statues teach it: the
  remains telling their story when looked at.
- A grave or a monument in the street (D7, C), once a settlement's cells can change.
- Hiring a retired or rescued adventurer (D8, C; 0050, D9).
- Dungeons as risk for reward, and winning as retiring with a high reputation rather
  than by an amulet: the maintainer's idea, raised while this was implemented, and on
  the roadmap.

## References

- `examples/roguelike/scripts/history.lua`: the history, the honours and the chronicle.
- `examples/roguelike/tests/test_history.cpp`: the tests.
- `examples/roguelike/scripts/main.lua`: `begin_at`, `end_run`, `lay_remains`, `act`.
- `examples/roguelike/scripts/guild.lua`, `days.lua`, `settlement.lua`: the jobs, the
  day's step, the news and the villagers (0050).
- `examples/roguelike/scripts/worlds.lua`: the world's folder and its index.
- `examples/roguelike/scripts/creatures.lua`: `creatures.hurt`, where harm to the
  player comes from.
