# 0006: Scripting in Lua

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-27 |
| **Updated** | 2026-12-27 |
| **Implemented in** | "Implement design 0006: scripting in Lua" (2026-12-27) |
| **Updates** | [0003](0003-the-pixel-grid.md) (the loop's hooks, D7) |
| **Updated by** | [0010](0010-state-that-survives-a-reload.md) (D6: a `keep` table), [0064](0064-small-additions-to-the-scripting-api.md) (`mark` for scripts; `lua.reload` gives `ok` and `error`), [0066](0066-settings-for-scripts-and-a-per-frame-hook.md) (the `args` table) |
| **Related** | [0002](0002-layout-build-and-dependencies.md) (dependencies), [0005](0005-rigid-bodies.md) (bodies, and determinism) |

## Summary

Milestone 3 of the roadmap: game content written in Lua, run by LuaJIT through sol2, and
reloaded while the game runs. The engine owns one Lua state per game. It loads the
game's scripts from a folder, and calls them:
- once at the start;
- after each tick;
- for each input event.

Scripts change the world through a `world` table: spawn and carve circles, fill
rectangles, spawn and push bodies, and ask what is where. They name materials by name.
The standard libraries that reach outside the game (`io`, `os`, `ffi`, `package`,
`debug`) are left out. `math.random` follows the world's seed.

F5, the engine's panel or Sonde reloads the scripts. A reload throws the Lua state away
and builds a new one; the world is untouched. If the new scripts fail to load, the old
ones keep running. An error in a script never stops the game: it is shown in the panel,
printed, and logged to Sonde. Lua never runs once per cell.

## Motivation

The game's content is meant to be data and small functions:
- potions, scrolls and items;
- what a stain does;
- monster behaviour;
- room templates.

Writing those in C++ means a rebuild and a restart for every change. Milestones 4 and 5
(the player, potions, monsters, the dungeon) are mostly this kind of content, so the
scripting layer and its rules come first.

**Goals:**
- Scripts can do in the world what the sandbox's tools and Sonde's `world_debug` can
  do, through a small `world` table.
- Editing a script and pressing F5 shows the change in a second, without losing the
  world.
- A script error is reported where it happened, and the game keeps running.
- A world driven by scripts is as deterministic as one without: the same seed and the
  same input give the same world ([0005](0005-rigid-bodies.md), D9).
- An agent can reload scripts and see their errors through Sonde.

**Not goals, for now:**
- C++ bindings of the game's own. A game adds Lua functions in milestone 4, when the
  player needs them; see "Open questions".
- Sprites from image files: bodies come from rows of characters (D8). Sprites need an
  image loader, a new dependency.
- Coroutines run by the engine (monster AI, milestone 5).
- Untrusted mods. Scripts are the game's own; the sandbox (D4) is against mistakes and
  hidden nondeterminism, not against an attacker.
- Stopping a script that loops forever. LuaJIT's instruction hooks don't run in compiled
  code, so a reliable time limit needs a watchdog thread; see "Open questions".
- Watching the files and reloading by itself (D10, C).

## Prior art

Opened on 2026-12-27, except where it says otherwise.

- **sol2** (<https://sol2.readthedocs.io/en/latest/>, the pages on exceptions, errors,
  safety and `state`). The site's "latest" is the documentation of 3.2.3; vcpkg pins
  3.5.0, so what it says was checked against the spike below where it matters.
  - Under LuaJIT, sol2 relies on LuaJIT to carry C++ exceptions. It doesn't define
    `SOL_EXCEPTIONS_SAFE_PROPAGATION` by itself: "It is your job to define it if you know
    that your platform supports it."
  - It advises `sol::protected_function` for calls into Lua. A `try`/`catch` around an
    unprotected call "is NOT enough".
  - `SOL_ALL_SAFETIES_ON` turns on argument and type checks for calls from Lua; they are
    off by default outside debug builds.
  - `open_libraries` takes the libraries to open, including `ffi` and `jit`; libraries
    left out aren't loaded.

  *Used:* protected calls (D7), safeties on (D7), only some libraries (D4).
- **LuaJIT 2.1** (<https://luajit.org/extensions.html>):
  - "Full" C++ exception interoperability on GCC and Clang with external unwinding: C++
    exceptions cross Lua frames, and Lua errors cross C++ frames with their destructors
    called. The page doesn't name arm64 macOS; the spike does.
  - `math.random` is a Tausworthe generator that "generates the same sequences from the
    same seeds on all platforms".
  - Nothing is said about the order of `pairs()`.

  *Used:* the interoperability (D7) and the generator (D5).
- **Factorio's Lua** (<https://lua-api.factorio.com/latest/auxiliary/libraries.html>,
  the page for 2.1.28), whose multiplayer needs every game to compute the same thing:
  - `io` and `os` are removed, "mostly to ensure determinism", and so are `loadfile`
    and `dofile`.
  - `pairs()` visits keys in the order they were inserted: Factorio changed its Lua to do
    that.
  - `math.random` is seeded from the map's seed, and `math.randomseed` does nothing.

  *Used:* the libraries removed (D4) and the seeded generator (D5). *Not suitable:*
  changing the Lua runtime to order `pairs()` (D5, B): Mote uses vcpkg's LuaJIT as it is.
- **Noita** (<https://noita.wiki.gg/wiki/Modding:_Lua_API>,
  <https://noita.wiki.gg/wiki/Modding:_Lua_Scripting>), LuaJIT 2.0.4:
  - Mods get the basic functions without `load`, `loadstring` and `require`, and the
    `table`, `string`, `math`, `bit` and `jit` libraries.
  - `io`, `os` and the rest come only when the player allows "unsafe mods".

  *Used:* the same safe set (D4), with an engine `require` confined to the game's
  folder.
- **Luau** (<https://luau.org/sandbox>):
  - It removes `io`, `package`, `dofile`, `loadfile` and bytecode loading.
  - `os` keeps only the clock and dates, and `debug` only `traceback` and `info`.
  - Each script gets its own globals, which fall back to read-only built-ins.

  *Used:* no bytecode loading (D4). *Not suitable:* separate globals for each script.
  Mote's scripts are one game's, and share one state.
- **Defold** (<https://defold.com/manuals/hot-reload/>):
  - A reloaded script is "re-executed in the running Lua environment".
  - Its `on_reload()` is called, and `init()` is not.
  - A module that returns a local table keeps its old values.

  *Used:* an `on_reload` hook (D6). *Not suitable:* re-running in the same state (D6,
  B), whose leftovers this design avoids.
- **lume.hotswap and lurker** (<https://github.com/rxi/lume>, `lume.lua` 2.3.0;
  <https://github.com/rxi/lurker>), for LÖVE. love2d.org refused the fetch (HTTP 403),
  so LÖVE's own documentation wasn't read.
  - lurker polls the files every half second and swaps changed ones in.
  - `lume.hotswap` patches the old module's tables with the new one's keys. Keys removed
    from the new version stay, and closures keep their old upvalues.

  *Not suitable:* patching in place (D6, B). *Watched:* polling the files (D10, C).

**A spike** (on the branch of this document, not kept): a program built against vcpkg's
`luajit` (the 2026-11-28 snapshot, LuaJIT 2.1) and `sol2` 3.5.0, at Mote's baseline,
in Debug on arm64 macOS, with `SOL_LUAJIT`. It found:
- **C++ exceptions do unwind through LuaJIT.** A C++ exception thrown under Lua frames
  is caught by C++ outside them. A Lua error raised under a C++ frame runs that frame's
  destructors. This is LuaJIT's "Full" interoperability.
- **A bound function's exception loses its message.** A bound function that throws
  `std::runtime_error("bad thing")` reaches Lua as the error "C++ exception".
  `luaL_error` keeps the message.
- **A call into Lua can lose its error.** `lua["fail"]()` called from C++ does nothing
  visible when `fail` raises an error. sol2 returns an error result, nothing reads it,
  and the C++ code carries on.
- **`pairs()` order changes between Lua states.** The 12 string keys `k1`…`k12` were
  visited in a different order by three states in the same process, and by three runs
  of the program. LuaJIT seeds its string hash at random for each state.
- **`math.random` repeats.** After `math.randomseed(42)` the first number was the same in
  every run: 0.95668963948039787.
- **No fused multiply-add.** `jit.status()` listed the optimisations `fold cse dce fwd
  dse narrow loop abc sink fuse`, without `fma`, so compiled code rounds floats as the
  interpreter does.

## Decisions

### D1. Where scripting lives

- **A (recommended): in the engine.** `mote::run()` owns the Lua state and calls the
  scripts, as it calls the `Game`. A game gives the folder of its scripts in its
  `RunConfig`. The example game then uses scripting only through the public API ("Use
  Mote on Mote"). Sonde, the panel and F5 can reload scripts without the game doing
  anything.
- B: in the game. Each game embeds LuaJIT and sol2 itself, and binds the world. That is
  the same work in every game, and the engine's tools (Sonde, the panel) can't see it.
- C: a separate library, `mote::scripting`, that a game links as well as the engine. It
  keeps LuaJIT out of games that don't script, but gains nothing over A until there is
  such a game.

*Decided (2026-12-27):* A, as recommended.

### D2. Whether the public API shows sol2

- **A (recommended): no.** LuaJIT and sol2 are PRIVATE to the engine, like Box2D. The
  public API adds the scripts' folder to `RunConfig`, and nothing else for now. A game
  that needs to add Lua functions of its own gets a way to do it in milestone 4, through
  a design of its own.
- B: `RunConfig` takes a callback that receives the `sol::state`, so a game can bind its
  own functions now. That puts sol2 and LuaJIT in every game's include path, and ties
  the API to sol2's types.

*Decided (2026-12-27):* A, as recommended.

### D3. When Lua runs

- **A (recommended): at fixed points of the loop, on the loop's thread.**
  - `on_start()`, once, after the world is made and before the game's `on_start`.
  - `on_tick()`, after each tick, after `World::step()` and before the game's
    `on_tick`.
  - `on_event(e)`, for each input event, after the engine's own keys and before the
    game's `on_event`.

  Each is a global function the scripts may define. `on_tick` runs once per tick, not
  per frame, so a script's effects follow the ticks and are deterministic (D5).
- B: once per frame. Frames vary with the machine, so a script would change the world a
  different number of times on each machine.
- C: an engine scheduler of coroutines, with `wait(ticks)`. Useful for monsters
  (milestone 5). It can be built on A when needed.

*Decided (2026-12-27):* A, as recommended.

### D4. Which libraries scripts can use

- **A (recommended): the libraries that stay inside the game.**
  - Opened: `base`, `math`, `string`, `table`, `bit` and `coroutine`.
  - Taken out of `base`: `dofile`, `loadfile` and `collectgarbage`; `load` and
    `loadstring` accept text only, not bytecode.
  - Not opened: `io`, `os`, `ffi`, `jit`, `debug` and `package`. Leaving `jit` closed
    doesn't turn the compiler off.
  - `require(name)` is the engine's own: it loads `name.lua` from the scripts' folder or
    a folder inside it, refuses `..` and absolute paths, and runs each file once per
    state.
  - `print` goes to the engine's log (D7).

  This is Noita's safe set. Taking out `os` also removes the clock, which is the commonest
  way to make a script nondeterministic.
- B: every library, as LuaJIT gives them. A typo can write files, and `ffi` can corrupt
  the engine's memory.
- C: A, plus `os.clock` for profiling. Sonde's marks measure time better, outside the
  script.

*Decided (2026-12-27):* A, as recommended.

### D5. Determinism

- **A (recommended): seeded randomness, and ordered iteration in the library.**
  - `math.random` keeps LuaJIT's generator, which is the same on every platform. It is
    seeded from the world's seed when the state is made, and after each reload.
    `math.randomseed` is taken away.
  - `pairs()` stays as it is, but its order changes from run to run (spike). The
    scripting guide says so. The engine adds `sorted_pairs(t)`, which visits the keys
    in order: numbers first, then strings.
  - A determinism test runs a scripted world twice, each with a fresh Lua state, and
    compares the worlds. The order changes between states (spike), so a script whose
    effect depends on `pairs()` order fails it.
- B: make `pairs()` visit keys in insertion order, as Factorio does. That means changing
  LuaJIT itself, and keeping a patch to vcpkg's port.
- C: say nothing, and let content authors find out. Replays and the determinism tests of
  0005 would fail with no clear cause.

*Decided (2026-12-27):* A, as recommended.

### D6. What a reload keeps

- **A (recommended): a new state each time.**
  - A reload builds a new Lua state, opens its libraries, binds `world`, and runs
    `main.lua`. It then calls the new scripts' `on_reload()` if they have one, and
    otherwise their `on_start()`.
  - If any of that fails, the new state is thrown away and the old one keeps running.
  - The world is C++ and isn't touched. Whatever Lua kept in its own variables is lost.
  - The engine calls scripts only by the names of their global functions, looked up at
    each call. It never keeps a Lua function between calls, so nothing calls old code
    after a reload. Milestone 4's handlers (`on_shatter`) follow the same rule: C++
    keeps the item's name, not its function.
- B: run the changed files again in the same state (Defold, `lume.hotswap`). Lua's
  variables survive, but functions and keys removed from a file stay behind, and old
  closures keep old values. Which code runs after a few reloads is hard to tell.
- C: A, plus a table `keep` that survives reloads. Copying it between states means
  copying any value, functions included. Worth doing when a script needs it.

*Decided (2026-12-27):* A, as recommended.

### D7. Errors

- **A (recommended): every call into Lua is protected, and every error is reported.**
  - The engine calls Lua through one function. It makes a protected call with a
    traceback, and checks the result.
  - An error goes three ways:
    - to standard error;
    - to the panel, which shows the last error and a count;
    - to Sonde, as a log event at the Error level, in the category `lua`.
  - The hook that failed runs again on the next tick. An error repeated every tick is
    counted but printed once, so the log stays readable.
  - The bound functions check their arguments, and report a mistake with a Lua error
    naming the function and the argument: `world.spawn_circle: no material "snad"`.
    They catch C++ exceptions and turn them into Lua errors with the same message, since
    a C++ exception reaches Lua as "C++ exception" (spike).
  - sol2 is built with `SOL_ALL_SAFETIES_ON`. The cost is a check per argument, per call,
    and Lua never runs per cell.
- B: an error turns off the hook that raised it until the next reload. An error per tick
  can't flood anything, but a hook that fails once by chance stays off with no sign
  beyond the log.
- C: an error stops the game. Simple, but each mistake in content costs a restart: the
  opposite of what reloading is for.

*Decided (2026-12-27):* A, as recommended.

### D8. The `world` table

- **A (recommended): the `World` API, with materials by name.** It mirrors what the
  sandbox and `world_debug` can do:
  - Size and time: `world.width()`, `world.height()`, `world.tick()`, `world.seed()`.
  - The grid:
    - `world.material_at(x, y)` returns a name;
    - `world.count(x, y, radius, name)`;
    - `world.spawn_circle(x, y, radius, name)`;
    - `world.carve_circle(x, y, radius)`;
    - `world.fill_rect(x0, y0, x1, y1, name)`.
  - Bodies:
    - `world.spawn_box(x, y, w, h, name)` and `world.spawn_ball(x, y, radius, name)`;
    - `world.spawn_body(x, y, rows, legend)`. Rows of characters draw the body; the
      legend names the material of each character, and a space is air. For example:

      ```lua
      world.spawn_body(100, 40, { " ## ", "####", " ## " }, { ["#"] = "wood" })
      ```
    - `world.body_at(x, y)`; `world.body(id)`, which returns a table of `BodyState`'s
      fields or nil; `world.push_body(id, ix, iy)`.

  Body ids are numbers, and 0 is none. Names cost a lookup per call. Ids would change
  when a game adds a material.

  This differs from the initial design's API in four places:
  - Materials are names, not `Materials.ACID` ids.
  - `carve_circle` has no blast force, because `World` has none yet.
  - `spawn_pixel_body(sprite_path, …)` becomes `spawn_body` with rows, because sprites
    need an image loader.
  - `apply_explosion_impulse` waits for milestone 4.
- B: the initial design's API as written. It needs sprite loading and a blast force now,
  for no content that uses them yet.
- C: materials by id, with a `materials` table of names to ids. Faster, but a script that
  keeps an id breaks when the game adds a material.

*Decided (2026-12-27):* A, as recommended.

### D9. Where scripts are, and how they are found

- **A (recommended): a folder named in `RunConfig`, the source folder in development.**
  - `RunConfig::scripts` is a folder, and its `main.lua` is run first. An empty path
    means no scripts.
  - The examples set it to their source folder, through a compile definition, so an
    edit followed by F5 needs no build.
  - A `--scripts DIR` option on the command line overrides it.
  - Packaging scripts for release waits for a release.
- B: CMake copies the scripts next to the executable. Each edit then needs a build
  before it can be reloaded, which defeats reloading.
- C: scripts compiled into the executable. The same problem as B, and worse.

*Decided (2026-12-27):* A, as recommended.

### D10. What reloads the scripts

- **A (recommended): F5, the panel, and a Sonde object `lua`.**
  - The engine takes F5 before the game sees it.
  - The panel gets a "Reload scripts" button, beside the scripts' state.
  - Sonde gets an object, `lua`, with:
    - properties `loaded` (whether a state is running), `reloads`, `errors` and
      `last_error`;
    - a method `reload`, which returns true, or false and the error.

  The initial design's `world_debug.reload_lua` is this method, on the object that is
  about Lua.
- B: A, with the reload on `world_debug`, as the initial design has it. `world_debug`
  is about the world. The scripts' state needs properties of its own, and a separate
  object keeps them together.
- C: A, plus watching the folder and reloading when a file changes (lurker). It saves a
  key press, but it also reloads half-saved files, in the middle of play. Easy to add
  later.

*Decided (2026-12-27):* A, as recommended.

### D11. Running Lua from Sonde

- **A (recommended): yes, in builds with Sonde.** `lua.run(code)` runs a chunk in the
  game's state, on the loop's thread, between ticks. It returns the chunk's results as
  text, or the error.
  - An agent sets up a scene in one call, and checks the scripts' state without new
    C++.
  - Sonde is only in the `dev` preset, and it listens only on the local machine.
  - The chunk has the same libraries as the scripts (D4), so it can't reach files.
- B: no. Every scenario an agent wants needs a `world_debug` method in C++.

*Decided (2026-12-27):* A, as recommended.

## Design

### The public API

```cpp
struct RunConfig
{
    // ... as now ...
    /// The folder of the game's Lua scripts: main.lua is run first (design 0006). Empty:
    /// no scripts.
    std::filesystem::path scripts = { };
};
```

Nothing else in the C++ API changes. `World` gains nothing for Lua: the bindings use
its public functions.

### The Lua API

```lua
-- Hooks: global functions the scripts may define (D3, D6).
function on_start() end
function on_tick() end
function on_event(e) end -- e.type, e.x, e.y, e.button, e.key
function on_reload() end

-- The world (D8).
world.width(), world.height(), world.tick(), world.seed()
world.material_at(x, y)                 --> "sand"
world.count(x, y, radius, "water")      --> number
world.spawn_circle(x, y, radius, "sand")
world.carve_circle(x, y, radius)
world.fill_rect(x0, y0, x1, y1, "stone")
world.spawn_box(x, y, w, h, "wood")     --> id, or 0
world.spawn_ball(x, y, radius, "stone") --> id, or 0
world.spawn_body(x, y, rows, legend)    --> id, or 0
world.body_at(x, y)                     --> id, or 0
world.body(id)                          --> { x, y, angle, vx, vy, spin, cells, mass, awake }, or nil
world.push_body(id, ix, iy)             --> true, or false for no such body

-- Libraries (D4, D5).
require("items.potions")  -- scripts/items/potions.lua, once
sorted_pairs(t)
math.random(...)          -- seeded from the world's seed
print(...)                -- to the engine's log
```

`e.type` is the same name as in `mote::Event`: `"mouse_down"`, `"mouse_up"`,
`"mouse_move"`, `"key_down"` or `"key_up"`.

### The loop

The loop of 0003 (D7), with the hooks of D3:

```text
start:        world made -> Sonde -> window -> scripts load, Lua on_start -> game.on_start
each frame:   Sonde pump -> events (F5 reloads; then Lua on_event -> game.on_event)
              -> ticks: world.step() -> Lua on_tick -> game.on_tick -> draw
```

A reload asked for from Sonde or the panel happens between ticks, on the loop's thread,
like everything else.

### Inside the engine

- `src/scripts.h` and `src/scripts.cpp` hold `class Scripts`. It owns the state, loads,
  reloads, calls the hooks through the protected call of D7, and keeps the error count
  and the last error.
- `src/lua_world.cpp` binds `world`. It catches every C++ exception and raises a Lua
  error with its message.
- `LoopState` gets a reload request, which the panel and Sonde set.
- `Introspection` gets the `lua` object.

### Dependencies and build

- `vcpkg.json` adds `luajit` and `sol2`, both MIT, which design 0002 expected.
- LuaJIT comes through pkg-config (`luajit.pc`), as vcpkg installs it. sol2 comes through
  its CMake package. Both are PRIVATE to `mote_engine`.
- The engine is built with `SOL_LUAJIT=1` and `SOL_ALL_SAFETIES_ON=1`.
- No exception-propagation flags are set; the spike showed LuaJIT's unwinding is enough.
  CI's Linux job confirms it with GCC.

### The sandbox

`examples/sandbox/scripts/main.lua` shows the API:
- R rains sand on the pointer;
- B drops a small wooden body drawn in rows;
- `on_tick` keeps a counter in the panel's log every 600 ticks.

It is short, and it is the example the guide shows.

### Tests

- **Libraries:** a script can't reach `io`, `os`, `ffi`, `debug` or `package`, and `load`
  refuses bytecode.
- **`require`:** it loads from the folder once, and refuses `..` and absolute paths.
- **Errors:**
  - an error in each hook is reported, with the file and line, and the next tick runs;
  - a bad argument reports the function and the argument;
  - a C++ exception in a binding keeps its message.
- **Reload:**
  - a reload keeps the world, runs `on_reload`, and replaces the functions;
  - a failed reload keeps the old scripts running.
- **Determinism:**
  - two worlds driven by the same scripts, each with a fresh state, match after 1000
    ticks;
  - `math.random` repeats for the same world seed;
  - `sorted_pairs` visits keys in order.
- **Through Sonde:**
  - `lua.reload` and `lua.run` work, and report errors;
  - the properties follow the state.

## Implementation notes

All in "Implement design 0006: scripting in Lua" (2026-12-27).

- **Where the tests are.** `Scripts` is inside the engine (D2), and the tests need a
  world with no window, so `run()` can't drive them. They are in a second test program,
  `mote-internal-tests`, which sees `src/`. `mote-tests` still uses the public API only.
  A game will want to test its own scripts the same way; that is for the design of
  milestone 4, with the game's own bindings.
- **Bindings.** The `world` table is bound with sol2. Each function takes its arguments as
  `sol::variadic_args` and checks them itself, so a mistake names the argument, as D7
  asks; sol2's own messages give only the stack position. `require`, `print`'s output,
  the hooks and `lua.run` use the Lua C API directly, around `protected_call`, which is
  the one way C++ calls Lua.
- **A Lua error inside a binding** is raised with `luaL_error`, outside any `catch`
  block. LuaJIT's unwinding runs the C++ destructors on the way out, as the spike showed.
- **`math.random`'s seed** is the world's seed's low 53 bits: LuaJIT seeds from a
  double, which holds no more exactly.
- **`print`** writes to standard output and Sonde's log. The engine has no log of its
  own, and the panel shows the scripts' state and last error, not their output. The
  sandbox's script prints a line every 600 ticks there, in place of the panel.
- **`lua.reload` fails with the error**, where D10 says "returns false and the error".
  Sonde's values are single numbers, strings and booleans, so a failed call is the way to
  carry the error; it is also what an agent sees first.
- **A new mark, `tick.scripts_done`,** follows `on_tick`, so the scripts' cost shows in
  `sonde marks`. In the sandbox, with sand raining from the script, `on_tick` took 21 µs
  a tick at p50 and 62 µs at most, over 300 ticks.
- **`spawn_body`'s rows may differ in length;** the short ones are padded with air.
- **`on_reload` failing** counts as a failed reload: the new state is thrown away, as D6
  says, though whatever `on_reload` did to the world before its error stays.
- **Checked through Sonde** in the `dev` sandbox:
  - `lua.run` with expressions, statements and errors;
  - a cart dropped by playing a key event to the script;
  - a broken file refused, with the old scripts still running;
  - a hook failing every tick: 121 errors counted, one logged;
  - the fixed file reloaded, and `on_reload` run;
  - `print` and errors in Sonde's log.
- **Not checked by eye:** F5 and the panel's button. Sonde can't send key presses or
  clicks yet (docs/rough-edges.md). Both call the same `Scripts::reload` that Sonde's
  `lua.reload` does.
- **LuaJIT's unwinding on Linux:** in an arm64 Ubuntu 24.04 container with GCC, all 47
  tests pass, the ones whose errors cross LuaJIT included. CI's Linux job checks x64.
- **The determinism test works:** with `pairs` in place of `sorted_pairs` in its script,
  it failed three runs out of three.
- **sol2 checked no argument, safeties or not,** until "Fix the crash on a method called
  with a dot" (2027-01-01). With LuaJIT 2.1, sol2 3.5 lets C++ exceptions propagate
  through Lua by default, and then skips its check before a call; its check during one
  is disabled in its source (`#if 0` in `sol/stack.hpp`). So `SOL_ALL_SAFETIES_ON` alone
  didn't give what D7 decided, and a method called with a dot read a missing `self` and
  crashed the game. The engine now also defines `SOL_EXCEPTIONS_ALWAYS_UNSAFE`: the
  checks run, and sol2 catches a C++ exception at the boundary and raises it as a Lua
  error. The roguelike's ticks, timed in the release build before and after, were the
  same within 0.1 ms.

## Open questions

- How a game adds Lua functions of its own (the player, in milestone 4): a registration
  API in `mote/scripts.h` that hides sol2, or a narrow view of the state.
- A time limit for a script that loops forever: a watchdog thread that sets a flag, which
  a hook in the interpreter checks. Compiled loops don't run hooks, so it would also need
  the JIT turned off while a limit is being enforced.
- Whether the bindings' safety checks (`SOL_ALL_SAFETIES_ON`) cost anything the marks can
  see; they should not, since Lua is called per tick and per event, not per cell.
- Whether `sorted_pairs` should be the default, replacing `pairs` and keeping the raw one
  as `unordered_pairs`.

## References

- The initial design document (not in the repository), sections 4, 4.1 and 4.2, and the
  milestones in section 7.
- [0003](0003-the-pixel-grid.md), D7: the loop, `Game` and `RunConfig`.
- [0005](0005-rigid-bodies.md), D9: determinism, and the bodies the API spawns.
- `include/mote/game.h`, `src/run.cpp`, `src/introspection.cpp`.
