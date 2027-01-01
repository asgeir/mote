# 0065: Adopting Sonde 1.32

| | |
|---|---|
| **Status** | Implemented |
| **Implemented in** | "Implement design 0065: adopting Sonde 1.32" (2026-12-31) |
| **Created** | 2026-12-31 |
| **Updated** | 2026-12-31 |
| **Updates** | [0007](0007-input-from-sonde.md) (D3–D5: input from the user to Sonde), [0059](0059-tools-for-checking-through-sonde.md) (D1: descriptions in Sonde as well as the skill), [0048](0048-places-in-the-engine.md) (D2: `world_debug.clear`'s size) |
| **Updated by** | [0077](0077-adopting-sonde-1-33.md) (D5: taking control back in the hand-over window) |
| **Related** | [0060](0060-getting-sonde.md) (getting Sonde), [0045](0045-input-as-actions.md) (the gamepad) |

## Summary

Sonde 1.32.0 has what four of Mote's open rough edges asked for, but Mote has to use it:

- **Descriptions** (D1): each of Mote's Sonde objects, methods and surfaces says in one
  line what it is for, so `object_inspect` and `window_list` say it where an agent looks.
  The server's instructions, which list every object today, shrink to what spans them.
- **`world_debug.clear(chunks_x, chunks_y)`** (D2): an overload of `clear()`, now that a
  port method's arguments can be left out, in place of `clear_to`.
- **"Show me" and `sonde record`** (D3–D5): Mote reports its user's input to Sonde, so a
  recording holds what the player did as tool calls, and it draws Sonde's hand-over in an
  ImGui window of its own, with a reply and a "Hand back" button.

## Motivation

Four open entries in `docs/rough-edges.md`, each now with what Sonde 1.32.0 offers
("Upgrade to Sonde 1.32.0", 2026-12-31):

- **"Sonde: an object or method can't say what it is for"** (2026-12-31). Checks of
  designs 0057 and 0058 wrote Lua probes for positions that `characters` and
  `pixel_bodies` already gave. Design 0059 put a table of "wanted, and what gives it" in
  the `checking-mote` skill meanwhile. Sonde 1.32.0 has `description` on `PortObject` and
  `PortMethod`, shown by `object_inspect` (Sonde's design 0181).
- **"Sonde: a surface can't say what its logical pixels stand for"** (2026-12-31). The
  `world` surface counts in cells, but `window_list` showed it as "640 × 384 logical
  pixels, device pixel ratio 8", and an agent worked out cells from pixels by hand.
  Sonde 1.32.0 has `description` on `Surface` and `SurfaceSpace`, shown by `window_list`.
- **"Sonde: a port method's arguments can't be left out"** (2026-12-30). Design 0048 (D8)
  gave `world_debug` a `clear_to(chunks_x, chunks_y)`, as a second `clear` was never
  called. Sonde 1.32.0 chooses between methods of one name by the arguments given
  (Sonde's design 0177).
- **"Sonde: 'show me' and `sonde record` can't record an application that draws its own
  window"** (2026-12-31). The maintainer has found "show me" useful: the user shows the
  bug, and the agent gets the steps as a script to run while it fixes it. Sonde 1.32.0
  has `ThreadPort::reportInput()`, for the input the user gave a surface, and
  `setHandover()` and `handBack()`, for a hand-over the application shows itself (Sonde's
  designs 0183 and 0184).

Goals: each of the four closed, checked by using it. Non-goals: anything else 1.32.0
added that needs nothing from Mote (`"timed"`, `value`, region screenshots, `sonde
settle`); recording the state a run starts from (see Open questions).

## Prior art

- **Sonde 1.32.0's guide, "Recording what the user does, and taking turns"**
  ([without-qt.md](https://github.com/asgeir/sonde/blob/v1.32.0/docs/guide/without-qt.md#recording-what-the-user-does-and-taking-turns)):
  report every event from the loop that polls them, the user's and Sonde's alike, mapped
  back to an `InputEvent`; Sonde leaves out its own. *Used* as it is, for D3.
- **Sonde's design 0183, "Recording a surface"**, and **0184, "Holds and sticks in a
  recording"** ([design/](https://github.com/asgeir/sonde/tree/v1.32.0/docs/design)):
  moves aren't recorded; a press and release are a click, or a drag past 4 pixels; a
  click on a place names the place; a key held 250 ms or more is a hold. *Used*: they
  decide what Mote's reports become, and D4 follows from them.
- **Sonde's Qt hand-over panel** (`src/gui/handover.cpp` at v1.32.0): a title for the
  turn ("Your turn", "Question for you", "Show me (recording)", "Agent working"), the
  agent's message, a reply, and a button to hand back. *Used*: D5's window shows the
  same.
- **Sonde's design 0181, "What an object is for"**: one line each, an empty one shows
  nothing; an object's shows in `object_inspect`'s data, a method's only in its text.
  *Used*, for D1.
- **Sonde's design 0177, "A port method's overloads"**: overloads chosen by the names
  given, or by how many in order; two that can't be told apart are warned about when the
  object is added. *Used*, for D2.
- **Dear ImGui's `io.WantCaptureMouse` and `io.WantCaptureKeyboard`**
  (`imgui.h` of 1.93.1, the version vcpkg builds): last frame's answer to whether ImGui wants this frame's input. Mote's
  loop already keeps it from the game with them (`src/loop/run.cpp`). *Used* for D4, with
  `ImGui::IsWindowHovered` and `ImGui::IsAnyItemActive` for the hand-over window alone.
- **SDL 3.5's event structures** (`SDL_events.h`): mouse coordinates in the window's
  points, `SDL_GetKeyName`, `SDL_GetGamepadStringForButton` and
  `SDL_GetGamepadStringForAxis`, which give the names `InputEvent` takes. *Used* for D3's
  mapping, the reverse of `push()` in `src/introspection/introspection.cpp`.

## Decisions

### D1. What the descriptions say, and what the server's instructions keep

- **A (recommended): every object, method and surface has one; the instructions keep only
  what spans them.** Each of the 15 objects says what it holds, each of its 48 methods
  what it does and gives, and each of the 11 surfaces what a logical pixel is (`world`:
  "a logical pixel is a world cell"; `render.cells`: "a pixel a cell, in the camera's
  view"). The instructions, 3,000 characters naming most objects today, keep the
  port, cells counted from the top left with y down, the two input surfaces, and "see
  `object_inspect` of each object". Each fact is then written once, beside the code it
  describes, and an object added later can't be left out of a list it isn't beside. The
  skill's table of "wanted, and what gives it" stays: it answers the question before the
  agent knows which object to inspect.
- B: descriptions on everything, the instructions as they are. Nothing lost, but each
  object is described twice, and the instructions already leave out `sound`,
  `saves`, `effects`, `triggers` and `backdrops`.
- C: descriptions only on the surfaces and the objects an agent misread. Less to write,
  and the next misreading is of an object without one.

*Decided (2026-12-31):* A, as recommended.

### D2. `world_debug.clear` to a size

- **A (recommended): `clear(chunks_x, chunks_y)` as an overload of `clear()`, and
  `clear_to` goes.** The Lua call is `world.clear(chunks_x, chunks_y)`, and Sonde's is
  then the same. Before 1.0 a Sonde object can change with a changelog entry (AGENTS.md);
  the developing guide's example is run again.
- B: the overload, and `clear_to` kept as well. Nothing breaks, but there are two names
  for one thing, and nothing uses the old one but the guide.
- C: as it is. The rough edge stays open, though Sonde has fixed its part.

*Decided (2026-12-31):* A, as recommended.

### D3. Which surface the user's pointer is reported on

Keys, text and the gamepad go to `window`, which takes them.

- **A (recommended): `window`, in points, always.** It is where the user's pointer is,
  ImGui's panels and the world alike, and it replays as it was done while the window and
  the camera are where they were. A click on a character names it, as Sonde names a place
  (`character 14`, or `camera` for the one the camera follows), which replays on the
  character wherever it has moved. One surface keeps a drag from a panel to the world
  whole.
- B: `world`, in cells, when the pointer is over the world and ImGui doesn't want it;
  `window` otherwise. A click on a cell replays on that cell after the camera has moved.
  But a cell out of the camera's view is refused on replay, a drag that crosses a panel's
  edge has to be split, and a recording names two surfaces for one pointer.

*Decided (2026-12-31):* A, as recommended.

### D4. What of the user's input isn't reported

- **A (recommended): input that the hand-over window itself takes.** Pointer events over
  it, and keys and text while its reply field is being typed in, as ImGui said last
  frame, as `io.WantCaptureMouse` keeps a click on a panel from the game today. Without
  this, a recording of "show me" ends with the reply typed as keys and a click on "Hand
  back", which replay into the game where the window no longer is. Input to the game's
  own ImGui windows (the guild's, the effects editor) is reported, as it is what the user
  did.
- B: everything. Simplest, and the agent deletes the last steps of every recording by
  hand.
- C: everything ImGui takes. Leaves out the game's own windows too, so a bug in one of
  them can't be shown.

*Decided (2026-12-31):* A, as recommended.

### D5. Where the hand-over shows

- **A (recommended): an ImGui window the engine draws, in every game built with Sonde.**
  It is drawn after the game's `on_ui`, so it is on top, at the top middle of the window:
  the turn's title as Sonde's panel names it, the agent's message, a recording mark while
  "show me" records, a reply field and a "Hand back" button that calls `handBack(reply)`.
  It shows only while a turn is on, and hides on `closed`. A game does nothing for it, as
  it does nothing for the other Sonde objects; the sandbox and the showcase have it too.
- B: a hook for the game's scripts, `on_handover(turn)`, and `sonde.hand_back(reply)`.
  Each game draws it in its own style, but each has to, and the Lua API grows for a
  developer's tool.
- C: a line in the engine's "Mote" debug window. Nothing new to place, but that window is
  hidden in play, which is when "show me" is used.

*Decided (2026-12-31):* A, as recommended.

## Design

Assuming the recommendations.

### Descriptions (D1)

`src/introspection/introspection.cpp`: each `Sonde::PortObject`, `PortMethod` and
`Surface` gains `.description`, one line in the guides' style: what it holds or does, its
units, and what a method gives back. For example:

- `characters`: "the characters: where they are, how they move, what they touch, their
  animation; a row each".
- `world_debug.move_body(id, x, y)`: "moves a body or character to (x, y) in cells, or the
  nearest place it fits, stopped; keeps its id".
- surface `world`: "a logical pixel is a world cell; a cell out of the camera's view is
  refused".

The server's instructions shrink to the port, the coordinates, the input surfaces and a
pointer to `object_inspect`. `tools/skill_references.py --check` already fails if the
skill leaves out an object; it stays as it is.

### `clear` (D2)

`world_debug` has `clear()` and `clear(chunks_x, chunks_y)`; `clear_to` is gone. The
developing guide's "Places in files" example is run again.

### Recording (D3, D4)

`Introspection::report(const SDL_Event &)`, called by the loop for each event
`Window::poll_events` gives, before the game handles it (`src/loop/run.cpp`). In a build
without Sonde it is empty. It maps the event back to a `Sonde::InputEvent`, the reverse of
`push()`, and calls `d->port.reportInput("window", event)`:

| SDL event | `InputEvent` |
|---|---|
| mouse motion | `Move`, at its point |
| mouse button down, up | `Press`, `Release`: the button, the clicks, the point |
| mouse wheel | `Wheel`: `deltaX`, `deltaY`, the pointer's point |
| key down, up (not repeats) | `KeyDown`, `KeyUp`: `SDL_GetKeyName`, with macOS's "Left Option" and "Left Command" named "Left Alt" and "Left GUI", and the modifiers from `mod` |
| text input | `Text` |
| gamepad added, removed | `GamepadAdded`, `GamepadRemoved`, the first gamepad as 0 |
| gamepad button down, up | `GamepadDown`, `GamepadUp`: `SDL_GetGamepadStringForButton` |
| gamepad axis | `GamepadAxis`: `SDL_GetGamepadStringForAxis`, the value from -1 to 1, a trigger's from 0 to 1 |

Events for another window, and a second gamepad, aren't reported: the surface takes one.
Sonde's own events come back through SDL's queue and are reported too, as the guide says;
Sonde leaves them out.

Input the hand-over window takes (D4) isn't reported: a pointer event while it was
hovered last frame, and a key or text while one of its items was active.

### The hand-over window (D5)

`Introspection::show_handover()`, called by the loop after `game.on_ui`, inside the
frame's ImGui frame. `setHandover` keeps the last `PortHandover` given. While
`userHasControl` is set and `closed` isn't, a window, "Sonde", at the top middle,
auto-sized, shows:

- the title: "Show me (recording)" while `recording`, "Question for you" for `question`,
  "Your turn" otherwise;
- the agent's message, wrapped;
- a reply field, and "Hand back", which calls `d->port.handBack(reply)` and clears it.

While the agent works, nothing shows: the game is the agent's to drive, and a window
would be in its screenshots.

### Checking it

Through Sonde, in the roguelike: `object_inspect` of `characters` and `window_list` show
the descriptions; `world_debug.clear` with and without a size; `app_handover {"to":
"show"}`, then the user plays, then "Hand back": the event gives the steps, and `sonde
run` of them does it again. `sonde record` from a terminal, without the hand-over.

### Tests

A unit test of the SDL-to-Sonde mapping for each row of the table, and the macOS names.
The rest is checked through Sonde, as above: it needs a Sonde client.

## Alternatives considered

- **A Mote-side recorder writing scripts itself:** Sonde already turns reports into tool
  calls, holds and sticks included; a second recorder would drift from it.
- **Report into `world` as well as `window`:** every event twice; Sonde would record both
  surfaces' steps.

## Implementation notes

From "Implement design 0065: adopting Sonde 1.32" (2026-12-31):

- **46 methods, not 48.** D1 counted 48; there are 46, `clear(chunks_x, chunks_y)` among
  them. Each method is now written with designated initialisers, so its description is the
  last field of its own initialiser. Checked through Sonde: every object has a
  description, no method lacks one, and `window_list` gives one for each of the 11
  surfaces.
- **`camera.fit()` was described from a run.** Nothing documented it, and it calls
  `Camera::fit(0, 0)`. In the roguelike it took the scale from 8 to 4 and the view from 320
  cells wide to 640, the whole world, so its description says that.
- **The mapping is a file of its own,** `src/introspection/reported.cpp`, with a test
  program of its own, `mote-introspection-tests`, built only with Sonde, as the renderer's
  tests reach past the public API. Alt and GUI are named "Left Alt" and "Left GUI" on
  macOS too, where SDL calls them "Left Option" and "Left Command".
- **D5 changed once the maintainer used it.** Three things, each found in a real turn:
  - *The agent's turn shows too.* As decided, nothing showed while the agent worked, and
    the maintainer, who had handed back before reading the message, couldn't tell whose
    turn it was, nor take it back. "Agent working" and the agent's message now show from
    the first turn until the agent closes the turns, as Sonde's own panel does. It is in
    the agent's screenshots meanwhile. The user still can't take control: Sonde gives a
    game no way to (a Sonde rough edge).
  - *The title says whose turn it is, not that it records.* "Show me (recording)", as
    Sonde's panel has it, was "slightly confusing" in the title bar; the title is "Your
    turn", and a red line inside says "Recording what you do, for the agent".
  - *The game keeps the keys.* The steps, run again with `sonde run`, didn't move the
    player: the click on "Hand back" had given the window ImGui's keyboard focus, and the
    game ignores keys while ImGui wants them; a player would have had none until they
    clicked the world. Three fixes, each found in a turn of the maintainer's. The window
    gives the focus back when the user's turn ends, and takes no input in the agent's.
    "Hand back" ends the user's turn in the game itself, with "Your turn ended; the agent
    is working.", as Sonde's panel says: Sonde calls the hand-over function only when the
    agent takes a turn (a Sonde rough edge), so the window had stayed at "Your turn". And
    the window has no keyboard navigation: a click on its title bar had given it the
    keys, and Right moved to the reply field instead of the player. In the last turn the
    player walked while Right was held, the window became "Agent working", and Right then
    walked the player with no click first; the steps, run again, walked the player from
    x 177.8 to 238.1, and `close` hid the window.
- **`sonde record` from a terminal wasn't tried by hand.** It takes the same reports as
  "show me" (Sonde's design 0183); only the hand-over was checked.

## Open questions

- **A recording starts from whatever the game was doing.** A repro script replays input,
  not the state before it; the agent still starts from `quick_start()` or a save. A
  recording could start with a save of the world, as `saves.write` makes. Not this
  document.
- **Aiming by hover isn't recorded**, as Sonde records no moves: a spell aimed by holding
  the pointer over a cell and pressing a key replays with the pointer wherever it is. A
  click there records the point. If it matters in practice, it is a Sonde rough edge.

## References

- `src/introspection/introspection.cpp`: the objects, the surfaces, `push()`, the
  server's instructions.
- `src/loop/run.cpp`: the loop's events, `handle()`, `io.WantCaptureMouse`.
- `docs/guide/developing.md`: the Sonde section; `.claude/skills/checking-mote/SKILL.md`.
- `docs/rough-edges.md`: the four entries above.
- Sonde 1.32.0: `docs/guide/without-qt.md`, designs 0177, 0181, 0183, 0184.
