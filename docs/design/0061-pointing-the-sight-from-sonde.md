# 0061: Pointing the sight from Sonde

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-31 |
| **Updated** | 2026-12-31 |
| **Implemented in** | "Implement design 0061: pointing the sight from Sonde" (2026-12-31) |
| **Updates** | [0020](0020-light-sight-and-memory.md) (the `sight` object) |
| **Related** | [0019](0019-the-gpu-renderer-and-the-camera.md) (the `camera` object's `follow`), [0059](0059-tools-for-checking-through-sonde.md) (the checking skill) |

## Summary

Sonde's `sight` object shows which body the player's sight follows, as `following`, but
can't change it: only Lua's `sight.follow` can. This design gives the object a method,
`follow(body)`, as the `camera` object has, so a check can point the sight at a body, or
at nothing, without a Lua snippet.

## Motivation

- **A rough edge, recorded on 2026-12-28 and still open.** Checking design 0031 in the
  roguelike, a pool was out of the player's view, drawn dimmed, and couldn't be judged.
  `object_set` of `sight`'s `following` was refused, though Lua's `sight.follow` can be
  set. Design 0059 gave Lua and Sonde `move_body`, the other half of that rough edge;
  this is the half left.
- **The refusal says nothing useful.** On 2026-12-31, after `quick_start()`, `sonde
  --app roguelike call object_set '{"object":"sight","property":"following","value":0}'`
  answered that the port "refused it (its write function returned false, or it has
  none), so it may be read-only there, or not take this value". `object_inspect` lists
  `following` beside the properties that can be set, with nothing to tell them apart.
  That is Sonde's to improve, and is in the rough edges; Mote can at least offer a way
  that works.
- **The camera already has the way.** Its object reads `following` and sets it with a
  method, `follow(body)`. An agent that used one expects the same of the other.

## Prior art

- **Mote's `camera` object** (design 0019, D9; `src/introspection/introspection.cpp`):
  `following` is read-only text, "body 7" or "point 120, 40", and `follow(body)` follows
  a body, or stops for 0 or less. *Used*: the same shape.
- **Mote's `sight` object** (design 0020, "Sonde"; design 0021): writable `darkvision`,
  `range`, `wall_clarity` and `outside`, and the methods `reveal()` and `forget()`.
  *Used*: `follow` joins its methods.
- **Lua's `sight.follow`** (`src/scripting/lua_light.cpp`): a body's id, or nil or 0 for
  none. It doesn't check that the body exists; a sight that follows a body that is gone
  sees from nowhere until it is set again. *Used*: the method takes ids the same way.
- **Sonde's `PortObject`** (`sonde/threadport.h`, Sonde 1.31.0): `write` returns only
  whether it took the value; a method may throw, and its message is the call's error.
  *Used* for D1's reason.

## Decisions

### D1. How the sight is pointed

- **A (recommended): a method, `follow(body)`, as the camera's.** A body's id follows
  it; 0 follows nothing. `following` stays read-only. An id that isn't a body's is
  refused with a reason ("no body 12"), since a method can throw and a write can't say
  why. It matches the `camera` object, so the checking skill names both in one row.
- B: `following` writable through `object_set`, as Lua's `sight.follow =` is. Closer to
  Lua, but unlike the camera, and a wrong id fails with Sonde's generic refusal, or is
  taken silently.
- C: nothing new: `lua.run` with `sight.follow = 12`. Works today, but it is the probe
  0059's skill tells agents to stop writing, and the rough edge stays open.

*Decided (2026-12-31):* A, as recommended.

## Design

The `sight` object in `src/introspection/introspection.cpp` gains a method:

```text
follow(body)    a body's id: the sight follows it; 0: it follows nothing.
                Answers true; refuses an id no body has.
```

It sets `world.sight().follow`, as Lua's `sight.follow` does. `following` stays as it
is, read-only.

- **Checked through Sonde,** not a unit test: the tests build without Sonde (the `ci`
  preset), so its objects aren't in them, and `tests/test_introspection.cpp` checks only
  the marks. In the roguelike: follow a body far from the player, see `following` change
  and the light's screenshot show what that body sees, follow 0 and see the floor go to
  memory, give an id no body has and see the reason, and follow the player again.
- **Docs:** the guide's "Screenshots, the camera and the look" section names
  `sight.follow(body)`; the checking skill's table gains it; the changelog; the
  rough edge moves to "Fixed".

## Alternatives considered

- **A writable `following` and a method both.** Two ways to the same thing, which is
  what misled the checks behind design 0059.

## Implementation notes

In "Implement design 0061: pointing the sight from Sonde" (2026-12-31), as designed. Checked through Sonde in the
roguelike, after `quick_start()`, the player body 65 and the crate by the oil pool body
16:

- `follow(16)` answered true; after a tick `following` was 16 and `seen_cells` 24,664,
  where from the player it had been 33,465. With the camera following 16 too, a
  screenshot of `window` showed the room around the crate seen.
- `follow(0)`: `following` 0, `seen_cells` 0.
- `follow(99999)` threw `no body 99999`, and `follow(-3)` threw `"body" must be a
  body's id, or 0 for none`; `following` stayed as it was.
- `follow(65)`: back to the player, 33,460 cells seen.

A negative id is refused rather than taken as none, as the camera's `follow` takes it:
the design says 0 is none, and a negative id is more likely a mistake.

## References

- `src/introspection/introspection.cpp`: the `sight` and `camera` objects.
- `src/scripting/lua_light.cpp`: Lua's `sight.follow`.
- `docs/rough-edges.md`: "Sonde can't point the sight, and Lua can't move a body", and
  "Sonde: an object can't say which properties can be set, nor why a write was refused".
