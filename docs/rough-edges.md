# Rough edges

What we hit while using Mote on Mote, and while using Sonde on Mote: something awkward,
missing or wrong, found in our own checks and investigations before a user found it
([AGENTS.md](../AGENTS.md#rules)). An entry about Sonde starts "Sonde:". Each is written down when it is hit, even when there is
no time to fix it then, so it gets fixed later.

Add an entry at the top of "Open": the date, what happened, the command or call that
showed it, and a fix if one is clear. When it is fixed, move it to "Fixed" with the
commit's subject. Something that needs a design goes in a design document instead, and
the entry links to it.

## Open

- **2027-01-02: A script can't make or change a material, so a scene can't try a
  variant of one.** Checking whether lava could build a spatter cone, a vent in the
  sandbox needed lava that bursts more than the standard lava did, and the sandbox's
  script had no way to make it: materials are made in C++ only (design 0080,
  implementation notes), and the sandbox runs on `standard_materials()`. The standard
  lava's `bursts` was changed and the sandbox rebuilt instead. A fix: a Lua
  `materials.replace(name, fields)` before the world is made, or a sandbox that reads its
  materials from a file; either needs a design, as design 0067 gave `replace` to C++.

- **2027-01-01: Sonde: `app_handover` is "Unknown tool" just after `sonde start` says
  ready.** Checking design 0077 in the roguelike, `sonde --app roguelike start --no-build
  -- --start dungeon` printed "ready: local socket …", and the next command, `sonde call
  app_handover '{"to":"user","message":"…"}'`, answered "Unknown tool: app_handover". Two
  seconds later the same call worked. The tool is there only once the game's loop has
  called `ThreadPort::setHandover()`, which is after the server is ready. A fix in Sonde:
  have `start` wait for the application's tools, or answer a tool that is not there yet
  with "not ready yet, try again" rather than "Unknown tool".

- **2026-12-29: Sonde's clicks reach the sandbox but not its ImGui panels.** Trying to
  pick water in the sandbox's Brush panel, `sonde --app sandbox call input_click
  '{"window":"window","x":1043,"y":70}'`, and `input_drag` with `"frames":3`, left the
  radio button unchanged and painted sand under the panel instead. `push()` in
  `src/introspection/introspection.cpp` queues real SDL events, and
  `Window::poll_events` hands each to `ImGui_ImplSDL3_ProcessEvent`, so the cause is
  not yet known; one guess is that ImGui's SDL3 backend reads the real cursor
  position each frame and overrides the pushed one. Two things to find out: why
  ImGui doesn't see the click, and whether a person's click on a panel also paints
  under it (the sandbox's `on_event` doesn't check `WantCaptureMouse`). Later the same day, checking design
  0041 in the showcase, `input_click` and `input_drag` on the effects editor's buttons,
  drags, checkboxes and combos all reached ImGui, and a click on the panel painted
  nothing under it: so the Brush panel's case is narrower than "ImGui's panels".
  Sonde 1.30.2's guide names the cause: while the window has the keyboard focus and the
  real mouse is outside it, ImGui's SDL3 backend puts the real cursor's place in each
  frame, over the pushed one. "Upgrade to Sonde 1.30.2" (2026-12-29) gives ImGui Sonde's pointer again after the
  backend's `NewFrame()`, as the guide does. Left open, as the failure didn't come back
  to check it against: in the sandbox, the same click chose water with the change and
  without it, with the sandbox behind other windows and in front of them, and the real
  mouse wherever it was.

## Fixed

- **2027-01-01: `object_set` of `camera.scale` answers with the scale before.** Checking
  design 0077 in the roguelike, `sonde call object_set
  '{"object":"camera","property":"scale","value":9}'` answered `camera.scale = 6`, the
  scale set before it, and `object_inspect` of `camera` straight after showed 9, paused or
  not. The `camera` object reads its values from `Camera::view()`, "the view the last
  update() gave", and a scale set takes at the next frame's update. The renderer's look
  fields don't lag: `look(…, 0)` sets the view's look at once. The object's description
  now says so.
  Fixed in "Say when the camera's scale takes, in its Sonde object" (2027-01-01).

- **2026-12-31: Sonde: an object can't say which properties can be set, nor why a write
  was refused.** In the roguelike after `quick_start()`, `sonde --app roguelike call
  object_set '{"object":"sight","property":"following","value":0}'` answered "couldn't
  set 'following': the application's port refused it (its write function returned
  false, or it has none), so it may be read-only there, or not take this value", and
  `object_inspect` lists `following = 65` beside the properties that can be set, with
  nothing to tell them apart. `Sonde::PortObject::write` returns only a bool. A fix in
  Sonde: let a port object name its writable properties, for `object_inspect` to mark
  the others read-only, and let its write give a reason, as a method's throw does.
  Sonde 1.33.0 has both (`PortObject::settable`, and a write that throws gives its
  reason), and Mote's six writable objects use them (design 0077): the same call now says
  "sight.following is read-only: it can set outside, darkvision, range and wall_clarity".
  Fixed in "Implement design 0077: adopting Sonde 1.33" (2027-01-01).

- **2026-12-31: Sonde: an application that draws its own window can't let its user take
  control.** Checking design 0065's hand-over in the roguelike, the maintainer handed back
  before reading the message, then wanted their turn again, and there was no way: the
  agent's turn showed only "Agent working". `Sonde::ThreadPort` has `handBack()` for the
  user, but nothing for them to take control, as Sonde's Qt panel lets them ("You took
  control back", its `src/gui/handover.cpp`). A fix in Sonde: a
  `ThreadPort::takeControl()`, for a button in the agent's turn.
  Sonde 1.33.0 has `ThreadPort::takeControl()`, and Mote's window has "Take back" in the
  agent's turn (design 0077).
  Fixed in "Implement design 0077: adopting Sonde 1.33" (2027-01-01).

- **2027-01-01: Sonde: a long value is cut at 2,000 characters, and the note says
  calling again reads the rest, which it doesn't.** Listing the engine's Lua functions
  for design 0073 through `lua.run`, a value over 2,000 characters came cut, with the
  note "Only calling the method again reads the rest"; calling `object_invoke` again
  with the same 3,000-character value returned the same first 2,000 characters, byte for
  byte. So the rest can't be read at all. The Sonde session confirmed it (2027-01-01):
  calling again isn't meant to page, and a fix needs a short design of Sonde's (a file,
  or a start and length as `object_inspect` reads a long property). Seen with
  `build/dev/sonde call object_invoke '{"object":"lua","method":"run","args":{"code":"local
  t = {} for i = 1, 600 do t[i] = string.format(\"%04d\", i) end return table.concat(t,
  \" \")"}}'`, twice. Not a rough edge, though it first looked like one: a value over
  200 characters of JSON (a string of 199 characters or more) comes as "Invoked run ->
  201 characters of JSON, in value" and a JSON block, not after the arrow. That is
  deliberate (Sonde's design 0180), and `sonde call ... --json` gives `value` in the
  same place at every length, as the checking-mote skill says to read it; the script
  that tripped on it read the text instead.
  Sonde 1.33.0 keeps the whole value: the note names a handle, and `object_inspect`
  of it with `"property":"value","from":2000` gave "characters 2000-2998 of 2999", the
  rest of the same 3,000-character value, in the roguelike.
  Fixed in "Upgrade to Sonde 1.33.0" (2027-01-01).

- **2026-12-31: Sonde: an application isn't told when its user hands back.** Checking
  design 0065's hand-over in the roguelike, the maintainer clicked "Hand back", which
  calls `ThreadPort::handBack()`, and the `handover` event came with the steps, but the
  game went on showing "Your turn": Sonde calls the function `setHandover()` gave only
  when the agent calls `app_handover` (`handover()` and `queueHandedBack()` in
  `src/core/surfacerecording.cpp`), though `docs/guide/without-qt.md` says it does "at
  each change of turn". Mote now marks the agent's turn itself when it hands back. A
  fix in Sonde: call it after a hand-back too, with the agent's turn; or say in the
  guide that the application ends the user's turn itself.
  Sonde 1.33.0 calls the application's handover function when its user hands back,
  with the agent's turn (`handedBack()` in its `src/core/surfacerecording.cpp`). Read in
  Sonde's code, not seen in a run: a hand-back is the user's click. Mote's own marking
  of the agent's turn is now redundant but harmless: Sonde's call then replaces its
  message, and the window says "Agent working".
  Fixed in "Upgrade to Sonde 1.33.0" (2027-01-01).

- **2026-12-31: Sonde: the hand-over's title "Show me (recording)" confused the
  maintainer.** Mote's hand-over window first took its titles from Sonde's Qt panel
  (`src/gui/handover.cpp`), and the maintainer found it "slightly confusing when the
  title bar ... always says `(recording)`". Mote's now says whose turn it is ("Your
  turn", "Agent working") and says it records in a red line inside. A fix in Sonde: the
  same in its own panel.
  Sonde 1.33.0's panel says whose turn it is ("Your turn"; its `src/gui/handover.cpp`),
  read in its code. Mote doesn't use that panel.
  Fixed in "Upgrade to Sonde 1.33.0" (2027-01-01).

- **2026-12-31: Sonde: on macOS, SDL doesn't know the names Sonde gives Alt and GUI.**
  Checking Sonde 1.32.0's key names, `sonde --app roguelike call input_keys
  '{"window":"window","keys":"Alt+S"}'` answered "The application didn't take: key down,
  key up", and so did `Meta+S`; `Ctrl+S` and `Shift+S` were taken. Sonde names the keys
  "Left Alt" and "Left GUI", and its guide's example passes them to
  `SDL_GetKeyFromName()`, but SDL's Cocoa backend renames those scancodes "Left Option"
  and "Left Command" (`SDL_SetScancodeName` in SDL 3.5.2's `SDL_cocoakeyboard.m`), so
  the call gives `SDLK_UNKNOWN` on macOS. Mote maps the two names itself
  (`src/introspection/introspection.cpp`). A fix in Sonde: the same two lines in the
  guide's example, with a line on why.
  Sonde 1.33.0's guide maps the two names itself in its SDL example, with a line on why
  (`docs/guide/without-qt.md`). Mote's own mapping stays.
  Fixed in "Upgrade to Sonde 1.33.0" (2027-01-01).

- **2026-12-28: Sonde: `sonde marks` names the app differently from every other
  command.** Timing the roguelike's frame, `sonde marks roguelike` failed with "APP is
  [LABEL=]here, local:NAME, url:URL or docker:CONTAINER[:SOCKET], not 'roguelike'", where
  `sonde --app roguelike call …` and `sonde --app roguelike stop` take the name as it is.
  `sonde --app roguelike marks --legs frame.start,render.done` works. Still so in Sonde
  1.30.0: `sonde marks roguelike --legs frame.start,render.done --for 1` fails the same
  way. A fix: let `marks`
  take a bare app name as `--app` does, as `here` for that app.
  With Sonde 1.33.0, `sonde marks roguelike --legs frame.start,render.done --for 1`
  reads the roguelike's marks.
  Fixed in "Upgrade to Sonde 1.33.0" (2027-01-01).

- **2027-01-01: A creature that goes without dying stays in the ids other creatures
  keep.** `creatures.die` clears every grudge against the creature (design 0018, D9),
  but four other paths take a creature away without it: a follower taking the stairs
  with the player (`main.lua`, where `game.creatures[id] = nil`), a body that burns,
  dissolves or breaks up (`creatures.lua`, "gone, as a floor is cleared"), and
  `guild.place` and the settlement taking away a villager whose job or person is gone.
  Nothing clears the grudges, `foe` or `leader` that other creatures hold against that
  id. Since design 0068 ids aren't handed out again, so a stale entry names nobody
  rather than a newcomer; but a follower who takes the stairs comes back with a new id,
  so a grudge against it is forgotten. Found by reading the code, not by a run. On
  Mote's side, a body that goes tells the game nothing: `world.body(id)` is just nil
  from then on, so the roguelike polls every creature each tick to notice. A fix: in
  the game, one `creatures.forget(game, id)` that every path calls, clearing grudges,
  `foe` and `leader`; in the engine, an `on_body_gone(id, why)` hook, so a game need not
  poll. The game's half is done in "Fix the ids creatures keep of one that has gone"
  (2027-01-01): every path calls `creatures.forget`. A follower who comes back by the
  stairs still has a new id, so nothing is held against it on the floor it left. The
  engine's hook is [design 0076](design/0076-telling-the-scripts-a-body-has-gone.md):
  `on_body_gone(e)`, where the roguelike now forgets a creature and tidies its items.
  Fixed in "Implement design 0076: telling the scripts a body has gone" (2027-01-01).

- **2027-01-01: `watch_hits` misses landings slower than about 8 cells a second.**
  "Fix four loop, camera and input defects found in review" (2027-01-01) set Box2D's
  `hitEventThreshold` to 0, as its default of 1 m/s is 10 cells a second in Mote's
  units. Since then a box pushed up at 11 cells a second lands at about 8.6 and is
  reported (the test "a hit slower than Box2D's own threshold is reported at the
  watched speed", in `tests/test_tools.cpp`). A slower landing still gives no hit event
  from Box2D itself, with the threshold at 0: this was checked by printing Box2D's raw
  events. So `watch_hits(id, 1)` promises hits it never reports.

  The cause is Box2D's contact recycling, not the landing's speed. Box2D sets a
  contact's hit flag from its shapes only in `b2UpdateContact`, and skips that for a
  contact whose two bodies have barely moved relative to each other (Box2D v3.2.0,
  `b2Collide` in `physics_world.c`). The test watches the box while it rests on the
  floor, so the contact between them keeps the flag it had before hits were on. A
  small hop never moves the box far enough for Box2D to rebuild the contact; a hop
  that lands at about 9 cells a second or faster does. Plain Box2D 3.2 does the same,
  at Mote's settings and with no Mote code: a box with hits on from its creation
  reports a landing at 1.2 cells a second, and one whose hits are turned on once it
  rests reports nothing below 12.5. `b2Body_EnableContactRecycling(false)` doesn't
  help: it only applies to contacts made after it. Box2D's `main` still does the same.
  The roguelike isn't affected: it watches a potion bottle as soon as it is spawned in
  the air, and at 30 cells a second. The fix: in `World::Impl::watch`, after
  `b2Body_EnableHitEvents`, set the body's mass again, unchanged
  (`b2Body_SetMassData(b2, b2Body_GetMassData(b2))`), which is the one public call
  that makes Box2D rebuild all of a body's contacts. A box watched at rest then
  reports every landing from 1.24 cells a second up, at its speed.
  Fixed in "Fix watch_hits missing slow landings of a body watched at rest" (2027-01-01).

- **2027-01-01: A saved world keeps effects in flight, but not the definitions they
  use.** In the roguelike, each spell's effects are defined the first time it is cast
  (`magic.define`), so after a restart a bolt that was in flight when the game quit
  named an effect that no longer existed. Before the world was opened,
  `world.play('spell:bolt:fire::hit', 300, 200)` through Sonde's `lua.run` raised an
  error. The roguelike now keeps the names of its spells in its world's index and
  defines them again when it opens ("Fix eight roguelike defects found in review",
  2027-01-01). Every game that defines effects while it runs has to do the same. A fix
  in the engine: write the definitions of the effects in flight with the world and read
  them back, or at least refuse the load with a message that names the missing effect.
  Fixed in "Implement design 0075: effect definitions in a saved world" (2027-01-01).
- **2027-01-01: a script can't read where a light is, or list the lights.** Writing the
  chaos test (design 0073), its check that lights are finite had to read
  `world.light_at` at a few cells instead, as `world.add_light` returns an id and
  nothing reads it back: there is no `world.light(id)`, as there is `world.body(id)` and
  `world.trigger(id)`. A fix: `world.light(id)`, giving the light's table as
  `world.add_light` takes it, or nil once it is gone.
  Fixed in "Implement design 0074: what the scripts can read back" (2027-01-01).
- **2027-01-01: a save read runs `main.lua` afresh, but `script_status().reloads` doesn't
  count it.** The chaos test's runner lost its tables after `saves.read`, and the count
  it watched stayed the same; it now keeps a mark in its own table and looks for that
  after each tick. Sonde's `lua` object shows the same count, so an agent watching it
  can't tell either. A fix: count a save read as a reload, or count it apart
  (`ScriptStatus::reads`).
  Fixed in "Implement design 0074: what the scripts can read back" (2027-01-01).
- **2027-01-01: `world.count` and `world.material_at` read the cells of bodies too, and
  nothing reads only the loose cells.** The necromancer raises skeletons from loose bone
  (design 0072, D4), and a skeleton's body is bone. So his count of the bone near him
  counted the skeletons he had raised, and the raise took cells out of a living
  skeleton. Seen through Sonde: `world.material_at(x, y)` at a skeleton's centre answered
  "bone", and `world.body_at(x, y)` its id. The game works round it: a cell is loose if
  `world.body_at` is 0 there, and the count takes off the cells of the skeletons near, a
  loop over every creature. The guide's "Cells of the material within the radius" doesn't
  say either way. A fix: say in the guide that bodies count, and give `world.count` an
  option for loose cells only, `world.count(x, y, radius, material, { loose = true })`,
  which the grid can answer without a loop over bodies.
  Fixed in "Implement design 0074: what the scripts can read back" (2027-01-01).
- **2027-01-01: Nothing reads where a projectile is.** Checking design 0070 in the
  roguelike, a fire bolt played with `world.play("fire_bolt", x, y, { angle = -math.pi
  / 4 })` had to be checked from a screenshot: `world.effect(id)` gives only a count of
  projectiles, and the `effects` object's rows give where each effect was played, not
  where its projectiles are now. A fix: a row per projectile in the `effects` object, or
  its place and velocity in `world.effect(id)`, as `World::for_each_effect` could give.
  Fixed in "Implement design 0074: what the scripts can read back" (2027-01-01).
- **2027-01-01: A method of an engine object called with a dot, not a colon, crashes
  the game.** Checking the necromancer's tower through Sonde, `lua.run` with
  `sight.reveal() return true` ended the roguelike with SIGSEGV; `sonde symbolize` put
  it in sol2's getter for `mote::Sight`, reading a `self` that wasn't passed. The same
  call with a colon, `sight:reveal()`, works. A slip in one line of a script, or of an
  agent's probe, should be a Lua error with the line, not a crash that loses the run.
  The checking-mote skill wrote it with the dot, which is how it was hit; that typo is
  fixed. A fix, to check first: sol2's safety checks (`SOL_SAFE_USERTYPE`, or all of
  them with `SOL_ALL_SAFES_ON`), which should turn a missing or wrong `self` into an
  error; measure what they cost a tick. A seeded chaos test of the Lua API, on the
  roadmap's "Later", would find the rest of this kind.
  Fixed in "Fix the crash on a method called with a dot" (2027-01-01): sol2's safeties
  were already on, but with LuaJIT 2.1 sol2 3.5 lets C++ exceptions propagate through
  Lua, and then checks no argument at all (its check before the call is skipped, and its
  check during it is `#if 0`). `SOL_EXCEPTIONS_ALWAYS_UNSAFE` turns propagation off, and
  the checks run: a call without `self` is now the Lua error "expected userdata,
  received no value … bad argument into 'void(mote::Sight &)'". No cost showed in the
  roguelike's ticks.

- **2026-12-28: A game can't change a standard material.** Implementing design 0025, the
  roguelike was to mist over its pools, but water comes from `standard_materials()`, and
  `Materials` can only add: there is no way to give the standard water an `emits`. So
  the standard fire and embers throw sparks for every game, and no game's water mists. A
  fix: `Materials::edit(name)`, returning the `MaterialDef` to change before a World is
  made from it; it changes the C++ API, so it needs a design. A second case, design 0031: its
  coverings were meant for the roguelike's `materials.cpp`, but water, oil, smoke and
  steam are the standard ones, so they went into `standard_materials()` and every game
  gets them.
  Fixed in "Implement design 0067: changing a standard material" (2027-01-01):
  `Materials::replace` and `replace_particle`; the roguelike's water mists.

- **2026-12-27: A game has no per-frame callback other than `on_ui`.** The sandbox's
  brush paints every frame, paused or not, so it runs in `Game::on_ui`, mixed with the
  ImGui code (`examples/sandbox/main.cpp`). Fix: a `Game::on_frame(World &)` before the
  ticks, for input-driven changes.
  Fixed in "Implement design 0066: settings for scripts, and a per-frame hook"
  (2027-01-01): `Game::on_frame(World &, float seconds)`, where the sandbox's brush now
  paints.

- **2026-12-29: A game's C++ can't hand its scripts a setting.** The sandbox's
  `--scene showcase` is parsed in C++, but the scene is built in Lua, and nothing in
  `mote::Game` or `RunConfig` reaches the scripts: no call into Lua, and no value they can
  read. The workaround is a scripts folder of its own for the showcase, chosen by the
  flag, so changing scene means starting again (design 0032). A fix: `RunConfig::args`, a
  table of strings the scripts read as a global `args`.
  Fixed in "Implement design 0066: settings for scripts, and a per-frame hook"
  (2027-01-01): `RunConfig::args`, the scripts' `args`; the sandbox passes `args.scene`,
  and keeps a folder for each scene for its backdrops, effects and figures.

- **2026-12-28: A material's reactions with one neighbour share one random draw, so
  their order matters.** Giving the roguelike's coals a rare spark (0.01) beside their
  fire (0.6): written after the fire's rule, the spark's never fired, since
  `World::Impl::react` (`src/world.cpp`) tests every rule for a neighbour against the
  same `unit(mix(base + i))`, and any draw under 0.01 is under 0.6 too. Workaround in
  `examples/roguelike/materials.cpp`: the rare rule first, and the likely one's chance
  less the rare one's. A fix: a draw for each rule (mix in the rule's index), so each
  rule's probability means what it says; it changes which reactions fire for a seed,
  so the determinism tests' worlds change too.
  Reactions got a draw for each rule and neighbour in "Implement design 0037: steam and
  smoke in a room" (2026-12-29); coatings still shared one, and the roguelike's
  smoulder had the same workaround. Each coating rule now has its own draw too, the
  first keeping the one it had: "Give each coating rule its own random draw"
  (2027-01-01). A test with two rules beside the air, 0.5 and 0.1, gave 761 of the first
  and 0 of the second before, and 739 and 75 after. In the roguelike, 41 cells of
  smoulder on a brick ledge went out as fast before as after, about half in 100 ticks,
  and the roguelike's workaround went.

- **2026-12-31: Sonde: "show me" and `sonde record` can't record an application that
  draws its own window.** The maintainer has found `app_handover {"to": "show"}` useful:
  the user shows the bug, and the agent gets the steps as a repro script to run while it
  fixes it. In Mote it can't work. The recorder (`src/gui/recorder.cpp`) sees input
  through a Qt application event filter, on Qt windows, and the hand-over panel
  (`src/gui/handover.cpp`) is a Qt window; both are in Sonde's Gui library. Mote's
  window is SDL's, a `Sonde::Surface`, whose input Sonde only ever sends, never sees.
  A fix in Sonde: let a surface report the input its user gave, as the
  `Sonde::InputEvent`s it already takes, for the recorder; and let an application that
  draws its own hand-over panel learn of a hand-over and hand control back, through the
  port.
  Sonde 1.32.0 has what this asked for: `ThreadPort::reportInput()` for the user's input
  on a surface, and `setHandover()` and `handBack()` for a hand-over panel the
  application draws (Sonde's design 0184). Left open until Mote uses them, which needs a
  design: where the window reports its input, and an ImGui hand-over panel.
  Mote reports its user's input on the `window` surface and draws the hand-over in an ImGui
  window: `app_handover {"to":"show"}`, then the maintainer held Right and handed back,
  and the event gave `input_keys` with `hold`, "held 1280 ms", and the release, which
  `sonde run` played again, walking the player from x 177.8 to 238.1:
  "Implement design 0065: adopting Sonde 1.32" (2026-12-31).
- **2026-12-31: Sonde: an object or method can't say what it is for.** Mote's Sonde
  objects (`characters`, `pixel_bodies`, `world_debug`, ...) already gave the positions
  and velocities that the checks of designs 0057 and 0058 read with Lua probes, again and
  again; nothing at the moment of writing the probe said so. `Sonde::PortObject` and
  `Sonde::PortMethod` (`sonde/threadport.h`) have names and argument names, but no
  description, so `object_inspect` can't say when to use one. A fix in Sonde: an
  optional description on each, shown by `object_inspect` and with the object tree.
  Design 0059 (D1) puts the descriptions in a skill meanwhile.
  Sonde 1.32.0 has an optional `description` on a port object and a method, shown by
  `object_inspect` (Sonde's design 0181). Left open until Mote's objects carry one.
  Each of Mote's 15 objects and 46 methods has a description, which `object_inspect`
  shows: "Implement design 0065: adopting Sonde 1.32" (2026-12-31).
- **2026-12-31: Sonde: a surface can't say what its logical pixels stand for.** Mote's
  `world` surface counts in cells: `sonde call input_move '{"window":"world","x":60,"y":320}'`
  put the pointer at cell (60.5, 320.5) (design 0007, D1). But `window_list` shows it as
  "'world' (thread game-loop): 640 × 384 logical pixels, device pixel ratio 8", which
  doesn't say so. Checking design 0058, I took it for screen pixels, worked out a cell's
  pixel on the `window` surface by hand from two moves, and recorded here that Mote
  declared no space for its cells, which was wrong: the guide's Sonde section shows the
  `world` surface taking cells. A fix in Sonde: let `Sonde::Surface` carry a line of
  text that `window_list` shows, such as "a logical pixel is a world cell".
  Sonde 1.32.0 has a `description` on a surface and a space, shown by `window_list`
  (Sonde's design 0181). Left open until Mote's `world` surface says "a logical pixel
  is a world cell".
  `window_list` shows "'world' ...: a logical pixel is a world cell, from the top left,
  the whole world seen or not; a cell out of the camera's view is refused":
  "Implement design 0065: adopting Sonde 1.32" (2026-12-31).
- **2026-12-30: Sonde: a port method's arguments can't be left out, and a second method
  of the same name is silently never called.** Giving `world_debug.clear` an optional
  size (design 0048, D8). With the arguments `{"chunks_x","chunks_y"}`, `object_invoke
  '{"object":"world_debug","method":"clear"}'` answered `clear takes chunks_x,
  chunks_y: 'chunks_x' is missing, 'chunks_y' is missing`. Two `PortMethod`s named
  `clear`, one with no arguments and one with both, made the second unreachable:
  `"args":{"chunks_x":3,"chunks_y":2}` answered `clear takes no arguments: 'chunks_x'
  isn't one, 'chunks_y' isn't one`, and nothing warned when the object was made. A QObject's
  overloads are chosen by the names given (Sonde's `docs/guide/tools.md`), so a port
  object's could be too; or `PortMethod` could mark arguments optional. Either way, two
  methods of one name should be chosen between or refused. Mote named the sized one
  `clear_to`.
  Sonde 1.32.0 chooses between methods of one name by the arguments given, and warns of
  two it can't tell apart (Sonde's design 0177). Left open until Mote decides whether
  `clear_to` goes back to being `clear(chunks_x, chunks_y)`.
  `world_debug` has `clear()` and `clear(chunks_x, chunks_y)`; `clear` with `chunks_x`
  alone answered "No overload of 'clear' takes chunks_x. Candidates: clear(),
  clear(chunks_x, chunks_y)": "Implement design 0065: adopting Sonde 1.32" (2026-12-31).
- **2026-12-31: Sonde: a script gets `object_invoke`'s result only as text.** Trying
  design 0059's step-and-watch script with `sonde run`, each `object_invoke` returned
  `{"images":[],"text":"Invoked step -> 238"}` and `{"images":[],"text":"Invoked run ->
  \"38.0 332.9\""}`: the method's value is only inside the text, so a script parses
  "Invoked NAME -> " off it, and a string comes back quoted. A fix in Sonde: give
  `object_invoke` structured content with the method's value, as other tools have.
  Sonde 1.32.0 gives it as `value`: `tools/sonde/watch.js` now reads
  `object_invoke({...}).value`, and printed the falling player as before: "Upgrade to
  Sonde 1.32.0" (2026-12-31).
- **2026-12-31: Sonde: a build without `sonde run` doesn't say so.** Looking for a way
  to step and watch a value in one call (design 0059, D3), `sonde run` answered only
  "sonde: no command 'run' (see sonde --help)", and the help listed `record` and `types`
  under repro scripts, without `run`; yet `sonde types` declares the script's arguments
  "in `sonde run SCRIPT ARG...`", and the skill's `references/repro-scripts.md`
  describes it. The command is added only `#ifdef SONDE_SCRIPTING`
  (`tools/cli/commands.cpp`), from the build option `SONDE_BUILD_SCRIPTING`, and this
  install had been built with `-DSONDE_BUILD_SCRIPTING=OFF` (by the agent that installed
  it, to skip fetching QuickJS). Built again from the v1.31.0 tag with it on, `sonde run`
  is there. A fix in Sonde: in a build without scripting, `sonde run` says that it was
  built without `SONDE_BUILD_SCRIPTING`, and `sonde types` doesn't offer it.
  Sonde 1.32.0 says "this sonde was built without scripting (the CMake option
  SONDE_BUILD_SCRIPTING was ..." (`tools/cli/common.h`); read in the source, not run,
  as Mote's build has scripting on: "Upgrade to Sonde 1.32.0" (2026-12-31).
- **2026-12-31: Sonde: a screenshot is always of the whole surface.** Checking design
  0058's aim arrow, a few cells beside the player in a 1280 × 768 window, each screenshot
  was cropped and enlarged by hand with `sips` (four times) to see it. `window_screenshot`
  takes only `window` and `maxSize`. A fix in Sonde: a region (`x`, `y`, `width`,
  `height`, in the surface's logical pixels or a space), or an `object`, a place to take
  it around, with a margin.
  Sonde 1.32.0 takes a region: `window_screenshot
  '{"window":"window","object":"camera","margin":40}'` gave the player, 104 × 144 points
  at 209 × 289 pixels: "Upgrade to Sonde 1.32.0" (2026-12-31).
- **2026-12-31: Sonde: `window_list` calls them surfaces, but the input tools take
  `window`.** Looking into a character's jump in the roguelike, `window_list` listed
  "Surfaces, which input_* aim at", so `input_keys '{"surface":"window","keys":"Return"}'`
  seemed right. It failed with "unknown argument 'surface' (the arguments are: frames,
  hold, keys, release, repeat, window)". `window_screenshot` did the same. Each tool's
  reply then says "Pressed 'Return' in surface 'window'". A fix in Sonde: use one word
  throughout, in the listing, the replies and the argument's name, or accept `surface`
  as another name for `window`.
  Sonde 1.32.0's `window_list` says "Surfaces, which input_* aim at with \"window\"";
  the argument is still `window`: "Upgrade to Sonde 1.32.0" (2026-12-31).
- **2026-12-30: Sonde: the guide's SDL gamepad example loses presses while the window
  is in the background.** Taking Sonde 1.31.0's `input_gamepad` into Mote, as
  `docs/guide/without-qt.md` shows, with a virtual joystick of SDL's own: `input_gamepad
  '{"window":"window","buttons":"south","hold":true}'` answered that the application
  took each event, but the game's `jump` stayed up, and a stick moved after plugging in
  didn't move the player. SDL drops a gamepad's presses, and a stick moving away from
  rest, while the program has windows and none has the keyboard focus
  (`SDL_PrivateJoystickShouldIgnoreEvent` in SDL 3.5's `SDL_joystick.c`), and an agent's
  game is rarely in front. Only the state when it was plugged in got through. Mote sets
  `SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS` while Sonde's gamepad is plugged in, and
  resets it when it is unplugged. A fix in Sonde: the same in the guide's example,
  with a line on why.
  Sonde 1.32.0's example sets the hint, with why: "Upgrade to Sonde 1.32.0" (2026-12-31).
- **2026-12-30: Sonde: a call's reply doesn't say how long the call took.** The same
  measurement. `sonde call object_invoke '...' --json` answers `{"images":[],"text":
  "Invoked run -> \"1\""}`, and the `sonde` process's own start costs about 100 ms, so
  a method's time has to be taken as a difference with a bare call. A duration in the
  reply, measured in the application around the invoke, would make it a reading.
  Sonde 1.32.0 has `"timed": true`: `lua.run` of `return worlds ~= nil` answered
  "Invoked run -> \"false\" in 0.1 ms": "Upgrade to Sonde 1.32.0" (2026-12-31).
- **2026-12-27: Sonde: `input_keys` names the modifiers "Ctrl", "Shift", "Alt" and
  "Meta", which `SDL_GetKeyFromName` doesn't know.** Sonde's guide (without-qt.md, "Input
  for a window you draw") and its message to this project say the key names suit
  `SDL_GetKeyFromName`. For the four modifiers they don't: SDL 3.5.2 calls them "Left
  Ctrl", "Left Shift", "Left Alt" and "Left GUI" (`src/events/SDL_keymap.c`), so the
  guide's example pushes `SDLK_UNKNOWN` for the Ctrl of `Ctrl+S`. Mote maps the four
  itself (design 0007). Fix: name them as SDL does, or say in the guide to map them.
  Sonde 1.31.0 already named them as SDL does, "Left Ctrl" and so on, and Mote's own
  map of "Ctrl", "Shift", "Alt" and "Meta" no longer matched anything; it is gone. But
  see the open entry on macOS's names for Alt and GUI: "Upgrade to Sonde 1.32.0"
  (2026-12-31).
- **2026-12-27: Sonde: the guide's SDL example sets a key event's `key` but not its
  `scancode` or `mod`.** Dear ImGui's SDL3 backend reads the modifiers from `mod`, and
  the key from `key` and `scancode`, so with the example, `Ctrl+S` reaches ImGui as a bare
  S. Mote sets both (design 0007, D3). Fix: set them in the example, from
  `SDL_GetScancodeFromKey` and the event's `shift`, `control`, `alt` and `meta`.
  Sonde 1.31.0's example sets `scancode` and `mod`, and says ImGui wants them: checked
  in its `docs/guide/without-qt.md`, "Upgrade to Sonde 1.32.0" (2026-12-31).
- **2026-12-31: The scripts' `ui` has no tabs.** Design 0057 (D7) puts the tome in "a Tome
  tab" of the guild's and the shrine's windows. `ui` has `window`, `text`, `bar` and
  `button` (`docs/guide/scripting.md`), so the tome's pages follow the window's own
  buttons, and the shrine's window is now taller than its blessings. A fix: `ui.tabs({
  "Guild", "Tome" })`, returning the one chosen, over Dear ImGui's tab bar; or
  `ui.section(label)`, a collapsing header.
  Fixed by design 0064: "Implement design 0064: small additions to the scripting API"
  (2026-12-31).
- **2026-12-30: A script can't time anything.** Measuring how long the roguelike takes to
  make a world (design 0049, D3), which is Lua. Scripts have no `os.clock`, no timing
  marks (`MOTE_MARK` is C++ only, `include/mote/marks.h`) and no clock of their own, so
  the only measure was from outside: `sonde call object_invoke` on `lua.run` with
  `require('worlds').create(...)`, less a bare `return 1`. Both took about 100 ms, so
  the answer (about 50 ms) is a difference of two noisy numbers. A `mark(name, id)` for
  scripts, passed to `Sonde::mark`, would let `sonde marks --legs` time any stretch of
  Lua; a wall clock in scripts would work too, but would let a game depend on time.
  Fixed by design 0064: "Implement design 0064: small additions to the scripting API"
  (2026-12-31).
- **2026-12-28: Neither Lua nor Sonde can list the specks, only count them.** Checking
  design 0027's sparks, whether they start with the flame's speed and whether they gather
  under the roguelike's lintel, `world.specks()` in Lua failed: `World::specks()` is in
  the C++ API only, and the `world` object in Sonde gives `specks`, `specks_emitted` and
  `specks_dropped` as counts. The workaround was to grab `render.cells` 80 times and find
  the pixels of a spark's exact colours, which works only because a glowing speck is now
  drawn as its own colour, and gives no speeds. A fix: bind `world.specks(x0, y0, x1,
  y1)` in Lua, giving each speck's place, speed, kind and life, as `World::specks` does,
  so `lua.run` reaches it from Sonde too.
  Fixed by design 0064: "Implement design 0064: small additions to the scripting API"
  (2026-12-31).
- **2026-12-27: Sonde: a port method returns one plain value, so it can't say "false,
  because…".** Design 0006 (D10) has `lua.reload` return false and the error. A
  `Sonde::Value` is a bool, number or string, so a failed reload throws, and the agent
  sees `reload threw: reloading main.lua: main.lua:45: '=' expected near 'is'`. That
  works, but a method that has a result and a reason (`{ok, error}`, `{id, warnings}`)
  can't return both. Fix: let a method return `Sonde::Values` (a map), as properties
  do.
  Sonde 1.28.0 adds `PortMethod::callForValues`, which returns `Values`; what
  is left is for Mote's `lua.reload` to use it.
  Fixed by design 0064: "Implement design 0064: small additions to the scripting API"
  (2026-12-31).
- **2026-12-31: every run through Sonde shares one saves folder, and nothing said how to
  give one its own.** Checking design 0064, worlds made in one run of the roguelike
  through Sonde were still there in the next, and `quick_start()` opened them:
  `.sonde/config.json` passes `--saves build/dev/saves/roguelike` to every run. The game
  already takes the last `--saves`, and `sonde start -- ARGS` adds arguments for one
  run, so `sonde --app roguelike start -- --saves DIR` gives a run a fresh folder.
  Fixed by saying so in developing.md and the `checking-mote` skill: "Implement design
  0064: small additions to the scripting API" (2026-12-31).
- **2026-12-31: The light spreads every glow in the world each tick, also those far out
  of view.** Measuring design 0052's temple in the optimised build (`build/measure`),
  `object_inspect sim_stats` gave `light_ms` 2.5 to 2.8 with 24 braziers lit and 0.9
  with their coals turned to stone, the same at the temple's foot as at its shrine, 700
  cells above: about 0.075 ms a brazier, wherever the player is. A place of many lights
  pays for all of them. A fix: skip a glow whose reach, about 36 cells for a tile of
  fire (design 0021, D2), can't touch the camera's view or the eye's field of view,
  with the memory of what is out of view kept as it is now.
  Fixed by "Implement design 0063: light where it can be seen" (2026-12-31): only what can reach the sight's area is
  spread. The temple's light took 0.97 ms a tick at its foot and 1.05 at its shrine,
  against 2.77 and 2.54 before.
- **2026-12-31: An effect's events don't say who played it.** Implementing design 0057's
  spells, a spell's bolt that hits a creature has to hurt it on behalf of its caster, the
  player or a goblin shaman. `world.play(name, x, y, { by = id })` takes the caster, and
  the engine keeps it with the effect (`Effect::by`, `src/world/effects.cpp`), but the
  `EffectEvent` that `on_effect(e)` gets has `effect`, `name`, `x`, `y`, `body` and
  `material`, and no `by`. The game keeps its own map from each spell's effect id to its
  caster (`keep.casts`, in the roguelike's `main.lua`), filled when it plays one and
  emptied on the effect's "end". A fix: add `by` to `EffectEvent` and to its Lua table,
  0 where the effect was played by no one. Fixed by "Implement design 0062: small fixes to the scripting API" (2026-12-31): `e.by`, and the roguelike no longer keeps `keep.casts`.
- **2026-12-30: A new place keeps the last place's backdrops.** Giving the roguelike's
  settlements a sky (design 0050): `world.clear(chunks_x, chunks_y)`, which makes the
  world "a new place of its own size", keeps the backdrops, as `docs/guide/scripting.md`
  says. A dungeon floor made after a settlement had the settlement's sky behind it, so
  every place that has none now calls `world.set_backdrops({})` itself. A loaded world
  brings its own. A fix: `world.clear(chunks_x, chunks_y)` clears the backdrops too,
  while `world.clear()`, for a new level of the same place, keeps them. Fixed by "Implement design 0062: small fixes to the scripting API" (2026-12-31): `world.clear(chunks_x, chunks_y)` clears them, and the roguelike's three `world.set_backdrops({})` are gone.
- **2026-12-30: `world.spawn_character` refuses a character's own position.** Bringing
  the player back where they stood (design 0049, the end of an adventurer's run).
  `world.character(id)` gives `x` and `y` as fractions, and `world.spawn_character(me.x,
  me.y, def)` threw `world.spawn_character: x must be a whole number`. The roguelike
  rounds in `spawn_player`. `spawn_character` could round, as a position given in
  cells; or `world.character` could give the cell it stands in as well. Fixed by "Implement design 0062: small fixes to the scripting API" (2026-12-31): `world.character` gives `feet_x` and `feet_y`, which `spawn_character` takes. Rounding had hidden a second fault: the respawn put the new adventurer's feet at the last one's centre, about 8 cells into the ground.
- **2026-12-28: Sonde can't point the sight, and Lua can't move a body.** Checking
  design 0031 in the roguelike, the pool was out of the player's view, so it was drawn
  dimmed and couldn't be judged. `sonde --app roguelike call object_set
  '{"object":"sight","property":"following","value":8}'` answered "couldn't set
  'following'", though Lua's `sight.follow` can be set; and no Lua call moves a body, so
  the player couldn't be put in the pool either. The workaround was a viewpoint from Lua,
  `sight:viewpoint{x=300, y=345, radius=80}`. A fix: make the `sight` object's
  `following` writable, as `sight.follow` is, and bind a `world.move_body(id, x, y)`
  for tests and debugging; the second changes the Lua API, so it needs a design.
  `world.move_body` came with design 0059, in "Implement design 0059: tools for checking through Sonde" (2026-12-31); the
  `sight` object's `following` still can't be set.
  Fixed by the `sight` object's `follow(body)`, in "Implement design 0061: pointing the sight from Sonde" (2026-12-31).
- **2026-12-31: There is no way to move a character to a place.** Checking design 0051
  through Sonde, bringing an adventurer from the guild hall to the road out took
  `object_invoke input push {action:"walk",value:-1,ticks:500}` and 500 ticks stepped;
  the tests, in `test_settlements.cpp` and `test_history.cpp`, instead remove the
  player's body and spawn another with `world.spawn_character`, which loses its
  animation's state, and must repeat the player's definition. A fix:
  `world.move_character(id, x, y)`, as `world.move_trigger` moves a trigger, putting
  the capsule there from the next tick with its velocity zeroed.
  Fixed by `world.move_body(id, x, y)`, and `world_debug.move_body` from Sonde, in
  "Implement design 0059: tools for checking through Sonde" (2026-12-31).
- **2026-12-31: A body or character made inside solid terrain sinks through it, out of
  sight, and nothing says so.** Trying design 0055's gear through Sonde, the goblin chief
  of a floor whose amulet lay at x 12 had been placed at x 0 (design 0054 put it 12
  cells left of the amulet), inside the wall. It sank through 24 cells of brick to the
  world's bottom, and when it died, its dagger and gold were dropped there, inside the
  brick: `world.material_at(15, 383)` was `"brick"`, `world.body(id)` gave the dagger's
  body at 15, 383.5, and `world.bodies_in(15, 383, 3)` found nothing, so it couldn't be
  picked up. `world.spawn_character` and `world.spawn_body` accept a place in rock without
  complaint, and their documentation doesn't say what happens. A fix: make them refuse
  (return 0) or lift what they make to the nearest place where its cells fit, and say
  which in `world.h`. The roguelike now places the chief and its goblins on the amulet's
  side toward the floor's middle. The sandbox shows it too: a box of wood made inside a
  disc of stone (`world_debug` `spawn_circle(300, 120, 24, "stone")`, then
  `spawn_box(297, 117, 6, 6, "wood")`) sank 5 cells and slept there, unseen. Fixed by
  "Implement design 0056: bodies made inside terrain" (2026-12-31), [design
  0056](design/0056-bodies-made-inside-terrain.md): a spawn makes what it makes at the
  nearest place within 32 cells where it fits, up first, or makes nothing and returns
  none. The same sandbox calls now make the box on top of the disc, where
  `world.body_at` finds it.
- **2026-12-29: Sonde: its input tools can't send a gamepad.** Checking the roguelike's
  actions (design 0045), whose walk, jump and the rest bind gamepad buttons, sticks and
  triggers as well as keys. Sonde's `InputEvent` has the kinds Move, Press, Release,
  Wheel, KeyDown, KeyUp and Text, so `input_keys` and `input_click` reach the keyboard
  and mouse bindings, but nothing drives `pad:south`, `pad:left_x` or a gamepad being
  plugged in or out. Mote works around it with the `input` object's `press` and `push`
  methods, which hold an action rather than a control: they show what the game does
  with a gamepad's input, but not that SDL's gamepad events reach the actions. A fix in
  Sonde: input kinds for a gamepad's buttons and axes, and for one added and removed,
  which an embedding application turns into SDL's gamepad events as Mote's `push()`
  does for keys.
  Sonde 1.31.0 has `input_gamepad`, and the window surface takes it: south jumped, east
  picked up, north used, dpad_up talked, and the left stick walked the player 60 cells
  and came back to 0 when let go: "Upgrade to Sonde 1.31.0" (2026-12-30).
- **2026-12-29: Sonde: `sonde start` can't pass arguments to the program.** The showcase
  needs `--scene showcase`, and a repeatable shot needs `--paused` too (design 0032);
  `sonde start --help` offers only `--no-build`. The workaround is an app of its own in
  `.sonde/config.json`, `showcase`, that always starts paused, so looking at it by eye
  takes an `object_set` of `sim_stats.paused` first. A fix: `sonde start -- ARGS...`,
  appended to the app's `run`.
  Sonde 1.31.0 has it: `sonde --app sandbox start --no-build -- --scene showcase
  --paused` started the showcase paused at tick 0, and `sonde status` said "started
  with: --scene showcase --paused". The `showcase` app stays, as a shorter name:
  "Upgrade to Sonde 1.31.0" (2026-12-30).
- **2026-12-29: Sonde: a call that outlasts the 5 second wait is reported as failed, but
  goes on.** `sonde --app showcase call object_invoke
  '{"object":"sim_stats","method":"step","args":{"ticks":600}}'` in the `dev` build
  answered "request started on thread game-loop but hasn't finished within 5.0 s", yet
  the ticks ran: the tick was 600 a few seconds later, and the next calls waited behind
  it. `sonde call` has no option to wait longer. The workaround is calls of 100 ticks. A
  fix: a `--timeout` for `sonde call`, or a tool's own longer wait for a method that
  says it is slow. Checking design 0040 in the showcase, with its third storey, a step of
  120 ticks also passed the 5 seconds; steps of 5 ticks each answered in time.
  Sonde 1.31.0 waits 30 s for a call that has started: the step of 120 ticks answered
  "Invoked step -> 720" after 7.0 s. The step of 600 ticks takes longer than that in
  the `dev` build; it answered after 30 s that the request "goes on" and must not be
  repeated, and the tick was 600 after it: "Upgrade to Sonde 1.31.0" (2026-12-30).
- **2026-12-29: Sonde: a method returns one value, not a record.** Not Sonde's: Mote's
  mistake. The `saves` object's `write(name)` (design 0046) returned the text "3956947
  bytes in 230.0 ms", on the belief that a method's callback returns one `Sonde::Value`.
  Sonde 1.30.2 has `PortMethod::callForValues` for a method with more than one thing to
  say, which returns `Values` and which `object_invoke` shows as a map; Sonde's
  `docs/guide/extending.md` has an example. `write` now uses it, and answers
  `{"bytes":3956943,"ms":482.357666}`: "Return a record from the saves object's write"
  (2026-12-30).
- **2026-12-29: Sonde can't type into the effects editor's name field.** Design 0007, D4
  refused Sonde's text events "until something in Mote takes text", and the effects
  editor's New field (design 0041) is the first thing that does. Checking it in the
  showcase, `sonde --app showcase call input_text '{"window":"window","text":"spark_test"}'`
  answered "The application didn't take: text", and New then refused an empty name. The
  workaround was to make the effect from Lua and save it with `effects.save`. A fix:
  D4's option B, pushing `SDL_EVENT_TEXT_INPUT` from `push()` in
  `src/introspection/introspection.cpp`, with each string kept alive until the frame has
  read it; how SDL3 wants a pushed event's text owned needs checking first.
  Fixed by "Upgrade to Sonde 1.30.2" (2026-12-29): Sonde 1.30.2's guide settles how SDL owns a pushed text's
  string, and `push()` now pushes `SDL_EVENT_TEXT_INPUT`, keeping each string until
  SDL's queue has no text event left. In the showcase, a click on the New field,
  `sonde --app showcase call input_text '{"window":"window","text":"spark_test"}'`
  ("The application took each") and a click on New made the effect, "Made spark_test;
  Save writes it".
- **2026-12-28: Sonde: `sonde marks` gives negative times when a mark's id repeats,
  and doesn't say why.** Timing `World::shown` for design 0026, temporary marks all used
  the id 0; `sonde --app roguelike marks --legs extra.start,extra.glow,extra.done --for 2`
  reported "extra.start → extra.glow 1 -57 ms" as its p50, since it paired one frame's
  start with another's end. With an id a frame, the same call gave 44 pairs and 11 ms. A
  fix: when a leg ends before it starts, or an id comes again before its leg ended, say
  so (as the "unmatched" line does), and leave such pairs out of the times.
  Fixed in Sonde 1.30.2, by its release notes: such a pair is left out, on a line that
  says so. Not run again here: the marks that showed it were temporary, and are gone.
- **2026-12-29: Lua's `world.count` counts only within a circle.** Checking burning oil in
  the sandbox through Sonde, `return world.count("oil")` failed with "world.count: takes
  4 arguments, not 1", though C++ has `World::count(MaterialId)` for the whole world. A
  circle of radius 400 round the middle stood in for it. Fix: let `world.count(material)`
  with one argument count the whole world, in `src/scripting/`, and list it in the
  scripting guide's table.
  Fixed by "Let Lua's world.count count the whole world" (2026-12-29): through Sonde,
  `return world.count("stone")` gives 9088 in the sandbox, as the circle of radius 400
  does, and `world.count(1, 2, "stone")` fails with "world.count: takes 1 or 4
  arguments, not 3".
- **2026-12-28: Sonde: a surface for screenshots only still needs an input function.**
  Design 0019 shows the renderer's cell image as a surface, `render.cells`, so that
  `window_screenshot` can take it; nothing should click on it. `Sonde::Surface::input`
  is required, so Mote gives one that throws "render.cells is for screenshots only",
  and `window_list` still offers the surface to the input tools. Fix: let `input` be
  empty, and have the input tools refuse such a surface with Sonde's own message.
  Fixed in Sonde 1.30.0, and in Mote by "Upgrade to Sonde 1.30.0" (2026-12-28): the four
  render surfaces have no input function. `window_list` says each "takes no input: for
  window_screenshot only", and `input_click` on `render.cells` fails with "Surface
  'render.cells' takes no input", naming `window` and `world`.
- **2026-12-28: Sonde: a click whose every event the surface refused still says
  "Clicked".** Design 0019's `world` surface refuses a cell out of the camera's view.
  `sonde --app roguelike call input_click '{"window":"world","x":20,"y":20}'`, with the
  camera panned to (400, 250), answered "Clicked at (20, 20) in surface 'world': 3
  events over 3 pumps of its thread. Its input function threw on: move (...), press
  (...), release (...)", and the call succeeded. An agent that reads the first words, or
  only the exit status, thinks the click landed. Fix: when the input function threw on
  every event, fail the call with the first reason.
  Fixed in Sonde 1.30.0: the same click out of the camera's view now fails, exit 1,
  with "The input function threw on move at (20, 20) in surface 'world': the cell isn't
  in the camera's view". It fails when any event throws, not only all of them.
- **2026-12-28: Sonde: `sonde log` with no `--app` reads a stale log.** With two apps in
  `.sonde/config.json` and only the roguelike running, `sonde log -n 2` printed the
  sandbox's "lua: sandbox script started" from `.sonde/state/app.log`, a file of the
  day before, when there was one app; `sonde --app roguelike log` read the running
  app's. A fix: with no `--app`, read the one app that is running, or say that several
  are configured and name them, as `sonde status` does.
  Fixed in Sonde 1.30.0: with only the roguelike running, `sonde log -n 2` said
  "roguelike, the only application running (--app picks another)" and printed its log.
- **2026-12-28: Sonde: a command with no `--app` doesn't say which app it tried.** With
  the roguelike running and the sandbox not, `sonde describe input_keys` failed with
  "sonde: nothing is listening at http://127.0.0.1:29447/mcp", where
  `sonde --app roguelike describe input_keys` worked. `.sonde/config.json` names two
  apps, `sandbox` and `roguelike`, so the command picked one without saying which, or
  that `--app` chooses. Fix: name the app in the message, and list the others that are
  running.
  Fixed in Sonde 1.30.0: with only the roguelike running, `sonde describe input_keys`
  said "roguelike, the only application running (--app picks another)" and worked.
- **2026-12-27: Sonde: `input_keys` can't hold one key while it presses another.** To
  check designs 0011 and 0012 through Sonde, the player had to cross floor 0's pools and
  jump its wall: hold D, and press Space on the way. `input_keys` takes a key sequence
  (`"Down Down Return"`) and holds each key for `frames`, one at a time, so D is up by the
  time Space goes down. `lua.run` put the player by the stairs and the items instead,
  which checks less than walking there. Fix: a way to hold keys down across calls
  (`input_key_down`, `input_key_up`), or chords held together (`"D+Space"` held for
  `frames`).
  Fixed in Sonde 1.29.0: `input_keys` takes `"hold": true`, and a later call lets go
  with `"release": true`. Checking design 0021, `sonde --app roguelike call input_keys
  '{"window":"world","keys":"D","hold":true}'`, then Space, then a release, walked the
  player from x 30 to x 117.
- **2026-12-27: Sonde: `sonde marks` names the application differently from the other
  commands.** `sonde marks --legs tick.start,tick.grid_done --local
  mote-sandbox-<instance>` failed with "unrecognized arguments: --local"; it takes
  `local:mote-sandbox-<instance>` as a positional argument, where `sonde call` and
  `sonde tools` take `--local NAME`. Fix: accept both forms in every command.
  Fixed in Sonde 1.29.0: `sonde marks --legs tick.stamp_done,tick.light_done --for 3
  --local mote-roguelike-<instance>` timed 180 ticks of the light pass.
- **2026-12-27: Sonde: the mark buffer overflows within seconds in a game.** With the
  sandbox busy, `sonde marks --legs tick.start,tick.grid_done --for 3
  local:mote-sandbox-<instance>` reported "lost 13136 marks before they were read: raise
  Sonde::setMarkCapacity()": two marks a tick and two a frame at 120 Hz. Fix: a default
  sized for a game loop, or a capacity in `.sonde/config.json`; and say in `sonde marks
  --help` that without `--for` it sees only what is still in the buffer.
  Fixed in Sonde 1.29.0: marks from before reading began no longer count as lost, and
  `SONDE_MARK_CAPACITY` sets the capacity. The same three seconds of the roguelike
  reported nothing lost.
- **2026-12-27: Sonde: Qt shows through in an application without Qt.** `sonde call
  object_inspect '{"object":"sim_stats"}'` on a `PortObject` lists `objectName: QString`,
  and the port's own values as "(dynamic)" properties. Mote has no Qt in its API, so this
  is noise to an agent. Fix: list a port object's values as its values.
  Fixed in Sonde 1.29.0: `sonde --app roguelike call object_inspect
  '{"object":"sight"}'` lists `darkvision = 12`, `outside = "dimmed"` and the rest, with
  no `objectName`.
- **2026-12-27: Sonde: `object_invoke` takes its arguments only by position.** A port
  method has argument names (`spawn_circle(x, y, radius, material)`), but `sonde describe
  object_invoke` gives `args` as an array, and `object_inspect` shows the names only for
  a method with none (`step_once()`). An agent has to know the order from elsewhere.
  Fix: show the names in `object_inspect`, and accept an object of named arguments.
  Fixed in Sonde 1.29.0: `object_inspect` lists `pan(x, y, seconds)`, and
  `'{"object":"camera","method":"pan","args":{"x":40,"y":300,"seconds":0}}'` works.
- **2026-12-28: Sonde's key presses to the `world` surface were refused when cell 0, 0
  was out of the camera's view.** Checking design 0020, `sonde --app roguelike call
  input_keys '{"window":"world","keys":"Down"}'` at the stairs did nothing, and the same
  to `window` did: the surface checked a key's position, which a key doesn't have, as a
  click on a cell. Keys now skip the check. Fixed in "Implement design 0020: light, sight and memory" (2026-12-28).
- **2026-12-28: The scripts' `print` reached `sonde log` only once 4 KB of it had built
  up.** After `sonde start --app roguelike`, `sonde --app roguelike log` was empty:
  `print` wrote to standard output, which is buffered when it goes to a file. It is
  flushed at each line. Fixed in "Implement design 0020: light, sight and memory" (2026-12-28).
- **2026-12-27: Sonde: a game can't be screenshotted.** The bodies' wireframe overlay
  (design 0005) couldn't be checked by eye: Sonde's `window_screenshot` works on Qt
  windows only, and the sandbox is a bare executable, which the desktop's screen tools
  can't capture. Without a picture, an agent also can't find a panel's controls to click
  (design 0007 found the panel's button from ImGui's layout by hand). Fix: a screenshot
  hook on `Sonde::Surface`, which the renderer would fill from the frame it has drawn.
  The input half of this entry was fixed in Sonde 1.27.0 and design 0007: before, the
  brush (design 0003) could be checked only through `world_debug.spawn_circle`. Again
  in design 0009: the roguelike's HUD (the `ui` table) could be checked only by a test
  that draws it into a headless ImGui context, and `screencapture -l` of its window
  failed with "could not create image from window", for want of the screen-recording
  permission.
  Sonde 1.28.0 lets a `Sonde::Surface` give its frames to `window_screenshot`, and
  design 0019 gives them: "Implement design 0019: the GPU renderer and the camera"
  (2026-12-28).
- **2026-12-28: A character can wedge in a notch of rough floor and never get out.** While
  checking design 0018 through Sonde, an awake goblin chasing the player on floor 2 (run
  1) stopped at x 122 for good: it sat in one of the floor's "bites" (design 0011's
  roughening, `world.carve_circle` of radius 2), about 4 cells wide and 2 deep, with
  throttle −1 and `vx` near 0, `on_ground` flickering. The controller finds the ground
  with one ray straight down from the capsule's middle (`World::Impl::steer` in
  `src/characters.cpp`); in a notch narrower than the capsule, that ray meets the
  notch's sloped side, steeper than `min_ground_normal` (0.7), so the ground isn't
  walkable: no walking force, and no jump, which wants walkable ground. Shown by
  `lua.run`: `g = require('monsters').spawn(game, 'goblin', 126, 71)
  game.creatures[g].state = 'awake'` there, then `world.character(g)` each second.
  Monsters have had it since design 0011 roughened the floors; people (design 0018) made
  it show, as they walk more. A second case, the same run: an adventurer following the
  player jumped over them to reach that goblin (design 0018) and came down on the
  player's head, at y 54 above the player's 63. The ray met the top of the player's
  capsule, too steep to stand on, so it stayed there, throttle 1 and `vx` 0, not on the
  ground and unable to jump off.
  Fixed in "Let characters' leading foot find the ground" (2026-12-28). The cause was
  not quite as guessed above: over the notch, the one ray went down to its bottom, and
  the pogo, which holds the capsule a leg's length over what the ray hits, pulled it
  down onto the notch's rims, wedged; on the player, the ray missed them and found
  nothing, and the character pushed itself into their shoulder. A second ray, half a
  cell in from the side the character walks toward, finds the rim or the shoulder, and
  the higher walkable ground of the two holds it. Rays at both sides held a character
  over a ledge it walked off by its trailing side, and on the top of a 6-cell wall it
  walked against: only the leading side counts, and only ground a step or less above
  the feet. `tests/test_characters.cpp` has both cases, the floor copied from the game.
- **2026-12-27: `world.cast` stopped at the caster's own cells.** A monster looks from
  its eye, which is inside its own body, so the first cell a cast met was its own
  (`examples/roguelike/scripts/monsters.lua`, `first`). The script cast again from
  there until it was out, up to 16 times. Fixed by design 0014's filter, a fifth
  argument with a body to see through, `world.cast(x0, y0, x1, y1, { through = id })`,
  in "Implement design 0014: polish" (2026-12-27).
- **2026-12-27: Lua had no `world.clear()`, so the roguelike's R didn't start again.**
  Design 0009's `main.lua` called `world.clear()` when R was pressed after dying, and
  failed with "attempt to call field 'clear' (a nil value)"; no test pressed R. Found by
  design 0011's tests, whose stairs need it. Fixed by binding `World::clear()`, in
  "Implement design 0011: the dungeon floor" (2026-12-27), with a test that dies on a
  floor and presses R.
- **2026-12-27: Sonde: `sonde start` runs one application per checkout.** Mote has two
  programs to drive, the sandbox and the roguelike, and `.sonde/config.json` names one
  command to build and run. To check the roguelike (design 0008), its "build" and "run"
  had to be edited by hand, and put back after. Fix: let the configuration name several
  applications, and `sonde start NAME` pick one, the first by default.
  Fixed in Sonde 1.28.0: `.sonde/config.json` names both programs under `"apps"`,
  and `sonde start --app roguelike` ran the roguelike beside the sandbox, in
  "Implement design 0011: the dungeon floor" (2026-12-27).
- **2026-12-27: Sonde: `window_list` gives a surface's name, but not its size.** `sonde
  call window_list '{}'` printed "'window' (thread game-loop)" and "'world' (thread
  game-loop)". To aim a click, an agent wants the surface's size too, which Sonde has
  from `Surface::size`. Fix: show the width, height and pixel ratio.
  Fixed in Sonde 1.28.0: `sonde --app roguelike call window_list` printed
  "'world' (thread game-loop): 640 × 384 logical pixels, device pixel ratio 4".
- **2026-12-27: Sonde: a table row with more cells than headers is padded with an empty
  header, without a word.** `pixel_bodies` (design 0005) gave 10 cells a row and 9
  headers, by mistake; `sonde call model_read '{"object":"pixel_bodies"}'` returned the
  headers with a tenth, `""`, and no warning, so the mistake showed only by reading the
  headers against the cells. Fix: `model_read` (or `Sonde::PortRows` when the port
  builds it) reports rows whose width doesn't match the headers.
  Fixed in Sonde 1.28.0, by its release notes: `model_read` says how many rows
  don't match their headers. Not seen here: Mote's tables match theirs now.
- **2026-12-27: Sonde: `model_read` has no compact form for reading a table.** Each cell
  comes back as `{"display": "…"}` inside each row's `"cells"`, after a line of prose, so
  reading `pixel_bodies` from the command line took a Python one-liner that cut the
  JSON out of the output. Fix: a `--json`-clean output, or a compact form (headers once,
  then a list of values a row), for agents and scripts.
  Fixed in Sonde 1.28.0: `model_read` with `"compact": true` gave each cell as
  its text, as in `"cells": ["13", "76.00", "63.52", ...]` from `characters`. The line of
  prose before the JSON is still there.
- **2026-12-27: Sonde: `sonde start` and `sonde status` say the sandbox isn't answering
  when it is.** `sonde start` waited 30 s and printed "not listening on local socket
  mote-sandbox-<instance> … (does it call listenFromEnvironment()?)"; `sonde status`
  said the socket was "held by pid … which doesn't answer". Meanwhile `sonde call
  object_tree '{}' --local mote-sandbox-<instance>` answered every time. Reported to
  the Sonde session; `developing.md` says to pass `--local` until it is fixed. Seen
  again implementing design 0005: `sonde start` gave up after 30 s three times out of
  three, and each time a plain `sonde call`, without `--local`, answered at once.
  Fixed in Sonde 1.28.0: `sonde start --app roguelike` printed "ready: local
  socket mote-roguelike-…", and `sonde status` listed both programs, the roguelike
  "running"; `developing.md` no longer says to pass `--local`.
- **2026-12-27: A reload loses all of a game's own state.** Reloading the roguelike
  through Sonde (`object_invoke` `lua.reload`) left `game.health` nil, and `on_ui` failed
  every frame; before design 0009, `on_tick` failed every tick on a nil `game.player`.
  As design 0006 (D6) decided, a reload starts Lua afresh, and whatever the scripts
  kept is lost: the player's id, health, stains and the bottles in flight. The
  roguelike's `on_reload` now finds the player again, through `world.bodies_in` over
  the whole world, and starts the rest afresh. Fix: design 0006's option C, a `keep`
  table of plain values (numbers, strings, booleans and tables of them) copied into the
  new state, which a design document would settle. Fixed by design 0010's `keep`
  table, in "Implement design 0010: state that survives a reload" (2026-12-27).
- **2026-12-27: The game got no keys until the world was clicked.** Dear ImGui focuses
  the first panel it makes, and with keyboard navigation on, a focused panel takes
  every key. Driving the roguelike through Sonde, `sonde call input_keys
  '{"keys":"D","frames":240,"window":"world"}'` changed nothing (`game.held` stayed
  empty, through `lua.run`) until an `input_click` on the world. Fixed in "Implement
  design 0008: the player" (2026-12-27): `run()` clears ImGui's focus after the first
  frame.
- **2026-12-27: A game can't run its scripts without a window.** The scripts (design
  0006) run only inside `mote::run()`, which opens a window, so their tests use the
  engine's internal `Scripts`, in a test program that reaches into `src/`
  (`mote-internal-tests`). The example game will need the same thing to test its potions
  and monsters. Fix: a public, headless way to run a world with its scripts, a tick at a
  time, without sol2 in the API (design 0006, D2). It belongs in the design of
  milestone 4, with the game's own Lua bindings.
  Fixed in "Implement design 0008: the player" (2026-12-27): `mote::Simulation` (design
  0008, D6), which the script tests and the roguelike's tests use.
