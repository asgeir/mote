# 0041: An effects editor

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-29 |
| **Updated** | 2026-12-29 |
| **Implemented in** | "Implement design 0041: an effects editor" (2026-12-29) |
| **Related** | [0006](0006-scripting.md) (scripts, their folder and reloads), [0010](0010-state-that-survives-a-reload.md) (what a reload keeps), [0040](0040-effects.md) (effects, and the format this saves) |

## Summary

Design 0040 made effects data: Lua tables of parts, kept by name in the world. This
document adds an **editor** for them, a window of the engine's own, opened from the
"Mote" panel. It lists the effects defined, shows the selected one as an outline of its
parts with the selected part's fields beside it, and changes the world's definition as
each field is edited, so the next play, and the effects in flight, use the change at
once. A Play button plays it at a spot picked in the world. Save writes it as a Lua file
in the scripts' folder, `effects/<name>.lua`, in the format design 0040 reads, and a new
`world.load_effects()` defines every such file, so what the editor saves is what the
game loads.

## Motivation

Tuning an effect today means editing a Lua file, pressing F5, and playing the effect
again: from a script, a scroll in the roguelike, or `effects.play` through Sonde. A
blast's strength, a bolt's gravity or a trail's spacing takes many rounds of that, each
a few seconds, with the world reset or moved on between them. The roadmap's "Next" asks
for an editor in the engine's panel that saves the format.

### Goals

- See every effect defined, and the parts of each, with every field design 0040's
  format has.
- Change a field and see the change the next time the effect plays, with no reload and
  no world reset.
- Play the effect at a chosen spot, in a chosen direction, again and again.
- Add, copy, remove and reorder parts, a projectile's trail included, and make a new
  effect.
- Save an effect as a Lua file that design 0040's reader reads back to the same
  definition, and that a person can still read and edit by hand.
- Use it on the roguelike's and the showcase's effects.

### Non-goals

- **Curves over time.** Defold keys a property to a curve over an emitter's life;
  design 0040's parts have none. A part that changes over time is a part that repeats.
- **A node graph.** An effect is a list of parts; chains are by name.
- **Editing materials, particles or anything else.** Other editors would be designs of
  their own.
- **Keeping a hand-written file's comments and layout.** Save writes the whole file
  (D5).
- **A shipped game's tools.** Who may open the engine's panel in a released game is for
  later (open questions).

## Prior art

- **Defold's particle FX editor**
  ([manual](https://defold.com/manuals/particlefx/)): an outline of the effect's
  emitters and modifiers, with the selected one's properties below it; play, stop and
  pause from the View menu, and an edit is seen at once, even while paused. Numeric
  properties have a value and a spread. *Used:* the outline with the properties beside
  it (D2), and edits seen at once (D3). Its curves are a non-goal.
- **Unreal's Niagara**
  ([overview](https://dev.epicgames.com/documentation/en-us/unreal-engine/overview-of-niagara-effects-for-unreal-engine)):
  an emitter is a stack of modules in fixed groups (spawn, update, events, render), run
  top to bottom; one emitter's events start another's handler. *Used:* a stack of parts
  run in order, as design 0040's already are, and chains shown as links by name. *Not
  suitable:* its modules are shader graphs, far more than a table of fields needs.
- **serpent** ([repository](https://github.com/pkulchenko/serpent)): writes a Lua table
  as text that `loadstring` reads back, in one line or as an indented block, with sorted
  keys and a number format (`%.17g`). *Not suitable* as the writer (D5): the engine
  holds an `EffectDef`, not the Lua table it came from, and sorted keys would put a
  part's action after its timing fields. *Used:* the idea that saved text must load back
  to the same value, which a test checks.
- **Dear ImGui's extensions**
  ([wiki](https://github.com/ocornut/imgui/wiki/Useful-Extensions)): node editors
  (imnodes, imgui-node-editor), curve and timeline editors (ImCurveEdit, ImSequencer),
  reflection-based inspectors, and a source editor (ImGuiColorTextEdit). *Not suitable:*
  each is a new dependency, and none is needed for a list of parts with fields: plain
  ImGui trees, sliders, drags and combos do it (D2).
- **Noita** ([modding](https://noita.wiki.gg/wiki/Modding)): spells and projectiles are
  XML and Lua files edited outside the game; there is no editor for them in the game.
  The community's Component Explorer shows and edits components' values in a running
  game. *Used:* editing the live values in the running game (D3).
- **Mote's own:** the sandbox's "Brush" panel already turns a click in the world into a
  cell through the camera (`PointToCell`), as picking a spot to play needs (D6). Design
  0040's reader already names what is wrong with a table, as the editor's checks need.

## Decisions

### D1. Where the editor lives

- **A (recommended): a window of the engine's, in C++, opened from the "Mote" panel.**
  It edits the world's `EffectDef`s directly, and every game has it with no code of its
  own. The panel is where the engine's other tools are.
- B: a Lua script, on the `ui` table. That needs most of ImGui in Lua (trees, sliders,
  combos, inputs), and every game would carry the script.
- C: a program of its own. It would need its own world to play effects in, or a link to
  the game's, and couldn't show the effect in the game's own scene.

*Decided (2026-12-29):* A, as recommended.

### D2. How it shows an effect

- **A (recommended): an outline and the selected part's fields.** The list of effects
  on the left; the selected effect's parts as a tree, a projectile's trail as its
  children and its `on_hit` and `on_end` as the names they play; the selected part's
  fields beside it, each as the widget that fits it: a drag for a number, with the
  range the checks allow, a checkbox, a colour, a combo of the materials, particles or
  effects by name. As Defold's editor does.
- B: a node graph of effects and their chains. A new dependency, and an effect is a list,
  not a graph: only the chains by name are links.
- C: the Lua source in a text box, defined again on each change. Needs no widgets per
  field, but the editor then edits text, not values, and can't offer a material's name
  or a field's range.

*Decided (2026-12-29):* A, as recommended.

### D3. What an edit changes

- **A (recommended): the world's definition, at once.** Each change is given to
  `define_effect` as it is made, so the next play uses it, and effects in flight run
  their next parts from it (design 0040, D7). A change the checks refuse is shown, and
  the definition keeps its last good value.
- B: a copy, given to the world with an Apply button. One more step at every change,
  for nothing: an unsaved change is lost at the next reload anyway, which is the revert.

*Decided (2026-12-29):* A, as recommended.

### D4. Where an effect is saved, and how the game loads it

- **A (recommended): `effects/<name>.lua` in the scripts' folder, and
  `world.load_effects()`.** The new function defines every `.lua` file directly in the
  scripts' `effects/` folder, each by its file's name, in the order of the names, and
  returns the names. A game calls it in `on_start` and `on_reload`, in place of its own
  loop over a list of names, and an effect the editor saves, or makes, is loaded at the
  next reload. The roguelike's effects are already there; the showcase's move from
  `bays.lua` to files.
- B: save to `effects/<name>.lua` and leave the loading to the game, as now. An effect
  the game defines from elsewhere, as the showcase does from `bays.lua`, would be saved
  where nothing reads it, and the next reload would undo the save without a word.
- C: `define_effect` remembers the file a definition came from. A table built in a
  script has no file, and the engine can't tell which file a table came from.

*Decided (2026-12-29):* A, as recommended.

### D5. How the file is written

- **A (recommended): by the engine, from the `EffectDef`.** In C++, in design 0040's
  format: one part a line where it fits, the action first, then its fields in the order
  the format documents them, then `at`, `every`, `times` and `chance`; a field at its
  default left out; materials, particles and effects by name; numbers in the shortest
  form that reads back to the same float (`std::to_chars`). The file is replaced whole,
  with a first line saying the editor wrote it, so a hand-written file's comments are
  lost when it is saved from the editor; the editor says so before the first save over
  a file it didn't write. A test checks that every kind of part reads back the same.
- B: serpent, in Lua. A new dependency; it would need the table, which the engine
  doesn't keep, and it sorts keys alphabetically.
- C: change only the fields that changed, in the file's own text. Keeps comments, but
  needs a Lua parser that keeps the text's layout, which is far more work than the
  editor itself.

*Decided (2026-12-29):* A, as recommended.

### D6. Where it plays

- **A (recommended): at a spot picked in the world.** A Pick button makes the next
  click in the world the spot, and a drag from it the direction and speed, drawn as an
  arrow while the editor is open; Play plays the effect there, and "Again every N
  ticks" plays it over and over. The click is the editor's, not the game's.
- B: at the centre of the view, aimed to the right. Nothing to pick, but a blast against
  a wall, or a bolt at a target, can't be set up.
- C: in a preview world of its own, as Unreal's and Defold's editors do. Needs a second
  world, its own scene to fill, and a second view to draw it in; and the effect isn't
  seen against the game's own materials.

*Decided (2026-12-29):* A, as recommended.

### D7. Undo

- **A (recommended): snapshots of the definition, with Undo and Redo.** A snapshot is
  kept when an edit ends (ImGui's `IsItemDeactivatedAfterEdit`, so a drag is one step),
  per effect, up to 100. Ctrl+Z and Ctrl+Shift+Z while the editor has the keyboard.
  Revert reads the effect's file again.
- B: Revert only. A wrong drag on one field would lose every other change since the
  last save.

*Decided (2026-12-29):* A, as recommended.

### D8. What the editor can add and remove

- **A (recommended): parts, and new effects; not files.** Add a part of any kind, at the
  end of an effect or of a trail; copy one; remove one; move one up or down. A new
  effect needs a name, as a module's name is (letters, digits and `_`), and starts with
  one part. Removing an effect's file is left to the person: it is a file in their
  source tree.
- B: also delete effect files. A file deleted by a click in the game is one a person
  may not have meant to lose.

*Decided (2026-12-29):* A, as recommended.

### D9. Sonde

- **A (recommended): `effects` gains `source(name)` and `save(name)`.** `source` gives
  the text the editor would write, so an agent can read an effect, and a test of the
  writer can run through Sonde; `save` writes it. An agent edits a definition as now,
  with `world.define_effect` through the `lua` object.
- B: nothing new. The editor's file format could then only be checked by hand, in the
  window.

*Decided (2026-12-29):* A, as recommended.

### D10. Which builds have it

- **A (recommended): every build with the engine's panel.** The panel is already a
  developer's tool, shown in every build. Save writes only inside the scripts' folder,
  and says so when it can't.
- B: only builds with Sonde (`MOTE_WITH_SONDE`). The release preset would lose it, and
  the release preset is where effects are seen at their real speed.
- C: a `RunConfig` flag, off unless a game turns it on. One more thing for each game to
  set, before there is a shipped game to hide it from.

*Decided (2026-12-29):* A, as recommended.

## Design

### The window

"Effects…" in the "Mote" panel opens the window "Effects". It has:

- **A toolbar:** New, Pick, Play, "Again every N ticks", Undo, Redo, Save, Revert; and
  the effect's file, with a mark while it has unsaved changes.
- **The effects:** the names `World::effect_names()` gives, one selected.
- **The outline:** the selected effect's parts, each as its action and its main value
  ("explode 9, strength 60", "projectile 180, 90 ticks"), with a projectile's trail
  under it, and its `on_hit` and `on_end` as the names they play; a click on one
  selects that effect. Buttons to add a part, copy, remove, and move up or down.
- **The fields** of the selected part: every field of design 0040's table for that kind
  of part, then the part's `at`, `every`, `times` and `chance` (in a trail, `every` only,
  in cells, and `chance`). A message under them if the checks refused the last change.

The world's input doesn't see the keyboard while a field has it (ImGui's
`WantCaptureKeyboard`, as now). While Pick is on, the next click in the world goes to the
editor.

### Saving and loading

Save writes `effects/<name>.lua` in the scripts' folder, making the folder if there is
none:

```lua
-- Written by Mote's effects editor (design 0041).
return {
    { projectile = {
        speed = 180, gravity = 0.1, lifetime = 90,
        light = { colour = { r = 1, g = 0.55, b = 0.2 }, radius = 30 },
        trail = {
            { every = 3, spawn = { material = "fire", chance = 0.5 } },
            { emit = { particle = "spark", spread = 15 } },
        },
        on_hit = "blast", on_end = "blast",
    } },
}
```

`world.load_effects()` defines each `effects/*.lua` file, by its name without `.lua`, in
the order of the names, and returns the names. A file that fails to load or to define
raises an error that names the file, as `require` does. It reads each file every time
it is called, so a saved file is read again at the next reload.

### The C++ API

```cpp
namespace mote {
/// Design 0040's Lua for an effect: what the editor saves, and Sonde's effects.source.
std::string effect_source(const World &world, std::string_view name);
}
```

The window itself is the engine's, in `src/loop/`, beside the "Mote" panel; it is not in
the public API.

### Sonde

`effects.source(name)` gives `effect_source`'s text; `effects.save(name)` writes it to
the effect's file and gives its path.

## Alternatives considered

- **Hot-reloading effect files as they change on disk,** with the editing in a text
  editor of the person's choice. Saves the F5, but keeps every round of a change in the
  text: no ranges, no names to pick from, and no Play at a spot.
- **Keeping effects only in saved worlds or `keep`.** They would no longer be files in
  the game's source, so they couldn't be reviewed or diffed.

## Open questions

- Should a released game's build hide the engine's panel, and with it the editor? That
  is for the first game that ships.
- Should Play draw the projectile's path before it is fired, as a preview of where a
  bolt with gravity lands?

## Implementation notes

"Implement design 0041: an effects editor" (2026-12-29):

- **The writer names an explode `carve`** when it pushes nothing, throws nothing, leaves
  nothing and keeps the default throw speed, since that is what `carve` reads as. A
  `leave` chance with no material to leave isn't written: the reader can't take one.
- **A projectile's light is written as the reader takes it:** its colour and radius
  only, since the reader gives a projectile's light design 0040's other defaults.
- **The parts compare with `==`,** defaulted on each part, on `EffectDef` and on
  `Colour`: the editor uses it to tell an edit from none, and the round-trip test to
  check that a file read back is the definition written.
- **`world.load_effects()` reads each file again each call,** reading the file itself
  rather than through `require`, which keeps what it has read, so a call in `on_reload` after Save or Revert sees the file as it is now.
  Revert reads the one file the same way, through `Scripts::load_effect`.
- **A drag in the world gives 4 cells a second for each cell dragged.**
- **The Effects... button is on the panel's Pause and Step row,** not a row of its own:
  a row more pushed the Mote panel over the showcase's panel.
- **Undo kept a freed definition.** The first version passed the world's own definition
  to the code that keeps the one before an edit, and `define_effect` frees that when it
  replaces it, so an undo could put back garbage: in the showcase, undoing a drag of
  blast's radius left it with no parts. It is now copied first, and
  `World::effect_def`'s comment says the pointer goes with the next definition of the
  name.
- **Sonde can't type into the New field,** since Sonde's text events are still refused
  (design 0007, D4). It is in [the rough edges](../rough-edges.md); the check made its
  effect with `lua.run` instead, and saved it with `effects.save`.

## References

- `src/world/effects.cpp`, `include/mote/effects.h`: the definitions the editor edits.
- `src/scripting/lua_world.cpp`: design 0040's reader, which the saved files must
  satisfy.
- `src/loop/run.cpp`: the "Mote" panel, and how input yields to ImGui.
- `examples/roguelike/scripts/effects/`, `examples/sandbox/showcase/bays.lua`: the
  effects there are to edit.
- [docs/guide/scripting.md, Effects](../guide/scripting.md#effects).
