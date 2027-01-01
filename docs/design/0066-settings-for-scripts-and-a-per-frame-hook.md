# 0066: Settings for scripts, and a per-frame hook

| | |
|---|---|
| **Status** | Implemented |
| **Implemented in** | "Implement design 0066: settings for scripts, and a per-frame hook" (2027-01-01) |
| **Created** | 2027-01-01 |
| **Updated** | 2027-01-01 |
| **Updates** | [0003](0003-the-pixel-grid.md) (D7: `Game` gains `on_frame`, `RunConfig` gains `args`), [0006](0006-scripting.md) (an `args` table), [0008](0008-the-player.md) (D6: `Simulation` gains `set_args`) |
| **Related** | [0032](0032-a-showcase-scene.md) (the showcase's scripts folder), [0046](0046-saving-to-disk.md) (the player's `settings`) |

## Summary

Two small additions to how a game and the engine meet, each the fix an open rough edge
proposes:

- **`RunConfig::args`** (D1 to D3): named strings a game's C++ hands its scripts, which
  they read as a global table `args`, from the first line of `main.lua`. The roguelike's
  first use is `--start dungeon`, to go straight to a dungeon as `quick_start()` does.
- **`Game::on_frame(World &, float seconds)`** (D4, D5): called once a frame, after the
  input and before the ticks, paused or not. The sandbox's brush moves there, out of its
  ImGui code. Scripts get no such hook yet: it would hand them the clock they are kept
  from, and what it changed in the world would depend on the frame rate.

## Motivation

Two open rough edges in `docs/rough-edges.md`, each checked against `main` on
2027-01-01:

- **"A game's C++ can't hand its scripts a setting"** (2026-12-29). The sandbox parses
  `--scene showcase` in C++, but the scene is built in Lua, and nothing in `Game`,
  `RunConfig` or `Simulation` reaches the scripts: no value they can read, and no call
  into Lua. The sandbox picks a scripts folder instead (`examples/sandbox/main.cpp`,
  `parse()`), whose comment names the rough edge. The roguelike has the same gap from
  the other side: `quick_start()`, `quick_temple()` and `quick_guild()` exist, but only
  an agent can call them, through `lua.run`; a person testing by hand clicks through the
  world and settlement screens each time.
- **"A game has no per-frame callback other than `on_ui`"** (2026-12-27). The sandbox's
  brush paints every frame, paused or not, so it runs in `Game::on_ui`, in front of the
  Brush panel's ImGui code (`examples/sandbox/main.cpp`). `on_ui` is for drawing
  panels: it runs between ImGui's `NewFrame()` and `Render()`, after the ticks, and its
  Lua twin is "the only place the `ui` table works". `on_tick` doesn't run while paused.

Non-goals:

- **Changing the scene without starting again.** With `args`, the scene is still chosen
  once, at the start; a script can already clear the world and build another.
- **Folding the showcase into the sandbox's scripts.** The showcase's folder holds its
  own backdrops, effects and figures, which the engine loads from the scripts folder
  (`renderer.set_folder(scripts.folder())`, `world.load_effects()`), so it keeps its
  folder for those; only the comment that blames the rough edge changes.
- **Parsing the command line in the engine.** Each game keeps its own options and its
  own usage message.

## Prior art

- **LÖVE** (`love.run` in
  [callbacks.lua](https://raw.githubusercontent.com/love2d/love/main/src/modules/love/callbacks.lua),
  and [arg.lua](https://raw.githubusercontent.com/love2d/love/main/src/modules/love/arg.lua)):
  a frame handles the events, then calls `love.update(dt)` with the time since the last
  frame, then `love.draw()`. `love.load` gets the command line twice: as given, and with
  the engine's own options taken out; the global `arg` is the raw command line. *Used*
  for D4: the hook's place (after the events, before the update of the world) and its
  argument. *Not suitable* for D1: the game's scripts would parse the command
  line, where Mote's games parse theirs in C++ and print their own usage.
- **Godot** ([OS](https://docs.godotengine.org/en/stable/classes/class_os.html),
  [idle and physics processing](https://docs.godotengine.org/en/stable/tutorials/scripting/idle_and_physics_processing.html)):
  `get_cmdline_user_args()` gives the raw strings after `--`, which the engine ignores;
  `_process(delta)` runs each drawn frame, `_physics_process(delta)` before each fixed
  step. *Used*: the split of a per-frame hook from the tick's, with the frame's time.
  *Not suitable* for D1, as LÖVE's raw list.
- **Defold** ([sys](https://defold.com/ref/sys-lua/)): `sys.get_config_string("section.key")`
  reads named settings from `game.project`, and `--config=section.key=value` on the
  command line overrides one. *Used* for D1: named settings, read by name, as strings.
  Its manuals on scripts and project settings were not reachable (404), so when its
  `update(dt)` runs wasn't checked.
- **SDL3's main callbacks** ([SDL_AppInit](https://wiki.libsdl.org/SDL3/SDL_AppInit),
  [SDL_AppIterate](https://wiki.libsdl.org/SDL3/SDL_AppIterate)): `SDL_AppInit` gets
  `argc` and `argv`; `SDL_AppIterate` is one pass of the loop, with no time step given,
  and its rate isn't guaranteed. *Not suitable* as a model for a game's hook: a hook
  without the frame's time makes every game measure it.
- **Mote's own hooks** (design 0006, D3, and `docs/guide/scripting.md`): each C++ hook
  has a Lua twin that runs just before it, looked up by name at each call. *Not used*
  for D5, for the two reasons below.
- **The guide's "What scripts can use" and "Keeping the world deterministic":** scripts
  have no `os` and no clock, and `mark` "returns nothing, so a script learns no time from
  it"; the same seed and the same input give the same world. *Used* for D5: a frame's
  time would be a clock, and a frame-driven change to the world depends on the frame
  rate.
- **`Simulation::set_saves_folder`** (design 0046, D3): a setting for the scripts, set
  before `start()`, which `run()` takes from `RunConfig`. *Used* for D2.

## Decisions

### D1. What a game hands its scripts

- **A (recommended): named strings.** `RunConfig::args`, a
  `std::map<std::string, std::string>`, becomes a global Lua table `args` of the same
  names and values: `args.start == "dungeon"`. A missing name is nil. It is there
  before `main.lua` runs, so a module can read it as it loads, and it is the same after
  a reload. As Defold's settings, read by name; the game's C++ decides what to pass,
  from its own options, and the scripts don't see the engine's.
- B: the raw command line, as LÖVE's `arg` and Godot's user arguments: a list of
  strings, for the scripts to parse. The game's usage would be split between C++, which
  rejects unknown options today, and Lua, which would have to be told which to accept.
- C: typed values, a `std::variant<bool, double, std::string>` for each name, given to
  Lua as booleans, numbers and strings. Saves a `tonumber` in the scripts, at the cost
  of a wider C++ type in the public API for settings that come from text anyway.

*Decided (2027-01-01):* A, as recommended.

### D2. How a `Simulation` gets them

`run()` builds a `Simulation` from `RunConfig`; a game's tests build one themselves.

- **A (recommended): `Simulation::set_args(std::map<std::string, std::string>)`,
  before `start()`,** as `set_saves_folder` is. `run()` calls it with `config.args`. A
  call after `start()` takes effect at the next reload. It adds nothing to the
  constructor, which every test calls.
- B: a parameter of the constructor, after `scripts`, defaulting to none. One way in,
  but a fifth positional parameter, and the settings of the folder of saves already go
  the other way.

*Decided (2027-01-01):* A, as recommended.

### D3. The first game to use them

Mote on Mote: an addition with no user is untested in the way that matters.

- **A (recommended): the roguelike's `--start dungeon|temple|guild`.** `main.cpp`
  checks the value and passes `args.start`; `on_start` calls `quick_start()`,
  `quick_temple()` or `quick_guild()` after its own setup, so a person testing by hand
  starts where an agent would. The sandbox passes `args.scene` too, so its scripts know
  their scene, but keeps its folders (a non-goal).
- B: only the sandbox's `args.scene`. Nothing in its scripts needs it today, so it would
  be passed and never read.
- C: none until a game asks. The rough edge stays half fixed: the API would be there,
  unused.

*Decided (2027-01-01):* A, as recommended.

### D4. When the per-frame hook runs

- **A (recommended): `Game::on_frame(World &, float seconds)`, once a frame, after the
  input and before the ticks, paused or not.** `seconds` is the frame's time as the
  camera has it, at most 0.25 s. The input has just been handled, so what it does (a
  brush's paint) is in the world before the ticks run, as LÖVE's `love.update` follows
  its events. It runs while paused, as the brush does today.
- B: after the ticks, before the panels (Godot's `_process` in a single-threaded game
  runs after the physics step). What it does is seen by the renderer at once, but the
  ticks of that frame miss the input.
- C: no new hook: say in the guide that `on_ui` is the place. It costs nothing, but
  leaves input handling inside the ImGui frame, and `on_ui` isn't called without a
  window.

*Decided (2027-01-01):* A, as recommended.

### D5. A Lua hook too

Each C++ hook has had a Lua twin that runs first (design 0006, D3). This one is
different in two ways: its `seconds` is a clock, which scripts are kept from on purpose
("What scripts can use"), and whatever it changes in the world happens once a frame,
not once a tick, so the same seed and the same input no longer give the same world
("Keeping the world deterministic"). Input already comes at frame times, but it is the
input; a frame's count isn't.

- **A (recommended): the C++ hook only, for now.** It fixes the rough edge, which is the
  sandbox's C++. Scripts keep `on_tick` for the world and `on_ui` for panels; a script
  that needs something each frame is a rough edge of its own, and its design weighs
  what it needs against the two costs above.
- B: a Lua `on_frame()` with no argument, before the game's, and
  `Simulation::frame()` for tests. No clock, but frame-driven changes to the world are
  still open to scripts, and the guide would need a third rule.
- C: a Lua `on_frame(seconds)`, as the C++ one, and `Simulation::frame(seconds)`. What
  LÖVE and Godot give, with both costs.

*Decided (2027-01-01):* A, as recommended.

## Design

### Settings for the scripts

```cpp
struct RunConfig
{
    // ...
    /// Named settings for the game's scripts, from its own command line (design 0066,
    /// D1): the global table `args`, there before main.lua runs.
    std::map<std::string, std::string> args = { };
};

class Simulation
{
public:
    // ...
    /// The scripts' `args` (design 0066, D2): set before start(); a later call takes
    /// effect at the next reload.
    void set_args(std::map<std::string, std::string> args);
};
```

In Lua, `args` is a table of strings, made afresh at each load from the settings, so a
script that changes it changes it until the next reload. `lua.run` reads it as any
global: `return args.start`.

The roguelike's `main.cpp` takes `--start dungeon|temple|guild`, rejects other values
with its usage message, and sets `config.args["start"]`. `main.lua`'s `on_start` ends
with:

```lua
local starts = { dungeon = quick_start, temple = quick_temple, guild = quick_guild }
if args.start then
    starts[args.start]()
end
```

The sandbox sets `config.args["scene"]` to `basin` or `showcase`.

### The per-frame hook

```cpp
class Game
{
public:
    // ...
    /// Each frame, after the input and before the ticks, paused or not (design 0066,
    /// D4): `seconds` since the last frame, at most 0.25.
    virtual void on_frame(World & /*world*/, float /*seconds*/) { }
};
```

In `run_loop`, after `poll_events` and `sdl_input.point(mapping)`:

```cpp
game.on_frame(world, frame_seconds);
```

`Game`'s comment says that what `on_frame` changes in the world happens once a frame,
so it isn't the same from run to run, as input isn't.

The sandbox's brush (painting, carving and the click's body) moves from `on_ui` to
`on_frame`; `on_ui` keeps the Brush panel.

## Alternatives considered

- **A call into Lua from C++** (`Simulation::call("name", ...)`): the game's C++ could
  call `quick_start()` itself. More general, but it makes the C++ depend on the names of
  the scripts' functions, and values going both ways is an API of its own; settings
  read by the scripts need neither.
- **Environment variables**, read with a Lua `os.getenv`: the scripts have no `os`, on
  purpose (the guide's "What scripts can use"), and they would bypass the game's own
  option checking.

## Implementation notes

From "Implement design 0066: settings for scripts, and a per-frame hook" (2027-01-01):

- **The roguelike says where it started.** With `--start`, `on_start` prints "roguelike
  started at the temple" (or the dungeon, or the guild) and returns, in place of the
  line that asks the player to choose a world. Checked through Sonde: started with
  `--start temple`, `lua.run` of `return args.start, game.at, keep.screen` gave `"temple,
  temple 1, nil"`, and the log had "roguelike started at the temple". `--start crypt`
  and a `--start` with no value each exit with 2 and the usage.
- **The sandbox passes `args.scene` always,** `basin` when `--scene` isn't given, so its
  scripts never find it missing. Checked through Sonde: `basin` in the sandbox and
  `showcase` in the showcase. Its usage message now names `--saves` too, which it had
  left out.
- **The brush, checked.** Started paused, a click on the `world` surface at (320, 200)
  painted 113 cells of sand, at tick 0: `on_frame` runs while the world is paused.
- **A test's name can't start with `--`.** Catch2 read "--start, as args.start, …" as an
  option, and the test failed before it ran; it is "args.start, from --start, …".

## Open questions

- Whether `args` should show in Sonde, as a property of the `lua` object. `lua.run`
  reads it already; the question is only whether an agent would look for it there.

## References

- `include/mote/game.h`: `Game`, `RunConfig`
- `include/mote/simulation.h`, `src/scripting/scripts.cpp`: `Simulation`, the hooks
- `src/loop/run.cpp`: `run_loop`
- `examples/sandbox/main.cpp`, `examples/roguelike/main.cpp`,
  `examples/roguelike/scripts/main.lua` (`quick_start` and `on_start`)
- `docs/guide/scripting.md`: the hooks' table
- `docs/rough-edges.md`: the two entries of 2026-12-27 and 2026-12-29
