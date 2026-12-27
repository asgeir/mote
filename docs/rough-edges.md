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

- **2026-12-27: Sonde: a port method returns one plain value, so it can't say "false,
  because…".** Design 0006 (D10) has `lua.reload` return false and the error. A
  `Sonde::Value` is a bool, number or string, so a failed reload throws, and the agent
  sees `reload threw: reloading main.lua: main.lua:45: '=' expected near 'is'`. That
  works, but a method that has a result and a reason (`{ok, error}`, `{id, warnings}`)
  can't return both. Fix: let a method return `Sonde::Values` (a map), as properties
  do.
- **2026-12-27: A game can't run its scripts without a window.** The scripts (design
  0006) run only inside `mote::run()`, which opens a window, so their tests use the
  engine's internal `Scripts`, in a test program that reaches into `src/`
  (`mote-internal-tests`). The example game will need the same thing to test its potions
  and monsters. Fix: a public, headless way to run a world with its scripts, a tick at a
  time, without sol2 in the API (design 0006, D2). It belongs in the design of
  milestone 4, with the game's own Lua bindings.
- **2026-12-27: Sonde: a table row with more cells than headers is padded with an empty
  header, without a word.** `pixel_bodies` (design 0005) gave 10 cells a row and 9
  headers, by mistake; `sonde call model_read '{"object":"pixel_bodies"}'` returned the
  headers with a tenth, `""`, and no warning, so the mistake showed only by reading the
  headers against the cells. Fix: `model_read` (or `Sonde::PortRows` when the port
  builds it) reports rows whose width doesn't match the headers.
- **2026-12-27: Sonde: `model_read` has no compact form for reading a table.** Each cell
  comes back as `{"display": "…"}` inside each row's `"cells"`, after a line of prose, so
  reading `pixel_bodies` from the command line took a Python one-liner that cut the
  JSON out of the output. Fix: a `--json`-clean output, or a compact form (headers once,
  then a list of values a row), for agents and scripts.

- **2026-12-27: Sonde: a game can't be given mouse input or screenshotted.** Checking the
  sandbox's brush (design 0003) needed a click and a drag in the SDL window; Sonde's
  input and window tools work on Qt windows only, so the brush was checked only through
  `world_debug.spawn_circle`, which it calls. Fix: synthetic input and screenshot hooks
  an embedding application implements (the maintainer has asked the Sonde session for
  them). The bodies' wireframe overlay (design 0005) couldn't be checked by eye either:
  the sandbox is a bare executable, which the desktop's screen tools can't capture.
- **2026-12-27: Sonde: `sonde start` and `sonde status` say the sandbox isn't answering
  when it is.** `sonde start` waited 30 s and printed "not listening on local socket
  mote-sandbox-<instance> … (does it call listenFromEnvironment()?)"; `sonde status`
  said the socket was "held by pid … which doesn't answer". Meanwhile `sonde call
  object_tree '{}' --local mote-sandbox-<instance>` answered every time. Reported to
  the Sonde session; `developing.md` says to pass `--local` until it is fixed. Seen
  again implementing design 0005: `sonde start` gave up after 30 s three times out of
  three, and each time a plain `sonde call`, without `--local`, answered at once.
- **2026-12-27: Sonde: `sonde marks` names the application differently from the other
  commands.** `sonde marks --legs tick.start,tick.grid_done --local
  mote-sandbox-<instance>` failed with "unrecognized arguments: --local"; it takes
  `local:mote-sandbox-<instance>` as a positional argument, where `sonde call` and
  `sonde tools` take `--local NAME`. Fix: accept both forms in every command.
- **2026-12-27: Sonde: the mark buffer overflows within seconds in a game.** With the
  sandbox busy, `sonde marks --legs tick.start,tick.grid_done --for 3
  local:mote-sandbox-<instance>` reported "lost 13136 marks before they were read: raise
  Sonde::setMarkCapacity()": two marks a tick and two a frame at 120 Hz. Fix: a default
  sized for a game loop, or a capacity in `.sonde/config.json`; and say in `sonde marks
  --help` that without `--for` it sees only what is still in the buffer.
- **2026-12-27: Sonde: Qt shows through in an application without Qt.** `sonde call
  object_inspect '{"object":"sim_stats"}'` on a `PortObject` lists `objectName: QString`,
  and the port's own values as "(dynamic)" properties. Mote has no Qt in its API, so this
  is noise to an agent. Fix: list a port object's values as its values.
- **2026-12-27: Sonde: `object_invoke` takes its arguments only by position.** A port
  method has argument names (`spawn_circle(x, y, radius, material)`), but `sonde describe
  object_invoke` gives `args` as an array, and `object_inspect` shows the names only for
  a method with none (`step_once()`). An agent has to know the order from elsewhere.
  Fix: show the names in `object_inspect`, and accept an object of named arguments.
- **2026-12-27: A game has no per-frame callback other than `on_ui`.** The sandbox's
  brush paints every frame, paused or not, so it runs in `Game::on_ui`, mixed with the
  ImGui code (`examples/sandbox/main.cpp`). Fix: a `Game::on_frame(World &)` before the
  ticks, for input-driven changes.

## Fixed
