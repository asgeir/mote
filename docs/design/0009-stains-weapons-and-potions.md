# 0009: Stains, weapons and potions

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-27 |
| **Updated** | 2026-12-27 |
| **Implemented in** | "Implement design 0009: stains, weapons and potions" (2026-12-27) |
| **Updated by** | [0058](0058-aiming-from-the-hands.md) (where the sword cuts from), [0064](0064-small-additions-to-the-scripting-api.md) (`ui.tabs`) |
| **Related** | [0005](0005-rigid-bodies.md) (bodies, and their cells as particles), [0006](0006-scripting.md) (Lua and its hooks), [0008](0008-the-player.md) (characters, and D1's split of milestone 4) |

## Summary

This is milestone 4's second part ([design 0008](0008-the-player.md), D1). The player
gets stained by what they touch, swings a weapon that cuts crates and doors, and
throws potion bottles that shatter where they land and spill what they hold. The
rules (stains, health, items, what a potion does) are the game's, in Lua (D1). The
engine gives the Lua what it can't work out for itself:
- what each character touches, counted by material (D2);
- impacts of the bodies the game watches, through a new hook `on_hit` (D3);
- a way to shatter a body into flying cells (D4);
- a query for the bodies in a circle, and carving that cuts bodies but spares the
  terrain, from which Lua builds a swing (D5).

Lua also gets a small `ui` table, so that the game can show the player's health and
stains (D6). The roguelike adds glass and poison gas to its materials (D7), and Sonde
shows what each character touches (D8).

## Motivation

The roadmap's milestone 4 asks for "stains, weapon swings and throwable potions". The
original plan describes them:
- creatures track stains from what they touch: Wet, Oiled, On Fire, Acid-Covered,
  Frozen and Poisoned, with the rules between them in Lua;
- swords and axes carve arcs through crates, doors and enemies;
- a potion is a Lua table with `on_drink` and `on_shatter`; thrown, it is a fragile
  bottle that shatters on impact.

What the engine lacks for them:
- **Nothing says what a character touches.** Lua could count cells round the player
  with `world.count`, a circle at a time, a material at a time.
- **Nothing reports an impact.** A bottle can't know it hit the floor.
- **A body can't be removed or broken on purpose.** A bottle that shatters must go,
  and its glass should fly.
- **Carving can't spare the terrain.** `carve_circle` cuts bodies, but cuts the stone
  wall behind them too.
- **A game can't show anything** but the world: no health, no stains.

**Goals:**
- The player is stained by water, oil, fire, acid and poison gas, and stains interact
  as Noita's do: wet stops fire, oil keeps it burning, liquid puts it out.
- A swing cuts a crate or a door in two, and knocks bodies away.
- A thrown bottle shatters on what it hits and spills its potion there.
- Drinking a potion works too.
- The player's health and stains are on the screen.
- All of it is tested headless, through `Simulation`.

**Non-goals:**
- Monsters, and hitting them: milestone 5. The engine's part (D5's query finds
  characters) is here; damage to monsters is the game's then.
- Dipping, identification by appearance, an inventory to choose from, scrolls:
  milestone 5's items.
- The Frozen stain: there is no cold or ice yet (D7).
- A physical blade on a joint (D5's option B).

## Prior art

- **Box2D 3.2's contact events** (`docs/simulation.md`, "Contact events", in Box2D's
  source, v3.2.0). Three kinds: begin touch, end touch, and hit. A hit event has the
  shapes, the point, the normal and the approach speed. It is reported only for
  shapes with `enableHitEvents`, which "creates some overhead", and above the world's
  `hitEventThreshold` (1 m/s by default). *Used* for impacts (D3), for the shapes of
  watched bodies only. Begin-touch events: *not suitable*, as they have no speed, and a
  bottle resting on a shelf would "hit" it.
- **Noita's status effects** ([noita.wiki.gg, "Status
  Effects"](https://noita.wiki.gg/wiki/Status_Effects); its "Stains" page redirects
  there). Stains come from "contact with or consuming" materials, and act while any
  remains. Wet prevents ignition and is used up by fire; Oiled keeps a creature on fire
  longer; nearly any liquid puts out On Fire; Toxic and Poisoned take health each tick.
  The page doesn't say how fast a stain fills or wears off. *Used* for the stains and
  their rules (D1's design); the rates are ours, to tune.
- **NetHack's potions and vapours** ([nethackwiki, "Potion"](https://nethackwiki.com/wiki/Potion)
  and ["Vapors"](https://nethackwiki.com/wiki/Vapors)). A potion that hits a monster
  affects it "to a lesser extent than from quaffing it"; when it shatters, vapours
  can affect those nearby, the player included. *Used:* a shattered potion's effect is
  its material, spilled where it lands, so what it does follows from the world, and
  `on_shatter` may add more. Dipping and identification by appearance are *watched*
  for milestone 5.
- **Mote's own bodies** (design 0005): cells displaced by a body fly as particles and
  land back in the grid (D7 there). *Used* for shattering (D4).

## Decisions

### D1. Where the rules live

- **A (recommended): in the game's Lua.** Stains, health, items, what a potion or a
  weapon does: tables and functions in the roguelike's scripts, ticked in `on_tick`.
  The engine gives facts (D2 to D5), not rules. That is what design 0006 is for, and
  a rule changes at F5, without a build.
- B: stains in the engine: a material names the stain it leaves, and characters carry
  stain amounts that fill and wear off in C++. It is faster, but every new rule
  (oil keeps fire burning) is engine code, and stains are only one game's idea.

*Decided (2026-12-27):* A, as recommended.

### D2. What a character touches

- **A (recommended): counted by the engine, read by Lua.** As it stamps a character
  (design 0005, D2), the engine counts the cells beside the character's cells, by
  material: so many of water, so many of fire. `world.character(id).touching` is a
  table of those counts, for the last tick. The stamp visits those cells already, so
  it costs little.
- B: Lua counts with `world.count(x, y, radius, material)` each tick, for each
  material. That is a circle, not the character's shape, a pass a material, and it
  can't tell cells beside the character from cells near it.
- C: Box2D sensors. Liquids, gases and fire aren't in Box2D, so they can't touch one.

*Decided (2026-12-27):* A, as recommended.

### D3. Impacts

- **A (recommended): Box2D's hit events, for the bodies the game watches.**
  `world.watch_hits(id, speed)` turns hit events on for a body's shapes, above a speed
  in cells a second. After each tick, the engine calls the hook `on_hit(e)` for each
  hit of a watched body: `e.body`, `e.other` (another body's id, or 0 for the
  terrain), `e.x`, `e.y`, and `e.speed`. Only a few bodies are watched (bottles,
  arrows later), so the overhead and the calls into Lua stay small.
- B: hit events for every body, always, with one threshold. Every crate landing would
  call into Lua, and Box2D's docs advise against hit events for shapes that don't
  need them.
- C: Lua compares each watched body's velocity tick to tick, and calls a large change
  a hit. It is a tick late, has no point or other body, and misses a glancing hit.

*Decided (2026-12-27):* A, as recommended.

### D4. Breaking a body

- **A (recommended): `world.shatter_body(id)` and `world.remove_body(id)`.** Shattering
  turns each of the body's cells into a particle, flying at the body's velocity at that
  cell plus a little scatter; the particles land as cells (design 0005, D7). A glass
  bottle leaves shards on the floor. Removing takes the body and its cells away with no
  trace. Both return false if the body is gone.
- B: `remove_body` only; Lua spawns the shards itself with `spawn_circle`. Shards
  that don't fly, and Lua doing the engine's work.

*Decided (2026-12-27):* A, as recommended.

### D5. Weapon swings

- **A (recommended): Lua builds a swing from two engine queries.** `world.bodies_in(x,
  y, radius)` returns the ids of the bodies, characters included, with a cell within
  the circle. `world.cut_circle(x, y, radius)` carves like `carve_circle`, but only
  bodies' cells, and not a character's: the terrain and the wielder stay whole. A
  swing in Lua sweeps a few circles along an arc over a few ticks, cuts with them,
  pushes what it finds with `push_body`, and tells the game which characters it hit.
  A sword and a hammer differ in the Lua: how far it cuts, how hard it pushes.
- B: a physical blade: a body held to the character by a revolute joint with a motor,
  cutting where its hit events (D3) say it touched. It is the most physical, but it
  needs joints and attached bodies in the API, and a blade a few cells thin tunnels
  through what it should hit at a swing's speed.
- C: one engine call, `world.swing(x, y, radius, from, to, force)`, that sweeps, cuts
  and pushes. It is simpler to call, but it fixes what a swing is in the engine, which
  D1 leaves to the game.

*Decided (2026-12-27):* A, as recommended.

### D6. What the game shows

- **A (recommended): a small `ui` table in Lua.** A hook `on_ui()` runs each frame,
  in which a script calls `ui.window(title, x, y)`, `ui.text(s)`, `ui.bar(label,
  fraction)` and `ui.button(label)`, which returns whether it was clicked. Dear ImGui
  draws them. It is enough for a HUD (health, stains, the potion in hand) and for a
  game's debug panels, and nothing of ImGui reaches the scripts. Run without a window,
  through `Simulation`, `on_ui` isn't called.
- B: the game's C++ draws the HUD from the Lua state, through a way for `Game` to
  read the scripts. The game's rules would be in Lua and its screen in C++, which
  must know the Lua's tables.
- C: no HUD yet: the player's state through `lua.run` and `print`. Playing it, a
  person couldn't see their health.

*Decided (2026-12-27):* A, as recommended.

### D7. The new materials

- **A (recommended): glass and poison gas, in the roguelike's materials.** Glass is a
  solid, for bottles, which stays as shards when it lands. Poison gas is a gas a
  little heavier than smoke, which fades, for a potion's cloud. Frozen waits until
  there is ice and cold.
- B: those, and ice with a "cold" reaction for Frozen. Freezing is a material change
  (water to ice) that the reactions can't express well yet, as they don't move heat.

*Decided (2026-12-27):* A, as recommended.

### D8. What Sonde shows

- **A (recommended): `touching` in the `characters` table.** A column with each
  character's counts as text ("water 12, oil 3"), and a count of hits a tick in
  `sim_stats`. The game's state (health, stains) is read through `lua.run`.
- B: a `player` object with the game's state: it needs a way for a game to add Sonde
  objects (design 0008, D7's option B).

*Decided (2026-12-27):* A, as recommended.

## Design

This section is the design as decided.

### In the engine

```cpp
struct CharacterState
{
    // ... as in design 0008
    /// Cells beside its cells at its last stamp, by material; air left out.
    std::vector<std::pair<MaterialId, std::uint32_t>> touching;
};

struct Hit
{
    BodyId body;            ///< The watched body.
    BodyId other;           ///< The body it hit, or none for the terrain.
    float x, y, speed;      ///< Where, in cells; how fast they met, in cells a second.
};

class World
{
    // ...
    bool watch_hits(BodyId id, float speed);   ///< speed 0 stops watching
    /// The hits of the last tick, in the order Box2D reports them.
    std::span<const Hit> hits() const;
    bool shatter_body(BodyId id);
    bool remove_body(BodyId id);
    std::vector<BodyId> bodies_in(int x, int y, int radius) const;
    void cut_circle(int x, int y, int radius);
};
```

The tick gains no step: the touching counts come from the stamp, and the hits from
Box2D's step, read after it. `Simulation::step()` calls `on_hit` for each hit, then
`on_tick`. A body removed in `on_hit` is gone before `on_tick`.

### In Lua

```lua
function on_hit(e)
    local bottle = bottles[e.body]
    if bottle then
        world.shatter_body(e.body)
        bottles[e.body] = nil
        potions[bottle.potion].on_shatter(e.x, e.y, e.speed)
    end
end

function on_ui()
    ui.window("You", 10, 10)
    ui.bar("Health", game.health / 100)
    for name in sorted_pairs(game.stains) do ui.text(name) end
end
```

### The roguelike

- **Health and stains.** The player has 100 health. Each stain has an amount from 0
  to 1: touching fills it, time wears it off. Rules, after Noita's:
  - Wet: from water; puts out fire, and stops the player catching fire.
  - Oiled: from oil; while on fire, the fire lasts longer.
  - On fire: from fire and embers; takes health each second, and sets fire round the
    player; touching water puts it out.
  - Acid-covered: from acid; takes health; water washes it off.
  - Poisoned: from poison gas; takes health while it lasts.
- **The weapon.** F swings a sword toward the pointer: a quarter circle over 8 ticks,
  cutting bodies within it and pushing them away.
- **Potions.** Keys 1 to 4 pick water, oil, acid or poison; Q throws one toward the
  pointer, and E drinks it. A thrown bottle is a small glass body, spawned clear of
  the player and pushed. On a hit faster than 30 cells a second it shatters, and its
  potion spills its material where it broke. Drinking applies its stain at once:
  drinking oil makes you Oiled.
- **The level** gains a wooden door to cut through, a brazier of fire, and a cask of
  oil.

### Tests

Through `Simulation`, in the engine's tests:
- `touching` counts water for a character in a pool, and nothing on dry stone;
- a watched body falling on the floor gives one hit, with its speed; an unwatched one
  gives none;
- `shatter_body` leaves the body's cells as cells nearby, and `remove_body` leaves
  none;
- `bodies_in` finds a box and a character, and `cut_circle` splits a box but leaves
  the stone and the character.

And in the roguelike's, through its keys:
- walking into water makes the player Wet, and into fire, On Fire, unless Wet;
- a swing cuts the door in two;
- a thrown oil bottle shatters on the floor and leaves oil there;
- the player's health falls in acid.

## Open questions

- **How fast stains fill and wear off.** Noita's wiki doesn't say. Start with a
  second to fill and five to wear off, and tune in the level.
- **Whether hits between two watched bodies come once or twice.** Box2D reports a hit
  once, for the shape pair. Each watched body should get it; the engine can report it
  once a body, which is simpler for Lua.
- **A bottle and its thrower.** A bottle spawned inside the player's capsule would hit
  it at once. Spawning it clear works; a collision filter between them may be needed.

## Implementation notes

In "Implement design 0009: stains, weapons and potions" (2026-12-27):

- **One impact is many of Box2D's hit events.** Box2D reports a hit for each pair of
  shapes, and a body is many triangles (design 0005, D4), so a box landing on the floor
  gave several hits in the same tick, and a bottle would have shattered, then had hits
  for a body that was gone. `hits()` has one Hit for each pair of bodies a tick, the
  fastest of their events. A hit between two watched bodies is in it once for each, as
  the open question proposed.
- **A broken body's scraps hung in the air.** The sword's first cuts left single cells
  of wood in mid-air, which stopped the player like a wall. A piece of a body too small
  to be one (design 0005, D8) is displaced, and `displace()` put a slow cell straight
  back where it was. That suits a liquid or powder, which then falls in the grid, but a
  solid stays where it is put. Solid cells now always fly as particles, and land.
- **The sword cuts with radius 2, 8 cells from the player.** With a radius of 4, the
  first trial, one swing carved 108 of the door's 138 cells to air: a hole, not a cut.
  With a reach of 11, the swing passed beyond the door's fallen pieces, which then
  blocked the player. Now a swing cuts the door into three pieces that keep most of its
  cells, and they fall.
- **The level.** The world was full from left to right, so the door and the brazier are
  left of the start, and the moves of design 0008 to the right are as they were. The
  door stands under a stone lintel, which holds it upright. There is no cask of oil:
  the pool of oil already oils the player. The brazier is a block of stone on which
  `level.tick()` keeps fire burning.
- **The rates.** Stains fill in a second and wear off in five, as the open question
  proposed. Fire takes 5 health a second, acid 4 and poison 2: at 10, 8 and 4 the player
  burned to death while walking out of the brazier. Water and acid put fire out; oil
  doesn't, as it burns. Fire dries a wet player and then sets them alight, as Noita's
  fire depletes Wet.
- **A bottle and its thrower.** A bottle is spawned 8 cells from the player's centre
  across, 12 up or down, clear of the capsule, and a throw is never steeper down than a
  little below level, so that the bottle doesn't start in the floor. No collision filter
  was needed.
- **`Simulation::ui()`.** `run()` calls the scripts' `on_ui` through it, as it calls
  the other hooks, and a test can call it in a headless ImGui frame. A `ui` function
  outside `on_ui` raises an error; one that draws needs `ui.window()` first. Every
  window a script began is ended, even after an error. The game's windows neither take
  the focus nor navigate with the keys, so that the world keeps them.
- **A reload loses the game's state.** As design 0006 (D6) decided, a reload starts Lua
  afresh. The roguelike's `on_reload` finds the player again, as the one character in
  the world, and starts health and stains afresh. A `keep` table that survives a reload
  (design 0006, D6, option C) is in [rough-edges.md](../rough-edges.md).
- **Checked through Sonde.** In `mote-roguelike` under Sonde (`.sonde/config.json`
  pointed at it for the check): the `characters` table showed the player touching
  `stone 4` at the start and `stone 4, wood 10` against the door. One swing (F, the
  pointer to the left through `input_move`) split the door into three bodies.
  Through it, at the brazier, the player touched `stone 9, fire 1`, and the Lua state
  read through `lua.run` had burning 0.99 and health falling. A potion of water (1, E)
  put the fire out (wet 0.93), and a thrown bottle of oil (2, Q) broke on the steps at
  (209, 341), leaving 35 cells of oil and 10 of glass there. The HUD couldn't be seen:
  Sonde can't capture the window ([rough-edges.md](../rough-edges.md)).

## References

- `src/bodies.cpp`, `src/characters.cpp`: stamping, and characters.
- `src/lua_world.cpp`, `src/scripts.cpp`: the `world` table and the hooks.
- `examples/roguelike/`: the game.
- Box2D 3.2.0's `docs/simulation.md`, "Contact events".
