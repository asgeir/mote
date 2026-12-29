# 0043: Animated characters

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-29 |
| **Updated** | 2026-12-29 |
| **Implemented in** | "Implement design 0043: animated characters" (2026-12-29) |
| **Related** | [0005](0005-rigid-bodies.md) (pixel bodies and their stamp), [0008](0008-the-player.md) (characters: a capsule of cells, moved by Box2D's mover), [0013](0013-monsters.md) (the monsters' kinds), [0040](0040-effects.md) (definitions in files of their own, loaded by name) |

## Summary

A character is a still block of one material, stamped into the cells each tick, so it
slides over the floor like a mannequin on ice. This document gives it frames. A
character's **look** is a set of frames, each drawn as rows of characters with a legend
of materials, as `world.spawn_body` draws a body, and named animations over them:
`stand`, `walk`, `jump`, `fall` and `swim`, which the engine picks from the character's
state, and any others the game plays (`attack`, `climb`). Each tick, before the stamp,
the character's cells are replaced by its frame's. The capsule stays its shape in Box2D,
so it moves exactly as today; only its cells change. A walk is timed by distance, a
frame every so many cells walked, so its feet keep pace with the ground. A look faces
the way the character goes, by mirroring its frames.

## Motivation

The roguelike's player, goblins, rats and shopkeepers are capsules of flesh. They can't
be told apart but by size, nothing shows which way they face or whether they are
walking or falling, and they glide. The cells are the picture in Mote (design 0005): a
character that moves its legs must move its cells.

### Goals

- A character has frames for standing, walking, jumping, falling and swimming, picked
  by its state and speed with no script, and timed by its stride.
- It faces the way it goes.
- The game can play other animations, once or over and over, and hear when one ends or
  reaches a marked frame: a swing's hit, a step's sound later.
- The frames are cells of materials, so they are lit, seen, remembered and covered by
  water as every other cell is; and water and sand move round them as they move.
- No change to how a character moves: the capsule, the mover and the pogo stay as
  design 0008 made them. A character with no look is drawn as it is today.

### Non-goals

- Climbing, ladders and ropes: the engine has no vertical input yet (design 0008's open
  question). A `climb` animation can be defined and played by the game.
- Frames from image files (D3), skeletal animation, and blending between frames.
- Bodies other than characters: a crate doesn't animate.

## Prior art

- **Aseprite's tags** ([Tags](https://www.aseprite.org/docs/tags/),
  [Frame duration](https://www.aseprite.org/docs/frame-duration/),
  [CLI](https://www.aseprite.org/docs/cli/)): an animation is a named range of frames,
  played forward, in reverse or ping-pong; each frame has a duration of its own; the
  JSON export lists the tags as `frameTags` with `name`, `from` and `to`. *Used*:
  an animation is a name over a list of frames, with a way to play them (D4). The
  export's frame durations are not used: Mote's time is ticks (D4). *Watched*: an
  Aseprite import, if frames come from images (D3, B).
- **Godot's AnimatedSprite2D and SpriteFrames**
  ([AnimatedSprite2D](https://docs.godotengine.org/en/stable/classes/class_animatedsprite2d.html),
  [SpriteFrames](https://docs.godotengine.org/en/stable/classes/class_spriteframes.html)):
  animations are named; each has a speed in frames a second and a loop mode (none,
  linear, ping-pong), and each frame a relative duration; `speed_scale` speeds it up,
  `play` starts one, `animation_finished` and `animation_looped` are signals, and
  `flip_h` mirrors the frames. *Used*: the loop modes, a frame's relative length, a
  play that ends with an event (D5, D8), and mirroring for facing (D6). *Not suitable*:
  timing a walk by a speed scale; a walk timed by distance keeps the feet on the ground
  at every speed, which a scale only approximates (D4).
- **Noita's enemies** ([Making a custom enemy](https://noita.wiki.gg/wiki/Modding:_Making_a_custom_enemy),
  [Making a custom spritesheet](https://noita.wiki.gg/wiki/Modding:_Making_a_custom_spritesheet)):
  a creature is an entity drawn as a sprite over the world, with a hitbox and a
  platforming component, not cells; its sheet has a row for each animation (idle, walk,
  attack), with a frame count and speed, and frames can carry events such as "throw"
  that the game reacts to. Its rigid bodies are cells, but its creatures aren't. *Used*:
  events on frames (D8). *Not suitable*: drawing characters as sprites over the cells
  (D2, B); in Mote a character is cells (design 0008, D2), and design 0031 already
  turned down sprites for bodies. The pages say nothing about timing a walk to speed.
  The wiki's "Modding: Sprites" page is gone (a 404).

## Decisions

### D1. What this document covers

- **A (recommended): frames for characters, picked by the engine from their state,
  facing by mirroring, and animations the game plays, with events.** Everything a
  character needs to stop gliding, with nothing new in how it moves.
- B: A, and climbing in the engine, with its animation. Climbing needs a vertical input
  and a new way to move (design 0008's open question): a document of its own.
- C: only animations the game plays, picked in Lua each tick. Less engine, but every
  game writes the same stand-walk-jump logic, a tick behind the state it reads.

*Decided (2026-12-29):* A, as recommended.

### D2. How a frame becomes cells

- **A (recommended): each tick, before the stamp, the character's cells are replaced by
  its frame's.** The stamp already writes every cell of a character each tick (design
  0005), so this is a copy of its few hundred cells. The capsule stays its shape in
  Box2D, and its mass stays the capsule's cells' (design 0008, D2), so it moves as
  today. Water, sand and gases move out of the frame's cells as they do out of a body's,
  and its cells are lit, seen and remembered as cells.
- B: drawn by the renderer as a sprite over the capsule, whose cells are drawn as air.
  Smooth, and as Noita does, but the picture and the world disagree: water fills the
  arm's swing, light passes through it, and design 0031 already turned down sprites for
  bodies.
- C: the shape stays the capsule, and only its colours change, a frame being colours
  over it. Cheap, but legs can't part, and a frame can't reach past the capsule.

*Decided (2026-12-29):* A, as recommended.

### D3. How frames are written

- **A (recommended): rows of characters with a legend of materials, in Lua,** as
  `world.spawn_body` takes them (design 0006, D8), each frame a table of rows. At 6 by 14
  cells, a frame is 14 short strings: it is read and reviewed as text, needs no file
  format and no new code to load, and a legend names materials, so a look's eyes are a
  dark material and its tunic cloth. A look is best kept in a file of its own,
  `looks/NAME.lua`, loaded by `world.load_looks()` as effects are (design 0040).
- B: PNG images, a colour of the picture for each material, loaded by the scripts with
  `SDL_LoadPNG` (design 0042, D5), with Aseprite's JSON for the tags. Easier to paint,
  but a colour must be matched to a material exactly, and the frames are no longer
  text. It can come later, making the same tables as A.
- C: both now. Twice the work before either is used.

*Decided (2026-12-29):* A, as recommended.

### D4. How an animation is timed

- **A (recommended): in ticks, and a walk by distance.** An animation has a list of
  frames, `ticks` a frame (each frame may give its own), and a way to play: `loop`,
  `ping_pong` or `once`. A `walk` gives `stride` instead: the cells walked between one
  frame and the next, so its frame is the distance walked over the ground divided by
  `stride`, and its feet keep pace at any speed, stopping when it stops. Ticks keep it
  deterministic and saved with the world (design 0016).
- B: frames a second, as Godot. Ticks are Mote's time; seconds would be turned into
  ticks anyway, and could drift between a run at 60 ticks a second and a replay.
- C: a walk in ticks, sped up by speed (Godot's `speed_scale`). The feet slide whenever
  the speed isn't the one it was drawn for.

*Decided (2026-12-29):* A, as recommended.

### D5. Which animation plays

- **A (recommended): the engine picks by state, and the game may play one over it.**
  Each tick, in this order: `swim` if it is under water (`submerged` over a half);
  `jump` if it is in the air going up; `fall` if in the air going down; `walk` if on the
  ground and moving faster than 2 cells a second; `stand` otherwise. A look that lacks
  one uses the next it has, and `stand` is required. `world.animate(id, name)` plays the
  game's own over that: a `once` one until it ends, then back to the engine's; a looping
  one until `world.animate(id, nil)`. A new state starts its animation at its first
  frame; the walk keeps its distance.
- B: the game picks every tick, as C in D1.
- C: a state machine in the look's definition, with transitions and conditions. More
  than five states need, and a language of its own to learn.

*Decided (2026-12-29):* A, as recommended.

### D6. Which way a character faces

- **A (recommended): its frames are drawn facing right, and mirrored when it faces
  left.** It faces the way of its throttle when it steers, else the way it moves when
  faster than 2 cells a second, else the way it last faced. `world.face(id, dir)` turns
  it, for a creature that looks at what it fights. One set of frames, as Godot's
  `flip_h`.
- B: frames for each way. Twice the drawing, for the few looks that aren't symmetric
  but for their facing, which can still use A with frames of their own.

*Decided (2026-12-29):* A, as recommended.

### D7. A frame's size and where it sits

- **A (recommended): every frame of a look is the same size, and its bottom middle is
  the capsule's bottom middle.** A frame may be wider or taller than the capsule, for
  an arm's swing or a hat: the body's box becomes the frame's (design 0005's bodies
  have a box of cells already). The look gives its size once, `width` and `height`, and
  each frame is checked against it when the look is defined.
- B: each frame its own size, with an origin. What Aseprite's trimmed sheets need, and
  a box that changes size each frame, which the stamp would have to grow and shrink.

*Decided (2026-12-29):* A, as recommended.

### D8. The API and the events

- **A (recommended):**
  - Lua: `world.define_look(name, def)` and `world.load_looks()`; a character's
    definition gains `look = "goblin"`; `world.animate(id, name)`, `world.face(id,
    dir)`, and `world.character(id)` gains `animation`, `frame` and `facing`.
  - Events: a frame may name an `event`; `on_animation(e)` hears, after `on_effect` and
    before `on_tick`, a frame's event as `e.type = "event"` with `e.event`, and a `once`
    animation's end as `"end"`, each with `e.body` and `e.animation`.
  - C++: `World::define_look(name, LookDef)`, `CharacterDef::look`, `World::animate`,
    `World::face`, and `CharacterState` gains the same three fields.
  - Sonde: the `characters` object's rows gain the animation, the frame and the facing,
    and `world_debug` gains `animate(id, name)`.
- B: the look given inline in each character's definition, with no names. Simpler for
  one character, but every goblin would carry its own copy of the frames.

*Decided (2026-12-29):* A, as recommended.

### D9. What the games use

- **A (recommended): the roguelike's player, goblin, rat and slime, and its people,
  each get a look,** with stand, walk, jump, fall and swim, and the player an `attack`
  when it swings (design 0009), whose hit frame names an event. The showcase's Bodies
  bay gains a character walking to and fro. The looks are in
  `examples/roguelike/scripts/looks/`.
- B: only the player. The monsters, the most in view, would still glide.

*Decided (2026-12-29):* A, as recommended.

## Design

This section assumes the recommendations.

### A look

```lua
-- looks/goblin.lua
return {
    width = 8, height = 14,               -- every frame's size (D7)
    legend = { g = "goblin skin", e = "soot", c = "cloth" },
    frames = {
        stand = { "   gg   ", "  ggge  ", ... },  -- 14 rows of 8
        step1 = { ... }, step2 = { ... }, step3 = { ... }, step4 = { ... },
        up = { ... }, down = { ... }, swing = { ... }, hit = { ... },
    },
    animations = {
        stand = { frames = { "stand" } },
        walk = { frames = { "step1", "step2", "step3", "step4" }, stride = 3 },
        jump = { frames = { "up" } },
        fall = { frames = { "down" } },
        attack = { frames = { "swing", { "hit", event = "hit", ticks = 6 }, "swing" },
                   ticks = 4, play = "once" },
    },
}
```

The materials here are a sketch: the games' looks will need a few new solids, a skin
and a cloth, defined with them.

A frame is a table of rows, each as wide as the look. A space is air; every other
character must be in the legend, and name a solid material. An animation's `frames` are
frame names, or tables with a name and the frame's own `ticks` or `event`; `ticks` is a
frame's length (6 unless given), `stride` a walk's cells a frame, and `play` one of
`"loop"` (the default), `"ping_pong"` or `"once"`. `stand` is required. A look is
checked whole when it is defined, and a mistake names the frame and row.

In C++ it is a `LookDef` of the same parts; `World::define_look` keeps it by name,
replacing one of that name, and a character made with it afterwards uses the new one.
A character keeps the look it was made with until it is gone.

### The tick

In `steer_characters`, after the mover has its input, each character with a look
picks its animation (D5) and its facing (D6), and moves on its frame: by a tick, or for
a walk by the distance its centre moved along the ground since the last tick. Then, in
`stamp_bodies`, its cells are its frame's, mirrored if it faces left, before they are
written. The cells keep the variant each was given when the look was made, as a body's
do, so a speckle doesn't crawl.

A character's mass is its capsule's, as now, whatever its frames hold (design 0008,
D2). Its buoyancy and `touching` are its cells', so they change a little from frame to
frame.

### Saving

A save keeps each character's look's name, its animation, its frame and the ticks into
it, its walk's distance and its facing. The looks' definitions are kept by the scripts,
as effects' are: a load into a world without the look draws the character as its
capsule, and says so in the log.

### Lua

| Function | What it does |
|---|---|
| `world.define_look(name, def)` | Keeps a look by name, replacing one of that name |
| `world.load_looks()` | Defines each `looks/NAME.lua` of the scripts folder as the look NAME; returns the names |
| `world.animate(id, name)` | Plays the look's animation over the engine's choice; nil gives it back. False if it isn't a character with a look, or the look has no such animation |
| `world.face(id, dir)` | Turns it: `1` right, `-1` left |
| `on_animation(e)` | A frame's `event` (`e.type == "event"`, `e.event`), or a `once` animation's end (`"end"`), with `e.body` and `e.animation` |

`world.character(id)` gains `animation`, `frame` (its name) and `facing`.

### Testing

- A character with no look stamps exactly the cells it does today.
- A look's frames are its cells: after a tick, the world's cells under it are the
  frame's, mirrored when it faces left.
- The engine's choice: standing, walking, a jump's rise and fall, and in water.
- A walk's frame goes by distance: the same frame after walking the same cells, at two
  speeds.
- A `once` animation plays to its end, sends its events and `"end"` once each, and gives
  the engine back its choice.
- `define_look` refuses a frame of the wrong size, a character not in the legend, a
  legend naming a material that isn't solid, and a look with no `stand`.
- A save and a load keep the animation, frame and facing; a replay plays the same
  frames.
- Through Sonde, in the roguelike: the player walking, jumping and swinging, by
  screenshots and by the `characters` object's rows.

## Alternatives considered

- **Sprites over the cells,** as Noita draws its creatures (D2, B). The picture and the
  world would disagree, which is the one thing Mote's cells are for.
- **Characters as many small bodies joined by joints,** a ragdoll, with limbs that move.
  Real legs on real ground, but a walk is then a controller's problem, and Box2D's
  joints between bodies of a few cells are fragile.

## Open questions

- Should a look carry its sounds, by event, once there is sound (the roadmap's Later)?
- Should frames come from PNGs and Aseprite's JSON (D3, B), and should the effects
  editor (design 0041) gain a look editor?
- Should a character's cells of other materials matter to the game, as a burning tunic?
  Today a character's cells are never burnt (design 0008, D2).

## References

- Aseprite: [Tags](https://www.aseprite.org/docs/tags/),
  [Frame duration](https://www.aseprite.org/docs/frame-duration/),
  [Command line interface](https://www.aseprite.org/docs/cli/).
- Godot: [AnimatedSprite2D](https://docs.godotengine.org/en/stable/classes/class_animatedsprite2d.html),
  [SpriteFrames](https://docs.godotengine.org/en/stable/classes/class_spriteframes.html).
- Noita wiki: [Making a custom enemy](https://noita.wiki.gg/wiki/Modding:_Making_a_custom_enemy),
  [Making a custom spritesheet](https://noita.wiki.gg/wiki/Modding:_Making_a_custom_spritesheet).

## Implementation notes

Implemented in "Implement design 0043: animated characters" (2026-12-29).

- **Where in the tick.** The Design section put the choice and timing in
  `steer_characters`, before Box2D's step. It runs in a step of its own,
  `animate_characters`, after the step and before `stamp_bodies`. The walk's distance is
  then the one walked this tick, and the frame chosen is the one stamped. The tick's
  marks are unchanged: it falls between `tick.box2d_done` and `tick.stamp_done`.
- **The body's box.** A character with a look has a box as wide and tall as the larger
  of its frames and its capsule, with both centred along its bottom. Its capsule's
  cells are made in that box, as before, to give it its shape and mass; the frame's
  then take their place. The capsule's offset in the box is kept with the character, so
  the probe's rays and a load's shape are where they were.
- **Odd and even widths.** A frame and a capsule whose widths differ by an odd number
  can't share a middle, and the frame would shift a cell each time it turned. So
  `spawn_character` refuses one, which the design didn't say.
- **Its mass after a load.** A load makes the body from its saved cells, the frame's,
  which gave it another mass. The character keeps its capsule's mass and sets it again
  after a load. The test "a save keeps a character's animation, and a replay plays the
  same frames" checks it.
- **Its buoyancy.** The Design section said a character's buoyancy would be its cells',
  changing "a little" from frame to frame. It changed more than a little: the
  roguelike's player has two thin legs where its capsule had four cells across, and with
  its capsule's mass it floated lower. Two of the roguelike's tests of swimming failed:
  they want its centre above row 354, and it ended at 363 and 366. Its buoyancy is now scaled by its capsule's count of cells over its
  frame's, so it floats as its material does. "a look doesn't change how deep a
  character floats" checks it: without the scale, the test's look floated 0.89 cells
  higher than its capsule; with it, 0.03.
- **Counting a shattered character's cells.** The roguelike's test "the sword kills a
  monster, which breaks into its cells" counted the cells before the swing, and the
  flesh that landed after. A goblin is now drawn in goblin skin, leather and eye, and
  its frames hold more or fewer cells, so the test counts those materials, and the
  cells it had as it died.
- **A look that has gone.** The Design section said that a load into a world without
  the look would draw the character as its capsule. The character keeps its look's
  definition with it, so a save keeps it too, and that case doesn't arise.
- **Facing for every character.** `CharacterState::facing` is kept for characters with
  no look too: it costs nothing, and a game may want it.
- **`world.animate(id, "")`.** In C++ an empty name gives the choice back. In Lua that is
  `nil`, and an empty string is refused, so a name built wrong isn't taken for "stop".
- **The next it has.** A look missing an animation uses the next in the order swim,
  jump, fall, walk, stand, as decided. With no `fall` and a `walk`, a fall shows the
  walk's frames, so the roguelike's rat names its `leap` for `fall` as well as `jump`;
  it has no `swim`, and swims with its `jump`.
- **The loaders.** `world.load_looks()` is `world.load_effects()`'s code with the
  folder's name as a parameter. The error for a file whose name isn't one now reads "a
  name is letters, digits and _" for both.
- **The games.** The roguelike gained five materials to draw in: cloth, leather, eye,
  goblin skin and fur. Their weight doesn't matter to a character, but they are what
  flies when one shatters. The player's sword now cuts from its `attack`'s "hit" frame,
  3 ticks after F, so the event has a use. In the showcase, the walker's ledge put the
  Bodies bay's ramp, ball and cart in shadow, so a lamp under the ledge lights them.
- **Checked through Sonde.** In the roguelike, the player walked right from x = 30 with a
  stride of 3. At x = 43.4, 61.4, 80.7, 100.5, 116.5 and 131.6 it showed walk1, walk3,
  walk1, walk4, walk1 and walk2: each the frame for (x − 30) / 3 strides. F gave its
  "hit" at tick 2259 and its end at 2267, 8 ticks later, after which it stood. A goblin,
  a rat, a slime and an adventurer spawned beside it each showed their look; the goblin
  turned to face the player and the rat bit it, with no script errors. In the showcase
  the walker paced between x = 554 and 614, turning at each end, and showed `fall` after
  each jump.
- **Renamed to figure.** "Look" already named the camera's colour grading,
  `camera:look` (design 0026), so a character's look is now its **figure**:
  `world.define_figure`, `world.load_figures`, `figures/NAME.lua`, the definition's
  `figure` field, and `FigureDef` and its parts in C++. This document keeps the name it
  was decided under. "Rename a character's look to figure" (2026-12-29).
