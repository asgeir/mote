# 0077: Adopting Sonde 1.33

| | |
|---|---|
| **Status** | Implemented |
| **Implemented in** | "Implement design 0077: adopting Sonde 1.33" (2027-01-01) |
| **Created** | 2027-01-01 |
| **Updated** | 2027-01-01 |
| **Updates** | [0065](0065-adopting-sonde-1-32.md) (D5: the hand-over window, which gains a way to take control back) |
| **Related** | [0060](0060-getting-sonde.md) (getting Sonde), [0059](0059-tools-for-checking-through-sonde.md) (checking through Sonde) |

## Summary

Sonde 1.33.0 answers the last two of Mote's Sonde rough edges that waited for it, but
only for an application that uses what it added. A port object can name the values that
can be set, and a write can say why it refused one; an application that draws its own
window can let its user take control back in the agent's turn. This design has Mote's
six writable Sonde objects name their settable values and throw their reasons, puts a
"Take back" button in Mote's hand-over window, and removes Mote's own marking of the
agent's turn at a hand-back, which Sonde now does.

## Motivation

"Upgrade to Sonde 1.33.0" (2027-01-01) moved Mote to Sonde 1.33.0 and closed five rough
edges. Two stay open, because they need Mote to change:

- **"Sonde: an object can't say which properties can be set, nor why a write was
  refused."** `object_inspect` of `sight` lists `following` beside the values that can be
  set, and `object_set` of it says only that the port refused it. Six of Mote's objects
  have a write function (`sim_stats`, `saves`, `light`, `sight`, `renderer`, `camera`);
  each returns a bare `false` for a name it doesn't set and for a value it won't take.
- **"Sonde: an application that draws its own window can't let its user take
  control."** Mote's hand-over window shows "Agent working" in the agent's turn, and takes
  no input. A user who handed back too soon has no way to take control again.

And one workaround is now redundant: when the user clicks "Hand back", Mote marks the
agent's turn itself, because Sonde 1.32 didn't tell it. Sonde 1.33 does.

Goals:

- `object_inspect` marks each value that can't be set "(read-only)", and `object_set`
  says why it refused a value.
- The user can take control in the agent's turn, from Mote's own window.
- Mote leaves to Sonde what Sonde now does.

Non-goals:

- **Sonde 1.33's other additions** (lists and records as values, argument kinds,
  methods that answer with rows, `readOnly` methods, held mouse buttons). Each may suit
  some of Mote's objects, but nothing Mote does needs them now; a later design can take
  them up one at a time.
- **New settable values.** What can be set stays what the write functions set now.

## Prior art

- **Sonde 1.33.0's guide, `extending.md`** (at the `v1.33.0` tag of
  [asgeir/sonde](https://github.com/asgeir/sonde)): "Say which values can be set with
  `settable`, not in the description, and throw the reason a write is refused, as a
  method does"; Sonde checks the list on every write. Its example is Mote's own `sight`.
  *Used:* the same, for each of the six objects.
- **Sonde 1.33.0's guide, `without-qt.md`:** an application without Qt calls
  `takeControl()` from its "Take control" button in the agent's turn, and, when the
  handover function is called with `tookControl`, says "You took control back".
  `takeControl()` returns false within half a second of `handBack()`, where a double
  click's second press would land. *Used.*
- **Sonde's Qt hand-over panel** (`src/gui/handover.cpp` at `v1.33.0`): its button is
  "Take back", and it is in the heading row, "away from where the user just pressed"
  "Hand back" (its design 0084). *Used:* the name, and a place away from "Hand back".
- **Dear ImGui** (`imgui.h`, as vcpkg installs it): `ImGuiWindowFlags_NoInputs` makes a
  window ignore the mouse, all of it or none. *Used:* the agent's-turn window takes the
  mouse, as the user's-turn window does, so that its button can be clicked.

## Decisions

### D1. How the writable objects say what can be set

- **A (recommended): each names its settable values in `settable`, and throws the reason
  for a value it won't take.** `sim_stats`: `paused`, `show_chunks`, `show_shapes`,
  `show_triggers`; `saves`: `showing`; `light`: `ambient_r`, `ambient_g`, `ambient_b`;
  `sight`: `outside`, `darkvision`, `range`, `wall_clarity`; `renderer`: each of its look's
  numbers; `camera`: `whole`, `scale`, `lead`, `smoothing`, `trauma`. A refused value
  throws `std::invalid_argument` with what the value takes ("it takes a number 0 or
  more", "it takes \"remembered\" or \"dimmed\""), which `object_set` says. Sonde refuses
  the other names before the write is called, naming those it can set, so the write no
  longer checks names it can't be given.
- B: `settable` alone, with the writes still returning `false`. The read-only values are
  marked, but a refused value still says only that the port refused it.
- C: say it in each object's description. Nothing checks a description, which is how
  `sight`'s said "all but following" while it took four of nine.

*Decided (2027-01-01):* A, as recommended.

### D2. How the user takes control back

- **A (recommended): a "Take back" button in the agent's-turn window, on the title's
  line, at its right.** It calls `takeControl()`. The window takes the mouse in the
  agent's turn as it does in the user's, so the button can be clicked. When the handover function is called with
  `tookControl`, the user's turn shows "You took control back." in place of the agent's
  message. On the title's line, the button is away from where "Hand back" was, at the
  window's foot, and `takeControl()` itself refuses a second press within half a second.
- B: a key, such as F9. Nothing to click, but a key the game might want, and one the
  user must know; a button says what it does.
- C: both. More ways than the one thing needs.

*Decided (2027-01-01):* A, as recommended.

### D3. When the agent's-turn window shows

- **A (recommended): as now, from the agent's first `app_handover` until it closes the
  turns.** `takeControl()` also works before the first hand-over and after `close`, but
  the window is then hidden, and the game is played or checked without Sonde's window on
  it; an agent that only reads never puts one there.
- B: always, while the game is built with Sonde. The user can take control at any
  moment, but every run of the `dev` build, the agent's screenshots included, would have
  the window at the top.

*Decided (2027-01-01):* A, as recommended.

### D4. Mote's own marking of the agent's turn at a hand-back

- **A (recommended): remove it.** Sonde 1.33 calls the handover function with the agent's
  turn when the user hands back, in the next pump; Mote pumps every frame, so the window
  shows "Agent working" one frame later, as Sonde's own panel does. One source of the
  turn, Sonde's.
- B: keep it. It sets the same turn a frame sooner, with its own message, "Your turn
  ended; the agent is working." But it is a second copy of what Sonde does, and its
  message is replaced a frame later anyway.

*Decided (2027-01-01):* A, as recommended.

## Design

### Settable values and reasons (D1)

| Object | `settable` | A refused value says |
|---|---|---|
| `sim_stats` | `paused`, `show_chunks`, `show_shapes`, `show_triggers` | "it takes true or false" |
| `saves` | `showing` | "it takes a folder in the saves, or \"\" for the top" |
| `light` | `ambient_r`, `ambient_g`, `ambient_b` | "it takes a number 0 or more" |
| `sight` | `outside`, `darkvision`, `range`, `wall_clarity` | "it takes \"remembered\" or \"dimmed\""; "it takes a number 0 or more"; "it takes a number from 0 to 1" |
| `renderer` | each name of its look's numbers, as its values show them | "it takes a number" |
| `camera` | `whole`, `scale`, `lead`, `smoothing`, `trauma` | "it takes true or false"; "it takes a number" |

Each write throws `std::invalid_argument` for a refused value and returns true otherwise.
The six objects' descriptions stop saying which values can be set: `object_inspect`
marks the others instead.

### Taking control back (D2, D3)

In the agent's turn, the hand-over window is drawn without `ImGuiWindowFlags_NoInputs`,
and has a "Take back" button at the right of its title's line, which calls
`d->port.takeControl()`. A turn with `tookControl` shows "You took control back." as its
message. Nothing else about the window changes.

### The hand-back (D4)

The "Hand back" button and the reply's Enter call `handBack(reply)` and clear the reply;
Mote no longer sets the agent's turn there.

### Checking

Through Sonde, in the roguelike: `object_inspect` of each of the six objects marks the
values not in its list "(read-only)"; `object_set` of a read-only value is refused,
naming those that can be set; a refused value says its reason; a good one is set. The
take-control button is the user's to click, and the maintainer checks it, as design
0065's hand-over was checked.

### Documents

The developing guide's Sonde section says which values can be set, where it lists them,
and that the user can take control back. The two rough edges move to Fixed.

## Alternatives considered

- **Leaving both rough edges open.** Sonde added the two features from Mote's list; not
  using them would leave Mote's objects the example Sonde's guide warns against.

## Open questions

- None.

## References

- `src/introspection/introspection.cpp`: the six objects' write functions, and
  `Introspection::show_handover`.
- Sonde 1.33.0: `src/core/sonde/threadport.h` (`PortObject::settable`,
  `ThreadPort::takeControl`, `PortHandover::tookControl`), `docs/guide/extending.md`,
  `docs/guide/without-qt.md`.
- `docs/rough-edges.md`: "Sonde: an object can't say which properties can be set, nor why
  a write was refused", and "Sonde: an application that draws its own window can't let its
  user take control".

## Implementation notes

- "Implement design 0077: adopting Sonde 1.33" (2027-01-01): as designed, but for where
  "Take back" is. The title's line is ImGui's title bar, which the window can't put a
  button in, so the button is on the first line below it, at its right, above the
  agent's message. It is still away from where "Hand back" was, at the window's foot.
- The write functions keep their own check of the name, returning false for one they
  don't set, though Sonde gives them only those in `settable`.
- Checked in the roguelike through Sonde: `object_set` of `sight`'s `following` said
  "sight.following is read-only: it can set outside, darkvision, range and wall_clarity";
  each of the six objects refused a wrong value with its reason, such as "couldn't set
  'wall_clarity': it takes a number from 0 to 1", and took a right one. After
  `app_handover` to the agent, the window showed "Agent working" with "Take back"; a
  click on it through `input_click` gave the user the turn, with "You took control
  back.", and the handover event said "The user took control back". Then, after
  `app_handover` to the user, the maintainer clicked "Hand back": `event_wait` of the
  handover source returned, and the window showed "Agent working" and "Take back", with
  no message, as Sonde gives none for it; `object_set` worked again.
