# 0064: Small additions to the scripting API

| | |
|---|---|
| **Status** | Implemented |
| **Implemented in** | "Implement design 0064: small additions to the scripting API" (2026-12-31) |
| **Created** | 2026-12-31 |
| **Updated** | 2026-12-31 |
| **Updates** | [0025](0025-visual-particles-and-wind.md) (D1: the specks in Lua), [0006](0006-scripting.md) (D2: marks for scripts; D4: `lua.reload`'s reason), [0009](0009-stains-weapons-and-potions.md) (D3: tabs in the `ui` table) |
| **Related** | [0002](0002-layout-build-and-dependencies.md) (timing marks), [0057](0057-magic.md) (the tome's tab), [0051](0051-history-and-the-dead.md) (the history window) |

## Summary

Four things scripts and agents lack, each a small addition that changes nothing that
exists:

- **`world.specks(x0, y0, x1, y1)`** (D1): the specks in a rectangle, each with its
  place, speed, kind, colour and life. Today Lua and Sonde can only count them.
- **`mark(name, id)`** (D2): a timing mark from a script, for `sonde marks`, so a
  stretch of Lua can be timed. Scripts have no clock, on purpose.
- **`ui.tabs(id, labels)`** (D3): a row of tabs over Dear ImGui's tab bar, giving the
  one chosen. The roguelike fakes tabs with buttons in two windows.
- **`lua.reload` says why it failed** (D4), as a result rather than an error, with
  Sonde's `callForValues`.

## Motivation

Four open rough edges in `docs/rough-edges.md`, each checked against `main` on
2026-12-31:

- **"Neither Lua nor Sonde can list the specks, only count them"** (2026-12-28).
  Checking design 0027's sparks, the only way to see where they went was to grab
  `render.cells` 80 times and look for their colours, which gave no speeds.
  `World::specks()` is C++ only.
- **"A script can't time anything"** (2026-12-30). Measuring how long the roguelike
  takes to make a world, which is Lua, the answer was the difference of two timings of
  whole Sonde calls, about 100 ms each. `MOTE_MARK` is C++ only.
- **"The scripts' `ui` has no tabs"** (2026-12-31). Design 0057 (D7) puts the tome in "a
  Tome tab" of the guild's and the shrine's windows; it follows their buttons instead,
  and the shrine's window is taller than its blessings. The history window
  (`history.lua`) fakes three tabs as buttons marked "> ".
- **"Sonde: a port method returns one plain value, so it can't say 'false,
  because…'"** (2026-12-27). Design 0006 (D10) has `lua.reload` return false and the
  error; it throws instead. Sonde 1.28.0 added `PortMethod::callForValues`, and what is
  left is Mote's to do.

## Prior art

- **`World::specks()`** (design 0025): each speck's `x`, `y`, `vx`, `vy`, `particle`,
  `colour` and `life`. *Used* for D1, as it is.
- **`world.character(id)`** gives a table of its state. *Used*: a speck is a table of the
  same kind.
- **Sonde's marks** (`sonde/marks.h`, 1.31.0): `Sonde::mark(name, id)` with a string or
  number id, cheap, kept in a ring a thread; `sonde marks --legs A,B` times the gaps.
  *Used* for D2, through `MOTE_MARK`'s build switch.
- **The guide's "What scripts can use"**: `os`, `debug` and the clock are left out "so
  that a script can't reach files, memory or the clock". *Used* for D2: a mark gives no
  time back to the script, so a game can't come to depend on it.
- **LÖVE's `love.timer.getTime()`** gives scripts a wall clock. *Not suitable*, for the
  reason above.
- **Dear ImGui 1.93.1's tab bar**: `BeginTabBar(id)`, `BeginTabItem(label, nullptr,
  flags)` true for the tab shown, `ImGuiTabItemFlags_SetSelected` to choose one from
  code. ImGui keeps which tab is chosen by the bar's id. *Used* for D3.
- **Sonde 1.31.0's `PortMethod::callForValues`**: a method returns named values, shown by
  `object_invoke` as a map; a throw still fails the call. *Used* for D4.

## Decisions

### D1. The specks in Lua

- **A (recommended): `world.specks(x0, y0, x1, y1)`, the specks in a rectangle,** corners
  included, as a list of tables: `x`, `y`, `vx`, `vy` in cells and cells a second,
  `kind`, the particle's name as `world.emit` takes it, `colour` as `{ r, g, b }`, and
  `life` in ticks. A rectangle keeps the answer to what is asked about: there may be
  8,192 specks. Sonde reaches it through `lua.run`.
- B: `world.specks()`, all of them. Simplest, and a list of thousands of tables for a
  question about one flame.
- C: A, and a Sonde object `specks` whose rows `model_read` gives. Easier for an agent
  than formatting a Lua table, and a second way to the same thing; it can come when a
  check wants it.

*Decided (2026-12-31):* A, as recommended.

### D2. Timing a script

- **A (recommended): `mark(name, id)`, a global function,** that takes a timing mark
  through `MOTE_MARK`: in a build with Sonde, `sonde marks` sees it; without, it does
  nothing. `id` is a string or a whole number, the tick if left out. It returns nothing,
  so a script learns no time from it, and a game can't depend on it.
- B: a clock for scripts, `os.clock` or `time()`. Times anything from inside, and opens
  what the guide keeps shut: a game whose result depends on how fast it runs.
- C: as now: time a script from outside, by Sonde calls. A difference of two noisy
  numbers.

*Decided (2026-12-31):* A, as recommended.

### D3. Tabs in the `ui` table

- **A (recommended): `ui.tabs(id, labels, select)`,** a row of tabs from the list of
  labels; it returns the label of the one shown, and the game draws that tab's content
  after it, in the same window. ImGui keeps which is shown; `select`, a label, shows
  that one from the script, as when a window opens on a given tab. The tome becomes the
  guild's and the shrine's "Tome" tab, and the history window's three tabs are tabs.
- B: `ui.tabs(id, { Guild = function() … end, … })`, each tab's content a function.
  Keeps the content with its tab, and makes a window's drawing a nest of functions where
  it is now a list of calls.
- C: `ui.section(label)`, a collapsing header. Shortens a window, but the sections are
  all open at once, which isn't what design 0057 asked for.

*Decided (2026-12-31):* A, as recommended.

### D4. `lua.reload`'s answer

- **A (recommended): `{ ok, error }`, with `callForValues`.** `ok` is true, or false with
  `error`, the message; a reload that fails is an answer, not a failed call, as design
  0006 (D10) meant. An agent reads `ok` rather than catching an error.
- B: as now: a failed reload throws, and the error is the message. It works; the rough
  edge closes as not worth changing.

*Decided (2026-12-31):* A, as recommended.

## Design

**Specks.** `world.specks(x0, y0, x1, y1)` (`lua_world.cpp`) filters `World::specks()`
by the rectangle, and builds a table each. Without the four arguments it raises an
error naming them.

**Marks.** `mark(name, id)` is bound with the base functions (`scripts.cpp`). It calls
`MOTE_MARK(name, id)` with a string, or the whole number as one; with no id, the tick.
A name over 32 bytes is cut by Sonde, which says so in the mark. The roguelike marks the
making of a world in `worlds.create`, `lua.world.start` and `lua.world.done`, so `sonde
marks --legs lua.world.start,lua.world.done` times it.

**Tabs.** In `bind_ui`: `BeginTabBar(id)`; for each label, `BeginTabItem(label, nullptr,
flags)`, with `SetSelected` for `select`, and `EndTabItem` at once; `EndTabBar`. It
returns the label whose item was shown. It errors outside a window, as `ui.button`
does, and for an empty list.

**Reload.** The `lua` object's `reload` (`introspection.cpp`) sets `callForValues`,
returning `{ ok = true }` or `{ ok = false, error = message }`.

**Tests:** `world.specks` gives the specks in a rectangle and none outside it, with their
kinds' names; `mark` is accepted with a string, a number and no id, and rejects other
types; `ui.tabs` outside a window errors, and in one returns a label (through the
roguelike's tests' `on_ui` frame); `lua.reload` of a script with an error gives `ok`
false and the message.

**Checked through Sonde:** `world.specks` round a burning brazier; `sonde marks --legs`
over the roguelike making a world; a screenshot of the guild's window with its Tome
tab; `lua.reload` with an error.

**Docs:** `scripting.md`'s world table, a line on `mark` in "What scripts can use", the
ui table, and the `lua` object in "Through Sonde"; `developing.md`'s Sonde section and
the `checking-mote` skill's table; the changelog; the four rough edges move to "Fixed".

## Implementation notes

From "Implement design 0064: small additions to the scripting API" (2026-12-31):

- **`world.specks` takes whole cells,** as every rectangle in the `world` table does, and
  counts a speck whose cell is inside, corners included, either way round. A character's
  centre is not a whole number, so a probe round the player uses `feet_x` and `feet_y`.
- **`mark` with no id, or a nil one, takes the tick.** A first version read a missing id
  through an empty `sol::object`, which has no Lua state, and crashed; the test caught it.
- **`ui.tabs` takes a nil `select` as none,** so `select` can be a condition's result, as
  in `frames == 3 and "Tome" or nil`. Before Dear ImGui has drawn the bar once, it
  answers the first label.
- **The shrine's window calls the tome itself.** `temple.window(game, slots)` and
  `guild.window` draw `magic.window` in their Tome tab; `main.lua` no longer draws it after
  them.
- **The history window's tab follows the tab bar.** `history.window` asks for
  `{ what = "tab" }` when the tab shown differs from `c.tab`, so `main.lua` keeps it as
  before.
- **`lua.reload` is tested through Sonde, not a unit test.** Mote's tests have no harness
  for its Sonde objects. A reload with `local = 1` added to `main.lua` answered
  `{"error":"reloading the scripts: main.lua:1937: '<name>' expected near '='…","ok":false}`,
  and the next, with it taken out, `{"ok":true}`.
- **Checked through Sonde:**
  - `world.specks` over six sparks emitted above the player gave all six, with
    kind `spark`, `vy` -20, life 50 and colour (255, 200, 90), and none in a rectangle
    beside them. The design named a brazier; sparks made on the spot were simpler to
    count.
  - `sonde marks --legs lua.world.start,lua.world.done` over three worlds made gave a
    median of 287 ms.
  - The shrine's, the guild's and the history windows showed their tabs; a click on a
    tab showed it, the tome's "Page 2: write" in the shrine's Tome tab wrote page 2, and
    the history window's "The world" set `keep.chronicle.tab` to `world`.
- **`quick_guild()`** was added beside `quick_temple()` to reach the guild's window for
  the check: the first settlement's guild, with its window open.
- **A run of its own needs a fresh saves folder.** Worlds made in one run through Sonde
  were opened by the next. `sonde --app roguelike start -- --saves DIR` gives a run its
  own; developing.md and the `checking-mote` skill now say so.

## Alternatives considered

- **One design each.** Each is a few lines, none depends on another, and together they
  are one review, as design 0062 was.

## References

- `docs/rough-edges.md`: the four entries.
- `include/mote/world.h` (`World::specks`), `include/mote/marks.h` (`MOTE_MARK`).
- `src/scripting/lua_world.cpp` (`bind_ui`), `src/introspection/introspection.cpp` (the
  `lua` object).
- `examples/roguelike/scripts/guild.lua`, `magic.lua`, `history.lua`: the windows.
