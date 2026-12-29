# 0032: A showcase scene

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-29 |
| **Updated** | 2026-12-29 |
| **Implemented in** | "Implement design 0032: a showcase scene" (2026-12-29) |
| **Updated by** | [0035](0035-fire-water-oil-and-steam.md) (the Burning bay gains a trough of burning oil) |
| **Related** | [0003](0003-the-pixel-grid.md), [0006](0006-scripting.md), [0016](0016-the-game-loop.md), [0019](0019-the-gpu-renderer-and-the-camera.md), [0020](0020-light-sight-and-memory.md), [0023](0023-how-materials-look.md), [0024](0024-coatings.md), [0025](0025-visual-particles-and-wind.md), [0027](0027-fire-that-holds-together.md), [0028](0028-liquids-that-settle.md), [0031](0031-liquids-and-gases-drawn-as-a-medium.md) |

## Summary

A fixed scene in the sandbox example: eight bays, each set up to show one thing the
engine does, such as water and oil with bodies in them, fire under a hood, or acid eating
wood. Each bay has a camera stop, reached by a key, from the sandbox's panel and from
Sonde. The scene is built by a Lua script through the public API. A run started with
`--scene showcase --paused` and stepped through Sonde gives the same frame every time on
one machine, so a change's look can be compared before and after. The scene is also the
engine's tech demo.

## Motivation

Judging a change by eye takes longer to stage than to judge. Checking 0031 in the
roguelike's first level meant:
- pointing a sight at the pool from Lua, because the player couldn't see it;
- raising the ambient light through Sonde, because the level is dark;
- moving the camera after the game had stopped resetting it;
- filling smoke a cell at a time, and capturing it before it rose away.

None of that is repeatable, so a before-and-after comparison compares two different
scenes.

**Goals:**
- Each feature with a look is set up in a bay of its own, ready to look at.
- One key, or one Sonde call, frames a bay.
- The same shot can be taken twice and compared.
- The scene shows Mote well to someone who has never seen it.
- It is built only with the public Lua API: Mote used on Mote.

**Non-goals:**
- Automatic image comparison in CI (D6).
- Sight and memory. They need a viewer, and belong to the roguelike, where they are
  judged in play.
- A menu, titles or a guided tour. The bays have names, and that is all.

## Prior art

- **Box2D v3's samples** ([sample.h](https://github.com/erincatto/box2d/blob/main/samples/sample.h),
  [main.cpp](https://github.com/erincatto/box2d/blob/main/samples/main.cpp)). Each sample
  is registered with a category and a name (`RegisterSample`). `[` and `]` step through
  them, and R restarts the current one. Each sample sets a home camera (`homeCenter`,
  `homeZoom`) that Home goes back to. *Used:* each bay has a name and a home camera, keys
  step through them, and a key rebuilds the scene (not R, which the sandbox's script
  already uses to rain sand). *Not used:* a sample is a scene of
  its own. Here the bays share one world, so the whole of it can be seen at once.
- **Unreal Engine's Content Examples**
  ([documentation](https://dev.epicgames.com/documentation/en-us/unreal-engine/content-examples-sample-project-for-unreal-engine)).
  This is "a showcase of different technology", one level per area of the engine, with
  numbered stands along each level, one example on each. *Used:* numbered stands in one
  level are the bays. *Not used:* a level per area. Mote has few enough features for
  one scene.
- **Unity's Graphics Test Framework**
  ([manual](https://docs.unity3d.com/Packages/com.unity.testframework.graphics@8.0/manual/index.html)).
  It compares rendered images with reference images, with a per-pixel threshold and a
  whole-image threshold. The references are kept per colour space, platform and graphics
  API, because the same scene renders differently on each. *Not used now* (D6): it shows
  the cost of golden images, references for each platform and thresholds to tune, which
  Mote doesn't need while one maintainer compares shots by eye.
- **The Powder Toy's stamps and saves**
  ([wiki](https://powdertoy.co.uk/Wiki/W/Stamps.html)). *Not read:* the wiki refused the
  automated fetch with a bot challenge. Its saves are known as user-made scenes, shared
  through its browser, not as a showcase the game ships with.

## Decisions

### D1. Where the showcase lives

- **A (recommended): a second scene of the sandbox,** chosen with `--scene showcase`.
  The sandbox is already the engine's own example, and its
  tools work in the showcase too: a box can be dropped into the pool, or sand poured on
  the fire. A second Sonde app, `showcase`, starts it with that flag.
- B: an example of its own, `examples/showcase`. Cleaner to read, but a third program to
  build and keep, with the sandbox's tools copied or missing.
- C: a level of the roguelike. Its sight, darkness and player get in the way of looking,
  and engine demos would be mixed into a game.

*Decided (2026-12-29):* A, as recommended.

### D2. How the scene is built

- **A (recommended): a Lua script,** in a scripts folder of its own, with the
  public Lua API (`fill_rect`, `spawn_box`, `spawn_body`, `add_light`, `coat_rect`,
  `emit_*`). Mote on Mote: what the script can't do is a rough edge, found by the
  scene. After an edit, F5 reloads it and a rebuild shows the change, with no build.
- B: C++ in the sandbox's `main.cpp`. The C++ API is wider, but changes need a build,
  and the Lua API would go untested.
- C: a picture or a text map, one character a cell. Easy to see the layout, but it is a
  new file format, and bodies, lights and emitters still need a script.

*Decided (2026-12-29):* A, as recommended.

### D3. The layout

- **A (recommended): two storeys of four bays in the sandbox's world** (640 × 384), each
  bay about 150 × 180 cells, walled in stone, with a stone shelf between the storeys.
  The whole scene fits one shot, and each bay fills the window at a scale of about 4.
  The walls keep one bay's smoke and water out of the next.
- B: one row of bays in a wider world. More room for each bay, but the world's size is
  set at start, so the sandbox's ordinary scene would get it too, and the whole scene
  no longer fits a shot.
- C: a bay per scene, as Box2D's samples are. Each bay gets the whole world, but
  nothing shows the engine all at once, and each change of bay is a rebuild.

*Decided (2026-12-29):* A, as recommended.

### D4. The bays

- **A (recommended): one bay for each feature with a look, eight to start with,** each
  named after what it shows:
  1. **Water and oil:** oil over water, a wooden box floating, a stone box sunk (0028,
     0031).
  2. **Fire:** a brazier of coals under a stone hood, open at one side for the wind:
     flames, smoke, sparks (0022, 0025, 0027).
  3. **Burning:** a wooden frame over coals, which catches and burns down to embers and
     smoke. It burns once; a rebuild starts it again.
  4. **Acid:** acid eating a wooden block and a stone one.
  5. **Steam:** water dripping from a basin onto a fire.
  6. **Surfaces:** blocks of stone, wood and embers and a sand pile, for the relief and
     rims (0023), with coatings on some of them (0024).
  7. **Light:** a dark corner with a lamp, glowing embers and a body casting shadows
     (0020, 0021).
  8. **Bodies:** a stack of boxes, a ball down a slope into sand, a cart (0005).

  A design that changes how something looks or moves adds a bay, or changes one, in its
  implementation. That rule goes in [reviewing.md](../guide/reviewing.md)'s checklist.
- B: the same bays, without the rule. The showcase would fall behind the engine.
- C: bays chosen for a demo rather than for checking. Better for a first impression, but
  it wouldn't help a review.

*Decided (2026-12-29):* A, as recommended.

### D5. Taking the same shot twice

The randomness of a tick is keyed on the seed and the tick count, and a load keeps the
count going (0016). So a rebuild looks the same, but doesn't replay the same ticks. Only a fresh run does.

- **A (recommended): start paused, and step a given number of ticks through Sonde.** Two
  small engine changes:
  - `RunConfig::paused`: the loop starts paused. The sandbox takes `--paused`.
  - `sim_stats`'s method `step`, with a `ticks` argument, beside `step_once`.

  A shot is then named by the bay and the tick: start with `--scene showcase --paused`,
  `step {"ticks": 600}`, `camera` `pan` and `snap` to the bay, and `window_screenshot`.
  It is the same frame each time on one machine. The developing guide gives the steps.
- B: `step_once` called a tick at a time. No engine change, but 600 calls for ten
  seconds, and no way to start paused: Sonde attaches after the first ticks have run.
- C: shots taken while it runs. No changes at all, and no two shots alike.

*Decided (2026-12-29):* A, as recommended.

### D6. Comparing shots

- **A (recommended): by eye, for now.** A change that alters a bay's look puts its before
  and after shots, taken as D5 says, in its pull request.
- B: golden images in CI, compared with thresholds. Unity's framework shows the cost:
  references for each platform and graphics API, thresholds to tune, and a GPU on the
  runners. Worth it once more than one person changes the renderer.
- C: a script, `tools/showcase.py`, that takes every bay's shot into a folder. Cheap to
  add once A has been used for a while; left until then.

*Decided (2026-12-29):* A, as recommended.

## Design

**The scene.** The sandbox takes `--scene showcase` (the default stays `basin`, today's
empty stone basin) and `--paused`. A game's C++ can't hand its scripts a setting, so the
scene is chosen by the scripts folder: `--scene showcase` runs the scripts in
`examples/sandbox/showcase/` rather than `examples/sandbox/scripts/`, and skips the
basin that `on_start` builds in C++. Changing scene means starting again.
`.sonde/config.json` gains an app, `showcase`, that runs the sandbox with
`--scene showcase`.

`showcase/main.lua` builds the scene: the stone walls and shelf of two storeys of four
bays (D3), then each bay's contents (D4). Its bays are a table:

```lua
showcase.bays = {
    { name = "Water and oil", x = 80, y = 100, scale = 4 },
    -- ...
}
```

`x` and `y` are the bay's centre in cells. Keys 1 to 8 frame a bay, `[` and `]` step
through them, 0 shows the whole scene, and Backspace builds the scene again. A window
drawn from Lua (`world.window`, `world.button`) lists the bays as buttons. From Sonde, the `lua` object's `run` frames a bay by name,
`showcase.go("Fire")`, or the `camera` object's `pan` and `snap` take a bay's `x` and
`y` directly.

The ambient light is the roguelike's, low, and each bay has a lamp of its own, so the
scene looks as the game does. The sight is off: it has no viewpoints, so everything is
drawn as seen.

**The engine.** `RunConfig::paused` (false by default) starts the loop paused.
`sim_stats` gains a method `step` with an argument `ticks` (1 to 36 000, an hour), which
runs that many ticks and returns the tick count.

**The docs.** [developing.md](../guide/developing.md) says how to start the showcase and
take a shot. [reviewing.md](../guide/reviewing.md)'s checklist asks whether a change to
how something looks updated its bay.

## Alternatives considered

- **The roguelike's first level, tidied up for looking.** It already has a pool, oil and
  a brazier. But its darkness and sight are part of the game, and switching them off for
  a check is the staging this design removes.
- **A gallery of saved worlds,** one per feature, loaded with `world.load`. A save is held
  in memory only, there is no file format for one, and a load keeps the tick count, so it
  would not replay the same either.

## Implementation notes

All in "Implement design 0032: a showcase scene" (2026-12-29).

- **The light is the first level's daylight, not the dungeon's dark.** With an ambient
  light of 0.12 and a lamp under each bay's ceiling, everything under something else was
  in shadow, and water, oil and the bodies in them could hardly be seen. The ambient is
  0.5, and the lamps stay. The Light bay, with no lamp of its own, is lit by the ambient
  too, so it shows shadows and colour rather than darkness.
- **No coatings in the Surfaces bay.** The standard materials have none: coatings are a
  game's own (design 0024), and the sandbox uses `standard_materials()` as they are. The
  bay shows relief and rims only.
- **Fire is kept going by the script.** Embers burn out in two or three seconds, and the
  standard materials have no lasting coals, as the roguelike's are. The Fire and Steam
  bays' scripts turn every cell of their beds back to embers each tick.
- **Acid falls anywhere over the blocks, for fifteen seconds.** At first it fell in one
  column for thirty: each drop eats one cell, so the drops drilled through the block and
  the shelf, and leaked into the Bodies bay below.
- **The same shot twice, to within one level in 255.** Two shots of the Fire bay at tick
  601, each from a fresh run started paused, differed in 978 pixels of 864,000 (0.11%),
  by 1 in 255, all in the flames. Their trail is kept from frame to frame, and fades by
  the frame's own time (design 0027), so a paused frame settles to nearly, not exactly,
  the same picture. The cells, the light and the sparks, all keyed on the tick, matched.
  This settles the first open question below.
- **Steps of 100 ticks.** In the `dev` build a tick of the showcase takes about 40 ms,
  most of it the light, so a `step` of 600 ticks outlasts Sonde's 5 second wait: Sonde
  reports it as failed, though it goes on. The guide steps 100 at a time. Two Sonde
  rough edges came from this: `sonde start` can't pass `--paused`, so the `showcase` app
  always starts paused, and a call can't wait longer than 5 seconds.
- **What the showcase found first.** In the Water and oil bay, the water still pokes up
  into the oil in peaks 4,300 ticks after it was built: two liquids, one over the other,
  don't settle flat, as design 0028 meant one liquid to. Fixed after, in "Level water under oil" (2026-12-29): see
  [0028](0028-liquids-that-settle.md)'s implementation notes.

## Open questions

- Whether the renderer's own randomness (the specks of 0023 and the particles of 0025) is
  keyed only on the tick, so that a paused, stepped frame really is the same. *Answered*
  in the implementation notes: all of it is but the flames' trail.
- Whether a game's C++ should be able to hand its scripts a setting, such as the scene,
  rather than choosing a scripts folder. Recorded in
  [rough-edges.md](../rough-edges.md); the folder works for now.
- Whether a game should be able to add its own Sonde objects or methods, so the showcase
  could have a `showcase` object rather than going through `lua` `run`. Not needed: the
  `run` route worked without trouble.

## References

- `examples/sandbox/main.cpp` and `examples/sandbox/scripts/`.
- `include/mote/game.h` (`Game`, whose scripts the C++ can't call; `RunConfig`), `src/introspection/introspection.cpp`
  (`sim_stats`, `camera`), `src/loop/loop_state.h`.
- `include/mote/world.h` (`save`, `load`), `src/base/hash.h` (randomness keyed on the
  tick).
- `.sonde/config.json`.
