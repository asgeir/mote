# Roadmap

What is being worked on, what comes next, and what is waiting. This is where the
project's plans live, not in anyone's notes or an agent's memory, so every contributor
and every session sees the same list. Keep it short: an entry is a line or two and a
link to its design document, issue or pull request. Done work leaves this file; the
changelog and the design documents keep it.

## Now

- The world map and travel: the roguelike's world is a map of 128 × 64 tiles made from
  its seed, with camps to start from and three dungeons, travelled a tile at a time on
  a clock of minutes. A world lives in a folder of its own, a file a place, and outlives
  its adventurers; several are kept ([design
  0049](design/0049-the-world-map-and-travel.md)). Done: "Implement design 0049: the
  world map and travel" (2026-12-30).
- Places in the engine: a world takes a new size when the scripts clear it to one or load
  a world of another, and one world is written to a file of its own and read back, with
  plain data for a world's index, in folders ([design
  0048](design/0048-places-in-the-engine.md)). Done: "Implement design 0048: places in
  the engine" (2026-12-30).
- Saving to disk: a game writes a save and reads it in a later run, as a reload from
  disk: the world, the worlds the scripts saved, and `keep`. A `settings` table, read at
  start and written at quit, keeps what the player chooses. The roguelike saves its run
  when it quits and goes on with it when it starts ([design
  0046](design/0046-saving-to-disk.md)). Done: "Implement design 0046: saving to disk"
  (2026-12-29).
- Input as actions: a game names its actions (walk, jump, swing) and binds keys, mouse
  buttons and a gamepad's buttons, sticks and triggers to them; scripts read them at
  the start of each tick, and the bindings change while the game runs. Saving them, and
  a screen to change them, wait for saving to disk and a game's own interface ([design
  0045](design/0045-input-as-actions.md)). Done: "Implement design 0045: input as
  actions" (2026-12-29).
- Sound: what the player hears, effects and music on buses whose volume and low-pass
  the game eases, so combat music starts with a fight and the world is muffled under
  water, with room for music that changes on the beat and in layers ([design
  0044](design/0044-sound.md)). Done: "Implement design 0044: sound" (2026-12-29).
- A showcase scene: a second scene of the sandbox, eight bays that each show one thing
  the engine does, with a camera stop each, and a run that starts paused and steps
  through Sonde, so a shot can be taken twice the same ([design
  0032](design/0032-a-showcase-scene.md)). Done: "Implement design 0032: a showcase
  scene" (2026-12-29). The first thing it found, that water under oil rested in heaps,
  is fixed: "Level water under oil" (2026-12-29).
- The order of the chunks: water piled up against a chunk's edge, and falling sand broke
  into steps below one, because the checkerboard's passes always went in the same order
  ([design 0033](design/0033-the-order-of-the-chunks.md)); and falling and spreading had
  faults of their own: a ladder of U shapes under a pour, bars on heaps of sand, and
  liquids that heaped like a solid ([design 0034](design/0034-falling-and-spreading.md)).
  Done: "Implement designs 0033 and 0034: the order of the chunks, falling and
  spreading" (2026-12-29).
- Fire, water, oil and steam: fire painted into water sent up flames, oil burnt all at
  once or not at all, wood burnt too fast, and steam fluttered apart into specks ([design
  0035](design/0035-fire-water-oil-and-steam.md)). Done: "Implement design 0035: fire,
  water, oil and steam" (2026-12-29). Drawing a gas as a cloud rather than as cells, so
  steam and smoke don't read as specks, is for a design of its own.
- Gases drawn as clouds: each gas cell's covering blurred on the GPU and shaped into a
  cloud with a soft edge, over open cells only, with the gas's own cells drawn as air
  ([design 0036](design/0036-gases-drawn-as-clouds.md)). Done: "Implement design 0036:
  gases drawn as clouds" (2026-12-29).
- Steam and smoke in a room: a gas spreads under a ceiling rather than heaping, steam
  and smoke live longer, smoke comes from what burns rather than from fire, is lighter,
  and a cloud churns inside, from the maintainer's notes on design 0036 ([design
  0037](design/0037-steam-and-smoke-in-a-room.md)). Done: "Implement design 0037: steam
  and smoke in a room" (2026-12-29).
- Trigger volumes: areas that tell the scripts when a body or character enters or
  leaves them, and when a material fills them or drains from them, for traps and
  scripted events; the roguelike's stairs are the first ([design
  0039](design/0039-trigger-volumes.md)). Done: "Implement design 0039: trigger volumes"
  (2026-12-29).
- Effects: spells, explosions and the like, as Noita's trailer shows them, as data in
  Lua files that the engine runs: explosions that carve by strength against each
  material's hardness, projectiles with trails, effects over time, and chains; the
  roguelike's scrolls of fire and of fire bolts, and the showcase's Effects bay ([design
  0040](design/0040-effects.md)). Done: "Implement design 0040: effects" (2026-12-29).
- An effects editor, in the engine's panel: an outline of an effect's parts and their
  fields, edits used at once, Play at a spot picked in the world, undo, and Save as
  `effects/NAME.lua`, which `world.load_effects()` defines ([design
  0041](design/0041-an-effects-editor.md)). Done: "Implement design 0041: an effects
  editor" (2026-12-29).
- A background layer: a back layer of materials at the cells' scale, which the game
  paints behind a dungeon's rooms or a settlement's houses, and backdrops further back
  that scroll slower than the camera, for giant caverns and outside spaces ([design
  0042](design/0042-a-background-layer.md)). Done: "Implement design 0042: a background
  layer" (2026-12-29).
- Animated characters: frames for a character's cells, stand, walk, jump, fall and swim
  picked from its state, a walk timed by its stride, facing by mirroring, and
  animations the game plays, with events ([design
  0043](design/0043-animated-characters.md)). Done: "Implement design 0043: animated
  characters" (2026-12-29). Climbing, which needs a vertical input, is for a design of
  its own.
- Bodies that break keep their motion: burning bodies in the showcase's Water and oil bay
  were pushed violently into the water, and once thrown into the air. A burning body is
  rebuilt almost every tick, and each rebuild gave its pieces the velocity of their
  grid's corner rather than of their centre, and dropped their buoyancy for a step
  ([design 0038](design/0038-bodies-that-break-keep-their-motion.md)). Done: "Implement
  design 0038: bodies that break keep their motion" (2026-12-29).
- Liquids and gases drawn as a medium: a translucent covering of a liquid's or a thick
  gas's colour over its own cells and over the cells of a body inside it ([design
  0031](design/0031-liquids-and-gases-drawn-as-a-medium.md)). Done: "Implement design
  0031: liquids and gases drawn as a medium" (2026-12-28). Smoke still reads as specks;
  see the design's implementation notes.
- A structure for the source files: `src/` in eight directories by subsystem, and a
  check that the simulation includes nothing from the renderer, Lua or the loop ([design
  0030](design/0030-a-structure-for-the-source-files.md)). Done: "Implement design 0030: a
  structure for the source files" (2026-12-28).
- Faster CI: the `ci` preset at `-O1`, a cache of the files clang-tidy found clean,
  ccache, documentation-only branches skipping the build, and the hosted macOS job weekly
  ([design 0029](design/0029-faster-ci.md)). Done: "Implement design 0029: faster CI"
  (2026-12-28).
- Liquids settle: a pool levels and sleeps, a drop rests where it lands, and a
  part-filled surface no longer flips every tick ([design
  0028](design/0028-liquids-that-settle.md)). Done: "Implement design 0028: liquids that
  settle" (2026-12-28).
- The production renderer is done, in the order its requirements were settled
  (2026-12-28): the GPU renderer and the camera ([design
  0019](design/0019-the-gpu-renderer-and-the-camera.md)); light, sight and memory
  ([0020](design/0020-light-sight-and-memory.md)), firelight and the edges of sight
  ([0021](design/0021-firelight-and-the-edges-of-sight.md)) and how gases rise
  ([0022](design/0022-how-gases-rise.md)); how materials look
  ([0023](design/0023-how-materials-look.md)) and coatings
  ([0024](design/0024-coatings.md)); visual particles and wind
  ([0025](design/0025-visual-particles-and-wind.md)); and post-processing
  ([0026](design/0026-post-processing.md)).

| | Requirement |
|---|---|
| Light | Part of the game. Light, sight and memory are separate. The player sees what is in line of sight and lit, plus a darkvision radius, and remembers the rest, dimmed, as last seen. Monsters and people see the same way, each with a darkvision radius. Effects (potions, items, spells) change anyone's darkvision. The player's sight takes extra viewpoints (farvision, clairvoyance). Light is computed on the CPU, per cell, in colour, with the direction it comes from. |
| Camera | Zoom by scale or by a reference size; following with an offset, a dead zone, smoothing, a lead and limits; scripted pans; shake and sway; fades and flashes. Driven from Lua and Sonde. Moves by sub-cell amounts over a crisp image at one pixel a cell. |
| Materials | Colour, light (how much it gives off and how much it blocks), motion and surfaces. Patterns anchored to the world that bodies take with them, auto-tiling from neighbours, normal maps at cell resolution. Coatings in the simulation (moss, fungus) that grow, burn and glow, drawn by splatting. See-through materials and a background layer are later. |
| Particles | Visual only, cell-sized, touching the grid, emitted by materials and from Lua. Spawned from a stencil or from existing cells, moved by a wind field. Hidden by sight unless they glow. They light the look only; light that matters for play rides on bodies (a thrown torch or glowstick). |
| Post-processing | Cells and distortions crisp on the grid. Glow, tone mapping and exposure, grading, vignette and the look of memory smooth, at the screen's resolution. |
| API | SDL3's GPU API, shaders compiled when building, ImGui's SDL GPU backend. Sonde screenshots through its readback. |

- Fire holds together and burns bright: a flame is drawn as one body, coloured by its
  age, lighting more when young, its sparks rising with it, and its smoke dark and apart
  ([design 0027](design/0027-fire-that-holds-together.md)). Done: "Implement design 0027:
  fire that holds together" (2026-12-28).
- People are done: a lost adventurer who follows, and shops, with sides, grudges and
  gold, on the minds of design 0017 ([design 0018](design/0018-people-in-the-dungeon.md)).
- Minds are done: goals, a planner and hierarchical states for monsters, shared with
  people later; goblins that gather and throw ([design
  0017](design/0017-minds-goals-and-plans.md)).
- The game loop is done: an amulet on floor 5 to carry back up, floors that are kept,
  and stairs up ([design 0016](design/0016-the-game-loop.md)).
- Water flows round bodies: what a body moving through liquid displaces goes into the
  cells it left, and only the surface flies, as a bow wave ([design
  0015](design/0015-water-flows-round-bodies.md)).
- The polish is done. Diving, drains and a budget for fountains, a cast that
  sees through the caster, and monsters that stop at drops are in ([design
  0014](design/0014-polish-diving-drains-and-sight.md)).
- Milestone 5, the dungeon, is done. Its floors ([design
  0011](design/0011-the-dungeon-floor.md)), items and identification ([design
  0012](design/0012-items-and-identification.md)) and monsters ([design
  0013](design/0013-monsters.md)) are in. Milestone 4, the player and their tools, is
  done too ([design 0008](design/0008-the-player.md), [design
  0009](design/0009-stains-weapons-and-potions.md)).

## Next

- A world to explore: its requirements are settled in [design
  0047](design/0047-a-world-to-explore.md). A place is a world of its own, of a size it
  picks; the player travels a generated map; a world outlives a run, keeps the places
  left in a file each, and its settlements' goals go on while the player is away. Its
  first step, places in the engine ([design 0048](design/0048-places-in-the-engine.md)),
  is in: worlds that change size, saved to files of their own, in folders, kept in step
  with an index of plain data. So is its second, the world map and travel ([design
  0049](design/0049-the-world-map-and-travel.md)), and its third, settlements and their
  goals on the world's clock ([design 0050](design/0050-settlements.md)), and its fourth,
  the world's history and what a dead adventurer leaves behind ([design
  0051](design/0051-history-and-the-dead.md)). Its fifth, more kinds of place, has begun:
  the mountaintop temple ([design 0052](design/0052-the-mountaintop-temple.md)) is in,
  climbed by levitation ([design 0053](design/0053-levitation.md)), and so are the lost
  city in the jungle ([design 0071](design/0071-the-lost-city-in-the-jungle.md)) and the
  necromancer's tower, whose blight spreads across the map each day he lives and costs
  the settlements it reaches ([design 0072](design/0072-the-necromancers-tower.md)).
  The three places that step names are all in.
- Risk, reward and retiring: a dungeon is an optional challenge, its threat felt on its
  floors, with a goblin chief at its amulet and richer floors deeper; a run ends when
  the player retires the adventurer at a guild, with a title from their reputation,
  and deeds count once a guild records them ([design
  0054](design/0054-risk-reward-and-retiring.md)). Done: "Implement design 0054: risk,
  reward and retiring" (2026-12-31).
- Equipment: a weapon, body armour and a cloak, worn outside the pack; a dagger, a
  sword and an axe; armour against blows, a cloak against stains; enchantment and a
  property, likelier deeper, unknown until worn a minute; wear from acid and fire that
  eats a piece's bonus, mended at a guild; and gear seen on the player, by a new
  `world.set_figure` ([design 0055](design/0055-equipment.md)). Done: "Implement design
  0055: equipment" (2026-12-31).
- Bodies made inside terrain: a spawn that would put a body or a character in solid or
  powder terrain moves it to the nearest place within 32 cells where it fits, up first,
  or makes nothing and returns none ([design 0056](design/0056-bodies-made-inside-terrain.md)).
  Done: "Implement design 0056: bodies made inside terrain" (2026-12-31).
- Magic: every adventurer carries a tome of up to five spells, outside the pack, and
  sets out with a bolt of fire. A spell is runes put together, a form, an element and
  up to two modifiers, built into an effect; casting costs mana, dearer in iron. Runes
  are learnt at the hearts of temples and dungeons, the tome is written at a guild or a
  shrine, and a goblin shaman casts from the same runes ([design
  0057](design/0057-magic.md)). Done: "Implement design 0057: magic" (2026-12-31).
- Aiming from the hands: swing and cast on the mouse's buttons and the gamepad's
  triggers, so the player can attack while getting away; the pointer read afresh each
  tick; every attack starting at the hand, toward the aim; an arrow of specks showing the
  aim, and a held throw showing its arc ([design
  0058](design/0058-aiming-from-the-hands.md)). Done: "Implement design 0058: aiming
  from the hands" (2026-12-31).
- Tools for checking through Sonde: a skill that says which of Mote's Sonde objects and
  methods gives what, kept true by a check; a Sonde script that steps and watches a
  value; `world.move_body`; the characters in view as places for Sonde's tools ([design
  0059](design/0059-tools-for-checking-through-sonde.md)). Done: "Implement design 0059:
  tools for checking through Sonde" (2026-12-31).
- Pointing the sight from Sonde: the `sight` object gains `follow(body)`, as the
  `camera` object has ([design 0061](design/0061-pointing-the-sight-from-sonde.md)).
  Done: "Implement design 0061: pointing the sight from Sonde" (2026-12-31).
- Small fixes to the scripting API: `e.by` on effect events, `world.clear(chunks_x,
  chunks_y)` clearing the backdrops, and a character's `feet_x` and `feet_y` for
  `world.spawn_character` ([design 0062](design/0062-small-fixes-to-the-scripting-api.md)).
  Done: "Implement design 0062: small fixes to the scripting API" (2026-12-31).
- Light where it can be seen: each tick spreads only the glows and lights that can reach
  the sight's area, and a cell outside it has the ambient light
  ([design 0063](design/0063-light-where-it-can-be-seen.md)).
  Done: "Implement design 0063: light where it can be seen" (2026-12-31).
- Small additions to the scripting API: `world.specks` in a rectangle, `mark(name, id)`
  for `sonde marks`, `ui.tabs`, and `lua.reload` giving `ok` and `error`
  ([design 0064](design/0064-small-additions-to-the-scripting-api.md)).
  Done: "Implement design 0064: small additions to the scripting API" (2026-12-31).
- Getting Sonde: the `dev` build fetches Sonde's pinned release by its archive and
  SHA-256 and builds what Mote uses, `sonde run` included; mise puts `build/dev` on
  `PATH` ([design 0060](design/0060-getting-sonde.md)). Done: "Implement design 0060:
  getting Sonde" (2026-12-31).
- Adopting Sonde 1.32: a description on each of Mote's Sonde objects, methods and
  surfaces; `world_debug.clear(chunks_x, chunks_y)` in place of `clear_to`; the user's
  input reported to Sonde, for "show me" and `sonde record`; and a hand-over window the
  engine draws ([design 0065](design/0065-adopting-sonde-1-32.md)). Done: "Implement
  design 0065: adopting Sonde 1.32" (2026-12-31).
- Settings for scripts, and a per-frame hook: a game hands its scripts named strings, the
  global table `args`, with the roguelike's `--start dungeon|temple|guild` as the first
  to use it; and `Game::on_frame`, once a frame after the input, where the sandbox's
  brush moves ([design 0066](design/0066-settings-for-scripts-and-a-per-frame-hook.md)).
  Done: "Implement design 0066: settings for scripts, and a per-frame hook" (2027-01-01).
- Changing a standard material: `Materials::replace` and `replace_particle` put a new
  definition in place of one of the same name, checked as `add` checks it; the roguelike's
  water mists ([design 0067](design/0067-changing-a-standard-material.md)).
  Done: "Implement design 0067: changing a standard material" (2027-01-01).
- A clock that lasts across sessions: reading a world's file moves the tick forward to
  the file's, and the next body's id past the file's, kept in a new `NEXT` section, so
  ticks and ids a game saved stay right after a restart ([design
  0068](design/0068-a-clock-that-lasts-across-sessions.md)). Done: "Implement design
  0068: a clock that lasts across sessions" (2027-01-01).
- How far a save file is trusted: reading a save or a world's file checks every index
  and reference in it against the rest, and what memory it can ask for, and refuses a
  file that fails, whole, with a message; a fuzz target, whose corpus runs as a test
  ([design 0069](design/0069-how-far-a-save-file-is-trusted.md)). Done: "Implement
  design 0069: how far a save file is trusted" (2027-01-01).
- Maths that is the same on every platform: the engine and the scripts' `math` use
  CORE-MATH's correctly rounded functions, and Lua's `^` its `pow`, in place of the C
  library's, which differ between macOS and Linux and between versions of glibc; a
  check keeps the C library's out of the simulation, and a scene's expected hash is
  tested on both platforms in CI
  ([design 0070](design/0070-maths-the-same-on-every-platform.md)). Done: "Implement
  design 0070: maths that is the same on every platform" (2027-01-01).
- A chaos test of the Lua API: every bound function and method called in seeded
  sequences on one world, with arguments made from a list of what each takes and then
  made wrong one at a time, checking after each call that the engine raised a Lua error
  naming the function or returned, and that the world is whole (it ticks, its numbers
  are finite, its cells add up, and a save reads back the same). A failure prints as a
  cut-down Lua script. The maintainer's idea, after a method called with a dot crashed
  the game ([design 0073](design/0073-a-chaos-test-of-the-lua-api.md)). Done:
  "Implement design 0073: a chaos test of the Lua API" (2027-01-01).
- What the scripts can read back: `world.light(id)` and `world.lights()`,
  `world.projectiles(effect)`, a `loose` option on `world.count`, and a count of save
  reads beside the count of reloads, with the lights and projectiles in Sonde's objects:
  four rough edges of one kind, each of which cost a workaround
  ([design 0074](design/0074-what-the-scripts-can-read-back.md)). Done:
  "Implement design 0074: what the scripts can read back" (2027-01-01).
- Effect definitions in a saved world: a saved world writes the definitions its
  effects in flight need, by name, and a read defines those the game hasn't, so a spell
  in flight across a quit still hits; the roguelike's workaround goes ([design
  0075](design/0075-effect-definitions-in-a-saved-world.md)). Done: "Implement design
  0075: effect definitions in a saved world" (2027-01-01).
- Telling the scripts a body has gone: an `on_body_gone(e)` hook for each body that goes
  while the world goes on, whether the engine takes it or the scripts remove it, with
  why and where it was; the roguelike's polls for gone bodies become the hook ([design
  0076](design/0076-telling-the-scripts-a-body-has-gone.md)). Done: "Implement design
  0076: telling the scripts a body has gone" (2027-01-01).
- Adopting Sonde 1.33: Mote's six writable Sonde objects name the values that can be
  set and say why they refuse one, the hand-over window gets a "Take back" button in the
  agent's turn, and Mote leaves marking the agent's turn at a hand-back to Sonde ([design
  0077](design/0077-adopting-sonde-1-33.md)). Done: "Implement design 0077: adopting Sonde
  1.33" (2027-01-01).
- A minimap: the engine draws a map of the place from the sight's memory, in a framed
  corner or the whole place on the screen, set by a `minimap` global and kept up where
  the sight saw; the roguelike shows the corner in every place but the world map, and
  the whole place while `map` (Tab) is held ([design 0078](design/0078-a-minimap.md)).
  Done: "Implement design 0078: a minimap" (2027-01-01).
- **A readable minimap:** the minimap's own dimming of what is remembered, and open
  blocks drawn no darker than a floor, so passages stand apart from the unknown ([design
  0079](design/0079-a-readable-minimap.md)).
  Done: "Implement design 0079: a readable minimap" (2027-01-01).
- **Temperature and lava:** heat in the grid that spreads through materials and changes
  them, hot cells that glow, and lava that moves as a thick fluid with a yield strength,
  crusts as it cools and throws blobs while hot ([design
  0080](design/0080-temperature-and-lava.md)). Heat done: "Implement design 0080, part
  1: heat" (2027-01-02). Lava done: "Implement design 0080, part 2: lava" (2027-01-02).
  Next, the roguelike: the fire temple, a volcano ([design
  0081](design/0081-a-volcano-temple.md)), to see how lava works with the engine's other
  systems before it is tuned further; then the dungeons' deepest floors.

## Later

Each needs a design document of its own.

- **Threads for the tick,** on a pool, once the timing marks show the tick needs it, with
  ThreadSanitizer in CI. The grid has no passes to run on threads now: [design
  0034](design/0034-falling-and-spreading.md), D1, sweeps each row of cells across the
  whole world, which made a chunk's edges invisible but made the grid's moves one
  sequence. A threaded grid needs a scheme of its own, and must keep the edges
  invisible: measure it with 0033's and 0034's tests of water at a chunk's edge and of
  falling sand. Noita's, as the maintainer read it in Petri Purho's GDC 2019 talk: for
  each row of 64×64 chunks, from the bottom, update the even chunks, then the odd ones;
  each update may touch a 128×128 window, 32 cells into its neighbours, so chunks of one
  parity can run at once; the row above goes odd first, then even. That is close to
  [design 0033](design/0033-the-order-of-the-chunks.md)'s order, which still piled water
  at chunk edges; the alternation between rows is new. Consider
  [Taskflow](https://github.com/taskflow/taskflow) against a plain `std::jthread` pool.
  Not yet: measured on 2026-12-29 in an optimised build with Sonde, the roguelike's first
  level ticks in 1.1 ms and the showcase's whole scene in 5.4 ms, of a 16.7 ms frame. The
  light takes most of it (0.94 ms and 4.2 ms), and the grid little (36 µs and 0.77 ms):
  when threads are due, the light is the first to put on them.
- **Hearing:** sound as part of the game, as light is: noise that spreads through the
  grid and round corners, which monsters hear (footsteps, a breaking potion, an
  explosion). What the player hears is design 0044's; this is what the world hears.
- **A world to explore:** the roguelike as a journey across a world rather than down one
  dungeon, in the steps [design 0047](design/0047-a-world-to-explore.md) (D9) settled,
  each with its own document:
  1. places in the engine: worlds of different sizes, and a world saved to a file and
     back (done, design 0048);
  2. the world map, generated from the world's seed, the start chosen on it, travel and
     the world's clock, and the world's folder; the dungeon as the first place on it
     (done, design 0049);
  3. settlements, with the people of design 0018, their goals stepped on the world's
     clock, and an adventurers' guild's board of jobs (done, design 0050);
  4. the world's history, and what a dead adventurer leaves behind (done, design 0051);
  5. more kinds of place, one at a time: a mountaintop temple (done, design 0052), a
     lost city in a jungle (done, design 0071),
     and a necromancer's tower that spreads blight to the land and settlements near it
     (the maintainer's idea, 2026-12-31; implemented, design 0072). Perhaps a temple is a structure set in an
     environment that changes it: a mountaintop, a jungle, a volcano, a city buried
     underground (also the maintainer's, 2026-12-31; see design 0052's open questions).
- **A history made before play,** as Dwarf Fortress makes one: the world ticked at a
  very high level before the first adventurer, so its cities, ruins and dungeons are
  where they are because of what happened there, not by a rule of the map's. The
  maintainer's idea, 2027-01-01, on [design 0071](design/0071-the-lost-city-in-the-jungle.md)'s
  D1; [design 0051](design/0051-history-and-the-dead.md) left it out, its history
  starting when the world is made.
- **A game's own interface:** menus, a title screen and a HUD drawn in the game's own
  look, with its own fonts. The `ui` table is Dear ImGui, which looks like the engine's
  panels, not a game.
- **Resource bundles:** a game shipped as an archive of its scripts, sounds, music and
  pictures, rather than a folder of loose files, each entry stored as it is or
  compressed (LZ4, or zstd, for the design to weigh), and read through one place that
  also reads a folder while developing. The engine reads files in few places now: the
  scripts and definitions by `std::ifstream` and a listing of the folder, sounds by
  `MIX_LoadAudio`, and backdrops by `SDL_LoadPNG`. PhysicsFS and plain zip are prior art
  to weigh against an archive of Mote's own. Ogg and PNG are compressed already, so the
  gain is in the scripts, the definitions and the WAVs.
- **Pathfinding:** the engine answers whether, and how, a walker that jumps so high, a
  swimmer or a flier gets from one place to another, as the grid changes. Monsters now
  steer straight at their goal in Lua, jumping what is in the way.
- **A dungeon master, and a shared world:** an idea to keep in mind, not a near goal.
  Several adventurers share a world, and a dungeon master, a person or an AI agent,
  takes part in their games: spawning what they meet, and giving characters their
  words. The game connects out to the dungeon master, so the player chooses to, and no
  router is in the way. Points to settle first:
  - **Not Sonde itself.** Sonde's `lua` object runs any code, so a dungeon master
    holding it could do anything on the player's computer. The dungeon master gets a
    narrow set of actions the game defines and checks ("spawn one of these, here", "say
    this as that character"); Sonde is where those tools are tried first.
  - **Sharing in turns or at once.** Adventurers taking turns in one world kept on a
    server is close to [design 0047](design/0047-a-world-to-explore.md) and design 0048
    as they stand, with the world's folder on a server. Playing at the same time needs
    one machine to run the world for all, or every machine to run it alike in
    lockstep; the tick is deterministic on one machine, but whether Box2D v3 gives the
    same results on other processors and compilers is unchecked.
  - **One writer.** Design 0048's new file for each write of a world and its index
    written last assume one machine writes a world, and design 0047 leaves worlds
    shared between players out. A shared world would revisit both.
  - **Dialogue needs somewhere to show,** so it waits for a game's own interface.

## Waiting

Agreed, but blocked on something outside the project. Say on what.
