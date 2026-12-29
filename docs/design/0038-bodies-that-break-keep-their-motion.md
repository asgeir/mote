# 0038: Bodies that break keep their motion

| | |
|---|---|
| **Status** | Implemented |
| **Implemented in** | "Implement design 0038: bodies that break keep their motion" (2026-12-29) |
| **Created** | 2026-12-29 |
| **Updated** | 2026-12-29 |
| **Updates** | [0005](0005-rigid-bodies.md) (D8: the velocity a piece starts with, and when it is first stamped) |
| **Related** | [0035](0035-fire-water-oil-and-steam.md) (burning oil, which keeps a body burning on water), [0015](0015-water-flows-round-bodies.md) (what a body displaces) |

## Summary

On 2026-12-29 the maintainer poured burning oil into the showcase's Water and oil bay. The
floating wooden box and ball caught fire. Then they were pushed violently down into the
water, and in one run one was thrown a long way into the air.

A burning body loses a cell or two almost every tick, so it is rebuilt almost every tick:
its Box2D body is destroyed and a new one made for each piece. Two things go wrong
there:

1. **The new body starts with the wrong velocity.** Mote gives Box2D the velocity of the
   piece's centre. Box2D takes it as the velocity of the body's origin, the corner of its
   grid, and adds the spin times the distance between them when the mass is set. A box
   spinning at 11 radians a second gained more than 100 cells a second, in a direction
   set by its spin.
2. **The new body floats for nothing on its first step.** Buoyancy is applied when a body
   is stamped, for the next step. A rebuilt body is a new Box2D body, so it loses that
   force and its damping, and falls on its first step as if in air. Rebuilt every tick, a
   burning box sinks.

This document gives each piece the velocity its own cells had, and stamps each piece as
soon as it is made, so its buoyancy and drag act on that step.

## Motivation

What was measured, in the showcase's Water and oil bay through Sonde, with burning oil
poured over the box and the ball:

- **The push.** The box sank 41 cells in 20 ticks, reaching 174 cells a second, and came
  to rest on the bay's floor. Gravity alone adds 1.6 cells a second a tick (98 cells a
  second squared); the box gained up to 50.
- **Where it came from.** A spike logged the box's velocity round each part of the tick.
  On a tick with a rebuild, the velocity changed before Box2D stepped at all: from −7.9
  to 115.8 cells a second at tick 431, and from −1.0 to 84.0 at tick 436. The box was
  spinning at 7 to 11 radians a second, and its centre is about 10 cells from its grid's
  corner.
- **Why.** Box2D 3.2's `b2BodyDef::linearVelocity` is "the initial linear velocity of the
  body's origin", and `b2Body_SetMassData`, which `create_body` calls after making the
  shapes, moves the centre of mass and adds the spin times how far it moved. Design 0005,
  D8, meant each piece to keep "the old one's velocity at its centre"; it has kept the
  velocity at its origin instead, since the first implementation. A body that breaks
  while still is unaffected, which is why it went unseen.
- **The lost buoyancy.** On a rebuild tick, the box's velocity changed by exactly gravity
  over the step, 1.63 cells a second, with no buoyancy or drag. After the push was fixed
  in a spike, the box still sank from y 131 to 149 while it was rebuilt every tick, and
  rose back when the rebuilds paused.
- **Both fixed,** in a spike: the box and the ball stayed at the surface while they
  burnt down, from 280 cells to 33, and the fastest either moved was 12 cells a second.

### Goals

- A body that loses cells keeps moving as its cells were moving.
- A body that loses cells in a liquid keeps floating as it did.

### Non-goals

- Making rebuilds cheaper, or fewer. A burning body is rebuilt most ticks; what that
  costs wasn't measured, and is for its own design if it shows.
- Loose solid cells that land on a body as terrain (see Open questions).

## Prior art

- **Box2D 3.2's source** (`include/box2d/types.h`, `src/body.c`, at the version vcpkg
  pins): `b2BodyDef::linearVelocity` is the velocity of the body's origin, and
  `b2Body_SetMassData` adds `angularVelocity × (new centre − old centre)` to the
  velocity. *Used*: D1 follows from it.
- **Box2D's [simulation documentation](https://box2d.org/documentation/md_simulation.html)**:
  a step "resets forces and torques", and damping is a field of the body's definition.
  So a force applied before a body is destroyed is lost, and a new body has no damping
  unless it is given some. *Used*: D2.
- **Noita** ([80.lv interview](https://80.lv/articles/noita-a-game-based-on-falling-sand-simulation/)):
  when a pixel of a rigid body is destroyed, the simulation recalculates the body's
  shape, or makes several bodies if it is cut into pieces, as Mote does. It says
  nothing about how motion is kept. The GDC talk on its tech has no public transcript.
  *Watched*: nothing to use.

## Decisions

### D1. The velocity a piece starts with

- **A (recommended): each piece's own centre of mass, as its cells were moving.** The
  piece's velocity is the old body's velocity at the piece's centre of mass, set after
  the mass, so Box2D doesn't shift it; its spin is the old body's. A piece cut from the
  rim of a spinning body flies off along the rim, as it should. This is what design 0005,
  D8, decided; the code didn't do it.
- B: the old body's centre-of-mass velocity for every piece, with its spin. Simpler, but
  the pieces of a spinning body would leave together rather than flying apart.
- C: as now. A spinning body that loses a cell is thrown.

*Decided (2026-12-29):* A, as recommended.

### D2. When a piece first floats

- **A (recommended): stamp each piece as soon as it is made.** The rebuild stamps it at
  once, before the step, so buoyancy and drag (design 0005, D6) act on that step, as they
  would have on the old body. It is lifted and stamped again after the step, as every
  awake body is: a rebuild costs one more stamp. In the spike, the box stayed at the
  surface.
- B: keep the old Box2D body for the biggest piece and change its shapes, rather than
  making a new one. It keeps its forces, damping, contacts and sleep, and saves making a
  body. But it is a bigger change to how bodies are rebuilt, and the other pieces still
  need A.
- C: carry the old body's last buoyancy force and damping over to the new one. It keeps
  what was lost, but applies a force worked out for a shape the body no longer has.

*Decided (2026-12-29):* A, as recommended.

## Design

Assuming the recommendations.

**`create_body`** takes the velocity of the body's centre of mass, and sets it with
`b2Body_SetLinearVelocity` after `b2Body_SetMassData`, so Box2D's shift of the centre
doesn't change it.

**`rebuild`** works out each piece's centre of mass from its cells, before it makes the
pieces, and gives each the old body's velocity at that point. After making a piece of at
least 4 cells, it stamps it.

**Tests:**
- A spinning body that loses a cell keeps the velocity of its centre to within a cell a
  second, and its spin.
- A piece cut from a spinning body leaves at the velocity its cells had.
- A floating body that loses a cell every tick stays afloat.

## Implementation notes

"Implement design 0038: bodies that break keep their motion" (2026-12-29):

- **`create_body` no longer passes the velocity in the body definition.** It sets it after
  the mass, so there is one velocity, the centre's, rather than one Box2D first takes as
  the origin's and then shifts.
- **The tests spin a body by dropping a plank with one end on a stone pillar,** since
  `push_body` pushes at the centre of mass and can't. They take it once its spin is
  steady from one tick to the next, so nothing touches it. On the old engine, the
  spinning plank that lost a cell gained 29 cells a second in a step, where gravity gives
  1.6; the floating box that lost a cell every tick sank 9.6 cells, where it now sinks
  0.5. The test of a split measures the pieces' centres a step after they parted, so it
  takes their relative motion over that step back out.
- **In the showcase,** with burning oil poured over the box and the ball, both stayed at
  the surface while they burnt away, between y 124 and 140, where the box had been driven
  to the floor at y 172. The fastest either moved was 34 cells a second, the box when it
  was down to about 55 cells, bobbing 8 cells up and
  back. No loose cell pinned a body (see Open questions).

## Alternatives considered

- **Not rebuilding a body for every lost cell,** only every few ticks or after a few
  cells. Fewer rebuilds, but a body would keep cells it has lost, and still need A for
  the rebuilds it does.

## Open questions

- **Loose solid cells on a body.** An island too small to be a body (fewer than 4 cells)
  is thrown as particles, which land as grid cells; a solid one is terrain. In the bay, a
  loose ember lay inside the box for 6 ticks, and wood cells above the sunk box
  held it on the floor, asleep: a sleeping body isn't stamped, so nothing lifted it. With
  D1 and D2 in the spike, neither happened. If it does, it needs its own design.

## References

- [Design 0005: Rigid bodies made of pixels](0005-rigid-bodies.md)
- [Design 0015: Water flows round bodies](0015-water-flows-round-bodies.md)
- [Design 0035: Fire, water, oil and steam](0035-fire-water-oil-and-steam.md)
- [Box2D: Simulation](https://box2d.org/documentation/md_simulation.html)
- [80.lv: Noita, a game based on falling sand simulation](https://80.lv/articles/noita-a-game-based-on-falling-sand-simulation/)
