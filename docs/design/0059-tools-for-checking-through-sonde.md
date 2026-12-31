# 0059: Tools for checking through Sonde

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-31 |
| **Updated** | 2026-12-31 |
| **Implemented in** | "Implement design 0059: tools for checking through Sonde" (2026-12-31) |
| **Updates** | [0007](0007-input-from-sonde.md) (the surfaces gain places) |
| **Updated by** | [0065](0065-adopting-sonde-1-32.md) (descriptions in Sonde) |
| **Related** | [0056](0056-bodies-made-inside-terrain.md) (where a body fits), [0019](0019-the-gpu-renderer-and-the-camera.md) (the surfaces through the camera), [0058](0058-aiming-from-the-hands.md) (where these probes were written) |

## Summary

Checking designs 0057 and 0058 through Sonde, the same probes were written again and
again, and one gap was recorded that wasn't one: Mote's `world` surface has always taken
cells, and the guide says so. This design adds what was missing, and puts a description
of the tools where an agent sees it at the moment it is about to write a probe.

- **A skill, `checking-mote`, describes the tools** (D1): its one-paragraph description
  is always in an agent's context; its body, a table from what is wanted to the tool
  that gives it, loads only when it is used.
- **Its long parts are copied from the guide by a script,** and a check fails when an
  object Mote shows isn't named in it (D2).
- **Stepping and sampling is a Sonde repro script,** not a new method (D3), once Sonde
  is installed with `sonde run`.
- **`world.move_body(id, x, y)` moves a body or a character** (D4), keeping its id, its
  sight and its camera, with its velocity stopped (D5).
- **The characters in view are places on the surfaces** (D6), so `input_move
  {"object": "camera"}` aims at the one the camera follows.

## Motivation

The rule "a probe written a third time is a candidate for a tool" (AGENTS.md) came from
these checks. Going through them:

| Probe | Times | What it lacked |
|---|---|---|
| Reading positions and velocities with `lua run` | many | Nothing: the `characters` and `pixel_bodies` tables give them. Not known at the moment of writing the probe. |
| Working out a cell's pixel on the `window` surface from two `input_move`s | 2 | Nothing: the `world` surface takes cells (design 0007, D1). A wrong rough edge was recorded and corrected. |
| `sim_stats.step`, then `lua run`, in a loop of shell calls | several | A loop in one call. |
| Making a test room and moving the player by spawning a new one | several | A way to move a body. The new player had a new id, so the sight and the camera still followed the old one, and the screenshots showed nothing until that was found. |
| Cropping a screenshot around the player with `sips` | 4 | A screenshot of a part of a surface, or around a thing on it. |

Two of the five needed nothing new, only knowing what was there. The rest need a tool,
and the knowing needs a place to be: the guide's Sonde section is long and written for
people, and an agent reads it only when it thinks to, which is the moment it already
believes it knows the answer. AGENTS.md is read whole every session, so a table there
costs every session, whether it checks through Sonde or not.

## Prior art

- **Claude Code's skills** ([code.claude.com/docs/en/skills](https://code.claude.com/docs/en/skills),
  read 2026-12-31): a project's skills live in `.claude/skills/<name>/SKILL.md`. A
  skill's description is in context from the start, so the agent knows when to use it;
  its body loads only when it is used, and files beside it only when read. The
  description is cut at 1,536 characters in the listing, and the body is best under 500
  lines. Skills follow the open Agent Skills standard, which other agents read too.
  *Used* for D1.
- **The Agent Skills standard** ([agentskills.io](https://agentskills.io)): the format's
  fields, outside Claude Code. *Used* for D1: the skill uses only its fields, `name` and
  `description`, so an agent other than Claude Code can read it.
- **Sonde's own skill** (`~/.local/sonde/share/sonde/templates/skills/sonde`, Sonde
  1.31.0): a `SKILL.md` of about 200 lines, whose description says when to load it
  ("before your first call to a Sonde tool"), and reference files read when needed. It
  covers Sonde for a Qt application, and says nothing of Mote's objects. *Used* for D1's
  shape: Mote's skill sits beside it, for what only Mote has.
- **Sonde's design 0123, references written from the guides**
  ([tools/skill_references.py](https://github.com/asgeir/sonde/blob/v1.31.0/tools/skill_references.py)):
  each reference file is a few sections of the guides, copied by a script, so every fact
  has one source; `--check` fails when they differ. *Used* for D2.
- **Sonde's repro scripts, design 0035**
  ([repro-scripts](https://github.com/asgeir/sonde/blob/v1.31.0/docs/guide/repro-scripts.md)):
  `sonde run` runs JavaScript in which each tool is a function; "one loop in one process
  and one session does what would otherwise be a separate command for each". *Used* for
  D3. The Sonde installed here was built without it (`SONDE_BUILD_SCRIPTING`): `sonde
  run` answers "no command 'run'", though `sonde types` and the guide describe it. That
  is in the rough edges.
- **Sonde's surface places and spaces, its design 0158** (`Sonde::SurfacePlace` and
  `Sonde::SurfaceSpace` in `sonde/threadport.h`): a place is a named rectangle on a
  surface, which the input tools aim at with `"object"` and `window_list` lists; a space
  is another way to count on a surface. *Used* for D6: places. Spaces aren't needed:
  the `world` surface already counts in cells.
- **Box2D 3.2's `b2Body_SetTransform`** (`box2d/box2d.h`): "This acts as a teleport and
  is fairly expensive"; `b2Body_SetTargetTransform` moves a kinematic body there over a
  step. *Used* for D4: a move is a teleport, made rarely, by a script or a check. The
  target transform is *not suitable*: Mote's bodies are dynamic.
- **Mote's design 0056**: a body made where terrain is goes to the nearest place within
  32 cells where it fits, up first, or isn't made. *Used* for D4: a body moved goes
  where it fits in the same way.
- **The Powder Toy, Noita and Sandspiel** have no agent-facing tools to compare with.
  Not looked at further.

## Decisions

### D1. Where the tools are described

- **A (recommended): a skill in the repository, `.claude/skills/checking-mote/`.** Its
  description, always in context, says when to load it: before the first Sonde call or
  Lua probe of a check, and before writing a probe a second time. Its body is a table
  from what is wanted ("where a character is", "point at a cell", "step and watch a
  value", "move the player") to the object, surface, method or script that gives it,
  with the traps (`world` counts in cells; a new character needs `sight.follow` and
  `camera.follow`). It is in context only when it is used.
- B: a table in the guide's Sonde section only. One place, for people and agents, but an
  agent reads it only when it thinks to, which is the trap this design is about.
- C: a table in AGENTS.md. Always seen, and always paid for, in every session, also
  those that never touch Sonde.
- D: descriptions in Sonde itself, on each object and method, shown by `object_inspect`
  and `sonde describe`: the description is where the tool is. Sonde's `PortObject` and
  `PortMethod` have no field for one, so this waits on Sonde; it is in the rough edges.

*Decided (2026-12-31):* A, as recommended.

### D2. Keeping the description true

- **A (recommended): its long parts copied from the guide by a script, and a check.**
  The skill's body is short and written for it; its `references/` are sections of
  [developing.md](../guide/developing.md)'s Sonde part, copied by
  `tools/skill_references.py` as Sonde's are. `check.py` gains `skill`: it fails when the
  references differ from the guide, or when an object Mote shows to Sonde (a
  `Sonde::PortObject` in `src/introspection/`) isn't named in the skill.
- B: written by hand, kept by review. Cheaper now; the skill drifts as objects come and
  go, and a skill that is wrong is worse than none, as it is trusted.
- C: the skill only points to the guide's headings. One source, but the agent then reads
  a long guide, which is what D1 avoids.

*Decided (2026-12-31):* A, as recommended.

### D3. Stepping and watching a value

- **A (recommended): a Sonde repro script, kept in the repository.**
  `tools/sonde/watch.js`, run as `sonde run tools/sonde/watch.js TICKS EVERY 'LUA'`,
  steps the world and prints the tick and the Lua expression's value every `EVERY`
  ticks. Nothing new in Mote; Sonde already does loops of tools. It needs Sonde
  installed with `sonde run` (`SONDE_BUILD_SCRIPTING`, on by default), which the guide's
  install steps will say.
- B: a method of Mote's, `sim_stats.sample(ticks, every, code)`, returning the ticks and
  values. Works with any Sonde, and is one call; but it is a second way to do what Sonde
  does, and each next "loop of X" would want its own method.
- C: nothing: shell loops of `sonde call`, as now. Each call is a process and a request;
  the checks in 0057 and 0058 wrote them by hand each time.

*Decided (2026-12-31):* A, as recommended.

### D4. Moving a body

- **A (recommended): `world.move_body(id, x, y)`, to where `world.body` and
  `world.character` say it is.** (x, y) is its centre of mass, so `move_body(id, b.x +
  10, b.y)` moves it 10 cells right. Its angle stays. Its cells go with it at once, and
  it goes where it fits, as a body made there would (design 0056): the nearest place
  within 32 cells, up first. It returns false if the body is gone or nothing fits near.
  A character is a body, so it moves too, with its id, its figure, the sight and the
  camera that follow it. `world_debug.move_body(id, x, y)` does the same from Sonde.
- B: to (x, y) as its top-left corner, as `world.spawn_body` takes it. Matches making a
  body, but not reading one: a script reads the centre, and would convert.
- C: no move; respawn, as now. Each check that moves the player re-points the sight and
  the camera, and anything keyed by the old id is lost.

*Decided (2026-12-31):* A, as recommended.

### D5. A moved body's speed

- **A (recommended): stopped.** Its velocity and spin are set to zero, and it is woken.
  A move is a placing: the player moved into a test room shouldn't arrive at the speed
  they were falling.
- B: kept. A moving thing teleported keeps going, as a portal would have it; a game that
  wants a portal can push it again after the move.

*Decided (2026-12-31):* A, as recommended.

### D6. Places for Sonde's tools

- **A (recommended): each character in the camera's view, on both surfaces, and the
  camera's target as `camera`.** On `window` in its logical pixels, on `world` in cells:
  the box of its capsule. A character is named `character <id>`, the id `characters`
  gives; the one the camera follows is also named `camera`, so `input_move
  {"window": "window", "object": "camera"}` aims at the player in the roguelike, and
  `window_list` lists what is on screen.
- B: characters and bodies. Bodies are many, debris and thrown things among them, and
  `window_list` would list each.
- C: places the scripts name, with a call such as `world.name_place(id, "player")`.
  Names a game chooses, but a new Lua function, and a game that names nothing gets
  nothing.

*Decided (2026-12-31):* A, as recommended.

## Design

**The skill.** `.claude/skills/checking-mote/SKILL.md`, with only the standard's fields:

```markdown
---
name: checking-mote
description: Check a change to Mote or the roguelike through Sonde: what each of Mote's
  Sonde objects, surfaces and methods gives, and the scripts in tools/sonde. Load it
  before the first Sonde call or Lua probe of a check, and before writing a probe a
  second time: what you are about to write may already be a tool.
---
```

Its body, under 150 lines:

- **What is wanted, and what gives it**, a table: where a character or body is and how
  it moves (`characters`, `pixel_bodies`); a cell's material (`world_debug.material_at`);
  the tick, the specks, the bodies awake (`sim_stats`); step N ticks
  (`sim_stats.step`); step and watch a value (`tools/sonde/watch.js`); press an action
  (`input.press`, `input.push`); point at a cell (`input_move` on `world`); point at the
  player (`"object": "camera"`); move the player (`world.move_body` or
  `world_debug.move_body`); a screenshot (`window_screenshot`, and the passes).
- **Traps**: the `world` surface counts in cells, `window` in points; stepping pauses;
  `object_invoke` of `input.press` needs `ticks`; a reload fails if `keep` holds a
  function; a character made anew needs `sight.follow` and `camera.follow`.
- **When a probe repeats**: the rule in AGENTS.md, and where to propose the tool.
- **`references/`**: the guide's Sonde sections, copied by `tools/skill_references.py`.

`check.py skill`, run by the pre-push hook: the references match the guide, and each
`Sonde::PortObject` name in `src/introspection/` appears in `SKILL.md`.

**The watch script.** `tools/sonde/watch.js`:

```js
// sonde run tools/sonde/watch.js TICKS EVERY 'LUA': steps, and prints the value of LUA
// (an expression, or code that returns) every EVERY ticks.
const [ticks, every, code] = args;
for (let done = 0; done < Number(ticks); done += Number(every)) {
  const tick = object_invoke({ object: "sim_stats", method: "step", args: { ticks: Number(every) } });
  log(tick.result, object_invoke({ object: "lua", method: "run", args: { code } }).result);
}
```

(The exact result fields are as `sonde types` declares them; checked when built.)

**Moving a body.** `World::move_body(BodyId id, float x, float y)`, in
`src/bodies/bodies.cpp`: the body's cells are lifted, its transform set by
`b2Body_SetTransform` with its angle kept, its place fitted as 0056's `clear_of_terrain`
fits a new one, its velocity and spin set to zero, woken, and stamped. A character's
mover joint is set to the new place, so it doesn't pull it back. Lua:
`world.move_body(id, x, y)`; Sonde: `world_debug.move_body(id, x, y)`.

**Places.** The `window` and `world` surfaces of `src/introspection/` gain `places`:
each character whose capsule's box meets the camera's view, as `character <id>`, and the
camera's target also as `camera`, through the frame's `PointToCell` for `window`.

**Docs.** The guide's Sonde section gains the watch script, `move_body` and the places,
and its install steps say Sonde needs `sonde run`; `scripting.md` gains
`world.move_body`; the changelog.

## Alternatives considered

- **A Mote method for every repeated probe.** Each one small, but Sonde's scripts do
  loops and sequences of tools already; methods are for what only Mote can see.
- **A `cells` space on the `window` surface.** It would let `window` aim by cell too, but
  `world` already does, and two ways to the same thing is what misled the 0058 check.

## Open questions

- Screenshots of a part of a surface, or around a place, are Sonde's to add
  (`window_screenshot` takes only `window` and `maxSize`). With D6's places, a
  screenshot around `camera` would need no more from Mote. In the rough edges.

## Implementation notes

In "Implement design 0059: tools for checking through Sonde" (2026-12-31), after design 0060 made the `dev`
build give `sonde run`:

- **A character's pogo is let go, not its mover.** The Design says the mover joint is
  set to the new place, so it doesn't pull the character back. The mover drives a
  velocity, not a place, so it needs nothing. The pogo joint does hold a place: the
  ground under the character, until the next tick casts afresh. `move` destroys it and
  clears `on_ground`, as a jump does. A test moves a walking player into the air, 120
  cells on, and it falls and stands there.
- **What a moved body displaces stays at its new place.** The lift keeps the cells a
  body left, for the next stamp to put what it displaces into. After a move those are
  far away, so `move` clears them, as for a body just made.
- **`CharacterState` gains its capsule's box,** `left`, `top`, `width` and `height`: the
  places need it, and the state gave only the centre. Not in the Design; a small
  addition to the C++ API. The Lua table doesn't show it.
- **A place is cut to the view,** so that `"object"` aims at the part on screen; a
  character wholly out of view isn't listed.
- **`watch.js` reads the text.** The Design's sketch read `tick.result`, which doesn't
  exist: a script gets `object_invoke`'s result only as text, `Invoked step -> 1109`
  (in the rough edges). The script reads the value after the arrow. It also takes an
  expression without `return`, and checks its arguments.
- **The check is a step of `checks.toml`, named `skill`,** run by `python3
  tools/check.py run skill` and at each commit and push, not a built-in of `check.py`. It
  also checks that the skill names each of the guide's reference files, and each
  surface, besides each object. Its first run caught a gap: the skill named `lua.run`
  but not the object `lua`.
- **The guide's Sonde part has headings now.** It was one section, "Build and test",
  with each subject a run-in paragraph, so a script had nothing to copy by. It has
  "Driving it through Sonde", with a heading for each subject, and a new section,
  "Tools for checking", with output from a run. Its count of the objects was out of
  date: nine, leaving out `sound`, `input` and `saves`.
- **Checked through Sonde** in the roguelike, after `quick_start()`, the player body 65:
  - `window_list` listed `character 65` and `camera` on both surfaces.
  - `input_move` with `"object": "camera"` put the pointer at cell (38.5, 333.8), the
    middle of the player's box, as `input.pointer()` read it.
  - `world_debug.move_body` to (90, 300) answered true. The player was there, stopped,
    with the same id. After 90 ticks they stood on the ground below, and a screenshot of
    `window` showed them lit there, with the camera following.
  - `watch.js 60 15` printed the fall: 303.1, 312.4, then 319.4 twice. With EVERY 0 it
    stopped with its usage, exit 1.

## References

- `src/introspection/introspection.cpp`: the objects and surfaces.
- `src/bodies/bodies.cpp`: `spawn`, `clear_of_terrain`, `stamp`, `lift`.
- `src/bodies/characters.cpp`: the mover joint.
- `docs/guide/developing.md`: the Sonde section.
- `AGENTS.md`: the rule on probes written a third time.
