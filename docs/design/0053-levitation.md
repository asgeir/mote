# 0053: Levitation

| | |
|---|---|
| **Status** | Implemented |
| **Implemented in** | "Implement design 0053: levitation" (2026-12-31), D1 to D5; "Implement design 0052: the mountaintop temple" (2026-12-31), D6 |
| **Created** | 2026-12-31 |
| **Updated** | 2026-12-31 |
| **Updates** | [0052](0052-the-mountaintop-temple.md): its climb (D4) needs a move the player doesn't have |
| **Related** | [0008](0008-the-player.md) (the player's controller, which the engine owns), [0052](0052-the-mountaintop-temple.md) (the temple, whose climb needs this), [0011](0011-the-dungeon-floor.md) (floors, and the search that proves them), [0045](0045-input-as-actions.md) (input as actions) |

## Summary

The player can't rise more than one tile at a time: a jump clears 15 cells, and a tile
is 8. Implementing design 0052 showed what follows from it: a climb can never turn back
on itself, so a place can't be climbed higher than it is wide, and the temple of 0052
can't be built as decided. The maintainer pointed out that the same holds in a dungeon:
a player who carves, burns or melts away the step they need is trapped, since the
floor's search proves only the floor as it was made. This gives the player a limited
levitation, as Noita's player has.

- **Levitation, not a hookshot** (D1).
- **The engine's character controller levitates** a character, as it already jumps and
  swims one; the game says when (D2).
- It is **limited by a meter** that drains while rising and fills on the ground (D3).
- **Holding Jump** in the air levitates; letting go falls (D4).
- **Every adventurer** has it, from the start (D5).
- **The floor's search learns the move,** for the places that count on it, the temple;
  the dungeon's floors are still made without it, so it stays the way out (D6).

## Motivation

Design 0008's player walks, steps up 4 cells, jumps 15 and swims. Nothing else raises
them. The floor's search (design 0011) models the same moves: walk, step up one tile of
8 cells, and fall.

**A climb can't turn back.** To step up to the left from a tile, the tile beside the
player's feet on the left must be solid. A player who came there from the left walked
or stepped through that tile, so it is air; one who came from the right is going left
already. So a climb that goes right goes on going right; to go back left the player
must fall. A place can be climbed only as high as it is wide in tiles: the temple of
0052, 60 tiles wide, could rise 60 rows, not its 96.

**A player can trap themselves.** The floors are proven when they are made, but the
world is cells: the sword and the explosions carve, fire burns wood, acid eats stone,
and 0052 brings snow that melts. A player who drops into a pit whose step they burnt
away has no way up. Today they wait to die, or start a new adventurer.

Goals:

- A way up that doesn't depend on the terrain, so the player can't be trapped.
- Climbs that turn back, so a tall place can be made.
- A limit, so the floors' shapes still matter.

Non-goals:

- Flight: levitation is a short rise, not a way to cross a level in the air.
- A hookshot or a rope, as items: perhaps later (D1).
- Monsters that levitate: the controller allows it, and nothing uses it yet.

## Prior art

- **Noita's levitation**, which the maintainer named. Its wiki has no page for it
  (`noita.wiki.gg/wiki/Levitation` gave HTTP 404) and the player's page
  ([Minä](https://noita.wiki.gg/wiki/Minä)) says nothing of it, so nothing is taken
  from a source here, only the idea as the maintainer gave it: a levitation limited by
  a meter that fills again. *Used* for D1 and D3, as the idea.
- **Terraria's wings** ([Terraria wiki: Wings](https://terraria.wiki.gg/wiki/Wings),
  read in part: the page was cut short after its introduction and the table of wings):
  flight by holding Jump, starting at once from a jump; a flight time that runs down to
  nothing, from 0.42 s for the first wings to about 2.8 s for the best, then a glide;
  the time back in full on standing on the ground, climbing, or hooking onto a tile.
  Some wings hover, holding Down, at half the cost. *Used* for D3 and D4: hold Jump,
  a time of about two seconds, refilled on the ground. *Not used:* the glide, and
  hovering at a lower cost.
- **Box2D 3.2's character movers**
  ([Box2D: Character mover](https://box2d.org/documentation/md_character.html)): the
  dynamic mover is a capsule moved by two joints; the mover joint takes velocity
  commands, with a largest force for x and for y apart, so gravity has the vertical
  axis to itself; the pogo joint is a damped spring to the ground, with limits for
  compression and tension apart, recreated each step from ray casts. Mote's controller
  is that mover (design 0008), and gives its joint no force in y. *Used* for D2: to
  levitate, the controller gives the mover joint a force in y and a speed up, and lets
  go of the ground's spring, as it already does for a jump.

**Tried for D2,** in the `dev` build through Sonde, with the roguelike's player and a
push each tick from Lua, `world.push_body(id, 0, mass * (-98 / 60 + (target - vy) *
0.25))`, where 98 cells a second squared is gravity:

- On the ground, the push did nothing: the pogo spring held the player down (vy -11.6
  against a target of -40, `on_ground` true, after 30 ticks).
- After a jump, under open air, the player rose at 41.6 cells a second against a
  target of 40 (from y 335.0 to 303.8 in 45 ticks); with a target of 0, they hovered
  within 3.3 cells for 60 ticks, and steered sideways at the air's force; let go, they
  fell back to the ground.

So the game could levitate the player from Lua alone, but only by fighting the
controller: a jump first, a push each tick, and a spring the controller doesn't know
to let go.

## Decisions

### D1. What gives the player a way up

- **A (recommended): levitation, limited.** Hold to rise, straight up, for a while. It
  needs nothing of the terrain, so it can't fail where the cells have changed; it is a
  move the floor's search can model (D6); and it is one controller change.
- B: a hookshot: aimed at a solid cell within reach, it pulls the player there. It
  depends on there being a solid cell in reach and in sight, in a world where cells
  burn, melt and fall; it needs aiming, a rope, and its own proof of what it reaches.
  A good item later, on top of A.
- C: both now. Twice the work, and two answers to one problem.

*Decided (2026-12-31):* A, as recommended.

### D2. Where levitation lives

- **A (recommended): in the engine's character controller.** `CharacterDef` gains
  `levitate_speed`, the speed of a rise in cells a second (0, the default, for a
  character that can't); `world.steer(id, throttle, jump, dive, rise)` gains `rise`.
  While a character rises, the controller lets go of the ground's spring, as for a
  jump, and gives the mover joint a force in y toward `levitate_speed` up. The engine
  owns the controller (design 0008, D3), so this is where it belongs: monsters can
  use it later, and the Sonde `characters` table shows it.
- B: in the game, by a push each tick from Lua, as tried above. No engine change; but
  it needs a jump to leave the ground, fights the controller's spring and joint, and
  each game that wants it writes it again.

*Decided (2026-12-31):* A, as recommended.

### D3. How it is limited

- **A (recommended): a meter of 2 seconds,** which drains while the player rises and
  fills again in 1 second while they stand on the ground. At 40 cells a second, a full
  meter rises 80 cells, 10 tiles. Terraria's best wings fly for about 2.8 seconds and
  its first for 0.4; 2 lets a player out of any pit of the dungeon's floors, and
  doesn't let them skip a floor. The meter is the game's, kept with the adventurer, so
  a blessing or a potion can change it later.
- B: no limit. Nothing traps the player, and nothing in a floor's shape matters any
  more.
- C: a number of uses, refilled on the ground. A short rise each, which a player
  spends in taps rather than holds.

*Decided (2026-12-31):* A, as recommended.

### D4. How the player levitates

- **A (recommended): hold Jump, in the air.** A jump goes up as now; held on past its
  top, or pressed again while falling, it levitates while the meter lasts; let go, the
  player falls. No new action or key; a tap jumps as it always has. In liquid, Jump is
  a swim stroke, as now, and doesn't levitate.
- B: an action of its own, `levitate`, on its own key. Clearer, but one more key, and
  Jump and levitation are one motion to the player.

*Decided (2026-12-31):* A, as recommended.

### D5. Who has it

- **A (recommended): every adventurer, from the start,** with the meter on the HUD.
  The point is that no one is trapped; an ability that has to be found doesn't do that.
- B: from a potion or an item, as NetHack's levitation. A treasure, but a player
  without one is trapped as now.
- C: from the temple's shrine, as a blessing (0052, D5). But the temple can't be
  climbed without it.

*Decided (2026-12-31):* A, as recommended, with a reason in the game from the
maintainer: every adventurer wears the adventurers' guild's amulet of membership, which
gives a limited levitation, to help them explore the dungeons, and protects them from
harm by falling. It is worn, not carried in the pack, so it can't be dropped, thrown,
sold or lost at death, and the remains (design 0051) don't carry it. The game has no
harm from falling yet, so the protection is the reason there is none; a design that
brings it should say what the amulet takes away.

### D6. What the floor's search knows

The search proves a floor: the stairs can be reached from the start, and from every
tile the player can get to (design 0011). A rise is a move it can model: from a tile
stood in, straight up while the tiles above are clear, for as many tiles as a meter
rises, onto a tile stood in beside the column.

- **A (recommended): a kind of place says which moves its search has.** The dungeon's
  floors are made as now, without the rise, so none needs it: it stays the player's
  way out when they have changed the floor, and a seed's floors are the same as
  before. The temple's search has it, with 8 tiles of rise, kept under the meter's 10
  for a margin, so its climbs can turn back (0052, D4).
- B: every place's search has the rise. The dungeons' floors can then be made with
  climbs that need it, and every seed's floors not yet made change; and the player's
  way out is spent on the way in.

*Decided (2026-12-31):* A, as recommended.

## Design

As decided: as recommended, with D5's guild's amulet.

**The engine** (D2): `CharacterDef::levitate_speed` (cells a second, 0 by default;
checked finite and 0 or more). `World::steer(id, throttle, jump, dive, rise)`: `rise`
is held, not latched as `jump` is, and does nothing to a character whose
`levitate_speed` is 0, or while it swims. While it rises, the controller sets the pogo
joint's tension to 0, and the mover joint's force in y to the same multiple of the
character's weight as its force in x on the ground, toward `-levitate_speed`.
`CharacterState::rising` says whether it is. In Lua, `world.steer(id, throttle, jump,
dive, rise)` and `world.character(id).rising`; Sonde's `characters` table gains the
column.

**The game** (D3, D4, D5): every adventurer wears the guild's amulet of membership,
which the HUD names beside the meter; it isn't an item of the pack. The player's
definition has `levitate_speed = 40`. The game
keeps `game.lift`, the meter, from 0 to 1: Jump held in the air, past a jump's first
ticks, steers with `rise` while `game.lift > 0`, draining it by 1 ÷ (2 × 60) a tick; on
the ground it fills by 1 ÷ 60 a tick. The HUD shows it as a bar. Monsters don't
levitate.

**The search** (D6): the floor generator's shape (design 0052, D4) gains `rise`, the
tiles of a rise its search allows, 0 for the dungeon's floors. With `rise > 0`, from a
tile stood in, each tile up to `rise` above it whose column is clear is a place to step
off sideways, onto a tile stood in.

**Measured in the implementation:** a rise of 2 seconds in the `dev` build's roguelike,
through Sonde: how high, and that the player hovers where they let go of nothing but
the meter.

## Alternatives considered

- **A higher jump,** of two tiles. A climb still can't turn back: the tile beside the
  feet on the side the player came from is air, however high they jump.
- **One-way platforms,** that the player jumps up through. They let a place be climbed,
  but only where they are: a player who traps themselves is still trapped.
- **Ladders or ropes,** placed by the generator or carried. The same as platforms, for
  a pit the player made; and a climbing move for the controller as well.

## Implementation notes

D1 to D5 are in "Implement design 0053: levitation" (2026-12-31).

- **A rise that has started carries on while Jump is held,** whatever the speed. The
  game first rose only while `vy` was slower than the rise's speed, as the design says,
  so that a held jump isn't cut short. But a rise holds `vy` at exactly -40, which isn't
  slower than -40, so `rising` was true only every other tick, and the meter drained at
  half its rate: 0.81 of it in 200 ticks. Now the test is `rising`, or slower than the
  rise's speed.
- **Measured** in the `dev` build's roguelike, through Sonde, with Jump held for 200
  ticks under open air: the player rose from y 335.0 to 248.0, 87 cells, a jump and a
  rise; the meter was empty about 130 ticks after the jump, and the player fell. About a
  second after landing, the meter was full again. Sonde's `characters` table shows the
  new column, `rising`.
- **The player went sideways while rising,** at about 10 cells a second, with no walk
  input, in the runs above. It was first taken for a fault of the player's figure and
  recorded as a rough edge. It wasn't. A character's cells have no collision shapes,
  only its capsule, so a frame can't push anything. The spot, x 40 on dungeon 1's first
  level, had filled with debris as the dungeon ran: glass shards and loose pieces of
  shattered bodies. A run there gave one push right and down within 10 ticks, which is
  a contact, and the speed lasted until landing, as nothing slows a body sideways in
  the air. Paused, at the same spot and in the same world, a jump kept `vx` at 0. The
  entry was taken out of the rough edges.
- **D6 is not built yet.** The search's rise is part of the shape of a floor that
  0052's `floor.layout` takes (0052, D4), and the dungeon's floors don't have it (D6).
  It comes with the temple.
- **D6, in "Implement design 0052: the mountaintop temple" (2026-12-31).** A shape's
  `rise` is the tiles a rise climbs: 8 for the temple, 0 for the dungeon. From a tile
  stood in, the search goes up the column while the tile over the head is clear, and at
  each height off to either side, onto a tile stood in or into a fall. Through Sonde,
  the player rose from the ledge under the temple's first hole, 60 cells, into the hall
  above, and stepped off onto its floor.

## Open questions

- A hookshot as an item (D1, B), once there are items worth finding.
- Monsters that levitate: bats, wraiths, a necromancer.
- A blessing or a potion that lengthens the meter (D3).
- Harm from falling: the guild's amulet protects its wearer (D5), so it would be for
  what doesn't wear one, monsters and villagers, or for a fall too far for the amulet.

## References

- `src/bodies/characters.cpp`: the controller, its mover and pogo joints.
- `include/mote/world.h`: `CharacterDef`, `CharacterState`, `World::steer`.
- `examples/roguelike/scripts/floor.lua`: the floor's search.
- `examples/roguelike/scripts/main.lua`: the player's definition and actions.
- `docs/guide/scripting.md`: `world.steer` and `world.character`.
