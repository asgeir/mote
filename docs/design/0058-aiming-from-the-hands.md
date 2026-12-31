# 0058: Aiming from the hands

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-31 |
| **Updated** | 2026-12-31 |
| **Implemented in** | "Implement design 0058: aiming from the hands" (2026-12-31) |
| **Updates** | [0045](0045-input-as-actions.md) (the roguelike's bindings, and the pointer), [0057](0057-magic.md) (D10: where casting is bound, and where a spell starts), [0009](0009-stains-weapons-and-potions.md) (where the sword cuts from) |
| **Related** | [0025](0025-visual-particles-and-wind.md) (visual particles), [0012](0012-items-and-identification.md) (throwing), [0055](0055-equipment.md) (weapons), [0056](0056-bodies-made-inside-terrain.md) (a body made inside terrain) |

## Summary

The roguelike's player should be able to fight while getting away: walk one way, and
swing, cast or throw the other. Aiming is already apart from walking (the mouse pointer
or the right stick), but the controls don't let both be done at once on a gamepad, the
pointer goes stale as the camera moves, each action starts from a different place, and
nothing shows where an action will go. This design binds the attacks to the mouse's
buttons and the gamepad's triggers, reads the pointer afresh each tick, starts every
attack from one point, the hand, at arm's reach from the torso toward the aim, and
shows the aim as a small arrow, and a throw's path as an arc.

## Motivation

What there is now, read from the code:

- **Aiming is apart from walking already.** `aim()` in `main.lua` takes the right stick
  (`aim_x`, `aim_y`) when it is pushed, else the pointer, else the way the player faces.
  Swing (F), throw (Q) and cast (C) all go through it. So with a keyboard and mouse the
  player can walk away and strike behind them, though A, D, F, Q and C all sit under the
  left hand, and the mouse's buttons do nothing.
- **On a gamepad, the right thumb is wanted twice.** The right stick aims, while jump
  (`pad:south`) and swing (`pad:west`) are face buttons under the same thumb: to swing,
  the player lets go of the aim. Cast (left trigger) and throw (right trigger) are fine.
- **The pointer goes stale.** The game keeps `game.pointer`, the cell under the mouse at
  its last `mouse_move` event. While the camera follows the player and the mouse is
  still, the cell under the mouse changes and `game.pointer` doesn't, so the aim turns as
  the player walks.
- **Each action starts somewhere else:**
  - a spell's bolt and the scroll of fire bolts: 5 cells along the aim from the
    capsule's middle;
  - the sword: its reach along the aim from the middle;
  - a potion: on an oval 8 cells across and 12 high, 1 left and 2 up, never aimed more
    than a little downward;
  - a torch or a piece of gear: 9 cells to the side and 2 down; a scroll or the amulet:
    9 to the side and 4 down. These four go only sideways and a little up, whatever the
    aim.
- **Nothing shows the aim.** The mouse pointer is the system's; a gamepad player sees
  nothing at all until the thing has gone, and a throw's path, which falls, is a guess.

Goals:

- attack while moving away, on either a keyboard and mouse or a gamepad;
- one origin for every attack, at the hand, toward the aim;
- an arrow that shows the aim, and an arc for a throw, as the maintainer asked;
- the goblins and the shaman throw and cast from their hands too, by the same rule.

Non-goals:

- arms that turn to the aim on the figure: the arrow is enough (maintainer, 2026-12-31);
- aim assist, or locking on to a foe;
- changing what each action does once it has started.

## Prior art

- **Noita's controls** ([noita.wiki.gg](https://noita.wiki.gg/wiki/Guide:_How_to_Play),
  read 2026-12-31): the mouse aims; the left button uses the wand, the right button
  throws; on a gamepad the right stick aims, RT uses the wand, Y throws and LT levitates.
  The wand is held at the hand and turns to the aim. *Used* for D1 and D2: the attacks on
  the mouse's buttons and the triggers, so the thumbs stay on the sticks. Mote puts the
  cast on the right button, not the throw: here a throw spends an item from the pack and
  is rarer than a spell, and Q stays for it.
- **Box2D 3.2's collision filtering**
  ([group__shape](https://box2d.org/documentation/group__shape.html),
  [group__world](https://box2d.org/documentation/group__world.html), read 2026-12-31):
  shapes with the same negative `b2Filter.groupIndex` never collide;
  `b2World_SetCustomFilterCallback` can veto a pair of shapes, called only when one of
  them has `enableCustomFiltering`; `b2Shape_SetFilter` changes a filter later, at
  "almost" the cost of making the shape again. *Considered* for D6, option B: a thrown
  body could pass through its thrower until clear of it, as an effect already does.
  Not recommended for now; see D6.
- **Trajectory previews in other games:** a hold-to-aim dashed arc with a mark where it
  lands, the throw on release ([Mycopunk's ThrowPreview
  mod](https://thunderstore.io/c/mycopunk/p/doku_macaron/ThrowPreview/)); a path drawn
  only up to the first thing it hits ([Critical
  Ops](https://critical-force.theymes.com/hc/en/critical-ops/articles/underhand-throw-and-grenade-trajectory-indicator-113));
  the preview made by simulating the throw's own motion ([Opsive's trajectory
  object](https://opsive.com/support/documentation/ultimate-character-controller/objects/trajectory-object/)).
  *Used* for D8 and D9: hold to see the arc, release to throw; the arc computed from the
  throw's own speed and gravity, step by step, and stopped at the first thing in the way.
- **A 2D arc drawn by flying small projectiles with a trail**
  ([Unity forum](https://discussions.unity.com/t/aim-preview-for-projectile-trajectory/26841)):
  the poster found it lagged behind the aim. *Not suitable*: the arc is computed whole
  each tick (D9), not flown.
- **Mote's visual particles** ([design 0025](0025-visual-particles-and-wind.md)): specks
  a cell in size, with a life in ticks, gravity, wind and glow; a glowing one is drawn in
  its own colour in the dark, wherever the eye's view reaches, never through a wall.
  *Used* for D7: the arrow and the arc as specks that live a tick, emitted each tick.
- **Dear ImGui's `WantCaptureMouse`:** Mote's loop already keeps a click on a panel from
  reaching the game's actions (`src/loop/run.cpp`). *Used* as it is for D1: a click on
  the HUD doesn't swing.

## Decisions

### D1. The mouse's buttons

- **A (recommended): the left button swings, the right button casts.** Q still throws; F
  and C stay bound to swing and cast too, for those who like keys. The two commonest
  attacks go to the hand that aims, and the left hand only walks, jumps and picks.
- B: as Noita: the left button swings, the right button throws, and C casts. Throwing
  spends an item, and is the rarer attack; casting is the one used again and again.
- C: no mouse buttons; the keys as now. Walking and attacking stay under one hand.

*Decided (2026-12-31):* A, as recommended.

### D2. The gamepad's buttons

- **A (recommended): the attacks on the triggers and shoulders, so the right thumb
  stays on the aim.**
  - The left stick walks, climbs and dives; the right stick aims (as now).
  - RT swings, LT casts, RB throws; LB jumps, and so does south, as now.
  - The d-pad's left and right choose the pack's slot (in place of the shoulders), up
    talks and down turns the page (as now). The d-pad no longer walks: the stick does.
  - North uses, east picks up (as now); west is free.
- B: as Noita: RT swings, LT jumps (it levitates there), and casting and throwing on
  face buttons. Casting would take the thumb off the aim again.
- C: as now. Swinging and jumping take the thumb off the aim.

*Decided (2026-12-31):* A, as recommended.

### D3. The pointer

- **A (recommended): the engine says where the pointer is, each tick: `input.pointer()`,
  the cell under the mouse through this tick's camera, or nil when the mouse isn't over
  the window.** The game drops `game.pointer` and its `mouse_move` handler. A small
  public API, in the input table where the actions are.
- B: the game keeps the mouse's place on the screen and turns it into a cell itself. It
  would need the camera's view, which scripts can't read, and would be done in every
  game.
- C: as now. The aim turns as the camera moves under a still mouse.

*Decided (2026-12-31):* A, as recommended.

### D4. Which aim, when both could

- **A (recommended): the one used last.** The right stick, while it is pushed; else the
  pointer, if the mouse moved since the stick was last pushed; else the way the player
  faces. A gamepad player who never touches the mouse doesn't aim at where a mouse lies
  still, and a mouse player's aim isn't taken by a pad left on the desk.
- B: the stick when pushed, else the pointer, else facing (as now). With the mouse over
  the window, a pad player who lets go of the stick aims at the mouse.

*Decided (2026-12-31):* A, as recommended.

### D5. Where an attack starts

- **A (recommended): at the hand: from the torso's middle, a cell above the capsule's,
  7 cells along the aim, about where the arms reach on the figure; nearer, where a wall
  is in the way, the last cell of air before it.** One function, `creatures.hand(id,
  angle)`, for the player and the creatures. A spell, the scroll of fire bolts and a
  throw start at the hand; the weapon cuts at its reach from the torso's middle, so its
  reach stays what design 0055 gave it. A throw goes the way it is aimed, as a potion's
  does now, not only sideways.
- B: at the hand, at a fixed 5 cells from the capsule's middle, through walls. Simpler,
  but a bolt cast with the face to a wall starts inside it, and a body made there is
  moved out of it, up to 32 cells, by design 0056.
- C: each as now, with the scroll's fix kept.

*Decided (2026-12-31):* A, as recommended.

### D6. A throw clear of its thrower

From the hand, a throw upward starts inside the thrower's head: a body made there hits
its thrower. An effect passes through its caster's cells until it has left them; a
body doesn't.

- **A (recommended): the game starts the throw further out along the aim, until the
  thrown body's box is clear of the thrower's capsule.** Upward, that is about 10 cells
  from the torso (the capsule's top is about 7 above it, and half the thing beyond);
  sideways, the hand. In `creatures.hand`, given the thing's size. No
  engine change, and the creatures' throws use it too.
- B: the engine lets a body through its thrower: `world.spawn_body(..., { by = id })`,
  with Box2D's custom filter vetoing the pair until their boxes part. As effects
  already work, and the throw can start at the hand; but a new engine API, and a filter
  callback that runs in Box2D's threads.
- C: as now: each throw's own offsets, never aimed far up or down.

*Decided (2026-12-31):* A, as recommended.

### D7. The aim arrow

- **A (recommended): a short arrow of specks at the hand, pointing along the aim, made
  each tick from a new particle kind, `aim`, that lives one tick, doesn't fall or drift,
  and glows a little.** Pale, 5 cells of shaft and a head of 2, shown while the player is
  alive and the aim isn't only the way they face (a stick pushed, or the mouse in the
  window). No engine change: specks already show in the dark and never through a wall.
- B: a new engine API, `world.mark(x, y, colour)`, cells drawn over the picture for one
  frame, unlit: sharper, the frame's and not the tick's, but a new thing in the
  renderer.
- C: Dear ImGui's foreground drawing, on the screen. It would need the camera's view
  to place it, and it wouldn't be in the world's pixels.

*Decided (2026-12-31):* A, as recommended.

### D8. When the throw's arc shows

- **A (recommended): while the throw is held. Q or RB down shows the arc from the hand,
  up to where it first meets something; let go, and it throws.** As the throw previews
  in other games. A quick tap throws as now, with a tick of arc. A creature's throw is
  as now.
- B: always, while the chosen slot holds something to throw. Shows the throw before it
  is wanted, over every fight.
- C: never; the arrow only.

*Decided (2026-12-31):* A, as recommended.

### D9. How the arc is found

- **A (recommended): the game steps the throw's own start and speed under gravity, a
  tick at a time, up to two seconds, and stops at the first cell that isn't air or gas,
  or the first body or character; every few steps is a speck.** For that the engine
  gives scripts its gravity: `world.gravity()`, in cells a second squared. Mote gives a
  body no drag in air (only under liquid, `submerged_damping` in `src/bodies/bodies.cpp`),
  so in air the arc is the throw's until it meets something; into a pool, it stops at
  the surface.
- B: the engine computes it: `world.predict(x, y, vx, vy)`, the points and what is hit,
  by the same steps Box2D takes. Exact, but a larger API for one use.
- C: a fixed arc drawn for a throw's usual speed, whatever the gravity. The arc would be
  wrong when the speeds change.

*Decided (2026-12-31):* A, as recommended.

## Design

As recommended.

**Controls** (the roguelike's `actions`):

| Action | Keyboard and mouse | Gamepad |
|---|---|---|
| walk | A, D, Left, Right | left stick |
| jump | Space, W, Up | south, left shoulder |
| aim | the pointer | right stick |
| swing | left button, F | right trigger |
| cast | right button, C | left trigger |
| throw (held: the arc) | Q | right shoulder |
| use, pick up, talk | E, G, T | north, east, d-pad up |
| next or previous slot | 1–9 | d-pad right, left |
| turn the page | X | d-pad down |

**The engine** gains two functions for scripts: `input.pointer()`, the cell under the
mouse this tick, or nil; and `world.gravity()`, in cells a second squared.

**The hand:** `creatures.hand(id, angle, size)` returns where an attack of the character
`id` starts: the torso's middle, a cell above the capsule's, plus 7 cells along `angle`,
brought back to the last air cell if a wall is nearer, and, for a thrown thing of `size`
`{ w, h }`, out along `angle` until its box is clear of the capsule. The player's spells,
the scroll of fire bolts and every throw start there; the swing cuts at its reach from
the torso's middle. The shaman's spells and the goblins' potions use it too.

**The aim:** the right stick while it is pushed, else `input.pointer()` if the mouse
moved since, else the way the player faces.

**What shows:** each tick, a few `aim` specks make an arrow at the hand along the aim.
While the throw is held, specks every few cells along the throw's arc, stepped under
`world.gravity()` from the thrown thing's start and speed, up to the first thing it
meets or two seconds; on release, the throw.

## Alternatives considered

- **Twin-stick by default with the arms on the figure turned to the aim:** a figure for
  each direction, or arms drawn apart from the figure. The maintainer judged an arrow
  enough.
- **Throwing by holding to charge its strength,** as Worms: a strength meter as well as
  the arc. The throws' strengths are part of what each thing is (a torch goes far, the
  amulet a short way), and the arc shows them.

## Open questions

- Whether the arrow should hide after the aim has been still a while.
- Whether the swing should show its arc too, at its reach.
- Rebinding these through `input.bind` in a settings screen.

## Implementation notes

In "Implement design 0058: aiming from the hands" (2026-12-31):

- **`creatures.hand` takes the game:** `creatures.hand(game, id, angle, size)`, not
  `creatures.hand(id, angle, size)`. A thrown thing clears the thrower's capsule (D6),
  and a goblin's capsule isn't the player's: the hand finds the size by the creature's
  kind in `game.creatures`.
- **One throw for every kind.** The five throws, `potions.throw`, `torches.throw`,
  `amulet.throw`, `scrolls.throw` and `items.throw_gear`, are gone. `items.throw_start`
  gives a throw's start and velocity, from the hand and a table of each kind's speed and
  lift (`items.throws`), and `items.throw` makes the thing there. The held throw's arc
  starts from the same `items.throw_start`, so the arc and the throw can't drift apart.
  The goblins' throws use `items.throw` too, so they also start at the hand.
- **`world.state_at(x, y)`, a function the design didn't name.** D9 stops the arc at
  the first cell that isn't air or gas, and a script had no way to tell a material's
  state: `world.material_at` gives only its name. `world.state_at` gives `"solid"`,
  `"powder"`, `"liquid"` or `"gas"`. The arc stops where it isn't `"gas"`, and at a body
  or a character by `world.cast`, which meets their stamped cells: a line through a
  character beside the player met its flesh, as the character's own body.
- **The arc matches the throw.** In a clear room, a potion's arc, stepped under
  `world.gravity()` at 60 ticks a second, was within 0.3 cells of the thrown bottle's
  path over 30 ticks. The arc stops after its 2 seconds (D9) even with the bottle still
  in the air: a test that aimed 30 cells up found its end 24 cells short of where the
  bottle broke, which is as designed. The test aims level instead, to land within 2
  seconds.
- **The tests point the mouse as the loop does.** `Game::point` in
  `examples/roguelike/tests/game.h` sets the input's pointer and sends a `mouse_move`,
  where tests used to set `game.pointer`. The test for the oil bottle presses Q, sees no
  bottle until it lets go, then sees one.
- **Checked through Sonde.** `input_move` over the window set the aim to the mouse, at
  the cell the loop mapped. Q held showed the arrow at the hand and the arc, and let go
  threw the bottle at 120 cells a second toward the pointer. `input_gamepad`'s right
  stick took the aim from the mouse, its right trigger swung along it, and once let go
  nothing aimed. Sonde's input tools can't name a cell, as Mote's surfaces declare no
  space for its cells: that is in [the rough edges](../rough-edges.md).

## References

- `examples/roguelike/scripts/main.lua`: the actions, `aim()`, `throw()`, `cast()`, the
  pointer.
- `examples/roguelike/scripts/potions.lua`, `torches.lua`, `amulet.lua`, `scrolls.lua`,
  `items.lua`: each throw's start and speed.
- `examples/roguelike/scripts/sword.lua`, `magic.lua`, `creatures.lua`: the swing, the
  casting, and the creatures' throws and casts.
- `examples/roguelike/materials.cpp`: the roguelike's particle kinds.
- `src/loop/run.cpp`: the mouse a panel takes; `include/mote/world.h`, `src/world/`: the
  input and the gravity.
- `docs/guide/scripting.md`: the input and particle sections.
