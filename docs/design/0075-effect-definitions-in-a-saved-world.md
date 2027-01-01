# 0075: Effect definitions in a saved world

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2027-01-01 |
| **Updated** | 2027-01-01 |
| **Implemented in** | "Implement design 0075: effect definitions in a saved world" (2027-01-01) |
| **Related** | [0040](0040-effects.md) (effects, and D7: where they are kept), [0046](0046-saving-to-disk.md) (saving, and D5: definitions saved by value), [0048](0048-places-in-the-engine.md) (what stays when a place changes), [0068](0068-a-clock-that-lasts-across-sessions.md) (a section added to format 1), [0057](0057-magic.md) (spells, whose effects are defined as they are cast) |

## Summary

A saved world keeps its effects in flight, but only by name, and not the definitions
those names stand for. After a restart, an effect whose definition the game makes as it
runs has nothing to run: its later parts don't happen, and a projectile's `on_hit`
plays nothing. Design 0046 decided that definitions are saved by value with what uses
them; effects in flight were left out. This design writes, with each world, the
definitions that what is in flight needs, by name, in a section of their own, and
defines on a read those the game hasn't. The roguelike's workaround, remembering its
spells' names in its index to define them again, can then go.

## Motivation

In the roguelike, each spell's effects are defined the first time it is cast
(`magic.define`, design 0057). Quit with a bolt in flight, start again, and read the
world: the bolt's effect and its hit effect are names the world no longer knows. The
rough edge of 2027-01-01, "A saved world keeps effects in flight, but not the
definitions they use", found it; the roguelike now keeps the names of its spells in its
world's index, and defines them again when the world opens (`magic.remember`).

What the engine does, from the code (`src/world/effects.cpp`, `src/world/saved.cpp`):

- An effect in flight is saved as its name, place, velocity, age and lights. A
  projectile is saved with its part by value, `on_hit` and `on_end` as names.
- Definitions live in the world, by name, and stay across a reload, `world.clear` and a
  change of place (designs 0040, D7; 0048, D1). They aren't in a saved world, so they
  are lost when the program ends.
- An effect in flight whose definition is missing runs no more parts and ends. A part
  or a projectile that plays a missing name plays nothing, and says nothing.
  `world.play` of a missing name, from a script, is an error.

So the loss is silent. Every game that defines effects while it runs (spells, generated
weapons) has to find this out and work round it as the roguelike did: "Use Mote on Mote"
(AGENTS.md).

Design 0046, D5, decided: "Effect and character definitions are saved with the effects
and characters that use them, by value, as the world holds them now." Characters'
figures and projectiles' parts are; effects in flight aren't, and its implementation
notes don't say why. This design settles how, since by value per effect would undo
design 0040, D7: a definition changed by name changes the effects in flight.

**Goals:** a read world runs its effects in flight as they would have run; no change for
a game that defines all its effects at start; saves written before still read.

**Non-goals:**
- Saving every definition: the game's own files (`effects/*.lua`, design 0041) and its
  start define most, as its materials are.
- Warning of a play of an unknown name from a part: see Open questions.

## Prior art

- **Mote's own saves** (design 0046): materials are written as a palette, name by
  number, as The Powder Toy's OPS saves do, and a read maps them by name and refuses
  one the game hasn't. A character's figure and a projectile's part are written by
  value. Design 0068 added a section (`NEXT`) within format 1, so files written before
  still read. *Used:* definitions by name, in a section of their own, within format 1.
- **Godot's resources**
  ([Resources](https://docs.godotengine.org/en/stable/tutorials/scripting/resources.html),
  [ResourceSaver](https://docs.godotengine.org/en/stable/classes/class_resourcesaver.html)):
  a sub-resource is either external, saved as a file of its own and referred to by
  path, or built in, saved inside the scene that owns it. `ResourceSaver.save` has
  `FLAG_BUNDLE_RESOURCES`, "Bundles external resources". The pages don't say what a
  load does with a missing external resource. *Used:* a saved world bundles what it
  refers to. *Not suitable:* a flag the game chooses; the engine knows which
  definitions a world needs.
- **Design 0040, D7:** definitions by name in the world, a definition given again
  replacing the old one, and effects in flight going on as the new one says. *Used:*
  on a read, the game's definition wins over the saved one.

## Decisions

### D1. Which definitions a saved world holds

- **A (recommended): those that what is in flight needs, by name.** The definition of
  each effect in flight, and of each name a projectile's `on_hit` or `on_end` plays,
  and, following those, each name a part plays (`play`, a trail's parts, a projectile
  part's own names), until no new name comes. Each is written once, by name. A world
  with nothing in flight writes none. This is design 0046, D5, for effects, without
  giving each effect a copy of its own.
- B: every definition the world has. Simpler, and it would also cover `world.play` of a
  name defined before a quit; but each place's file (design 0048) would carry every
  spell, and a game's own definitions would be frozen into every save.
- C: none, and a read refuses a world whose effects in flight name a definition the
  game hasn't, naming it, as a missing material is refused. Nothing silent; but the
  game must define every effect before it reads, which a game defining effects as it
  runs can't know to do, and the roguelike's workaround stays.

*Decided (2027-01-01):* A, as recommended.

### D2. On a read, when the game already has a definition of that name

- **A (recommended): the game's stays; a saved one fills only a name not defined.** As a
  definition given again changes the effects in flight (design 0040, D7), a game whose
  spell was fixed since the save plays the fix, and a definition from the game's own
  `effects/` files is never put back to an old copy. A saved definition put in is
  defined as any other: `world.effect_names()` lists it, and the game can replace it.
- B: the saved one replaces the game's. The world runs exactly as saved; but it would
  undo a fix, and undo the effects editor's files (design 0041) with an old copy.
- C: each effect in flight runs its own saved copy; new plays use the game's. Exact for
  what was in flight and current for the rest; but the world would hold definitions
  per effect, against design 0040, D7, and the effects editor's change would no longer
  reach an effect in flight.

*Decided (2027-01-01):* A, as recommended.

### D3. Where they are written

- **A (recommended): a section of their own after each world, `EFCT`, within format 1.**
  As design 0068 added `NEXT`: a file written before has no such section and reads as
  today, and the format's version stays 1, so no save is refused. The definitions are
  written with the same code as a projectile's part, which already writes every kind of
  part.
- B: in the world's own section, with the format's version made 2. Tidier, but every
  save written before is refused (design 0046, D5), the roguelike's among them, for a
  change that needs no refusal.

*Decided (2027-01-01):* A, as recommended.

### D4. The roguelike's workaround

- **A (recommended): remove it.** `magic.remember`, the index's `spells` and the calls in
  `open_world` and `on_reload` go; `magic.define` stays, defining a spell the first time
  it is cast. An index written before keeps a `spells` table nothing reads, which is
  harmless. The rough edge moves to Fixed.
- B: keep it as well. Nothing to change in the game, but the game would go on doing the
  engine's work, which is the rough edge.

*Decided (2027-01-01):* A, as recommended.

## Design

The recommendations, as one whole.

### Writing

When a world is written, to a save (`saves.write`), a place's file, or the chaos test's
round trip (`write_world`), the engine gathers the names it needs: each effect in
flight's, and each projectile's `on_hit` and `on_end`, in the world and, in a save, in
the worlds the scripts kept by name (`world.save`), which the save holds too (design
0046, D1). For each name it has a definition
of, it writes the definition and adds the names its parts play (a `play` part's name; a
projectile part's `on_hit`, `on_end` and its trail's parts), until no new name comes. A
name with no definition is left out: a world already in that state reads as it was.

The section `EFCT` follows the file's other sections: the count, then each name and its
definition, in the order of their names, so the same world writes the same bytes. One
section serves the file, whatever worlds it holds.

### Reading

After the world is loaded, each definition in `EFCT` whose name the game hasn't defined
is defined, as `world.define_effect` does, checked against the game's materials as any
definition is; a part naming a material this game hasn't refuses the read, naming it, as
the world's own palette does. A file with no `EFCT` reads as today.

Within one run, a world kept by `world.save` (design 0016) and loaded again needs
nothing: the definitions stay in the world across `world.load`.

### In C++

`SavedWorld` gains nothing; the gathering and the section are in the save file's code
(`src/scripting/save_file.cpp`), with a `World` function that lists the names in flight
and one that defines a name only if it is missing. The parts' writing moves from the
projectile's code to a function both use.

### The roguelike

`magic.remember` and `index.spells` go (D4). A bolt cast, the game quit and started
again, and the world read: the bolt flies on, and its hit plays.

### Tests

- A world with an effect whose definition is made by a script, written and read into a
  fresh `Simulation` that never defined it: the effect's later parts run, and its
  projectile's `on_hit` plays.
- A definition changed by the game before the read is kept (D2).
- A file written before, with no `EFCT`, reads as before.
- The same world writes the same bytes twice (the chaos test's invariant 7 already
  checks a round trip).
- In the roguelike: a bolt in flight across a quit and a fresh start.

### The guide

scripting.md's saving section says which definitions a saved world carries, and that
the game's own win.

## Alternatives considered

- **Give each effect in flight a pointer to its definition, as a projectile has,** and
  save it by value: exact, but against design 0040, D7 (D2's C).
- **Save definitions with `keep`:** the game's data, in its hands; but the engine knows
  what is in flight, and the game would have to.

## Open questions

- Whether a part or a projectile that plays an unknown name should say so, as an error
  in the log once per name. It is silent today, whatever this design does; after it, a
  missing name means a mistake in the game rather than a restart.
- Whether `world.play` of a name defined before a quit, not in flight, should be
  covered, as D1's B would.

## References

- `src/world/effects.cpp`: `start_effect`, `run_due_parts`, `end_effects`,
  `define_effect`.
- `src/world/saved.cpp`, `src/world/saved_file.cpp`: what a saved world holds; a
  projectile's part written by value.
- `src/scripting/save_file.cpp`: the sections, and `NEXT` (design 0068).
- `examples/roguelike/scripts/magic.lua`: `magic.define`, `magic.remember`;
  `examples/roguelike/scripts/main.lua`: `open_world`, `on_reload`.
- docs/rough-edges.md: "A saved world keeps effects in flight, but not the definitions
  they use" (2027-01-01).

## Implementation notes

From "Implement design 0075: effect definitions in a saved world" (2027-01-01):

- **`EFCT` is written only when there is something in it,** so a world with nothing in
  flight writes the same bytes as before. It comes last in the file, after the saved
  worlds, one section for the whole file.
- **A saved definition that can't be defined refuses the read,** naming the effect, as
  `World::define_effect`'s checks say; this is before the world is touched. Definitions
  defined before the failing one stay, which does no harm.
- **The roguelike's `magic.spell_of` went with `magic.remember`,** which was its only
  caller. The roguelike's test of the workaround, that a spell defined before a quit is
  defined at the next start, became one of what the rough edge was about: a bolt in the
  air at a quit hits after the next start. It fails without the engine's change.
- **The maths test's hash changed, and only by the new section.** "One scene of
  everything ticks to the same world on every platform" hashes the world's file from
  `WRLD` to its end, and its scene has effects in flight. Hashed up to `EFCT`, it gave the
  old value exactly, so the simulation didn't change; the new value takes in the
  section.
- **Checked in the roguelike through Sonde:** a fire bolt cast in dungeon 1 and in the
  air when `on_quit()` ran; its place's file held `EFCT` with `spell:bolt:fire:` and
  `spell:bolt:fire::hit`; a fresh start, opening the world from the worlds screen,
  listed both as defined in Sonde's `effects` object, though it never cast the spell.

