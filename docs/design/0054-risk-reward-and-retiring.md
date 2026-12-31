# 0054: Risk, reward and retiring

| | |
|---|---|
| **Status** | Implemented |
| **Implemented in** | "Implement design 0054: risk, reward and retiring" (2026-12-31) |
| **Created** | 2026-12-31 |
| **Updated** | 2026-12-31 |
| **Updates** | [0016](0016-the-game-loop.md) (D1: carrying the amulet up no longer ends the run), [0051](0051-history-and-the-dead.md) (D8: an adventurer retires when the player chooses, not when they win) |
| **Related** | [0047](0047-a-world-to-explore.md) (a world that outlives a run), [0050](0050-settlements.md) (the guild, its jobs and a dungeon's threat), [0052](0052-the-mountaintop-temple.md) (the temple's blessing, the first deed that isn't a dungeon's), [0013](0013-monsters.md) (monsters, by depth) |

## Summary

Today an adventurer's run ends when they carry a dungeon's amulet up to its first level
(design 0016, D1; design 0051, D8). A player who enjoys the world then has a reason to
stay out of dungeons. This design makes a dungeon an optional challenge, of greater
risk for greater reward, and makes winning retiring with a high reputation. All of it
is the roguelike's Lua, through the engine's public API.

- An adventurer **retires when the player chooses,** at any settlement's guild, and
  settles there (D1).
- **Carrying an amulet out is a deed,** worth what it is now; the run goes on (D2).
- **A dungeon's threat is felt on its floors:** a strong dungeon has more monsters, and
  worse ones, nearer the top (D3).
- **A chief guards each amulet,** stronger as the dungeon's threat grows; slaying it is
  a deed (D4).
- **Deeper floors, and stronger dungeons, are richer:** more gold and rarer items.
  Enchanted gear waits for a design of equipment (D5).
- **Reputation** is the sum of an adventurer's deeds' worth, shown on the HUD; on
  retiring it gives them a title, and the guild keeps a roll of the ten best (D6).
- **Death is the risk:** a deed counts only once a guild records it, so deeds done since
  the last guild are rumours if the adventurer dies first; and only a living adventurer
  retires, with a title, onto the roll (D7).

## Motivation

The maintainer raised it while design 0051 was implemented (the roadmap, "Dungeons as
risk for reward, and winning as retiring"): if beating a dungeon ends the run, a player
who likes the game won't beat dungeons. Each new kind of place (0052's temple, and the
jungle city and the tower to come) makes it worse, since there is more to do that
doesn't end the run.

The code shows a second problem. A dungeon's threat grows by a point every three days,
to 10 (design 0050, D5), and a win is worth 100 a point of it (0051, D2), so a dungeon
left to grow is the greater win. But threat is not felt on its floors: a floor's
monsters and items are drawn by its depth alone (`monsters.place` and `items.place`,
called with `depth` in `main.lua`). A dungeon at threat 10 plays as one at 2, and pays
five times as much.

### Goals

- A run ends when the adventurer dies or the player retires them, never by a dungeon.
- Going into a dungeon, and going deeper, is a choice: more danger, more reward.
- A dungeon's threat is real: what it pays is what it costs.
- Winning is retiring with a reputation the world remembers.

### Non-goals

- Equipment: armour, enchanted weapons, slots. A design of its own (D5).
- Age, or a clock that forces retirement (Alternatives considered).
- Reputation changing what the world offers, such as prices or jobs (Open questions).
- New kinds of monster beyond the chief (D4).

## Prior art

Most of the games' own wikis refused automated reads for this document (HTTP 402 and
429 from fandom.com and dwarffortresswiki.org), so the verdicts below rest on the
Wikipedia articles named, and say so where they are thin.

- **Brogue's lumenstones**
  ([Wikipedia: Brogue](https://en.wikipedia.org/wiki/Brogue_(video_game))): the goal
  is the Amulet of Yendor on floor 26, brought back to the surface; a player may also
  go deeper for lumenstones and a higher score. *Used,* as the shape of D2, D3 and D5:
  the amulet is not the end of what there is to do, and the deeper part is optional,
  for those who want the risk. The article gives no numbers; none are taken.
- **Sid Meier's Pirates!**
  ([Wikipedia: the 1987 game](https://en.wikipedia.org/wiki/Sid_Meier%27s_Pirates!);
  [the 2004 game](https://en.wikipedia.org/wiki/Sid_Meier%27s_Pirates!_(2004_video_game))):
  no set end; the career ends when the player retires, pressed to by age, and the
  retirement is a position in later life, from beggar to the King's adviser, by wealth,
  land, rank, marriage and other deeds. *Used* for D1 and D6: retiring is the end, and
  its title says how well the career went. *Not used:* age forcing it, in Alternatives
  considered.
- **Dwarf Fortress's adventure mode**
  ([Wikipedia: Dwarf Fortress](https://en.wikipedia.org/wiki/Dwarf_Fortress)): an
  adventurer can be retired instead of quitting; the world persists, and their life is
  in its legends among the historical figures. *Used,* as design 0051 used it, for D1
  and D7: the retired stay in the world and its history.
- **Mount & Blade: Warband's renown**
  ([Wikipedia](https://en.wikipedia.org/wiki/Mount_%26_Blade:_Warband)): winning
  battles raises renown, and enough of it lets the player serve lords, hold fiefs and
  hire more soldiers. *Watched,* for reputation that opens doors (Open questions). The
  article gives no formula.
- **Darkest Dungeon**
  ([Wikipedia](https://en.wikipedia.org/wiki/Darkest_Dungeon)): a hero who dies on an
  expedition is lost for good. *Not used* further: how its expeditions weigh risk and
  reward is on its wiki, which didn't load.
- **Design 0051's worth** (D2): a job is worth its gold, a win 100 a point of threat,
  and `history.adventurers` already sums each adventurer's. *Used* for D6, as the
  maintainer suggested there.

## Decisions

### D1. How a run ends

- **A (recommended): the player retires the adventurer at any settlement's guild.** The
  guildmaster's window (design 0050, D7) gets a button, "Retire here", which asks again
  before it acts. The adventurer settles there as a named villager, as design 0051's
  winner does at home (0051, D8), and the next adventurer starts as after a win today.
  Any guild, not only home's, so the player needn't cross the map to stop; where they
  retire is part of their story.
- B: only at their home's guild. A journey home at the end, as a hero's return; but a
  player far from home who wants to stop must walk back first, or die trying.
- C: anywhere, from the HUD. Quickest, but it skips the guild, which is where the world
  hears of it.

*Decided (2026-12-31):* A, as recommended.

### D2. What carrying an amulet out does

- **A (recommended): it is a deed, and the run goes on.** Back on the first level with a
  dungeon's amulet, the deed goes in the history, worth 100 a point of the dungeon's
  threat, as now (0051, D2), and the dungeon is won, so its threat falls a point a day,
  as now (0050). The amulet stays in the pack, a keepsake, as a recover job's thing
  does. A second dungeon's amulet is a second deed.
- B: the deed when the amulet is handed to a guildmaster, as a recover job is. Another
  journey with it, and another risk; but a player who dies on the map loses a deed they
  had already done.
- C: the amulet is sold. Gold, not reputation: a win would be worth what a shop pays.

*Decided (2026-12-31):* A, as recommended.

### D3. How a dungeon's threat is felt

- **A (recommended): a floor is made at its depth plus half the dungeon's threat.** When
  a floor is first made, its monsters and items are drawn as for a floor
  `depth + floor(threat / 2)` deep: more of them (the chance at a mark grows with
  depth, design 0013, D7) and worse ones (slimes from depth 2). A dungeon at threat 2
  plays one floor deeper than today, and at 10, five. A floor already made keeps what
  it has; the dungeon's newer monsters are on floors not yet seen.
- B: monsters' health and harm scale with threat. Each fight harder; but a rat that
  takes four blows reads as a bug, and the floors look the same.
- C: as now: threat only sets the reward. Nothing to change, and nothing to fear.

*Decided (2026-12-31):* A, as recommended.

### D4. A chief at the amulet

- **A (recommended): a goblin chief guards each amulet, and slaying it is a deed.** A
  goblin of a kind of its own, larger, with more health and harm, asleep beside the
  amulet on floor 5, with two goblins. Its health grows with the dungeon's threat when
  the floor is made: 60, and 10 a point. Slain, it is a deed worth 50 a point of the
  dungeon's threat, and it carries gold, by threat. A player may take the amulet
  without waking it.
- B: no chief: the amulet is the challenge, with D3's monsters about it. No new kind;
  but beating a dungeon has no moment.
- C: a chief on every floor. More deeds, and more to make; the floors then all end
  alike.

*Decided (2026-12-31):* A, as recommended.

### D5. What deeper floors give

- **A (recommended): costlier items and more gold, by the same level as D3.** Today a
  floor's items are drawn alike at every depth (`items.draw`: six in ten a potion, a
  quarter a scroll, the rest a torch, each kind as likely as the next). Drawn at D3's
  level, the kinds are weighted by their shop price (design 0018, D6) more steeply the
  deeper it is, so teleportation and magic mapping turn up more often below, and water
  less; and the gold monsters carry grows a fifth a level. Enchanted gear needs
  equipment the game doesn't have (only a sword): a design of its own, on the roadmap.
- B: enchanted swords now, a sword that harms more found deeper. One kind of gear
  without the rest of equipment: slots, armour and what an enchantment can be would be
  decided by it, without a design.
- C: no new reward: the deed's worth only. Reputation alone may be too little reason to
  go deeper.

*Decided (2026-12-31):* A, as recommended.

### D6. Reputation

- **A (recommended): the sum of the adventurer's deeds' worth, with a title when they
  retire, and a roll of the ten best.** The HUD shows it, beside the gold. On retiring,
  it gives a title, from five bands: under 100, a sellsword; to 300, an adventurer of
  the guild; to 700, a veteran; to 1,500, a hero of their home; above, a legend. The
  index keeps `index.retired`, the ten with the most reputation, each
  `{ run, name, home, title, reputation }`, and the guildmaster's window and the
  chronicle's honours tab show it. The retired villager says their title.
- B: A, and reputation changes the world: lower prices, better jobs on the board.
  Fuller; but each needs its own rules, for a design that does it.
- C: a number only, no title. Less to write; retiring then says nothing.

*Decided (2026-12-31):* A, as recommended.

### D7. What death costs

- **A (recommended): a dead adventurer doesn't retire.** Their deeds stay in the history
  and in the honours, the ten worthiest deeds, as now (0051, D2); but they get no title,
  and are not on the roll of the retired. Death ends the run, and the reputation built
  in it counts for nothing more. That is the risk D2 to D5 reward.
- B: a dead adventurer's deeds also leave the honours. Harsher; but the history is the
  world's record, and a great deed done is still done.
- C: no difference: the dead are on the roll too. Then a player loses nothing by dying
  rich, and nothing is risked.

*Decided (2026-12-31):* A′: A, and a deed is only confirmed when the adventurer reaches
a guild to record it. The maintainer's addition: deeds done since the last visit to a
guild are unconfirmed, and if the adventurer dies before the next, they are only
rumoured. So a deed's line goes in the history when it is done, unconfirmed, worth
nothing yet. Talking to any guildmaster confirms the adventurer's unconfirmed deeds:
each then counts its worth, toward their reputation and the honours, and the guild pays
for its jobs as now; retiring (D1), at a guild, confirms them too. If the adventurer
dies first, the lines stay unconfirmed and read as rumours ("It is rumoured that ..."),
worth nothing. This changes when D2's deed counts, not what it is: the amulet carried
out is written then, and counts once a guild hears of it. It makes the way home from a
dungeon part of the risk, as 0016's way back up was. On what the guild pays: the
maintainer's view is that some deeds are paid, as a bounty is, such as clearing out a
bandit settlement, while others are a gamble that the adventurer will get something out
of them. So the guild pays gold for its jobs, as now, and the deeds outside them (an
amulet, a chief, a blessing) earn reputation, and whatever the adventurer finds.

## Design

As recommended, with D7's confirmation.

**Confirmation** (D7): a line of a deed (`worth` above 0) is added with
`confirmed = false`, and doesn't go in the honours. `history.confirm(w, run)`, called
when the adventurer talks to a guildmaster and when they retire, sets `confirmed = true`
on their unconfirmed lines, puts each in the honours, and marks the history unwritten;
the guild's window says what it recorded. A job's line is added at `guild.pay`, at a
guild, so it is confirmed at once. Reputation, `history.adventurers`' worth and the
honours count confirmed lines only. The chronicle shows an unconfirmed line of a dead
adventurer as a rumour, "It is rumoured that " and its text, and of a living one as
"(not yet told to the guild)".

**Retiring** (D1, D7): `guild.window`, the board's window, gets "Retire here", with a second "Retire
<name>, with a reputation of N?" before it acts. `end_run` takes how the run ends:
`"retired"`, at a settlement, or `"killed"`. A retirement adds the `retired` line to
the history, the named villager to that settlement (0051, D8, now at the settlement
where they retire), its news line, and an entry to `index.retired`. `game.won` and the
win's screen go; the screen after retiring says the title and the reputation, and R
chooses the next adventurer, as after a death.

**Amulets** (D2): back on the first level with an amulet not yet counted, `game.won`
no longer ends the run: the `won` line goes in the history, worth as now,
`index.won[dungeon] = true`, and the message says so. The pack keeps the amulet.

**Threat on the floors** (D3, D5): `make_floor(depth)` takes
`level = depth + floor(threat / 2)`, from the dungeon's threat when the floor is made,
and passes `level` to `monsters.place` and `items.place` in place of `depth`;
`items.draw` takes it, to weight the kinds by price, and a monster's gold is
`k.gold * (1 + level / 5)`. The floor's layout, its seed and `amulet.depth` stay by
`depth`.

**The chief** (D4): `monsters.kinds.chief`, a goblin's figure larger, health
`60 + 10 * threat`, harm 12, gold `20 + 5 * threat`, placed on floor 5 at the amulet's
side with two goblins. Its death adds a `slew` line, worth 50 a point of threat.

**Reputation** (D6): `history.reputation(lines, run)`, the sum of the adventurer's
confirmed deeds; `game.reputation`, kept up as deeds are confirmed, for the HUD, which
also shows the worth not yet told to a guild.
`history.title(reputation)` gives the band's words. `index.retired` keeps the ten best,
ties to the earlier.

**Worlds made before this design:** their deeds' lines have no `confirmed`, and count
as confirmed. Their won adventurers retired under 0051 and are in the history; opening one fills `index.retired` from the history's `retired` lines,
with their reputation. An adventurer out on the map or in a dungeon goes on.

## Implementation notes

All in "Implement design 0054: risk, reward and retiring" (2026-12-31).

- **A hero's title names their home.** D6's "a hero of their home" is written with the
  home's name, "a hero of Oakmere", since an adventurer may retire somewhere else.
- **The roll says where they retired,** "retired to Stonedale": the entry's `home` is
  the settlement they retired to, which for a world made before this design, whose
  winners retired home, is the same.
- **An amulet knows its dungeon.** The amulet on floor 5 carries `dungeon`, so one
  carried into another dungeon and out of its first level still counts for its own;
  `counted` marks one already counted, so it is a deed once, however long it is carried
  about. An amulet left with a dead adventurer's remains stays counted, and its
  dungeon won: the next adventurer to carry it out has no deed of it.
- **A line has `said`,** the deed as its adventurer tells it, for a retired villager's
  words, which now give their greatest confirmed deed rather than their win: the won
  line had it, and the chief's and the blessing's have it too.
- **The guildmaster records deeds when the player talks to them or asks to be paid,**
  in `guild.pay`, so one place pays for jobs and records the rest.
- **The chief's figure** is a goblin's made larger, 10 cells by 18 over a capsule of 8
  by 18, with a crown of gold: `figures/chief.lua`.
- **Measured** in the `dev` build through Sonde and the tests:
  - floor 1 of dungeon 1, made at threat 0, had 1 monster and no slimes; made at threat
    10, 3 monsters, a slime among them, on the same layout;
  - of 2,000 items drawn at each level, the mean shop price was 25 with no level (as
    before), 27 at level 1, 30 at 5 and 32 at 10; scrolls of teleportation went from 94
    to 172, and potions of water from 264 to 13;
  - at threat 6, the chief on floor 5 had 120 health and 50 gold, stood on the ground
    12 cells from the amulet, and woke as the player came near. Slain, it was a deed
    worth 300; the amulet carried out, 600. Both were unconfirmed until the guildmaster
    of another settlement recorded them, "your name is worth 900 more to the guild".
    Retiring there gave "a hero of Oakmere", the roll, the news line and a villager.
  - The old world in the `dev` saves, whose adventurer Sela had won and retired under
    design 0051, opened with Sela on the roll, at a reputation of 235.

## Alternatives considered

- **Age forces retirement,** as in Pirates!: the world's clock ages the adventurer, and
  fighting gets harder. A natural end, and a clock to play against; but the player
  then loses a good run to time rather than to a choice, and the clock already drives
  threat and jobs. Left as an open question.
- **A score at death,** as NetHack's: every run ends with a number, dead or alive. The
  number is in the history already (D6); what is new here is that retiring alive is
  what counts.

## Open questions

- Reputation that opens doors (D6, B; Mount & Blade's renown): prices, jobs only a
  known adventurer is offered, followers who will join.
- Equipment, and enchanted gear found deeper (D5): its own design.
- Bounties as jobs (D7): the guild paying for a deed a settlement wants done, such as
  clearing out a bandit settlement, once there are such places.
- Age, or a long run's cost (Alternatives considered).
- The retired as followers or teachers for the next adventurer (0051, D8, C).

## References

- `examples/roguelike/scripts/main.lua`: `end_run`, the win on the first level, the HUD.
- `examples/roguelike/scripts/history.lua`: worth, honours and `history.adventurers`.
- `examples/roguelike/scripts/guild.lua`: the guildmaster's window.
- `examples/roguelike/scripts/days.lua`: a dungeon's threat, and a won dungeon.
- `examples/roguelike/scripts/monsters.lua` and `items.lua`: what a floor holds, by depth.
- `examples/roguelike/tests/test_history.cpp`: the win and retiring, today.
