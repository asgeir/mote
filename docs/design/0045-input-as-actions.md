# 0045: Input as actions

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-29 |
| **Updated** | 2026-12-29 |
| **Implemented in** | "Implement design 0045: input as actions" (2026-12-29) |
| **Updated by** | [0058](0058-aiming-from-the-hands.md) (the roguelike's bindings; `input.pointer()`) |
| **Related** | [0003](0003-the-pixel-grid.md) (the loop, and the fixed tick), [0006](0006-scripting.md) (`on_event`, and F5 before it), [0007](0007-input-from-sonde.md) (Sonde's input, pushed onto SDL's queue), [0010](0010-state-that-survives-a-reload.md) (`keep`), [0041](0041-an-effects-editor.md) (a panel that takes the keyboard), [0044](0044-sound.md) (an engine object, a Lua global and a Sonde object, as here) |

## Summary

A Mote game reads its input as SDL's raw events: `on_event` gets a key's name, and the
game keeps its own table of the keys held. This document adds **actions**: the game
names what the player can do (walk, jump, swing), binds keys, mouse buttons, and a
gamepad's buttons, sticks and triggers to each, and asks each tick whether an action is
down, was pressed or released, or how far an axis is pushed. The player's bindings can
be changed while the game runs, and the engine can listen for the next thing pressed,
for a screen that rebinds them. Actions are read at the start of each tick, so a press
is seen by exactly one tick however the frames and ticks fall, and the same input gives
the same world. Saving the bindings waits for saving to disk, and the screen to change
them for a game's own interface, both on the roadmap.

## Motivation

The roguelike's input is a page of `if e.key == "F"` in `on_event`, a `game.held`
table, and tables of key names for each direction. Every game would write the same, and
none of it reaches a gamepad. A player can't change a key without changing the scripts.

Reading input as events also does the game's work at the wrong time. `on_event` runs
before the frame's ticks, outside any of them, so a swing started there begins between
ticks. And the loop drops a key's release while an ImGui panel has the keyboard
(`to_event` in `src/loop/run.cpp`): let go of D while typing a name in the effects
editor, and the player walks on until D is pressed again.

### Goals

- Actions named by the game, each bound to any number of keys, mouse buttons and gamepad
  inputs.
- Buttons (down, pressed, released) and axes (-1 to 1), read the same from a key or a
  stick.
- Read at the start of each tick, the same however many ticks a frame has.
- Bindings that change while the game runs, and a way to listen for the next input, for
  a rebinding screen later.
- Gamepads plugged in and out while the game runs.
- Checked through Sonde, though Sonde has no gamepad.
- The roguelike played with actions, by keyboard and mouse or by a gamepad.

### Non-goals

- Saving the bindings: that waits for saving to disk (roadmap, Later).
- A screen to rebind them: that waits for a game's own interface (roadmap, Later).
- More than one player, each with a pad of their own.
- Touch, and gamepad rumble, gyros and touchpads.
- Recording a run's actions to replay it. Reading actions once a tick makes it possible
  later; it isn't done here.

## Prior art

- **Godot's input map and `Input`**
  ([InputEvent](https://docs.godotengine.org/en/stable/tutorials/inputs/inputevent.html),
  [Input](https://docs.godotengine.org/en/stable/classes/class_input.html),
  [InputMap](https://docs.godotengine.org/en/stable/classes/class_inputmap.html),
  [input examples](https://docs.godotengine.org/en/stable/tutorials/inputs/input_examples.html)).
  An action is a name and any number of input events: keys, mouse buttons, joypad
  buttons and joypad motion. A game asks `is_action_pressed`, `is_action_just_pressed`,
  `is_action_just_released` and `get_action_strength` (0 to 1, past the action's dead
  zone, 0.2 unless set), `get_axis(negative, positive)` and `get_vector` with a circular
  dead zone. The map can change at run time (`action_add_event`, `action_erase_events`)
  but isn't saved: a game saves its own bindings. Its documentation doesn't say whether
  a "just pressed" read in the physics tick can be missed or seen twice when frames and
  ticks don't line up. *Used*: names bound to many inputs, buttons and axes from either,
  a dead zone per action with Godot's default, bindings changed at run time and saved by
  the game (D2, D3, D7).
- **Unity's Input System actions**
  ([Actions](https://docs.unity3d.com/Packages/com.unity.inputsystem@1.11/manual/Actions.html)).
  Actions in named maps, bound by control paths such as `<Gamepad>/leftStick` and
  `<Keyboard>/w`, with composites (four keys as a 2D vector), and bindings loaded and
  saved as JSON. It updates once a frame, once a fixed update, or by hand, as the game
  chooses. *Used*: bindings named by a path of device and control, as text (D5).
  *Not suitable*: maps of actions that switch on and off, and the callbacks; more than
  a game here needs yet.
- **leafwing-input-manager, for Bevy**
  ([README](https://github.com/Leafwing-Studios/leafwing-input-manager)). Actions are a
  Rust enum, an input map binds each to several inputs (a key and a gamepad button),
  with chords, virtual D-pads from four buttons, and dead zones on axes. *Used*: an axis
  from two buttons, so A and D walk as a stick does (D3). *Not suitable*: chords; none
  of the roguelike's actions need two keys at once.
- **SDL3's gamepad API** ([category](https://wiki.libsdl.org/SDL3/CategoryGamepad),
  [SDL_GamepadButton](https://wiki.libsdl.org/SDL3/SDL_GamepadButton),
  [SDL_GamepadAxis](https://wiki.libsdl.org/SDL3/SDL_GamepadAxis),
  [SDL_AddGamepadMappingsFromFile](https://wiki.libsdl.org/SDL3/SDL_AddGamepadMappingsFromFile)).
  Buttons are named by place, not label: south, east, west and north are Xbox's A, B, X
  and Y and PlayStation's cross, circle, square and triangle, and the wiki says a game
  should let the player remap them. Sticks run from -32768 to 32767 and rest within
  about 8000 of 0, which varies by pad; triggers from 0 to 32767. Gamepads come and go
  while a game runs, and SDL says a game should always handle that. Mappings for pads
  SDL doesn't know can be added from a file. *Used* (D5, D6).
- **SDL_GameControllerDB** ([README](https://github.com/mdqinc/SDL_GameControllerDB)).
  A community file of mappings for SDL2 and SDL3, under the zlib licence, loaded with
  `SDL_AddGamepadMappingsFromFile`. *Used*: loaded if a game puts it in its scripts
  folder (D6). Not shipped with Mote; it changes often.
- **Sonde's input** (`Sonde::InputEvent` in `sonde/threadport.h`, 1.30.2). Pointer
  moves, presses, releases and the wheel, keys and text: no gamepad. *Used*: keys reach
  actions as a person's do; a gamepad is checked through the engine's own object (D9).
- **Mote's own `steer`** ([design 0008](0008-the-player.md)). A character's input
  holds from one `steer` to the next, read by the ticks. *Used*: actions are read where
  `steer` is, in the tick (D4).

## Decisions

### D1. What this document covers

- **A (recommended): actions, bound to keys, mouse buttons and gamepads, read each
  tick, with bindings that change at run time and a way to listen for the next input.**
  Everything a rebinding screen and a settings file will need, without either.
- B: A without gamepads. Smaller, but the gamepad is the main reason for actions, and
  adding it later would change how bindings are named.
- C: A, and the bindings saved to a settings file now. Saving is a design of its own
  (roadmap, Later), and settings are only one of the things it saves.

*Decided (2026-12-29):* A, as recommended.

### D2. Where the actions live

- **A (recommended): in the engine, a `mote::Input` that the `Simulation` owns, as it
  owns the `Sound`; a Lua global `input`, and a Sonde object `input`.** The engine sees
  SDL's events and the gamepads, and the tick is the engine's. A C++ game uses the same
  object.
- B: a Lua library the game `require`s, fed by `on_event`. Gamepads would still need
  the engine, the tick timing (D4) would be the game's to get right, and Sonde would see
  nothing.

*Decided (2026-12-29):* A, as recommended.

### D3. What an action is

- **A (recommended): a button or an axis.** A button is down or up, and was pressed or
  released this tick. An axis is a number from -1 to 1. Either can be bound to anything:
  a key on a button is down while held; a stick on a button is down past the dead zone;
  a key on an axis is 1, or -1 if it is bound as the negative side; a stick on an axis is
  its position, past the dead zone and scaled so that the dead zone's edge is 0. Each
  action has a dead zone, 0.2 unless the game sets one, as Godot's.
- B: every action a strength from 0 to 1, as Godot's, and axes as the difference of two
  actions. Walking left and right would be two actions where it is one movement.
- C: two-dimensional actions too, for a stick read as a whole with a round dead zone.
  The roguelike walks on one axis and aims by the pointer; a 2D action can come with a
  game that needs one.

*Decided (2026-12-29):* A, as recommended.

### D4. When actions are read

- **A (recommended): at the start of each tick.** The loop gathers a frame's events as
  they come, and each tick begins by taking them. A press is "pressed" on the first tick
  after it and on no other: carried over a frame that has no tick, and not seen again by
  a frame's second tick. A press and release within one tick count as pressed and
  released on that tick, though the action was never down at a tick's start. While the
  loop is paused nothing is taken, and the next tick sees what came meanwhile.
- B: once a frame, before the frame's ticks, as `on_event` runs now. Simpler, but a
  frame of two ticks sees "pressed" twice and a frame of none loses it, so a jump
  depends on the frame rate.
- C: no edges, only "down". The game would keep the last tick's state to find presses,
  as the roguelike does now, and a press and release between two ticks would be lost.

*Decided (2026-12-29):* A, as recommended.

### D5. How bindings are written

- **A (recommended): as text, a device and a control: `"key:Space"`, `"key:A"`,
  `"mouse:left"`, `"pad:south"`, `"pad:dpad_left"`, `"pad:left_x"`, `"pad:right_trigger"`.
  A trailing `-` or `+` takes half an axis (`"pad:left_x-"`, a stick pushed left) and,
  on an axis action, marks the binding as its negative or positive side (`"key:A-"`).**
  Keys by SDL's names, as `on_event` gives them; gamepad controls by SDL's names in lower
  case, without `SDL_GAMEPAD_BUTTON_`. Text is what a settings file and a rebinding
  screen will hold, and what Sonde shows.
- B: tables, `{ key = "Space" }`, `{ pad = "left_x", side = -1 }`. Longer to write, and
  a settings file would hold them as tables too.

*Decided (2026-12-29):* A, as recommended.

### D6. Gamepads

- **A (recommended): every gamepad connected drives the actions, as one player, with
  SDL's own mappings, and `gamecontrollerdb.txt` from the scripts folder if the game puts
  one there.** The engine starts SDL's gamepad subsystem, opens a pad when SDL adds one
  and closes it when it goes, and an action takes the largest value of its bindings
  across them all. `input.pads()` lists the pads connected, by name.
- B: the first gamepad only. A second pad plugged in would do nothing, which looks like
  a fault.
- C: a pad for each player. A multiplayer game is a design of its own.

*Decided (2026-12-29):* A, as recommended.

### D7. Changing bindings, and listening for the next input

- **A (recommended): `input.bind(name, bindings)` replaces an action's bindings, and
  `input.listen()` gives the binding of the next key, button or axis pressed (pushed
  past one half, for an axis), or nil until there is one. A game keeps its bindings
  through a reload in `keep`** ([design 0010](0010-state-that-survives-a-reload.md)),
  and saves them once saving exists. A listen takes the input: no action sees it.
- B: `bind` only; a rebinding screen would read `on_event` and turn a key's name into a
  binding itself, and gamepads, which `on_event` doesn't carry, couldn't be rebound.

*Decided (2026-12-29):* A, as recommended.

### D8. The panels, and `on_event`

- **A (recommended): `on_event` stays as it is, for the pointer and for what the game
  wants raw. While an ImGui panel has the keyboard or the mouse, a press doesn't reach
  the actions, nor `on_event`, but a release always does,** so a key held into a panel
  is let go. F5 reloads before either, as now.
- B: `on_event` gains `action_down` and `action_up` events, so a game can act on an
  action outside the tick. That is the timing D4 moves away from.

*Decided (2026-12-29):* A, as recommended.

### D9. Through Sonde

- **A (recommended): a Sonde object `input`: a row for each action (name, kind,
  bindings, down, value), the pads connected, and methods `press(action, ticks)` and
  `push(action, value, ticks)` that hold an action down, or an axis at a value, for a
  number of ticks, as a person's input would.** Keys still come through `input_keys`, as
  a person's do; the methods stand in for a gamepad, which Sonde can't send. That gap
  goes in the rough edges, for Sonde.
- B: no methods; gamepad bindings checked only by unit tests with events made in the
  test. A change couldn't be checked by using it, which AGENTS.md asks for.

*Decided (2026-12-29):* A, as recommended.

### D10. The roguelike

- **A (recommended): it reads actions only, and binds each to the keys it uses now and
  to a gamepad: `walk` an axis (A and D, the arrow keys, the left stick and the D-pad),
  `jump` (W, Up, Space, south), `dive` (S, Down, the left stick down), `swing` (F,
  west), `throw` (Q, the right trigger), `use` (E, north), `pick_up` (G, east), `talk`
  (T, the D-pad's up), `next` and `previous` (the right and left shoulders) to choose a
  pack slot, as 1 to 9 do on the keyboard, and `restart` (R, start).** With a pad, the aim is the right stick when it is pushed, and
  the way the player faces otherwise. M, the minds' overlay, stays a raw key in
  `on_event`: it is for debugging, not play.
- B: keyboard and mouse only, with the gamepad left to a game that needs it. Nothing
  would check the gamepad's half by playing.

*Decided (2026-12-29):* A, as recommended.

## Design

The engine's `Input` holds the actions, the pads and the events of the frame so far.

**Defining actions.** In Lua, before the first tick, usually in `on_start`:

```lua
input.define({
    walk = { axis = true, bind = { "key:A-", "key:D", "key:Left-", "key:Right",
                                   "pad:left_x", "pad:dpad_left-", "pad:dpad_right" } },
    jump = { bind = { "key:W", "key:Up", "key:Space", "pad:south" } },
    swing = { bind = { "key:F", "pad:west" } },
    throw = { bind = { "key:Q", "pad:right_trigger" }, dead_zone = 0.5 },
})
```

An action not marked `axis` is a button. A binding the engine can't read fails, naming
it. Defining again replaces the actions given and keeps the rest.

**Reading them,** in `on_tick` or anything it calls:

| Call | What it gives |
|---|---|
| `input.down(name)` | Whether the button is down at this tick's start |
| `input.pressed(name)` | Whether it went down since the last tick |
| `input.released(name)` | Whether it went up since the last tick |
| `input.value(name)` | The axis, -1 to 1; a button's is 0 or 1 |
| `input.bind(name, bindings)` | Replaces the action's bindings (D7) |
| `input.bindings(name)` | Its bindings, as text |
| `input.listen()` | The next input pressed, as a binding, or nil until there is one (D7) |
| `input.pads()` | The gamepads connected, by name |

Outside a tick (in `on_event` or `on_ui`), the calls give what the last tick saw.

**The tick.** The loop hands each SDL event to the `Input` as it comes: keys, mouse
buttons, gamepad buttons and axes, and gamepads added and removed. At the start of each
tick, before the scripts' `on_tick`, the `Input` takes what came since the last: an
action is pressed if any of its bindings went down, released if it went up, and down
or its value is what its bindings say at that moment. Pressed and released are cleared
when the next tick takes its own. While the loop is paused, nothing is taken.

**Gamepads.** The window starts `SDL_INIT_GAMEPAD` with video. At start, if the scripts
folder has `gamecontrollerdb.txt`, its mappings are added. On `SDL_EVENT_GAMEPAD_ADDED`
the pad is opened, and on `SDL_EVENT_GAMEPAD_REMOVED` closed; a pad's buttons held when
it goes count as released.

**Sonde.** The object `input` (D9). `press` and `push` act as a binding of their own
that the next ticks see, so `pressed` and `released` come out as they would from a pad.

**C++.** `Simulation::input()` gives the `Input`, with `define`, `down`, `pressed`,
`released`, `value`, `bind`, `bindings`, `listen` and `pads`, as in Lua.

## Alternatives considered

- **Saving first.** Rebinding without saving lasts until the game quits. But actions
  change how every game reads input, and saving changes nothing a game reads; settings
  are one small part of what saving holds.
- **Contexts, as Unity's action maps:** a set of actions on for walking and another for
  a menu. The roguelike has one context. A game with menus can define its menu's
  actions apart and read only those while the menu is open.

## Implementation notes

All in "Implement design 0045: input as actions" (2026-12-29), but the last.

- **Taken before the world steps.** The design says the input is taken before the
  scripts' `on_tick`. It is taken first of all in `Simulation::step()`, before the world
  steps, so `on_hit`, `on_trigger`, `on_effect` and `on_animation` see the same actions
  as `on_tick`.
- **Gamepads start in the loop, not the window.** The design has the window start
  `SDL_INIT_GAMEPAD` with video. It is started by `SdlInput`
  (`src/loop/sdl_input.cpp`), which hands SDL's events to the `Input` and holds the
  pads it opened, so that a window opened for a test or a tool doesn't open gamepads.
  If the subsystem won't start, the game runs without gamepads and says so.
- **`input.listen(false)` stops listening.** D7 has no way to give up waiting for a
  press, as a rebinding screen's Cancel would. In C++ it is `Input::stop_listening()`.
- **What listening takes.** A key, mouse button or pad button is taken as it goes down;
  an axis as it passes a half, with the side, as `pad:right_x-`. The release that
  follows reaches the actions, which see no change.
- **A release always comes to `on_event` too.** D8 fixes it for actions; `to_event` in
  `src/loop/run.cpp` now drops only a key's press while a panel has the keyboard, so a
  game still on `on_event` gets the release as well.
- **Through Sonde:** with D held in the showcase, `input.down("walk")` was true; after a
  click into the effects editor's name field and D let go there, it was false; and A
  pressed in the field left it false. Clicking a panel with no text field doesn't make
  Dear ImGui want the keyboard, so the roguelike's own panel doesn't show this.
- **The roguelike** needed three actions the design's list doesn't name: `climb`, W, Up
  or the left stick up, apart from `jump`, so that the way up takes the stick but a
  jump doesn't; `aim_x` and `aim_y`, the right stick, for the aim; and `slot_1` to
  `slot_9`. A key held from one floor to the next would jump or dive on arrival, now
  that held keys are read rather than their presses: the actions held when the player
  changes floor are ignored until let go. The roguelike's tests ran a tick after each
  press where they checked its effect at once, since a press now waits for a tick.
- **Sonde sends a gamepad since 1.31.0,** so D9's methods no longer stand in for one.
  Its `input_gamepad` plugs one into the `window` surface; Mote makes it a virtual
  joystick of SDL's own, as Sonde's guide shows, and SDL sends its events as a real
  gamepad's. SDL drops a gamepad's presses while no window of the program has the
  keyboard focus, so while Sonde's gamepad is plugged in Mote sets
  `SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS`. `press` and `push` stay, to act on an
  action by name: "Upgrade to Sonde 1.31.0" (2026-12-30).

## Open questions

- Should the engine's panel show the actions and their state, as it shows the buses'
  levels, for a person checking a pad by hand?
- Does a game want the stick's raw value too, before the dead zone, for a menu's
  cursor?

## References

- `src/loop/run.cpp`: `to_event`, where a release is dropped behind a panel, and the
  loop's frame and ticks.
- `examples/roguelike/scripts/main.lua`: `on_event`, `game.held` and `any()`, as they
  were before this design.
- [docs/roadmap.md](../roadmap.md): saving to disk and a game's own interface, in Later.
