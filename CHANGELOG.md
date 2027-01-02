# Changelog

What changed in each release of Mote. The design documents in
[docs/design/](docs/design/README.md) say why.

## Unreleased

### Added

- The fire temple ([design 0081](docs/design/0081-a-volcano-temple.md)): in the
  roguelike, a world's temple on hills stands on a volcano, with halls of basalt, pools of
  lava that hold their heat, and vents that pour lava while the player is there, up to
  2,000 cells of it. Lava burns and takes 30 health a second by its touch, spared by the
  fire blessing and halved by warding; monsters keep out of it. A temple placed before
  stays on the mountain. `--start volcano` and `quick_volcano()` go to it.
- Lava ([design 0080](docs/design/0080-temperature-and-lava.md), its second part): a
  liquid may have a `yield`, with a `stickiness` and `hot` and `cold` values
  (`Thickness{ at, yield, stickiness }`), so it holds a mound, spreads by its depth, runs
  fast down a steep slope and clings to solids; and `bursts` and `bursts_gas`, so it throws
  blobs of itself that carry their heat. The standard materials gain `lava`, `lava crust`,
  which rides on it, and `basalt`; stone conducts less and melts into lava at 1200 °C; and
  water that meets lava boils and crusts it. Cells in flight carry their temperature, and
  a file keeps it. A glowing cell open to the air loses its heat faster, as light.
- Heat ([design 0080](docs/design/0080-temperature-and-lava.md), its first part): every
  cell has a temperature that moves with it and passes to its neighbours; the open air
  cools towards an ambient temperature, and everything else does too, slowly. `MaterialDef` gains `conduction`,
  `temperature`, `melts`, `freezes` and `ignites` (each a `Change{ at, becomes }`),
  `glows_when_hot` and `hold`; a cell hotter than 500 °C glows by its heat, in its colour
  and in the light. In C++, `World::temperature_at`, `set_temperature`, `heat`,
  `ambient_temperature`, `set_ambient_temperature` and `warm_cells`; in Lua,
  `world.temperature`, `world.heat`, `world.ambient_temperature` and
  `world.set_ambient_temperature`; in Sonde, `world_debug.temperature_at`, `sim_stats`'s
  `warm_cells` and a `render.temperature` surface. A saved world keeps its temperatures,
  and a file written before reads as all at the ambient. The standard fire, embers,
  burning oil and steam are made hot, water boils at 100 °C and wood catches at 300.
- A minimap ([design 0078](docs/design/0078-a-minimap.md)): the engine draws a map of the
  place from the sight's memory, in a frame in the top-right corner or the whole place
  over the game dimmed, set through the global `minimap` (`shown`, `cells`, `width`,
  `height`, `marker`, `zoom`). In C++, `World::minimap()` and `update_minimap()`; in
  Sonde, a `minimap` object and a `render.minimap` surface. The roguelike shows the
  corner in every place but the world map, and the whole place while Tab (the pad's
  back button) is held.
- `on_body_gone(e)`, called after the tick for each body that went: `e.body`, `e.why`
  (`"lost"`, `"left"`, `"removed"` or `"shattered"`), and `e.x` and `e.y`, where it was
  last. In C++, `World::bodies_gone()`; in Sonde, `sim_stats`'s `bodies_gone`. The
  roguelike forgets a creature and tidies its items there, rather than checking every
  one each tick ([design 0076](docs/design/0076-telling-the-scripts-a-body-has-gone.md)).
- A save and a world's file keep the definitions of the effects in flight, and those
  they play, in a section of their own, `EFCT` ([design
  0075](docs/design/0075-effect-definitions-in-a-saved-world.md)). A read defines those
  the game hasn't; the game's own definitions stay. A file written before reads as it
  did, in the same format.
- What the scripts can read back ([design
  0074](docs/design/0074-what-the-scripts-can-read-back.md)): `world.light(id)` reads a
  light back as `world.add_light` took it, or nil once it is gone, and `world.lights()`
  lists them; `world.projectiles(effect)` gives where an effect's projectiles are and how
  fast they go; `world.count` takes `{ loose = true }`, to leave out the cells of bodies
  and characters. In C++, `World::lights()`, `World::projectiles(EffectId)`,
  `World::Count` and `ScriptStatus::reads`, the count of saves read.
- Sonde: a `projectiles` object, with a row for each projectile in flight; a row for each
  light in the `light` object; and `reads` in the `lua` object.
- The roguelike's necromancer's tower ([design
  0072](docs/design/0072-the-necromancers-tower.md)): one a world, on a marsh or forest
  tile of the map, in purple, 8 to 16 tiles from a settlement. It is climbed, as the
  temple is: 2 rooms across and 10 up, from a blighted marsh at its foot. Skeletons hold
  it, and the necromancer sleeps at its top. He casts bolts of acid and fire, and raises a
  skeleton from 40 cells of loose bone near him, up to six at once. A tablet at the top
  teaches a rune the world's other places don't, where one is left.
- The tower's blight: after a grace of 30 days, or once the adventurer's reputation
  reaches 300, it spreads from the tower a tile's edge at a time across the land near it,
  drawn grey-violet on the map. A blighted settlement loses a safety a day more, doesn't
  trade with blighted neighbours, lies under a greyer light, and hears of it in its news.
  The first one's guild posts a job, "Lift the blight: slay the necromancer", for 200
  gold. Slaying him is a deed worth 150, once a world, and the blight recedes.
  `quick_tower()` and `--start tower` go straight to the tower's foot.
- Acid eats bone.
- The roguelike's lost city in the jungle ([design
  0071](docs/design/0071-the-lost-city-in-the-jungle.md)): one a world, on a jungle tile
  of the map, in gold. It is one wide place, 9 rooms across and 4 down, 23 × 6 chunks,
  crossed from its edge under the canopy, through the ruins below, to a sanctum at the far
  side, and left the way the player came. A goblin warband holds it, with a chief asleep
  in the sanctum. The sanctum has a tablet, whose rune the world's dungeons and temple
  don't teach where one is left, and a vault of gold and gear. Reaching it is a deed worth
  150, once for each adventurer. `quick_city()` and `--start city` go straight there.
- The roguelike's vines: a green solid that hangs in curtains, burns as moss does, lets
  light and sight through, and is cut by a swing, which cuts no other terrain.
- The floor generator's paths that go across (`path = "across"`), with a last room from a
  set of its own (`ends`), and `loops`: the chance that a room off the path has the hole
  in its floor open, for more than one way.
- A chaos test of the Lua API ([design 0073](docs/design/0073-a-chaos-test-of-the-lua-api.md)):
  every function and method a script can reach, called in seeded sequences of 500 on one
  world, with arguments that are right, nearly right or wrong. After each call it checks
  that the call returned or was a Lua error naming the function, and that the world
  steps and stays whole; at the end, that a saved world reads back the same. A failure
  is cut down to the fewest calls that still fail, printed as Lua. `tests/chaos/api.lua`
  lists what each function takes, and the test fails on a binding it doesn't list.
  `mote-tests --chaos-seeds N`, `--replay FILE` and `--cut FILE` run it further by hand.

### Changed

- The minimap is easier to read ([design 0079](docs/design/0079-a-readable-minimap.md)).
  What is remembered is dimmed by the minimap's own memory look, `minimap.memory`
  (dim 0.7, grey 0.4 and no tint by default), not the view's. Open blocks are drawn no
  darker than `minimap.floor` (0.16), so passages stand apart from what was never seen.
  The picture's alpha says which blocks are open: remembered is now 129, and an open
  block has the low bit clear (254, 128). The `minimap` Sonde object gains
  `memory_dim`, `memory_grey` and `floor`, settable. `Memory` moves to
  `<mote/memory_look.h>`.
- The Sonde object `camera` says that its values are the view the last frame drew, and
  that a scale set takes at the next frame, so `object_set` answers with the one before.
- The Sonde objects `sim_stats`, `saves`, `light`, `sight`, `renderer` and `camera` name
  the values that can be set: `object_inspect` marks the others read-only, and
  `object_set` says why it refuses a value, such as "it takes a number from 0 to 1"
  ([design 0077](docs/design/0077-adopting-sonde-1-33.md)). Their descriptions no longer
  list them.
- The hand-over window has "Take back" in the agent's turn, which gives the user the turn
  again (design 0077).
- Mote needs Sonde 1.33.0 in the `dev` preset. It settles five of the Sonde rough edges
  Mote filed: a long value cut at 2,000 characters can be read whole, `sonde marks`
  takes an app's name, an application is told when its user hands back, its hand-over
  panel says whose turn it is, and its guide's SDL example maps Alt and GUI on macOS.
- The roguelike no longer keeps its spells' names in its world's index to define them
  again when the world opens: a bolt in flight across a quit is kept by the engine.
- The necromancer counts loose bone with `world.count`'s `loose`. He had counted the
  bone he carries himself, and so went on trying to raise a skeleton from too little
  bone when he could have been casting.
- The chaos test tells a save read by `ScriptStatus::reads`, and checks every light
  through `world.lights()`.
- A method of `camera` or `sight` checks the object it is called on, and its messages
  name it: `camera.pan(...)`, with a dot, fails with "camera:pan is a method: call it
  with a colon", not sol2's words, and a camera method's mistakes start with its name,
  "camera:pan: an ease must be ...", not "camera: ...". The messages of
  `world.move_light`, `world.remove_light`, `world.add_light`'s fields,
  `camera.shaking`, `camera.sway` and `camera.follow`'s point name them too.
  `camera:new()` and `sight:new()` fail saying there is one of each.

- The roguelike draws its places as a structure in a setting (design 0071, D4):
  `place.draw(layout, setting)` in `place.lua`, with the temple's mountain and the city's
  jungle as two settings. The temple is drawn cell for cell as before. A floor's shape
  now says which way its path goes with `path` ("down", "up" or "across") in place of
  `up`.

### Fixed

- `watch_hits` reports a slow landing of a body that was watched while it rested on
  something. Box2D kept the body's contacts as they were before hits were on, and
  reported nothing below about 9 cells a second.
- In the roguelike, a creature that goes without dying is forgotten by the others, as
  one that dies is: a follower who takes the stairs with the player, a body that burns
  or dissolves away, or a villager the guild or the settlement takes away. Before, the
  others kept their grudges against it, and it as their `foe` or `leader`.
- `ui.window("")`, and `ui.button("")` or `ui.tabs` with an empty id or label, crashed a
  debug build: Dear ImGui asserts that a name isn't empty. They are errors now, as is a
  name with a NUL in it. Found by the chaos test.
- `camera.whole = "x"` was an error in sol2's words; it now says "camera: whole must be a
  boolean".
- A method of an engine object called with a dot, not a colon (`sight.reveal()`), or on
  the wrong object, is a Lua error, not a crash. sol2 checked no argument from Lua: with
  LuaJIT 2.1 it lets C++ exceptions propagate, and then skips its checks, whatever
  `SOL_ALL_SAFETIES_ON` says. The engine now builds it with
  `SOL_EXCEPTIONS_ALWAYS_UNSAFE`, so every argument is checked, as design 0006 decided.
- In the roguelike, each place's rune is a draw of its own ([design
  0057](docs/design/0057-magic.md)'s notes): dungeons 1 and 3 and the temple taught the
  same rune in every world, because the game's generator starts from the seed XOR a number
  from the key, and xorshift is linear. `random.mixed(seed, key)` hashes them together
  first. A tablet already standing in a kept place keeps its rune.

## 0.1.0 (2027-01-01)

The first release. Mote is a C++20 engine for 2D games whose worlds are simulated pixel
by pixel:

- a grid of cells of sand, water, fire, acid, smoke and other materials, with coatings,
  and wind that fire lifts;
- rigid bodies made of cells, through Box2D v3, which break, burn and float;
- light, sight and memory;
- sound, effects and projectiles;
- saves, worlds kept in files, and a clock that lasts across sessions;
- LuaJIT scripting;
- AI agents can see into it and drive it at runtime through Sonde.

The same seed and the same input give the same world, on macOS and on Linux. It comes
with two example games: a roguelike, with a world map, three dungeons, shops and
followers, and a sandbox. 70 design documents say why it is as it is.

Nothing came before this release. So "Changed" and "Fixed" below are a record of what
changed during development, kept as it was written. Before 1.0, anything may change in
any release.

### Added

- A game can change a standard material ([design
  0067](docs/design/0067-changing-a-standard-material.md)). `Materials::replace` puts a
  new definition in place of the material of the same name, which keeps its id, checked
  as `add` checks it; it refuses air and a name that isn't there. `replace_particle` does
  the same for a kind of visual particle. The roguelike's water mists, as design 0025
  asked.
- Settings for a game's scripts, and a per-frame hook ([design
  0066](docs/design/0066-settings-for-scripts-and-a-per-frame-hook.md)).
  `RunConfig::args`, named strings, are the scripts' global table `args`, there before
  `main.lua` runs and made afresh at each reload; `Simulation::set_args` sets them for a
  test. `Game::on_frame(world, seconds)` runs once a frame, after the input and before
  the ticks, paused or not; scripts get no twin of it, to keep them off the clock. The
  roguelike takes `--start dungeon|temple|guild`, to start where `quick_start()`,
  `quick_temple()` or `quick_guild()` go; the sandbox passes `args.scene`, and its brush
  paints in `on_frame`.
- "Show me" and `sonde record` reach Mote's games ([design
  0065](docs/design/0065-adopting-sonde-1-32.md)). The engine reports the player's input
  to Sonde, on the `window` surface, so a recording holds what they did as tool calls,
  and draws Sonde's hand-over in a window of its own: whose turn it is, the agent's
  message, a reply and "Hand back", and "Recording what you do, for the agent" while it
  records. What is done to that window isn't recorded.
- Each of Mote's Sonde objects, methods and surfaces says what it is for, in
  `object_inspect` and `window_list`: the `world` surface, for one, says that a logical
  pixel is a world cell ([design 0065](docs/design/0065-adopting-sonde-1-32.md)).

- Small additions to the scripting API ([design
  0064](docs/design/0064-small-additions-to-the-scripting-api.md)). `world.specks(x0, y0,
  x1, y1)` gives the particles in flight in a rectangle, each with its place, speed,
  kind, colour and life. `mark(name[, id])` takes a timing mark for `sonde marks`, the
  tick if no id is given, and nothing in a build without Sonde. `ui.tabs(id, labels[,
  select])` draws a row of tabs and gives the label shown. The roguelike's guild and
  shrine windows have a Tome tab, its history window has real tabs, it marks
  `lua.world.start` and `lua.world.done` around making a world, and `quick_guild()` goes
  to the first settlement's guild.
- Small fixes to the scripting API ([design
  0062](docs/design/0062-small-fixes-to-the-scripting-api.md)). An effect's events say who
  played it: `e.by` in `on_effect`, and `EffectEvent::by` in C++, the body `world.play`
  was given as `by`, or 0, on its hits, signals and end alike. `world.character(id)`
  gives `feet_x` and `feet_y`, and `CharacterState` has them too: the cell under the
  middle of its feet, which `world.spawn_character` takes to make it again where it
  stood. The roguelike uses both: its spells no longer keep `keep.casts`, and a new
  adventurer stands where the last one stood, rather than made with its feet about 8
  cells into the ground and lifted out.

- Sonde's `sight` object has `follow(body)`, as the `camera` object has: it points the
  player's sight at a body, or at nothing for 0, and refuses an id no body has, with the
  reason ([design 0061](docs/design/0061-pointing-the-sight-from-sonde.md)). Its
  `following` stays read-only.
- Tools for checking through Sonde ([design
  0059](docs/design/0059-tools-for-checking-through-sonde.md)):
  - `world.move_body(id, x, y)` in Lua and `World::move_body` in C++, and
    `world_debug.move_body` from Sonde, move a body or a character at once: its centre of
    mass to (x, y), or the nearest place within 32 cells where it fits, up first. It
    arrives stopped, keeping its angle and its id, so a character's sight and camera
    still follow it. False if the body is gone or nothing near fits.
  - The characters in the camera's view are places on Sonde's `window` and `world`
    surfaces, named `character <id>`, and the one the camera follows also `camera`:
    `window_list` lists them, and `input_move {"object": "camera"}` points at the player.
    `CharacterState` gains `left`, `top`, `width` and `height`, its capsule's box.
  - `tools/sonde/watch.js`, run by `sonde run`, steps the world and prints a Lua value
    every few ticks.
  - A skill for agents, `.claude/skills/checking-mote/`, says which object, surface,
    method or script gives what. Its references are sections of `developing.md`,
    written by `tools/skill_references.py`; the check step `skill` fails when they differ
    from the guide, or when the skill leaves out an object or surface Mote shows to
    Sonde. The guide's Sonde part has headings now, so a script can copy its sections.
- The roguelike aims from the hands ([design
  0058](docs/design/0058-aiming-from-the-hands.md)). The mouse aims, or on a gamepad the
  right stick while the left stick walks, so the player can strike one way while getting
  away the other; without either, the player aims the way they face. The left mouse
  button swings and the right casts; F, C and Q still work. On a gamepad, the right
  trigger swings, the left casts, the right shoulder throws, the left shoulder jumps, and
  the d-pad's left and right choose the pack's slot. A swing cuts at its reach from the
  torso's middle, and spells, the scroll of fire bolts and every throw start at the
  hand, 7 cells along the aim or before a wall; a throw starts clear of the thrower, and
  goes the way it is aimed. A small arrow at the hand shows the aim. Q held shows the
  chosen item's arc, to where it would land; let go, it throws.
- `input.pointer()`, the cell under the mouse through this tick's camera, or nil off the
  window; `world.gravity()`, in cells a second each second; and `world.state_at(x, y)`,
  whether the material there is solid, powder, liquid or gas (design 0058).

- The roguelike's magic ([design 0057](docs/design/0057-magic.md)). Every adventurer
  carries a tome of five pages, outside the pack, and sets out with a bolt of fire on its
  first page. C casts the open page toward the pointer and X turns to the next written
  page (on a gamepad, the left trigger and the d-pad's down). A spell is a form (bolt,
  burst), an element (fire, water, stone, acid, light) and up to two modifiers (further,
  wider, twice), built into an effect. Casting costs mana, shown under health: 100 at
  most, filling in 20 seconds; a bolt of fire costs 25, a burst 40, each modifier half
  again and each piece of iron worn a quarter again. A stone tablet by the temple's
  shrine and by each dungeon's amulet teaches a rune drawn from the world's seed; the
  tome is written from the runes known at a guild or a shrine; a guild copies a scroll
  of fire or fire bolts into it for 30 gold; and a dead adventurer's tome, with their
  remains, teaches the runes they knew. The history records each rune an adventurer
  learns. From floor 3, a goblin shaman casts bolts at its foe while its mana lasts, and
  drops a scroll of fire bolts.

- The roguelike's equipment ([design 0055](docs/design/0055-equipment.md)). An
  adventurer wields a weapon and wears body armour and a cloak, out of the pack: E on a
  piece in the pack wears it. A dagger, a sword and an axe each swing their own way.
  Leather takes 2 off each blow and mail 4, and a blow does at least 1. A cloak halves
  how fast acid and poison stain the player from what they touch, and fire catches at
  half. A piece has an enchantment from -1 to +3 and may have a property (of fire, of
  venom, of warding, of the healthy, proofed), both likelier deeper. It is unknown until
  worn for a minute of play, or read by a scroll of identify. Fire burns cloth and
  leather and acid corrodes iron; wear eats a piece's bonus down to +0, never the piece,
  though a cloak burns away; any guild mends what is worn, at 15 gold a level. A fifth
  of a floor's items, and of a shop's, are gear; the goblin chief carries a piece. What
  the player wears shows on their figure. A new material: iron.

- `World::set_figure` and `world.set_figure(id, name)` give a character another figure
  after it is made, going on with its animation where the new figure has it; an empty
  name, or `nil`, takes its figure away. `CharacterState::figure` (in Lua, `figure`, and
  a column of Sonde's `characters` table) names a character's figure ([design
  0055](docs/design/0055-equipment.md), D8).

- The roguelike's dungeons as risk for reward, and retiring as winning ([design
  0054](docs/design/0054-risk-reward-and-retiring.md)). Carrying an amulet out is a deed,
  and the run goes on. A run ends when the adventurer dies, or when the player retires
  them at any settlement's guild, where they settle with a title from their reputation,
  the worth of their deeds; the guild keeps a roll of the ten best. A deed counts once a
  guildmaster records it; one never recorded is a rumour once its adventurer is dead. A
  dungeon's threat is felt on a floor made: drawn half the threat deeper, with more
  monsters, worse ones, costlier items and more gold. A goblin chief guards each amulet,
  stronger with the threat, and slaying it is a deed.

- The roguelike's mountaintop temple ([design
  0052](docs/design/0052-the-mountaintop-temple.md)): a world's map has a temple, on
  snow or hills beside a mountain. It is one tall place of 8 × 12 chunks, laid out by
  the floor's generator with a shape of its own, 3 rooms across and 8 up, its path
  climbing. Its foot is the mountain's snowy flank, outdoors; above are its halls, dark
  and lit by braziers; at the top is a shrine, where the adventurer chooses one of three
  blessings for the rest of their life: no harm from fire, none from poison, or darkvision.
  The deed goes in the history, worth 150. The climb is made by rising on the guild's
  amulet, which the floor's search now knows (design 0053, D6); the dungeon's floors are
  as they were. New materials: loose snow, which packs where it lies beside packed snow,
  stone or ice; packed snow; and ice. All three melt beside fire.

- Levitation ([design 0053](docs/design/0053-levitation.md)): a character can rise.
  `CharacterDef::levitate_speed` (in Lua, `levitate_speed`) is its speed up, 0 by
  default; `World::steer` and `world.steer` take a fifth argument, `rise`, held while
  it is to rise; and `CharacterState::rising` (in Lua, `rising`, and a column of
  Sonde's `characters` table) says whether it does. A character doesn't rise in liquid.
  In the roguelike, every adventurer wears the guild's amulet of membership: Jump held
  in the air rises at 40 cells a second, for two seconds, and a meter on the HUD fills
  again on the ground. A player who has dug or burnt away the step they needed can get
  out.

- The roguelike's history and its dead ([design
  0051](docs/design/0051-history-and-the-dead.md)): each adventurer has a name made
  from the world's seed, and a home, the settlement they set out from. The world keeps
  a history, in a `history` file of its own in its folder: who set out, found a place,
  did or let lapse a job, was killed and by what, or won; and the settlements' raids
  and lost villagers. Its ten worthiest deeds, a job by its gold and a win by 100 a
  point of its dungeon's threat, are its honours. A chronicle window shows it all, from
  the worlds screen and from the guild's board. A dead adventurer's remains, of a new
  material, bone, and everything they carried lie where they fell; their home hears of
  it, and its guild posts a job, with no deadline, to bring the remains home. A winner
  retires home, where the next adventurer can hear what they did.

- The roguelike's settlements ([design 0050](docs/design/0050-settlements.md)): the
  map's camps are now settlements, named from the world's seed, and a new adventurer
  starts in the one chosen, by its guild hall. A settlement is a street of 640 × 256
  cells in daylight, with a guild hall, a shop and houses; the road at either end leads
  back to the map, and E on its tile comes in. Its guildmaster, shopkeeper and named
  villagers live there. Once a game day, at 06:00, every dungeon's threat and every
  settlement's people, stores, safety and troubles are stepped by fixed rules, also
  for the days crossed while travelling. A trouble posts a job on the guild's board:
  rescue a villager or recover a thing lost on a dungeon's floor, or slay a dungeon's
  monsters, for gold and by a deadline. T to the guildmaster opens the board, to take a
  job (three at most) and be paid; the HUD lists the jobs taken. Each settlement keeps
  ten lines of news, told to the settlements a day's travel away. A world made before
  this gets its settlements where its camps were.

- The roguelike's world map and travel ([design
  0049](docs/design/0049-the-world-map-and-travel.md)): a world of 128 × 64 tiles made
  from its seed, of water, sand, grass, forest, jungle, marsh, hills, mountains and
  snow, with three dungeons, three to five camps and roads between them. A new
  adventurer chooses a camp, each with its own gift, and travels a tile at a time, by
  A, D, W and S or the arrows; each step takes the land's minutes on the world's clock,
  half on a road, and a minute passes every 3,600 ticks in a place. E on a dungeon's
  tile goes in; Up or W at its first level's archway comes out. Each world lives in a
  folder of its own under `worlds/`: a file a place, written at each change of place
  and at quit, and an index written after them. The dungeons are kept from one
  adventurer to the next; carrying a dungeon's amulet out wins that adventurer's run.
  Several worlds are kept, listed at start, and one can be removed. `quick_start()`
  goes straight into dungeon 1, for tests and agents.

- Places in the engine ([design 0048](docs/design/0048-places-in-the-engine.md)): a
  world takes a new size with `world.clear(chunks_x, chunks_y)`, or by loading a saved
  world of another size; what was defined stays, and the tick goes on.
  `world.chunks_x()` and `world.chunks_y()` give its size in chunks. `saves.write_world(name, info)` writes
  the world alone to a new file, `name.N.world`, and returns `name.N`;
  `saves.read_world(file)` loads one at once. `saves.write_data(name, t)` and
  `saves.read_data(name)` keep plain data, for a world's index, and
  `saves.tidy(folder, keep)` removes the world files the index doesn't name. Names may
  have folders, up to four parts joined by `/`. In C++, `World::clear(chunks_x,
  chunks_y)`, `Simulation::write_world` and `read_world`.
- Sonde: the `saves` object's `showing` picks the folder it lists, and each row has a
  `kind`; `write_world` and `read_world` write and read a world's file.
  `world_debug.clear_to(chunks_x, chunks_y)` clears to a new size.
- The sandbox's P travels between its basin and a cavern of 24 × 16 chunks, each kept in
  a file while the other is played.

- Saving to disk ([design 0046](docs/design/0046-saving-to-disk.md)): a save holds
  what a reload keeps, the world with its tick and seed, the worlds the scripts saved,
  and `keep`, and reading one is a reload from disk. The global `saves` writes
  (`saves.write(name, info)`), reads (`saves.read(name)`, carried out once the hook
  returns), lists, newest first, and removes them. A read calls the new hook
  `on_load(name)`, or `on_reload()`. Materials are matched by name, so a game may add or
  reorder materials and still read its saves; a save of another format, a missing
  material or a damaged section is refused, and the game goes on as it was. A save is
  written to a temporary file, synced and renamed, so a crash never leaves half of one.
  Saves are `NAME.save` in SDL's folder for the game, or `RunConfig::saves`. In C++,
  `Simulation::write_save` and `read_save`.
- Settings: the global `settings`, plain data the game fills, is read from
  `settings.lua` before `main.lua` and written after the new hook `on_quit()`, which
  runs before the window closes.
- Sonde: a `saves` object, with the folder, a row for each save, and methods `write`,
  `read` and `remove`. `write` answers with the save's size in `bytes` and the time it
  took in `ms`.
- The roguelike saves its run when it quits and goes on with it when it starts; a death
  or a win removes the save. It and the sandbox take `--saves DIR`.
- Input as actions ([design 0045](docs/design/0045-input-as-actions.md)): the global
  `input` names what the player can do. `input.define({ walk = { axis = true, bind =
  { "key:A-", "key:D", "pad:left_x" } }, jump = { bind = { "key:Space", "pad:south" }
  } })` binds keys, mouse buttons and a gamepad's buttons, sticks and triggers, each
  action with a `dead_zone` (0.2). Scripts read `input.down`, `pressed`, `released` and
  `value` in `on_tick`: each tick takes the input first, and a press is seen by exactly
  one tick. `input.bind` changes an action's bindings while the game runs, and
  `input.listen()` gives the next control pressed, as a binding. Every gamepad
  connected drives the actions; SDL's `gamecontrollerdb.txt` in the scripts folder adds
  mappings, and `input.pads()` lists them. In C++, `Simulation::input()` is the same,
  and tests hand it keys and buttons with `key`, `mouse`, `pad_button` and `pad_axis`.
- Sonde: an `input` object, with a row for each action, the pads connected, and
  methods `press(action, ticks)` and `push(action, value, ticks)` that hold an action
  as a gamepad would.
- The roguelike plays with a gamepad: the left stick or the d-pad walks, south jumps,
  west swings, the right trigger throws, north uses, east picks up, the shoulders choose
  a slot, and the right stick aims.
- Sound ([design 0044](docs/design/0044-sound.md)): what the player hears, mixed by
  SDL3_mixer. The global `sound` plays effects with `sound.play(name, opts)`, from a
  file `sounds/NAME.ogg` or `.wav`, or a definition `sounds/NAME.lua` that picks among
  files, varies the pitch and limits how many play at once. A sound played at `x` and
  `y` is panned across the listener and fades out with distance; `sound.listener(x,
  y)` sets the listener, the camera's centre otherwise. `sound.music(name, { fade = s
  })` crossfades to a piece from `music/`. Every sound plays on a bus, `master`,
  `music`, `effects` or one the game makes, and `sound.bus(name, fields, seconds,
  ease)` eases its `gain` and `low_pass` cutoff. Asks are carried out once a frame; a
  paused loop pauses all but the music. With no audio device, the game runs silent.
  In C++, `Simulation::sound()` is the same, mixed into memory for tests. `mote::eased`
  is public, the curve the camera and the buses ease by.
- Sonde: a `sound` object, with each bus's `gain`, `low_pass` and `peak`, the music,
  and a row for each sound playing; and methods `play`, `stop` and `music`.
- The roguelike has sounds and music, made by `tools/make_sounds.py`: footsteps on its
  figures' walks (a `step` event), the sword's swing, bites, breaking bottles and
  blasts, a dungeon piece, and a combat piece while a monster is after the player.
  Under water, its effects are muffled.
- Animated characters ([design 0043](docs/design/0043-animated-characters.md)): a
  character's `figure`, defined with `world.define_figure(name, def)` or from the files
  `figures/NAME.lua` with `world.load_figures()`, gives it frames drawn as rows with a legend
  of solid materials. Before each stamp its cells are replaced by its frame's, mirrored
  when it faces left; its capsule, its mass and how it moves don't change. The engine
  plays `stand`, `walk`, `jump`, `fall` and `swim` by its state, a walk timed by the
  distance walked (`stride`), and `world.animate(id, name)` plays the game's own, `once`
  or looping. A frame's `event`, and a `once` animation's end, call the new hook
  `on_animation(e)`. `world.face(id, dir)` turns a character, and `world.character`
  gains `facing`, `animation` and `frame`. A save keeps each character's animation.
- Sonde: `characters`' rows gain `animation`, `frame` and `facing`, and `world_debug`
  gains `animate(id, name)`.
- The roguelike's player, rat, goblin, acid slime and people have figures, in
  `examples/roguelike/scripts/figures/`, with five new materials to draw them in: cloth,
  leather, eye, goblin skin and fur. The player's sword cuts from its swing's "hit"
  frame, and a monster plays its attack as it bites. The showcase's Bodies bay has a
  walker on a ledge, with a lamp under it.

- A back layer ([design 0042](docs/design/0042-a-background-layer.md)): a second grid of
  materials behind the cells, painted by the game with `world.paint_back(x0, y0, x1, y1,
  material)` and `world.paint_back_circle`, and read with `world.back_at`. Where the cell
  in front is air, it is drawn in its material's colours and pattern, times
  `world.set_back_shade` (0.55 unless set), lit by the light in front of it. Its
  materials change only by those calls, but coatings grow on it where the front is air,
  cross between a wall's face and the back wall beside it, and react with the cell in
  front: fire there burns its moss. `world.coat_back` and `world.back_coating` set and
  read them. A save keeps it; `world.clear()` empties it. A world never painted keeps no
  back layer.
- Backdrops: up to four pictures behind the back layer, far to near, set with
  `world.set_backdrops` and read with `world.backdrops()`. Each is a PNG in the scripts
  folder, placed and scrolled as in Godot's `Parallax2D`: `scroll`, `at`, `texel`,
  `repeat_x`, `repeat_y`, `area` and `tint`. They show where the front and the back are
  both air, lit by the ambient light times their tint, and under sight and memory as the
  air in front of them. The pictures are read again after a reload; one that doesn't
  load is drawn as nothing, logged once and named in Sonde.
- Sonde: `world_debug`'s `back_at(x, y)` (as `"brick, moss 3"`), `paint_back` and
  `coat_back`, and a `backdrops` object, a row for each backdrop with its picture's size
  or why it didn't load.
- The Mote panel's "Hide what's behind" checkbox hides the back layer and the backdrops.
- `tools/make_backdrops.py`, which makes the showcase's backdrop pictures.
- An effects editor ([design 0041](docs/design/0041-an-effects-editor.md)), opened by the
  Mote panel's Effects... button: the effects defined, an outline of the selected one's
  parts, with a projectile's trail and the effects it plays, and the fields of the part
  selected. An edit is used at once, by effects in flight too; a value the world refuses
  is shown, and the last good one kept. Pick a spot and a direction by dragging in the
  world, Play there, once or again every so many ticks; add, copy, remove and reorder
  parts; make a new effect; undo and redo, 100 edits deep for each effect. Save writes
  `effects/NAME.lua` in the scripts folder, asking before it replaces a file written by
  hand, and Revert reads it again.
- `world.load_effects()`: defines each `effects/NAME.lua` of the scripts folder as the
  effect NAME, reading the files again each call, and returns the names.
- `mote::effect_source(world, name)`, the Lua file for an effect's definition, with only
  what isn't a default, and `mote::effect_source_mark`, its first line.
- `operator==` on `EffectDef`, each of its parts, and `Colour`.
- Sonde's `effects` object: `source(name)`, the file the editor would write, and
  `save(name)`, which writes it.
- Effects ([design 0040](docs/design/0040-effects.md)): spells, explosions and the like,
  as data the world runs each tick. An effect is a Lua table of parts, best kept in a
  file of its own: `explode`, which carves along rays against each material's hardness,
  so a harder wall shelters what is behind it, throws part of what it carves as cells in
  flight, leaves part as another material, and pushes bodies away; `carve`, `spawn`,
  `emit`, `light`, `push`; `projectile`, a point that flies with gravity, drag, bounces
  and a lifetime, with a trail of parts along its path and effects played where it hits
  and ends; `effect`, which plays others, fanned round its direction; and `signal`. Each
  part may wait, repeat, or run by chance. `world.define_effect`, `world.play`,
  `world.stop_effect` and `world.effect` in Lua, and `World::define_effect`,
  `World::play` and the rest in C++. The `on_effect(e)` hook hears a projectile's hits,
  the signals and the ends, after `on_trigger`. Effects in flight are kept by a reload
  and a saved world, and ended by a clear; the definitions stay.
- `MaterialDef::hardness` (design 0040, D4): how much of an explosion's strength a cell
  of it uses up. Sand 2, embers and wood 5, stone 20 in the standard materials.
- Sonde's `effects` object: the effects defined, a row for each in flight, and a `play`
  method.
- The roguelike's scroll of fire bolts, which fires a bolt toward the pointer that blasts
  where it hits and hurts a creature it hits, and hardness for its materials.
- The showcase's Effects bay, in a third storey: a bolt at a stone wall with wood behind
  it, a shell that breaks into bomblets, and a blast in sand, in turn.
- Trigger volumes ([design 0039](docs/design/0039-trigger-volumes.md)): areas, rectangles
  or circles of cells, that report the bodies and characters that enter and leave them,
  by their cells and a category mask, and a material that fills them or drains from them,
  by a count. `World::add_trigger`, `move_trigger`, `remove_trigger`, `trigger`,
  `for_each_trigger` and `trigger_events`; in Lua, `world.add_trigger`,
  `world.move_trigger`, `world.remove_trigger`, `world.trigger` and the hook
  `on_trigger(e)`, after `on_hit` and before `on_tick`. Triggers belong to the world: a
  reload, a saved world and `World::clear` treat them as they treat bodies. Sonde has a
  `triggers` object, `sim_stats` counts `trigger_events` and turns on `show_triggers`,
  and the engine's panel has "Show the triggers".
- `MaterialDef::ageing`: the chance each tick that a cell's lifetime counts down, above 0
  and at most 1 (1 if not set), so a material can live longer than the 255 ticks its
  lifetime counts ([design 0037](docs/design/0037-steam-and-smoke-in-a-room.md), D2).
- Lua's `world.count(material)`: with the material alone, `world.count` counts its cells
  in the whole world, as C++'s `World::count(MaterialId)` does. With four arguments it
  still counts within a circle.
- `burning oil`, a standard material: oil that has caught, which floats on oil and burns
  at its surface, giving off flames ([design
  0035](docs/design/0035-fire-water-oil-and-steam.md), D3). The showcase's Burning bay
  has a trough of it, lit and filled again every twenty seconds.
- The engine library, `mote::engine`, and the first example, `mote-sandbox` ([design
  0002](docs/design/0002-layout-build-and-dependencies.md)).
- The build: CMake presets (`dev`, `ci`, `release`), dependencies from vcpkg pinned by
  its baseline, `mise run bootstrap` to get vcpkg, and Catch2 unit tests.
- Sonde, optional (`MOTE_WITH_SONDE`, on in the `dev` preset), and the `MOTE_MARK`
  timing marks.
- The pixel grid ([design 0003](docs/design/0003-the-pixel-grid.md)): `mote::World`, a
  grid of cells in 64×64 chunks that sleep when settled, stepped deterministically at
  60 ticks a second; `mote::Materials`, a table of materials and the reactions between
  them, and `standard_materials()`: sand, water, oil, stone, wood, acid, fire, embers,
  smoke and steam.
- `mote::run()` and `mote::Game`: the engine owns the loop, with pause and single step,
  and draws the world as a texture.
- The material sandbox: paint and carve the materials with the mouse.
- Sonde objects `sim_stats` and `world_debug`, and marks on each tick.
- CI on Linux and macOS.
- Rigid bodies made of cells ([design 0005](docs/design/0005-rigid-bodies.md)), with Box2D
  3.2: `World::spawn_body`, `spawn_box` and `spawn_ball`, `body`, `body_at`,
  `push_body` and `for_each_body`. Bodies fall, tumble, float or sink, push sand and
  water aside with a splash, burn and dissolve, and break in two when cut. Cells they
  push aside fly as particles and land back in the grid.
- The sandbox's Box, Ball and Push tools, and a wireframe of the bodies' shapes and the
  terrain's chains in the engine's panel.
- Sonde: `pixel_bodies`, a table of the bodies; `world_debug`'s `spawn_box`,
  `spawn_ball` and `push_body`; body, shape and particle counts in `sim_stats`, and its
  overlays writable; marks `tick.lift_done`, `tick.box2d_done` and `tick.stamp_done`.

- Lua scripting ([design 0006](docs/design/0006-scripting.md)), with LuaJIT and sol2:
  `RunConfig::scripts` names a folder whose `main.lua` the engine runs. Scripts define
  `on_start`, `on_tick`, `on_event` and `on_reload`. They change the world through a
  `world` table with materials by name, and get only the libraries that stay inside the
  game. `math.random` follows the world's seed, and `sorted_pairs` iterates in order.
  F5 and the panel reload the scripts, and errors are reported without stopping the game.
- Sonde: the object `lua`, with `reload` and `run(code)`; script errors and `print` in
  Sonde's log; the mark `tick.scripts_done`.
- The sandbox's script: R rains sand, B drops a cart; `--scripts DIR`.

- Sonde's input tools reach the game (`input_click`, `input_drag`, `input_keys` and
  the others) through two surfaces: `world`, in cells, and `window`, in points ([design
  0007](docs/design/0007-input-from-sonde.md)). Builds with Sonde need Sonde 1.27 or
  later.

- Characters ([design 0008](docs/design/0008-the-player.md)): bodies that don't turn,
  walk up slopes and low steps, jump, float or sink by density, and swim up, moved by
  Box2D's dynamic mover. `World::spawn_character`, `steer`, `character` and
  `for_each_character`, and in Lua `world.spawn_character`, `world.steer` and
  `world.character`. `BodyState::character` marks their bodies.
- `mote::Simulation`: a world and its scripts, stepped without a window, for a game's
  tests and tools. `run()` uses one.
- Sonde: the table `characters`, and a `character` column in `pixel_bodies`.
- The example roguelike, `mote-roguelike`: a first level of slopes, steps, sand, water,
  a wall, a crate and oil, and a player who walks, jumps and swims, with its tests.
- The player's tools ([design 0009](docs/design/0009-stains-weapons-and-potions.md)):
  - `CharacterState::touching`: the cells beside a character, counted by material.
  - Impacts: `World::watch_hits` and `hits()`, from Box2D's hit events, and the Lua
    hook `on_hit(e)`.
  - `World::shatter_body`, which breaks a body into flying cells, and `remove_body`.
  - `World::bodies_in`, the bodies in a circle, and `cut_circle`, which cuts bodies
    but spares the terrain and characters.
  - In Lua, those as `world.watch_hits`, `shatter_body`, `remove_body`, `bodies_in` and
    `cut_circle`, and `touching` in `world.character()`'s table.
  - A `ui` table (`window`, `text`, `bar`, `button`) for a game's HUD, drawn in the
    hook `on_ui()`, and `Simulation::ui()`, which calls it.
  - Sonde: a `touching` column in `characters`, and `hits` in `sim_stats`.
- The roguelike: stains (wet, oiled, burning, acid, poisoned) and health, a sword that
  cuts and pushes, potions of water, oil, acid and poison to drink or throw, a HUD, a
  door to cut through and a brazier, and the materials glass and poison gas.
- State that survives a reload ([design 0010](docs/design/0010-state-that-survives-a-reload.md)):
  the global table `keep`, copied into the new Lua state before `main.lua` runs. It
  holds plain data; a function or a coroutine in it fails the reload, with its path.
- `world.clear()` in Lua: air everywhere, with no bodies, characters or particles.
- The roguelike's dungeon ([design 0011](docs/design/0011-the-dungeon-floor.md)): below
  the first level, floors of 4 × 4 rooms joined by a path, as in Spelunky, made from
  the world's seed and the depth, with doors, fountains of a liquid chosen for the
  floor, and stairs down. Every floor's stairs can be reached, from everywhere the
  player can get to.
- The roguelike's items ([design 0012](docs/design/0012-items-and-identification.md)):
  potions and scrolls lie on the floors as bodies, which break, burn and are cut; a pack
  of nine, with G to pick up, E to use and Q to throw; random appearances each run, until
  a kind's effect is seen; scrolls of fire, teleportation and identify; and the material
  paper. The endless potions are gone: the player starts with one labelled potion of each
  kind.
- The roguelike's monsters ([design 0013](docs/design/0013-monsters.md)): rats, goblins
  and acid slimes at the floors' marks, each a character with a small mind of plain
  data, kept across a reload. They see the player, come after them and bite; the sword,
  fire, acid and poison hurt them, through the same stains as the player; they break
  into their cells when they die, and a slime spills its acid. The material slime.
- `World::cast` and Lua's `world.cast(x0, y0, x1, y1)`: the first solid cell on a line,
  the terrain's or a body's, for sight (design 0013, D3).
- `.sonde/config.json` names both programs: `sonde start --app roguelike` runs the
  roguelike beside the sandbox. The `dev` build needs Sonde 1.28.
- Diving ([design 0014](docs/design/0014-polish-diving-drains-and-sight.md)): a fourth
  argument to `World::steer` and `world.steer`, `dive`, a stroke down in liquid. In the
  roguelike, Down or S dives, away from the stairs, and monsters dive after the player.
- Body categories and a cast's filter (design 0014): `mote::category`,
  `World::set_category` and `world.set_category`, `category` in `BodyState` and
  `world.body`; `mote::CastFilter`, and a fifth argument to `world.cast`, a table of
  `mask` and `through`.
- The roguelike's drains (design 0014): the material drain, which water, oil and acid
  beside it drain into, as the tile `_` in the floors of the rooms with fountains. Each
  fountain gives at most 1,200 cells, kept across a reload. Monsters stop at a drop
  deeper than they could climb back up, unless the player is below.
- Saving the world and loading it again ([design
  0016](docs/design/0016-the-game-loop.md), D2): `World::save` returns a
  `World::Saved`, the grid, the bodies with their ids and the particles in flight, and
  `World::load` puts it back. In Lua, `world.save(name)`, `world.load(name)` and
  `world.forget(name)`, whose saves a reload keeps. Sonde's `world_debug` lists them,
  with their sizes, as `saved`.
- The roguelike's game loop (design 0016): an amulet on floor 5, carried back up to the
  first level, wins the run. The floors the player leaves are kept as they were, and
  stand still until they come back. Each floor's start has an archway up, which Up or W
  climbs. Each run, after a death or a win, is a new dungeon; the first run of a seed is
  the dungeon it always was. The material gold.
- Minds for the roguelike's creatures ([design
  0017](docs/design/0017-minds-goals-and-plans.md)): `mind.lua`, goals chosen by
  relevance, an A* planner over named facts, and actions that run as small hierarchical
  state machines, all plain data in `keep`. Goblins pick up what lies about, the amulet
  included, throw potions at the player, and drop what they carry when they die. M
  shows each monster's goal, plan and state.
- People in the roguelike ([design 0018](docs/design/0018-people-in-the-dungeon.md)): a
  lost adventurer on some floors, who follows the player once asked and fights beside
  them, and shops on some floors, whose shopkeeper quotes, bills, buys, blocks the door
  while the player owes, and turns on a thief. T talks to the person nearest. Gold
  coins: a purse of 50 to start, carried by goblins and people, dropped when they die.
  Prices go by an item's kind, so a price says something about an unknown item.
  Creatures are on sides and keep grudges against whoever struck them or threw a bottle
  at them. Followers near the player take the stairs with them.

- The GPU renderer and the camera ([design
  0019](docs/design/0019-the-gpu-renderer-and-the-camera.md)). The world is drawn with
  SDL3's GPU API, on Metal on macOS and Vulkan on Linux, from shaders written in GLSL
  and compiled when building. An image of the visible cells, at a pixel a cell, is
  scaled to the window with sharp bilinear filtering, so cells stay crisp at any scale
  and the view moves by fractions of a cell.
- `mote::Camera`, from `Simulation::camera()`, and the Lua `camera` table: zoom by a
  scale or by a reference size; following a body or a point with an offset, a lead, a
  dead zone, smoothing by a half-life, and limits; queued pans, zooms and holds; trauma
  shake, sway, fades and flashes.
- Sonde: `window_screenshot` of the `window` and `world` surfaces, and of the
  renderer's cell image, `render.cells`; the objects `camera` and `renderer`.
- `World::colour` of a rectangle of the world.
- `mote-gpu-tests`, the renderer's tests on a GPU device with no window; in CI, on Mesa's
  lavapipe.
- The roguelike's camera follows the player at 8 pixels a cell (on a Retina screen),
  looking a little ahead; a new floor comes up out of black, and the scroll of fire
  shakes the view.

- Light, sight and memory ([design 0020](docs/design/0020-light-sight-and-memory.md)),
  computed in the tick, after the bodies are stamped: an ambient light; lights
  (`World::add_light`, `move_light`, `set_light`, `remove_light`), each at a point or
  riding a body, that reach what a field of view from them reaches and fall off to
  their radius; and materials that glow, with a `glow` colour that may be brighter
  than 1, a `clarity` that says how much light passes them, and a `flicker` that varies
  a glow, or a light, smoothly and deterministically. Fire and embers glow and flicker;
  water, oil, smoke and steam let some light through. `World::light_at` gives a cell's
  light and where it comes from.
- `World::sees`: whether one cell sees another, the same both ways, stopped by what is
  opaque, and only if the far cell is lit or within a darkvision.
- `mote::Sight`, from `World::sight()`: the player's sight. It follows a body, sees its
  field of view where lit or within its darkvision, and extra viewpoints, and
  remembers the cells it has seen as they were. Remembered cells are drawn dimmed and
  grey, and unknown ones black; the memory is saved with the world.
  `World::remember_all` remembers everything.
- The renderer's light image, at a pixel a cell in half floats, multiplied in the
  composite, and Sonde's `render.light` surface of it.
- Lua: `world.add_light`, `move_light`, `remove_light`, `light_at`, `set_ambient`,
  `ambient` and `sees`; and the `sight` table: `follow`, `darkvision`, `range`,
  `eye_x` and `eye_y`, `viewpoint{}`, `seen`, `remembered`, `forget`, `reveal`.
- Sonde: the objects `light` (the ambient light, writable; the counts and time;
  `light_at(x, y)`) and `sight` (its settings and counts; `reveal()` and `forget()`),
  and `light_ms` in `sim_stats`. The mark `tick.light_done`.
- The roguelike's floors below the first level are dark. The player sees what is lit,
  and 12 cells in the dark. Torches lie about, are sold in shops, and light the way,
  carried or thrown; a potion of darkvision widens the darkvision for a minute; a
  scroll of magic mapping shows the whole floor, and one of clairvoyance the way down
  for a few seconds. Shops are lit. Goblins see far in the dark, rats less, and people
  hardly at all.
- Firelight and the edges of sight ([design
  0021](docs/design/0021-firelight-and-the-edges-of-sight.md)): `MaterialDef::haze`, how
  much of the light on a cell it gives back to the eye, so the air round a fire glows;
  `Sight::wall_clarity`, how deep the eye sees into a wall by the light on its face;
  `Sight::outside`, to draw what is out of view as it is now, dimmed (`Outside::dimmed`),
  rather than as remembered; and `Sight::visibility(x, y)`, how well a cell was seen.
  Lua's `sight.wall_clarity` and `sight.outside`, and both in Sonde's `sight` object.
- How gases rise ([design 0022](docs/design/0022-how-gases-rise.md)): `MaterialDef::rise`,
  a gas's chance a tick to rise, by default from how much lighter than air it is, and
  `MaterialDef::drift`, how much a breeze of smooth noise sways it as it rises. Fire,
  smoke and steam set their own.
- How materials look ([design 0023](docs/design/0023-how-materials-look.md)):
  `MaterialDef::pattern`, rows of colour indices anchored to the world where a cell is
  made, which the cell keeps as it moves; `MaterialDef::rim`, a tint along exposed faces
  by side and depth; and `heights`, `relief` and `bevel`, which shade a cell's light by
  its normal and the light's direction. `World::shown` gives that shading, a byte a
  cell, if asked, and Sonde captures it as `render.relief`.
- The roguelike's `brick`, for the dungeon's built walls.
- Coatings ([design 0024](docs/design/0024-coatings.md)): `Materials::add_coating` and
  `CoatingReaction`, a thin layer on a cell, kept in its spare flags, that grows over
  faces open to the air on a few random picks a tick from each chunk with one, even a
  sleeping chunk; reacts with its neighbours; goes with its cell; and is drawn patchy
  over its colour, and may glow. `World::coat`, `coat_rect`, `coating_at` and
  `set_coating_picks`; in Lua, `world.coat`, `world.coat_rect` and `world.coating`; in
  Sonde, `world_debug`'s `coating_at` and `coat`, and `sim_stats`' `coatings_picked` and
  `coatings_grown`.
- The roguelike's moss, near water, which burns by smouldering and giving off flames,
  and glowcaps, below the first floor, which glow faintly.
- The roguelike's `coals`: they glow, never burn away, and give off fire into the air
  above them, and now and then a `spark`, which glows, wanders up and dies out. The
  first level's brazier holds a bed of them in its top.
- Visual particles and wind ([design 0025](docs/design/0025-visual-particles-and-wind.md)):
  specks a cell in size that are only looked at, never saved and read by nothing in the
  simulation. `Materials::add_particle` and `ParticleDef` (colours, life, gravity, drag,
  how much the wind carries it, glow and flicker, and whether it stops, bounces or
  vanishes at a cell); `MaterialDef::emits`, picked at random among the cells in view,
  and `MaterialDef::heat`. `World::emit`, `emit_rect`, `emit_circle`, `emit_stencil`,
  `emit_from`, `specks`, `set_speck_cap`, `set_emit_picks`, `set_view`, `wind_at` and
  `push_wind`, and the same in Lua. The wind is a coarse grid round the view that the
  breeze sets going, walls stop and heat lifts. A speck shows where its cell is seen, and
  a glowing one wherever the eye's view reaches; its glow lights the picture only.
  `Sight::reached`. In Sonde, `sim_stats`' `specks`, `specks_emitted` and
  `specks_dropped`, `world_debug`'s `wind_at` and `emit`, and the `render.wind` surface.
- The standard `spark` particle: fire and embers throw sparks and lift the wind. In the
  roguelike, the brazier's coals throw them, dust motes drift off brick into the light,
  wet ceilings drip, and a broken bottle throws glass.
- Post-processing ([design 0026](docs/design/0026-post-processing.md)): what gives off
  light, and is seen, glows, a halo a few cells wide and a faint haze beyond, at any
  zoom; the brightest light is toned towards white, by Khronos PBR Neutral; and the
  camera's look grades the picture: `exposure`, `glow`, `saturation`, `contrast`, `tint`,
  a `vignette`, and how `memory` is drawn, eased by `Camera::look` and `camera:look` in
  Lua. The air over heat shimmers, by whole cells. `World::shown` gives what each cell
  gives off and the shimmer's offsets. Sonde's `renderer` object shows the look and sets
  it, and the surfaces `render.scene` and `render.glow` show the picture before its last
  pass and its glow. In the roguelike, each floor down is darker and colder, and
  remembered in blue-grey, and the potion of darkvision brightens the picture in green.
- The showcase ([design 0032](docs/design/0032-a-showcase-scene.md)): `mote-sandbox
  --scene showcase`, eight bays in two storeys that each show one thing the engine does,
  each framed by a key, built by a Lua script in `examples/sandbox/showcase/`. A second
  Sonde app, `showcase`, starts it paused.
- `RunConfig::paused` starts the loop paused, and the sandbox's `--paused` sets it; the
  Sonde object `sim_stats` has a method `step {ticks}`, which runs that many ticks in one
  call. A fresh run started paused and stepped to a tick draws the same shot each time.

- `MaterialDef::friction`: the chance a tick that a powder which could slide holds
  instead, 0 by default and 0.1 for the standard sand; a column of Sonde's material
  table ([design 0034](docs/design/0034-falling-and-spreading.md), D4).

### Changed

- A script's `math` is the same on every platform ([design
  0070](docs/design/0070-maths-the-same-on-every-platform.md)). `math.sin`, `cos`,
  `tan`, `atan`, `atan2`, `exp`, `log` and `pow`, and `^`, are correctly rounded;
  `math.atan` takes an `x`, and `math.log` a base. `math.asin`, `acos`, `log10`, `sinh`,
  `cosh` and `tanh` are gone, and raise an error that says why.
- `world_debug`'s `clear_to(chunks_x, chunks_y)` is now `clear(chunks_x, chunks_y)`, an
  overload of `clear()`, as Sonde 1.32 tells them apart; `clear_to` is gone. Sonde's
  server instructions for Mote's games are shorter: the objects describe themselves
  ([design 0065](docs/design/0065-adopting-sonde-1-32.md)).
- Mote needs Sonde 1.32.0 in the `dev` preset. `tools/sonde/watch.js` reads a method's
  value from `object_invoke`'s `value` rather than from its text, and the developing
  guide shows `window_screenshot` of a region and `object_invoke`'s `"timed": true`.
- Sonde's `lua.reload` answers `{ ok, error }` rather than failing the call when the
  scripts don't load ([design 0064](docs/design/0064-small-additions-to-the-scripting-api.md)).
- The light is worked out only where the sight could see it: a tick leaves out a glowing
  cell or a light that can't reach the cells within the sight's range of its eye, or a
  viewpoint's radius, and a cell beyond them has the ambient light, for
  `world.light_at` and `world.sees` alike. Inside, the light is the same, cell for cell;
  with the sight off, everything is lit as before ([design
  0063](docs/design/0063-light-where-it-can-be-seen.md)). `World::light_skipped()`, and
  `light_skipped` on Sonde's `sim_stats` and `light` objects, count what was left out.
  In the roguelike's temple, the light took 0.97 ms a tick at its foot and 1.05 at its
  shrine in the optimised build, against 2.77 and 2.54 before.

- `world.clear(chunks_x, chunks_y)`, and `World::clear(int, int)`, clear the backdrops
  too: a new place starts with none, while `world.clear()`, a new level of the same
  place, keeps them ([design 0062](docs/design/0062-small-fixes-to-the-scripting-api.md),
  D2). The roguelike no longer calls `world.set_backdrops({})` after making a place.

- The `dev` preset fetches Sonde and builds it with Mote ([design
  0060](docs/design/0060-getting-sonde.md)): the release `src/CMakeLists.txt` pins
  (1.31.0), as GitHub's archive of its tag, checked by its SHA-256. It builds what Mote
  uses, the `sonde` command with `sonde run` included, into `build/dev/sonde`, and
  `mise.toml` puts `build/dev` on `PATH`. Sonde no longer needs installing by hand, nor
  `CMAKE_PREFIX_PATH`; Qt 6.8 or later still comes from the system. An install of the
  same version named on `CMAKE_PREFIX_PATH` is used in place of the release, for work on
  Sonde itself.
- A body or character isn't made inside terrain ([design
  0056](docs/design/0056-bodies-made-inside-terrain.md)). If any of its cells would be on
  solid or powder terrain, or outside the world, `spawn_body`, `spawn_box`, `spawn_ball`
  and `spawn_character` make it at the nearest place within 32 cells where none is, up
  first among places as near; with none, they make nothing and return none (0 in Lua).
  Before, it sank into the rock out of sight, and the grid's queries didn't find it. The
  roguelike clears a door's frame of the rough stone's bumps before making the door, and
  its creatures, its chief and the player's followers are skipped where there is no room.

- Mote needs Sonde 1.31.0 in the `dev` preset. Sonde's `input_gamepad` plugs a gamepad
  into the `window` surface, as a virtual gamepad of SDL's own, so an agent can drive
  the actions' gamepad bindings ([design 0045](docs/design/0045-input-as-actions.md)).
  While it is plugged in, the game hears gamepads with its window in the background.
- The roguelike no longer saves its run with `saves.write("run")`, nor keeps its floors
  with `world.save`: its world's folder keeps them (design 0049). R, once an adventurer
  is dead or has won, shows the camps for the next, in the same world.
- A save, or a world saved by name, of another size than the game's world is read, and
  gives the world its size, where it was refused. `saves.list(folder)` lists a folder,
  with each entry's kind and size, and `saves.remove(name)` removes a world's file, a
  data file or a folder too.
- The roguelike reads actions, not key events: its keys are as they were, and M,
  which shows the minds, is still a key in `on_event`.
- Mote needs Sonde 1.30.2 in the `dev` preset. Sonde's `input_text` now reaches the
  game, as SDL text events, so an agent can type into the effects editor's name field
  ([design 0007](docs/design/0007-input-from-sonde.md), D4); and Dear ImGui is given
  Sonde's pointer each frame, so its SDL3 backend doesn't put the real cursor in its
  place while the real mouse is outside the window.
- Mote needs SDL3_mixer, from vcpkg, built with its own WAV and Ogg Vorbis decoders.

- `world.load_effects()`'s error for a file whose name isn't one now says "a name is
  letters, digits and _", as `world.load_figures()`'s does.
- The roguelike paints brick behind its dungeon floors, wood behind a shop, and stone
  behind its first level; its moss and glowcaps grow onto those walls. The showcase has a
  sky and far mountains behind its top storey, a far cave wall behind the two below, and
  a wooden back wall in its Light bay.
- The roguelike and the showcase define their effects with `world.load_effects()`. The
  showcase's effects moved from `bays.lua` to files of their own, in
  `examples/sandbox/showcase/effects/`.
- The roguelike's scroll of fire is an effect: flames thrown out all round the reader,
  each leaving fire, in place of a ring of fire made at once.
- The showcase's world is 9 chunks high, not 6, for its third storey.
- The roguelike's stairs down and way up are trigger volumes, made with their floor and
  kept with it, in place of its own test of where the player stands.
- Steam and smoke in a room ([design
  0037](docs/design/0037-steam-and-smoke-in-a-room.md)):
  - A gas spreads sideways only when it has no room above, as a liquid flows only when it
    can't fall, so steam and smoke spread under a ceiling as a layer rather than heaping
    in a drift, and a puff still keeps together in open air (D1). Steam and smoke spread
    4 (from 0). The roguelike's poison cloud, which spread 2 in open air, now does so
    only under a ceiling.
  - Steam lives about 15 seconds (from 3 to 4) before it rains back down as water, and
    smoke about 8 (from 2 to 3), by an `ageing` of 0.25 and 0.4 (D2, D3).
  - Fire becomes air, not smoke. Embers and burning oil give off smoke into the air
    beside them, at 0.03 a tick, so a fire's smoke is as much as what burns; a brazier's
    flames no longer fill a room with it. The roguelike's coals give off a wisp, at 0.002
    (D4).
  - Smoke is a lighter grey, `rgb(84, 84, 86)` and its neighbours, from `rgb(40, 40, 40)`,
    so it shows against dark air (D5).
  - A cloud churns: each of its gas cells carries a value from smooth noise where it was
    made, in its `vx`, and its covering in `World::shown`'s cloud image pulses by it, from
    0.15 to 1.85 times, so the cloud's density changes in patches that move with the gas
    (D6).
- Steam and smoke are drawn as clouds, not specks ([design
  0036](docs/design/0036-gases-drawn-as-clouds.md)). A gas with a `covering` is drawn as
  air in the cell image; its covering is blurred on the GPU over the 5 × 5 cells round
  each, and drawn as a cloud with a soft edge where enough of them are gas, over air, gas
  and bodies but not the terrain, a powder or a liquid. A lone cell gives no cloud.
  `World::shown` gains a `cloud` span for it, and gases are no longer in its `medium`.
  Sonde shows the blurred clouds as `render.cloud`. Smoke covers by 0.6 (from 0.35) and
  steam by 0.5 (from 0.25), since a cloud is now as strong as its covering only where it
  is whole. The renderer's cell image takes three cells round the view, not one.
- Wood burns slower: it catches from embers at 0.008 a tick (from 0.02), and embers live
  150 to 250 ticks (from 90 to 180), so a block of 40 by 40 lasts about 40 seconds, not
  16 ([design 0035](docs/design/0035-fire-water-oil-and-steam.md), D4).
- Steam and smoke don't spread sideways (from 2), and steam rises at 0.9 (from 0.6), so a
  puff keeps together rather than fluttering apart (D5).
- The standard liquids spread three times as far a tick: water 15, oil 9, acid 12
  ([design 0034](docs/design/0034-falling-and-spreading.md), D3).
- Liquids and gases are drawn as a medium ([design
  0031](docs/design/0031-liquids-and-gases-drawn-as-a-medium.md)): `MaterialDef::covering`,
  from 0 to 1, draws a translucent layer of the material's mean colour, smoothed, over its
  own cells and over the cells of a body inside it, so a box or a character in water
  looks in it rather than cut out of it. A body's cell is inside where the medium is on
  both sides of it along its row, or on one side with a solid on the other; the covering
  there is lit as the medium beside it. A liquid's top is drawn brighter. Water covers by
  0.45, oil 0.7, smoke 0.35 and steam 0.25. `World::shown` gives the image, and Sonde's
  `render.medium` shows it.
- The engine's sources are in eight directories by subsystem: `src/world/`, `bodies/`,
  `light/`, `render/`, `scripting/`, `loop/`, `introspection/` and `base/` ([design
  0030](docs/design/0030-a-structure-for-the-source-files.md)). A check keeps the
  simulation (`world/`, `bodies/`, `light/`, `base/`) from including the renderer, Lua,
  the loop or Sonde's objects. Includes inside `src/` name the directory. Nothing
  changes for a game: the public headers stay in `include/mote/`.
- CI no longer cancels a run on `main` when another merge follows it, which left the
  earlier merge marked cancelled; only a pull request's runs are cancelled by a newer
  push.
- CI and the git hooks are faster ([design 0029](docs/design/0029-faster-ci.md)). The
  `ci` preset builds at `-O1`, keeping Debug's assertions, so the unit tests take about
  7 s on a Mac instead of about 55. clang-tidy skips a file it found clean whose input
  hasn't changed (`tools/tidy_cache.py`, from Sonde), and CI compiles through ccache. A
  branch that changes only documentation skips the build, the tests and clang-tidy, in
  the hook and in CI (`check.py changes`). The hosted macOS job runs every Monday and by
  hand, not after each merge, where it often found no runner and failed `main`'s check.
  `.github/` now counts as code.
- Liquids come to rest ([design 0028](docs/design/0028-liquids-that-settle.md)): a liquid
  cell that lands on a liquid is restless for 120 sideways moves, which it spends going
  the way it last went; then it moves only towards a place where it can fall, looked for
  up to 64 cells along its own liquid. A pool levels and sleeps, a drop rests where it
  lands, and a part-filled surface no longer flips every tick. A level pool's tops are
  within 2 of each other, not 1.
- A loaded body's centre is within a rounding step of the saved one, as Box2D gives it
  back; the save test no longer asks for it exactly (design 0016, implementation notes).
- Fire is drawn as one body, not as cells ([design
  0027](docs/design/0027-fire-that-holds-together.md)): `MaterialDef::flame` gives a
  flame's colours by its age, above 1 when young, and the renderer keeps the flames'
  image from frame to frame, fading, draws it smoothly over the cells it covers, and
  glows round it. `World::shown` gives the image, and Sonde's `render.flames` shows it.
  A flame lights the world by its age; the standard fire is brighter, pale yellow when
  young and red when old, and smoke is a dark, neutral grey. `WorldRenderer::render`
  takes the frame's time.
- A glowing speck is drawn as its own colour, not lit by the light where it is, and a
  speck a material emits starts with the rise of the gas round it, so a spark leaves a
  flame as fast as it rises (design 0027).
- The composite draws into an image of its own, the window's size, in half floats, and
  passes follow it (design 0026, D1): `Window::end_frame` takes a step for them. The
  tone curve is Khronos PBR Neutral, after the glow, in place of design 0021's; the edge
  of what is seen is filtered at the screen's resolution, smooth at any zoom.
- Metal shaders keep their textures' bindings (`--msl-decoration-binding`): SPIRV-Cross
  numbered them in the order the shader first used them.

- Stone is rough, lighter along its top and darker underneath (design 0023). The
  roguelike's dungeon walls are brick rather than stone.
- Fire, smoke and steam no longer rise in bands. A gas rises with a chance a tick and
  sways as it goes, and gases are updated top row first, after the rest bottom row
  first, so a mass of gas rises together rather than peeling into stripes ([design
  0022](docs/design/0022-how-gases-rise.md)). Fire is a smaller, denser flame: it lives
  16 to 32 ticks rather than 30 to 60, and doesn't spread sideways. The roguelike's
  `level.tick` is gone: its brazier's coals keep the fire going.
- The roguelike's `spark` is a visual particle, the engine's, rather than a material: it
  no longer wakes its chunk or lights the world for play (design 0025).

- The roguelike's creatures, monsters and people, share `creatures.lua`; `monsters.lua`
  keeps the monsters' kinds. `game.monsters` is now `game.creatures`, each with a
  `side`. A mind's facts are about the foe it picks (`sees_foe`, `near_foe`), not the
  player. Sight passes characters, stopping only at terrain and bodies, and a creature
  jumps over a character in its way.

- The roguelike's monsters think with the minds of design 0017. A monster's `state` is
  "asleep" or "awake"; awake, its `goal`, `plan` and `path` say what it is doing, in
  place of design 0013's hunting, fighting, searching and fleeing.

- The roguelike's stairs down keep the floor the player leaves, rather than clearing it
  ([design 0016](docs/design/0016-the-game-loop.md)), and R starts the next run after a
  win as after a death. `floor.make` takes a third argument, `last`: the deepest floor,
  with the amulet where its stairs would be.
- A body's bow wave starts in front of it: a displaced cell thrown from round about a
  body starts in the free cell most in the way it is thrown, not in the trough behind
  the body. A character wading waist-deep raised the water 6 cells; now 4.
- Water flows round a moving body ([design
  0015](docs/design/0015-water-flows-round-bodies.md)): the liquid or gas a body moves
  into goes into the cells it has just left, on the same line across its motion, and
  only cells at a liquid's surface are thrown, as a bow wave. A block pushed along under
  water threw water 27 cells up; now 3. A displaced cell no longer goes up through the
  body that displaced it while a free cell is near: a splash comes out from under a
  falling body's sides.
- `world.steer` takes four arguments: `id, throttle, jump, dive`.
- A swimming character's legs no longer hold it to the bottom, so one lighter than the
  liquid floats up from it.

- `mote::World` refuses a world of more than 2^31 − 1 cells, whose cells an `int` can't
  index.
- clang-tidy runs in the pre-push hook and in CI, with the checks `.clang-tidy` lists.
- The pre-commit hook formats the staged C++ files that need it, and stages the result,
  unless a file also has unstaged changes. `check.py run STEP` names the untracked files
  it leaves out, and takes them with `--untracked` (project-workflow 0.4.0).
- The script tests run through `mote::Simulation`, in `mote-tests`;
  `mote-internal-tests` is gone.
- A failed reload's error starts "reloading the scripts", not "reloading main.lua": it
  may fail in copying `keep`.
- The renderer no longer uses OpenGL; glad is gone from the dependencies. The world is
  no longer always drawn whole: the camera decides what shows. Sonde's `world` surface
  refuses a click on a cell out of the camera's view.
- `BodyId` and the `category` bits are in `<mote/ids.h>`, which `<mote/world.h>`
  includes.
- The renderer draws the world as `World::shown` gives it: as the player's sight sees
  and remembers it, lit. With the sight off, as before, but lit by the ambient light,
  which is white unless set.
- The roguelike's creatures see with `world.sees`, so they need light or their
  darkvision to see. Its glass lets light through. Floors hold torches as well as
  potions and scrolls: six in ten a potion, a quarter a scroll and the rest a torch.
- Glows add up: glowing cells crowded in a tile of 8 × 8 cells shine up to four times
  as brightly. A glow fades by a fraction a cell, not a fixed step, so it reaches
  farther and stays warm. Flicker is two layers of noise, and a crowd's tile wavers as a
  whole; fire's flicker is stronger and slower, in larger patches.
- What is drawn: light above 1 is toned down smoothly, keeping its hue, rather than
  clipped; how well a cell is seen fades with its light and over the last 16 cells of
  the sight's range; the edges of what is seen are softened; and `World::shown` gives a
  seen cell's alpha from 0.5 to 1 by how well it is seen, and its haze in the colour's
  alpha. Unknown cells' colour is 0, not opaque black. Screenshots of the cell image
  are opaque.
- The roguelike's first level is lit at 0.6, not 1, and shows what is out of the
  player's view dimmed; the brazier's column of fire lights the level round it and
  shows behind the door's lintel. The torch's light flickers more, and more slowly.
- The guides use Sonde 1.29's arguments by name: the development build is checked with
  Sonde 1.29.
- Mote needs Sonde 1.30 or later, in the `dev` preset. The renderer's surfaces for
  screenshots (`render.cells`, `render.light`, `render.relief`, `render.wind`) take no
  input, and Sonde's input tools refuse them.

### Fixed

- A world ticks the same on macOS and on Linux ([design
  0070](docs/design/0070-maths-the-same-on-every-platform.md)). The simulation and the
  scripts used the C library's `sin`, `cos`, `atan2`, `log`, `pow` and `hypot`, whose
  results differ in the last bit between the two: a test scene ended as two different
  worlds. They now use CORE-MATH's correctly rounded functions, copied into
  `third_party/core-math/`, and a check refuses the C library's maths in the simulation.
  Two sorts of cells in a body's pairing could order equal cells differently with
  libc++ and libstdc++; they now break every tie.
- A save or a world's file is trusted for nothing that could harm the game ([design
  0069](docs/design/0069-how-far-a-save-file-is-trusted.md)). Reading one now checks
  every index and reference in it against the rest: each chunk's rectangles, each body's
  size, stamps, slot and id, the body each cell names, that a body is made of air and
  solids, as `spawn_body` requires, a character's capsule, mass and animation, the
  lights, backdrops, triggers, effects and projectiles, and that what Box2D is given
  passes Box2D's own tests. A file that fails is refused whole, with a message naming
  what, and the world is left as it was: a damaged or edited file that passed its CRC
  made the engine read and write past its arrays. A list in a file can ask for no more
  items than the file could hold: a body's list of a few bytes could ask for gigabytes.
  `tests/fuzz/` holds a libFuzzer target for reading a file, whose corpus `ctest` reads
  on every platform, and the `fuzz` preset builds it, with a clang that has libFuzzer.
- The tick and the next body's id last across sessions ([design
  0068](docs/design/0068-a-clock-that-lasts-across-sessions.md)). `saves.read_world`
  moves the tick forward to the tick the file was written at, never back; a new
  session started again at 0, so the ticks a game kept in its data were in the future.
  A world's file, and a whole save, keep the next body's id in a new `NEXT` section, and
  reading one takes the larger: a new session handed out again the ids of bodies
  removed before the save. A file written before is still read, as before. In the
  roguelike, a rat that bit just before a quit bites again after a start, rather than
  waiting as long as the last session lasted, and a shaman's mana isn't far below 0.
- In the roguelike:
  - An adventurer who has retired, or died, does nothing more. Retired, they could still
    walk to the map, talk and take jobs, and the world was written with them in it. R
    pressed on the tick of a death now ends the run first, so the remains are laid and
    the jobs go back. No window of the run's, the guildmaster's or the shrine's, stays
    open.
  - A job done but not yet paid stops its trouble: its clock no longer fills, and a
    clearing job's monsters no longer raid. A trouble could cost the settlement while
    its job waited for the player to come back.
  - `quick_start()`, and so `--start`, gives the jobs of the adventurer it puts aside
    back to the guild, and the history says that adventurer was never seen again. The
    chronicle called them "still out", with their jobs held for ever.
  - The spells cast in a world are defined again when it is read, so a bolt in flight at
    a quit still hits. Their names are kept in the world's index.
  - A shopkeeper buys the items left in the shop in the order of their ids. With too
    little gold for all, which were bought changed each time the floor was read.
  - A creature hurt while aiming a throw aims again from the start, not from where it
    was cut short.
  - The clock's day turns at 06:00, as the guild's and the history's do. From midnight to
    06:00 the screen said a day the jobs had not reached.
  - The worlds screen says why a world can't be opened. It said nothing.
- Sonde's input reaches the game as a person's would:
  - A button pressed on the `world` surface always comes up. A release whose cell the
    camera had moved out of view was refused, and so was Sonde's own attempt to let
    go, so the game and the panels saw the button held.
  - A click with modifiers (`input_click`'s `modifiers`) presses them around it, as key
    events: Dear ImGui and the game saw a plain click.
  - Text sent to `world` goes to the game, as keys did: it was checked as a click at
    cell (0, 0).
  - A place between cells on `world`, as a character's, is aimed at where it is, not
    half a cell off.
  - `window_list` gives `world` a device pixel ratio of 1, its picture's: it gave the
    camera's scale.
- "Show me" records the user's own gamepad, not Sonde's virtual one, which stays
  plugged in once `input_gamepad` has used it. A reply typed but not sent when the
  agent ends the user's turn is cleared, rather than sent with the next turn's.
- A key binding fires whatever the case it was written in. SDL found `key:space`, so it
  was accepted, but the key it sends is named "Space", so it never fired.
- `watch_hits` reports hits below 10 cells a second. Box2D reports a hit only from 1
  m/s by default, which is 10 cells a second in Mote, whatever speed was asked for. A
  landing slower than about 8 cells a second may still go unreported.
- A camera shot's zoom of 0 or less is refused from Lua, and kept within `min_scale` and
  `max_scale` from C++; it divided by 0 where the view was drawn. The camera's `lead`,
  `smoothing`, `min_scale` and `max_scale`, and the fields of `offset`, `dead_zone`,
  `shaking` and `sway`, refuse NaN and infinity when set one at a time from Lua, as
  they did when set whole: NaN lasted for ever.
- When a game's C++ hook throws, the scripts still get `on_quit` and the player's
  settings are still written, as when the window closes, before the run ends with the
  error.
- A sleeping body that the grid changed just before a save breaks after the load, as it
  would have without one. Which bodies wait to be lifted at the next tick wasn't saved,
  so a plank cut in two and saved hung whole over air until something woke it. The load
  finds them again, from a cell of the body's that the grid no longer holds as it was;
  the save's format is unchanged.
- An explosion throws each cell at the speed of the nearest ray that reached it, on
  every platform. Its cells were sorted by place only, with a sort that needn't keep
  equal ones in order, so which ray's distance was kept could differ between macOS and
  Linux. How far a carved cell flies may change for a seed.
- A kind of visual particle's flicker is checked as a material's is: a size of 0 divided
  by 0 where it was drawn.
- A trigger that counts no materials stays unfilled after a save is read back. Its
  counts were made again from its materials, none, as if it counted and held none, so
  an `at_least` of 0 filled it at the first tick.
- The wind is read again after `World::clear` and `World::load`: cleared chunks sleep,
  so the old walls went on stilling the wind there. Gusts pushed before go too.
- A script can no longer stop the game through a metatable on `_G`. The engine looked
  up hooks, `keep`, `settings`, `world` and `tostring` outside any protected call, so the
  "strict globals" idiom, an `__index` that raises for a global nobody set, ended the
  process when the game had no `on_start`, `on_reload` or `on_load`. It reads them raw
  now, past any metatable.
- A table reached twice is refused in text, as a cycle was: `saves.write_settings` says
  so, and the saves' listing shows a save's info as "?". Each copy was written out in
  full, so a chain of shared tables doubled the text at each link: a save of a few
  hundred bytes hung the listing of saves that Sonde reads.
- Scripts no longer have `newproxy` and `gcinfo`. A `__gc` of `newproxy`'s ran whenever
  the collector did, at no tick of the world's choosing, and when the engine closed the
  scripts; `gcinfo` told of memory, which differs from run to run. The engine closes the
  scripts before the rest of what it holds for them.
- Three slips in Mote's Sonde objects. The `camera` object's `follow(body)` refuses an
  id no body has, as the `sight` object's does, where it followed nothing without a
  word. The `render.cloud` surface is taken away with the window, as the other passes
  are, and the `renderer` object's `passes` names it. The `sight` object's description
  names the four properties that can be set: it said every one but `following`.
- Two of a coating's reactions with the same neighbour each have the chance they say:
  they shared one random draw, so a rarer one after a likelier one never fired, as
  materials' reactions did before design 0037. Which coatings react changes for a seed.
- Sonde's `input_keys` reaches the game with Alt and Meta on macOS. Sonde names them
  "Left Alt" and "Left GUI", as SDL does, but SDL on macOS calls them "Left Option" and
  "Left Command", so Mote didn't know them and refused their events.
- The roguelike's scroll of fire bolts starts its bolt at the player's middle, where it
  is aimed from, as a spell's does ([design 0057](docs/design/0057-magic.md)). It started
  6 cells higher, and passed over a rat on the floor ahead that it was aimed at.

- The roguelike's goblin chief and its goblins were placed to either side of the amulet,
  so an amulet by the world's edge had its chief in the wall there and a goblin beyond
  the edge; made in rock, they sank through it, and what the chief carried was dropped
  where none could reach it. They are now placed on the amulet's side toward the floor's
  middle, and an item dropped by the world's edge lies inside it.
- A key let go while a panel had the keyboard, as after clicking into the effects
  editor's name field with a key held, never reached the scripts' `on_event`, so a game
  went on as if it were held. A release now always comes.
- A cell in flight that landed where the grid had filled its cell, buried in a heap that
  had fallen over it, was lost when there was no free cell within 8. It now goes to the
  first air above it through powders and liquids, or failing that the nearest air
  within 64 cells.
- A check step that timed out could end `tools/check.py` with a `PermissionError`
  traceback, not the timeout's message: on macOS, `os.killpg` refused to signal what was
  left of the step's process group. The step is now ended all the same, and the message
  says that some of what it started refused the signal and may still be running.
- A body that lost cells while spinning was thrown: each piece of a rebuilt body was
  given its centre's velocity as its grid corner's, and Box2D added the spin times the
  distance between them. A burning box in the showcase's Water and oil bay was driven to
  the floor at 174 cells a second. Each piece now starts with the velocity its cells
  had, at its own centre of mass ([design
  0038](docs/design/0038-bodies-that-break-keep-their-motion.md), D1).
- A body that lost cells in water sank: a rebuilt piece is a new Box2D body, and lost the
  buoyancy and drag of its last stamp for a step, so a burning body rebuilt every tick
  barely floated. Each piece is now stamped as soon as it is made (D2).
- Two reactions of a material with the same neighbour shared one random draw, so the
  second fired only when its chance was greater than the first's, and then less often
  than its chance said. Each now has a draw of its own ([design
  0037](docs/design/0037-steam-and-smoke-in-a-room.md), implementation notes).
- Fire painted into water sent up flames ([design
  0035](docs/design/0035-fire-water-oil-and-steam.md), D1 and D2). Water falling or
  flowing into the fire swapped with it, carrying it up through the pool, and marked it
  as moved, so it never had its turn to go out. A gas that a liquid or powder moves aside
  now keeps its turn that tick, and fire beside water goes out at once (from 0.5 a tick).
- Oil burnt all at once or not at all: lit from above, a pool went out; lit from inside,
  it went off in a flash and then out. It now burns as burning oil, from its surface
  down (D3).
- A chunk's edge showed ([designs 0033](docs/design/0033-the-order-of-the-chunks.md) and
  [0034](docs/design/0034-falling-and-spreading.md)). Water poured in one place piled up
  into a mesa whose walls were the edges of its 64×64 chunk, and falling sand broke into
  stepped bars below the edge between two chunk rows. The tick now moves what falls
  for the whole world first, from the bottom chunk row up, then gases from the top down,
  and sweeps each row of cells across the whole world, as one chunk is swept. A world
  plays out differently from the same seed than before.
- What falls came down in layers 8 rows apart, a ladder of U shapes under a pour: all
  falling cells gained speed in step. A falling cell now falls up to 2 cells short of
  its speed, by chance, so a pour falls as a stream ([design
  0034](docs/design/0034-falling-and-spreading.md), D2).
- Liquids heaped as sand does when poured, because on a slope they slid a cell a tick.
  A liquid now runs sideways before it slides, on over the place it can fall while it
  still could, as down a slope, so a poured liquid runs out flat (D3).
- A heap of sand had bars down its sides, rows of grains sliding off it in step. A
  powder now has a friction, and slides two cells where there is room (D4).
- Water under oil rested in heaps at 45°, as sand does, and never levelled out: a liquid
  spread sideways only into gases, though design 0003 says into lighter liquids too, and
  oil filling the place water left didn't wake the water resting beside it. Both are
  fixed, and a heap of water under oil now levels within 2 cells and sleeps.
- Sonde's key presses to the `world` surface were refused when the camera didn't show
  cell 0, 0: a key was checked as a click on a cell.
- The scripts' `print()` reached `sonde log` only once 4 KB of it had built up: written
  to a file, standard output was buffered. It is flushed at each line.
- A character no longer wedges in a notch of rough floor narrower than itself, or stays
  on another character's shoulder: besides the ray down from its middle, the controller
  casts one from the side it walks toward, and holds to the higher walkable ground of
  the two.
- The roguelike's monsters never jumped a wall: they took a number, the fraction of them
  in liquid, as true when it was 0, so they always swam. And a short monster took a
  taller player as above it, and jumped toward them, over gaps: heights are now
  compared at the feet.

- A character as short as it was wide (`height - step == width`) walked through walls:
  Box2D 3.2 refuses a capsule of no length, and returned no shape. Such a character now
  gets a circle.
- R, to start again after dying in the roguelike, failed: Lua had no `world.clear()`.
- The sandbox's Brush panel covered the engine panel's "Reload scripts" button; it is now
  at the top right.
- A game got no keys until its world was clicked: Dear ImGui's first panel had the
  keyboard focus.
- A small piece of a broken body could hang in the air for good: a slow solid cell was
  put back where it was, rather than falling. Solid cells now always fly and land.
- The roguelike failed on every tick after a reload, which had lost the player's id. It
  now keeps its state in `keep`: the player, their health and stains, and the bottles in
  flight.

### Known issues

The open entries in [docs/rough-edges.md](docs/rough-edges.md), as of this release.
Mote's own:

- `watch_hits` misses landings slower than about 8 cells a second.
- A creature that goes without dying stays in the ids other creatures keep, and the
  engine tells a game nothing when a body goes.
- Nothing reads where a projectile is, in Lua or through Sonde.
- A saved world keeps effects in flight, but not the definitions they use.
- Sonde's clicks don't reach the sandbox's Brush panel.

Six more are Sonde's, and wait on Sonde.
