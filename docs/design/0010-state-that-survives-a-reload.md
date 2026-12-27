# 0010: State that survives a reload

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-27 |
| **Updated** | 2026-12-27 |
| **Implemented in** | "Implement design 0010: state that survives a reload" (2026-12-27) |
| **Updates** | [0006](0006-scripting.md) (D6, what a reload keeps) |
| **Related** | [0009](0009-stains-weapons-and-potions.md) (the roguelike's state, and its implementation notes) |

## Summary

A reload builds a new Lua state (design 0006, D6), so a game's scripts lose everything
they kept: the roguelike's player id, health, stains and bottles in flight. This adds a
global table `keep`, whose contents the engine copies from the old state into the new
one at a reload, before `main.lua` runs (D1, D3). It holds plain data: numbers, strings,
booleans and tables of them, shared and cyclic tables included. A function or a
coroutine in it fails the reload, with the path to it, and the old scripts keep running
(D2). The roguelike keeps its state there, and its `on_reload` no longer searches the
world for the player (D4).

## Motivation

Design 0006 chose a new state at each reload, so that no old code runs after one, and
named this table as its option C: "Worth doing when a script needs it." Design 0009's
roguelike needs it:
- a reload left `game.health` nil, and `on_ui` failed every frame;
- before 0009, `on_tick` failed every tick on a nil `game.player`;
- the workaround, in 0009, finds the player again with `world.bodies_in` over the whole
  world, and starts health and stains afresh. A game with monsters, an inventory and
  identified potions would lose all of them at each F5.

It is recorded in [rough-edges.md](../rough-edges.md) and the roadmap.

**Goals:**
- What a script puts in `keep` is there, unchanged, after a reload.
- A script that keeps something that can't be copied learns which value, and the game
  goes on with the old scripts.
- No old code runs after a reload: design 0006's reason for a new state still holds.

**Non-goals:**
- Saving a game to disk. `keep` could be what a save writes, but saving needs the world
  too: a design of its own.
- Keeping functions, closures or coroutines.

## Prior art

- **Factorio's `storage`** ([Factorio's API, "Storage"](https://lua-api.factorio.com/latest/auxiliary/storage.html);
  `global` before 2.0). A mod's global table, saved and loaded with the game. It holds
  nil, strings, numbers, booleans, tables, and references to the game's objects.
  Functions "will throw an error when saving". Metatables are dropped, unless the mod
  registers them by name. Cycles are handled; the page doesn't say whether a table
  reached from two places stays one table. *Used:* plain data, functions refused,
  metatables dropped. Mote's ids are numbers already, so there are no object references
  to keep.
- **lume's `hotswap`** ([rxi/lume](https://github.com/rxi/lume), its README). It
  "Reloads an already loaded module in place", in the same state. *Not suitable:*
  design 0006 decided against reloading in the same state (D6, option B).
- **Design 0006's option C** (D6): a table that survives reloads, copied between
  states. That is this design.

## Decisions

### D1. The shape

- **A (recommended): a global table `keep`.** It is there in every state, empty at the
  start. At a reload, the engine copies the old state's `keep` into the new one. A
  script keeps what it wants by putting it there: `keep.game = keep.game or {}`. It is
  one name to learn, and reading it needs nothing new: Sonde's `lua.run` sees it.
- B: `on_reload(kept)` gets a copy of what the old state returned from a hook
  `on_unload()`. Two hooks to write, and the state is in no global for `lua.run` to
  read.
- C: `keep.save(name, string)` and `keep.load(name)`: the scripts turn their state into
  text and back. It needs no copying of tables in C++, but every game writes a
  serialiser.

*Decided (2026-12-27):* A, as recommended.

### D2. What can be kept

- **A (recommended): plain data; anything else fails the reload.** nil, booleans,
  numbers, strings, and tables whose keys are numbers, strings or booleans. A table
  reached from two places is one table in the new state too, and cycles are kept.
  Metatables are dropped. A function, a coroutine or a userdata, or a table as a key,
  fails the reload with the path to it: `keep.game.bottles[4].on_hit is a function`. The
  old scripts keep running, as after any failed reload (design 0006, D6).
- B: what can't be copied is left out, with a warning in the log. The reload works, and
  the game finds a hole in its state later, far from the cause.
- C: functions too, by `string.dump` and `load`. That is bytecode, which design 0006
  (D4) keeps out of scripts, and a function's upvalues aren't copied.

*Decided (2026-12-27):* A, as recommended.

### D3. When it is copied

- **A (recommended): before `main.lua` runs.** The new state's libraries, `world` and
  `ui` are bound, then `keep` is copied in, then `main.lua` runs, then `on_reload`. A
  module can read `keep` as it loads: `game = keep.game or {}` at the top of
  `main.lua` works on a first start and after a reload alike.
- B: after `main.lua`, before `on_reload`. `main.lua` would see an empty `keep`, and
  everything that reads it must wait for a hook.

*Decided (2026-12-27):* A, as recommended.

### D4. The roguelike

- **A (recommended): its state in `keep`.** `main.lua` keeps `game` in `keep.game`: the
  player's id, health, stains, the chosen potion, the bottles in flight. `on_reload`
  only prints. The search of design 0009 for the player goes. Its potion kinds are
  plain tables, so bottles in flight keep theirs.
- B: keep the search as well, as a fallback. Two ways to the same state, and the second
  hides a mistake in the first.

*Decided (2026-12-27):* A, as recommended.

## Design

This section is the design as decided.

### In the engine

`Scripts::make_state` takes the old state, if there is one. After binding `world` and
`ui`, and before running the prelude and `main.lua`, it copies the old state's global
`keep` into the new state's, or makes an empty table:

- The copy walks the old table depth first, and builds the new one with the Lua C API.
  A table it has seen (by `lua_topointer`) maps to the copy already made, so shared and
  cyclic tables stay so.
- Values are copied by type: nil, booleans, numbers and strings as they are; tables as
  above; anything else is an error with the path, built as the walk goes
  (`keep.game.bottles[4].on_hit`).
- The walk is iterative, with an explicit stack, so a deep table can't overflow C's
  stack. It checks Lua's stack with `lua_checkstack`.
- Strings are copied with their length: they may hold zeros.
- An error makes `make_state` fail, and the reload fails as when `main.lua` doesn't
  load: reported, and the old state kept.

`start()` makes a state with an empty `keep`: a first start keeps nothing.

### In Lua

```lua
-- main.lua
keep.game = keep.game or { health = 100, stains = {}, bottles = {} }
game = keep.game

function on_start()
    level.build()
    game.player = world.spawn_character(level.start.x, level.start.y, player)
end

function on_reload()
    print("reloaded; health " .. game.health)
end
```

### Tests

- A reload keeps numbers, strings, booleans, nested tables, a table reached from two
  places (still one table), a cycle, and a string with a zero in it.
- A metatable is dropped.
- A function, a coroutine or a table as a key in `keep` fails the reload with its path,
  and the old scripts keep running with their `keep`.
- `start()` starts with an empty `keep`.
- `main.lua` sees `keep` as it loads.
- The roguelike: a reload keeps the player's health and stains, and the game goes on.

## Implementation notes

"Implement design 0010: state that survives a reload" (2026-12-27):
- The copy is `copy_keep`, in `src/keep.cpp`, with the Lua C API. `make_state` takes the
  old state and calls it after binding `world` and `ui`, before the prelude and
  `main.lua`, as D3 decided.
- A failed reload's error started "reloading main.lua". It now starts "reloading the
  scripts", since a reload can fail in copying `keep` too:
  `reloading the scripts: copying keep: keep.game.oops is a function: keep holds only
  nil, booleans, numbers, strings and tables`.
- The roguelike's `main.lua` keeps `game` in `keep.game`. Its `on_reload` only prints.
  A test reloads it with the player stained by acid and a bottle of oil in flight: the
  player, health, stains and chosen potion are the same after it, and the bottle still
  breaks and spills.
- Checked through Sonde, on `mote-roguelike`: drinking acid, then `lua.reload`, gave
  `3, 80.8, 0.79, 3` (player, health, acid, potion) before and `3, 80.6, 0.78, 3` after,
  and health went on falling. `keep.game.oops = function() end`, then `lua.reload`,
  failed with the error above, and the game ran on; with it removed, the reload worked.

## Open questions

- **A limit on size.** A script could keep a huge table, and each reload would copy it.
  None is set: a reload is a developer's action, and a slow one shows the cost.

## References

- `src/scripts.cpp`: `make_state` and `reload`.
- Design 0006, D6: what a reload keeps.
- `examples/roguelike/scripts/main.lua`: the state to keep.
