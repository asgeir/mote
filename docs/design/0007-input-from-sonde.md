# 0007: Input from Sonde

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-27 |
| **Updated** | 2026-12-31 |
| **Implemented in** | "Implement design 0007: input from Sonde" (2026-12-27) |
| **Updated by** | [0019](0019-the-gpu-renderer-and-the-camera.md) (the surfaces through the camera, and their screenshots), [0059](0059-tools-for-checking-through-sonde.md) (places on the surfaces), [0065](0065-adopting-sonde-1-32.md) (the user's input reported to Sonde) |
| **Related** | [0002](0002-layout-build-and-dependencies.md) (Sonde, optional), [0003](0003-the-pixel-grid.md) (the loop and the sandbox's tools), [0006](0006-scripting.md) (F5 and the panel's reload) |

## Summary

Sonde 1.27.0 lets an application that draws its own window take Sonde's input tools:
`input_click`, `input_move`, `input_drag`, `input_scroll`, `input_keys`, `input_text` and
`window_list` (Sonde's design 0158). The application gives its thread port a
`Sonde::Surface`, with a name, a size and a function that takes each input event. Mote's
engine gives the loop's port two surfaces: `window`, in the window's points, and
`world`, in the world's cells. Their events are pushed onto SDL's queue, so they reach
the game, the scripts and the panel as a real mouse's and keyboard's do. An agent can
then check by using it what so far it could only check through the functions it calls:
the sandbox's brush and tools, F5, and the panel's buttons.

## Motivation

Three designs left something unchecked for want of input:

- **0003:** the sandbox's brush was checked only through `world_debug.spawn_circle`,
  which it calls, not by painting with the mouse.
- **0005:** the Box, Ball and Push tools, likewise.
- **0006:** F5 and the panel's "Reload scripts" button were checked only through Sonde's
  `lua.reload`, which they call.

This is the rough edge "Sonde: a game can't be given mouse input or screenshotted", in
[rough-edges.md](../rough-edges.md). Sonde now covers the input half.

**Goals:**
- Every input tool reaches the game through the same path as real input: SDL's queue,
  then ImGui, then `to_event`, then the scripts and the `Game`.
- An agent can click a cell without working out where the cell is on the screen.
- Nothing changes in builds without Sonde.

**Non-goals:**
- Screenshots. Sonde doesn't have `window_screenshot` for a surface yet.
- A public API for a game to add surfaces of its own. The engine owns the window.

## Prior art

- **Sonde's guide, [without-qt.md](https://github.com/asgeir/sonde/blob/master/docs/guide/without-qt.md),
  "Input for a window you draw".** It maps each `Sonde::InputEvent` to an SDL event and
  pushes it with `SDL_PushEvent`. Sonde calls the surface only inside `pump()`, one event
  a pump, so pumping just before polling SDL's events puts a press and its release in
  different frames. Mote's loop already pumps there. *Used*, with the additions in D3.
- **SDL3's [SDL_PushEvent](https://wiki.libsdl.org/SDL3/SDL_PushEvent).** A pushed event
  doesn't change SDL's device state, so `SDL_GetMouseState()` and
  `SDL_GetKeyboardState()` don't see it. Mote reads only events (no call to either, in
  `src/` or `examples/`). *Used*; the guide says so, for games that would read the state.
- **Dear ImGui's SDL3 backend** (`backends/imgui_impl_sdl3.cpp`, 1.93.1, as vcpkg builds
  it). A key event is read through its `key`, its `scancode` and its `mod`: the modifiers
  come from `mod`, not from earlier key events. Every event is matched to a window by its
  `windowID`. Sonde's example sets `key` alone, so `Ctrl+S` would reach ImGui as a bare
  `S`. *Used*, in D3.

## Decisions

### D1. The surfaces' coordinates

- **A (recommended): two surfaces, `window` in points and `world` in cells.** `window`
  is the window's size in points, for the panel and anything else on screen. `world` is
  the world's size in cells; its input function turns a cell into the point at the
  cell's centre, through the same mapping that draws the world, and pushes that. An
  agent paints at cell (320, 100) as `input_click '{"window":"world","x":320,"y":100}'`.
  Key events are the same through either.
- B: `window` alone, and `world_debug` shows the mapping (the view's origin and scale)
  for the agent to apply. Every call that aims at a cell needs the sum done first, and
  the mapping changes when the window is resized.
- C: `world` alone. The panel can't be clicked, since it lies over the world, outside
  it, or both.

Sonde plans "world-cell spaces" for a surface, which would replace `world` with a space
of `window`. Until then, B and C each lose something A has.

*Decided (2026-12-27):* A, as recommended.

### D2. Where the surfaces are made

- **A (recommended): in the engine's `Introspection`,** when the window exists. It
  needs the window and the mapping, both in `run()`. A game gets them without doing
  anything, as it gets `sim_stats`.
- B: a public `RunConfig` hook for the game to add surfaces. Nothing needs it, and it
  would put Sonde's types in the public API, against design 0002, D4.

*Decided (2026-12-27):* A, as recommended.

### D3. Key events

- **A (recommended): fill in `key`, `scancode` and `mod`.** `key` from
  `SDL_GetKeyFromName`, `scancode` from `SDL_GetScancodeFromKey`, and `mod` from the
  event's `shift`, `control`, `alt` and `meta`. ImGui then sees the modifiers.
- B: `key` alone, as Sonde's example does. Mote's own `to_event` reads only `key`, so the
  game would be fine; ImGui wouldn't see `Ctrl` with a key.

*Decided (2026-12-27):* A, as recommended.

### D4. Text events

- **A (recommended): refuse them** (the input function returns false), until something
  in Mote takes text. Sonde's reply then says the application didn't take them. Mote's
  panel has no text field, and the game reads keys, not text.
- B: push `SDL_EVENT_TEXT_INPUT`. The event points at its text, so Mote would keep each
  string alive until the game had read it, a frame or more later. That is code to get
  right with nothing to check it against.

*Decided (2026-12-27):* A, as recommended.

### D5. Which Sonde

- **A (recommended): require Sonde 1.27 in builds with Sonde** (`find_package(Sonde 1.27
  ...)`, up from 1.12). Only the `dev` preset builds with Sonde, on the maintainer's
  machine.
- B: keep 1.12, and add the surfaces only `#if` the headers are 1.27 or later. Two
  configurations to build and check, for no user.

*Decided (2026-12-27):* A, as recommended.

## Design

`Introspection` gets a new member, `show(Window &, const PointToCell &)`, called once the
window exists. It adds two surfaces to the loop's port:

| Surface | Size | Coordinates |
|---------|------|-------------|
| `window` | The window's size in points, and its pixel density | Points, as SDL gives them |
| `world` | The world's width and height, at the view's device pixels per cell | Cells: (x, y) becomes the point at that position, through the current mapping |

Each surface's input function builds an SDL event and pushes it:

| `Sonde::InputEvent` | SDL event |
|---------------------|-----------|
| `Move` | `SDL_EVENT_MOUSE_MOTION` |
| `Press`, `Release` | `SDL_EVENT_MOUSE_BUTTON_DOWN` and `_UP`, with the button and click count |
| `Wheel` | `SDL_EVENT_MOUSE_WHEEL`, with `deltaX` and `deltaY` in notches |
| `KeyDown`, `KeyUp` | `SDL_EVENT_KEY_DOWN` and `_UP`, with `key`, `scancode` and `mod` (D3) |
| `Text` | Refused (D4) |

Every event carries the window's id, which ImGui needs. A key name SDL doesn't know
(`SDL_GetKeyFromName` returns `SDLK_UNKNOWN`) is refused, so the reply says so.

`pump()` already runs at the start of each frame, before `poll_events`, so a pushed event
is handled in the same frame. A click's press and release are a frame apart, and `frames`
holds a button or key down longer. Holding R makes the sandbox's script rain sand.

The order of the loop is unchanged: Sonde, then the window, then the game's start.
`show(Window &, ...)` runs after the window is made, and the surfaces go with the port,
before the window closes.

In builds without Sonde, `show` does nothing, as the other members do.

## Implementation notes

All in "Implement design 0007: input from Sonde" (2026-12-27).

- **The surfaces go before the window, not with the port.** The Design said the surfaces
  go with the port, before the window closes; but the window is made after Sonde's
  server and port, so it goes before them. `run()` removes the surfaces itself, in a
  guard made after the window, so their functions never see a window that is gone.
- **The layout is computed before `pump()`,** not after it as before. On the first frame
  the `world` surface would otherwise map cells through an empty layout.
- **Sonde's modifier names aren't SDL's.** `input_keys` names them "Ctrl", "Shift", "Alt"
  and "Meta"; `SDL_GetKeyFromName` doesn't know them (SDL 3.5.2's
  `src/events/SDL_keymap.c` calls them "Left Ctrl", "Left Shift", "Left Alt" and "Left
  GUI"). Mote maps the four itself. Reported to Sonde (docs/rough-edges.md).
- **The first click on the panel's button found a real bug.** The sandbox's Brush panel
  sat at (10, 170), over the engine's panel, which had grown downwards with design 0006's
  scripts section; the "Reload scripts" button was under it, for a real mouse too. ImGui
  took the click, on the Brush panel. The Brush panel is now at the top right.
- **Checked through Sonde** in the `dev` sandbox, with Sonde 1.27.0:
  - `window_list` lists `window` and `world`;
  - a click at cell (500, 200) painted 113 cells of sand there, a circle of radius 6;
  - a drag from (520, 250) to (600, 250) painted a line;
  - F5 reloaded the scripts, and so did a click on the panel's button, once the Brush
    panel was moved;
  - R held for 60 frames rained sand, and B dropped the cart, which fell to the floor;
  - `Ctrl+R` was taken; text, and a key SDL doesn't know, were refused, and the reply
    said so.

  So the brush (design 0003), F5 and the panel's button (design 0006) are now checked by
  using them. The Box, Ball and Push tools (design 0005) weren't: choosing them means
  clicking the Brush panel, whose place depends on the window's width, and there is no
  screenshot yet to find it.
- **No unit test:** the surfaces need a window and Sonde, and the `ci` build has
  neither. The checks above are the test.
- **Text is taken now** (D4), in "Upgrade to Sonde 1.30.2" (2026-12-29): D4 refused it until something in
  Mote took text, and the effects editor's name field (design 0041) does. `push()`
  pushes `SDL_EVENT_TEXT_INPUT`, as Sonde 1.30.2's guide shows, and keeps each string,
  since SDL keeps the pointer and not the text, until no text event is left in SDL's
  queue. Typed through Sonde, the editor made an effect of the name.
- **ImGui is given Sonde's pointer** after its SDL3 backend's frame starts, in the same
  commit: while the window has the keyboard focus and the real mouse is outside it, the
  backend puts the real cursor's place in each frame, so a click from Sonde could land
  there. `Introspection::pointer()` is where Sonde's input last put it, and
  `Window::begin_frame` gives it to ImGui while SDL has no mouse focus.

## Open questions

- **Screenshots,** once Sonde has `window_screenshot` for a surface: the renderer could
  read back the frame it has just drawn.
- **The frame or tick in the reply,** which Sonde plans: it would let an agent wait for
  the tick after an input before reading the world.

## References

- `src/introspection.cpp`, `src/introspection.h`: the port and its objects.
- `src/run.cpp`: the loop, `to_event` and `PointToCell`.
- `src/window.cpp`: the SDL window.
- [developing.md](../guide/developing.md), "Driving it through Sonde".
