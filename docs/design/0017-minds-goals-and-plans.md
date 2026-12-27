# 0017: Minds: goals and plans

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-27 |
| **Updated** | 2026-12-27 |
| **Implemented in** | "Implement design 0017: minds" (2026-12-27) |
| **Updates** | [0013](0013-monsters.md) (D2: how a monster decides) |
| **Updated by** | [0018](0018-people-in-the-dungeon.md) (facts about a foe, not the player) |
| **Related** | [0010](0010-state-that-survives-a-reload.md) (`keep`), [0014](0014-polish-diving-drains-and-sight.md) (drops, and `world.cast`), [0016](0016-the-game-loop.md) (the amulet, and kept floors) |

## Summary

Design 0013 gave monsters a flat state machine of five states, made to be replaced.
This replaces it with a mind that monsters and, later, people in the dungeon share:

- A mind picks a **goal**: kill the player, stay alive, take what lies about (D4).
- A **planner** finds the actions that reach it, by searching over a few named facts,
  as F.E.A.R.'s did (D1, D3). Actions have preconditions, effects and a cost; the plan
  is the cheapest list of them.
- Each action **runs as a small hierarchical state machine**: its own states, inside
  parents that handle what every action must, such as being hurt or losing sight of the
  player (D6).
- The mind is plain data in `keep`, written in Lua, so a reload keeps every monster's
  goal and plan (D2).
- The first new behaviour: goblins pick up what lies about, the amulet included, and
  throw potions at the player (D7). What a thrown bottle of oil does next is the
  simulation's, not the goblin's.

## Motivation

Design 0013's maintainer asked for this when its D2 was decided: hierarchical state
machines, and very likely goal-oriented action planning, shared by monsters and NPCs,
for emergent behaviour. Design 0016 gave the game things worth planning for: the amulet,
the stairs and a run with an end.

What a flat machine can't do, today:
- **A monster does only what its states name.** A goblin walks past a potion lying on
  the floor; nothing can use one, because no state says "pick it up".
- **Every state repeats the same checks.** "Hurt? See the player? Lost them?" is
  written in each of `hunting`, `fighting`, `searching` and `fleeing`.
- **A new behaviour means a new state and every edge to and from it.** Five states
  have seven edges; each new one adds several, by hand.

Emergent behaviour comes from small rules meeting: a goblin that wants the player hurt,
knows a bottle hurts, and has a bottle, throws it; the oil catches the brazier's fire.
Nobody writes "throw oil near fire". A planner over actions gives that; a state machine
needs each case written.

**Goals:**
- A goblin that sees a potion lying about, and no player, picks it up; seeing the
  player, it throws it at them.
- Monsters do at least what they do now: sleep, hunt, bite, search and flee, and stop at
  drops (design 0014, D6).
- A new action or goal is a table in Lua, not new edges in a machine.
- A mind survives a reload, and a floor kept and loaded (design 0016): plain data only.
- Plans are deterministic: the same world and input give the same plans.
- An agent can see each monster's goal and plan through Sonde.
- Twenty monsters thinking cost under a millisecond a tick, measured.

**Non-goals:**
- People in the dungeon (NPCs). The mind is shared so that they can come later, with a
  design of their own.
- Monsters that follow the player up or down the stairs (design 0016's open question).
- Monsters that talk, trade or remember the player across runs.
- A path planner: monsters walk at what they want as now (design 0013, D4).
- A mind in C++: Lua, unless the timing says otherwise (D2).

## Prior art

- **F.E.A.R.'s planner** (Jeff Orkin, ["Three States and a
  Plan"](https://pages.cs.wisc.edu/~dyer/cs540/handouts/gdc2006_orkin_jeff_fear.pdf),
  GDC 2006). Its characters had a state machine of only three states (Goto, Animate and
  UseSmartObject) and planned sequences of actions with A*, as they planned paths, in
  the manner of STRIPS. *Used:* goals, actions with preconditions and effects, and A*
  over a small symbolic world state (D1, D3). *Not checked:* the PDF's text couldn't be
  read here; only what the search results said of it is stated.
- **Hierarchical state machines and pushdown automata** (Robert Nystrom, [Game
  Programming Patterns: State](https://gameprogrammingpatterns.com/state.html)). A state
  has a superstate; what a state doesn't handle goes up to its superstate, as an
  inherited method. It can be kept as a stack of states. A pushdown automaton pushes a
  state and pops back to what was before. *Used:* each action's states under parents
  that handle the common cases, kept as a list of names, plain data (D6). *Not used:*
  the push and pop of a pushdown automaton: the plan is what comes next.
- **Hierarchical task networks** ([Hierarchical task
  network](https://en.wikipedia.org/wiki/Hierarchical_task_network), Wikipedia). Tasks
  are primitive, as STRIPS's actions, or compound, made of simpler tasks; a plan comes
  from breaking compound tasks down. Strictly more expressive than STRIPS. *Not used:*
  the designer writes the ways a task breaks down, which is the hand authoring this
  design is to get away from. Option C of D1.
- **Utility systems** ([Utility system](https://en.wikipedia.org/wiki/Utility_system),
  Wikipedia). Each possible action gets a score, and the highest is chosen, or a weighted
  random one. Less hand-authored than a tree of priorities; the scores must be made on
  the same terms. *Used, a little:* a goal's relevance is a number (D4). *Not used:* as
  the whole mind, option B of D1: it picks one action, not a sequence that sets up the
  next.
- **Design 0013's own machine.** *Kept:* the senses (`monsters.sees`, a cast through
  its own body), moving (`go`, with drops), the bite, and thinking every 4 ticks,
  staggered by id. They become actions' parts, not states.

## Decisions

### D1. What decides

- **A (recommended): goals, a planner, and actions that run as small state machines.**
  A mind picks a goal; the planner finds the cheapest list of actions from what is true
  now to the goal; the first action runs until it is done or fails, then the next. This
  is F.E.A.R.'s split, and what the maintainer asked for: planning for what to do, state
  machines for how.
- B: utility scores alone: every few ticks, score each action, do the best. Simple and
  lively, but it never sets one action up for another ("pick up the bottle, then throw
  it"), which is where the emergence comes from.
- C: hierarchical task networks: each task written as the ways it breaks down. Fast and
  predictable, but the breakdowns are written by hand, as the state machine's edges are
  now.
- D: a hierarchical state machine alone. Removes the repeated checks, but a goblin still
  does only what its states name.

*Decided (2026-12-27):* A, as recommended.

### D2. Where the mind lives

- **A (recommended): in Lua, as plain data in `keep`.** A module `mind.lua`, shared by
  every kind of creature; each monster's record holds its goal, its plan (a list of
  action names with their targets), and its action's state path. A reload keeps them
  (design 0010), and so does a kept floor (design 0016). LuaJIT searching a few hundred
  states for each of twenty monsters, a few times a second, should be well under a
  millisecond; the implementation measures it, and moves the search to C++ only if it
  isn't.
- B: in the engine, in C++: a planner any game could use, with goals and actions
  registered from Lua. Faster, but the engine would have to know what a fact is, and a
  plan held in C++ needs its own way through a reload.
- C: in Lua, as coroutines. Each action written as a story; but `keep` can't hold one
  (design 0013, D2, option B).

*Decided (2026-12-27):* A, as recommended.

### D3. What the planner knows

- **A (recommended): a few named facts, each true or false.** `sees_player`,
  `near_player`, `hurt`, `holds_item`, `holds_throwable`, `item_seen`, `safe`. The
  senses fill them each think from the world; an action's preconditions and effects
  name them. Small enough for A* to search in a handful of steps; a plan reads as
  sentences.
- B: facts that are numbers too (health, distance), with comparisons. Plans that weigh
  more, but the search grows, and a plan is harder to read in a test.
- C: plan on the world itself, simulating ahead. The world is too big, and Box2D can't be
  run ahead and back.

*Decided (2026-12-27):* A, as recommended.

### D4. Which goal

- **A (recommended): each kind lists its goals; each goal has a relevance, a number from
  the facts; the most relevant that a plan reaches is pursued.** *Kill* (relevant when
  the player is seen), *Survive* (when hurt to the kind's `flee`), *Gather* (when an item
  is seen and the player isn't), *Rest* (otherwise). A kind's table says which goals it
  has: a rat has no *Gather*.
- B: a fixed order of goals per kind, the first whose condition holds. Simpler, but a
  hurt goblin with a bottle can't weigh fleeing against throwing.
- C: utility curves for relevance, the response curves of utility systems. More tuning
  than three kinds need; A's numbers can become curves later.

*Decided (2026-12-27):* A, as recommended.

### D5. When a mind plans again

- **A (recommended): when it must.** When the most relevant goal changes, when the
  action fails, or when the next action's preconditions no longer hold. Otherwise the
  plan runs on. The search is bounded: at most 6 actions, and 256 states searched; a
  goal it can't reach in that is skipped for the next.
- B: every think, every 4 ticks. Always fresh, but costs most, and a monster dithers
  between two plans of equal cost.
- C: on a timer, once a second. Cheap, but slow to react to being hit.

*Decided (2026-12-27):* A, as recommended.

### D6. How an action runs

- **A (recommended): each action is a small state machine inside a hierarchy.** The top
  state, *awake*, handles what any action must: hurt or the facts changing so that the
  goal does, which ends the action and makes the mind plan again (D5). Under it, an action
  is a parent of its own states: *goto* walks, jumps, swims and stops at drops (design
  0013's `go`); *attack* closes in and bites; *throw* faces and throws. What a state
  doesn't handle goes up to its parent. The state is kept as its path, a list of names
  (`{ "awake", "throw", "aiming" }`), plain data. *asleep* stays a state of its own,
  outside the mind, as now.
- B: actions as plain functions, called each think until they say done. Simpler, but
  every action repeats the checks the parents would handle once.
- C: behaviour trees for the actions. More than these actions need.

*Decided (2026-12-27):* A, as recommended.

### D7. The first new behaviour

- **A (recommended): goblins gather and throw.** A goblin picks up what lies about,
  potions, scrolls and the amulet, into a pack of three, and throws a potion at the
  player it sees, with the player's own throw (`potions.throw`). It doesn't know what a
  potion is, any more than the player does. A goblin that dies drops what it carries. So
  a goblin may carry the amulet off, and must be chased; or throw a bottle of oil that
  lands by the brazier.
- B: only what monsters do now, on the new mind: a change with nothing to show for it
  but the code.
- C: also monsters that use the water: rats that flee into a pool, and slimes that wait
  under its surface. Worth doing next, once A is played.

*Decided (2026-12-27):* A, as recommended.

### D8. How an agent sees a mind

- **A (recommended): in the plain data, and drawn.** Each monster's goal, plan and state
  path are in `keep.game.monsters`, read through Sonde's `lua.run`. The HUD gets a
  window, shown by a key (M), listing each monster on the floor: its kind, goal and plan.
- B: a Sonde object made from Lua, `minds`, whose table lists them. Better for an agent,
  but it needs a way for scripts to make Sonde objects, which the engine hasn't: a
  design of its own.
- C: only `lua.run`. Enough for an agent, nothing for a person playing.

*Decided (2026-12-27):* A, as recommended.

## Design

The mind, with the recommendations:

```lua
-- A kind's mind: its goals and actions, by name.
goblin.mind = { goals = { "kill", "survive", "gather", "rest" },
                actions = { "goto_player", "bite", "throw", "goto_item", "pick_up",
                            "flee", "wait" } }

-- An action: what must be true, what it makes true, its cost, and its states.
actions.throw = {
    needs = { sees_player = true, holds_throwable = true },
    gives = { player_hurt = true },
    cost = 2,
    states = { "aiming", "throwing" },
}
```

Each think (every 4 ticks, staggered by id, as now):

1. The senses fill the monster's facts from the world.
2. Each of its goals' relevance is worked out; the most relevant leads.
3. If the goal changed, or the action failed, or the next action's `needs` don't hold,
   the planner searches again: A*, from the facts to the goal, over the kind's actions,
   the cheapest first, ties broken by the actions' order in the kind's list, so the plan
   is deterministic.
4. The action runs: its state's function steers the character, and returns the next
   state, `done`, or `failed`.

A monster's record in `keep.game.monsters`:

```lua
{ kind = "goblin", health = 30, stains = { ... },
  goal = "kill", plan = { "goto_item", "pick_up", "throw" },
  path = { "awake", "goto_item", "walking" }, target = 17,
  pack = { { class = "potion", kind = "oil" } } }
```

`asleep` stays outside the mind: a sleeping monster doesn't think, as now.

## Implementation notes

In "Implement design 0017: minds" (2026-12-27):

- **The facts** are `sees_player`, `knows_player` (seen within the last 300 ticks),
  `near_player`, `holds_throwable`, `hurt_badly` (at the kind's `flee` or less),
  `item_seen` and `near_item`, sensed; and `player_hurt`, `safe`, `item_taken` and
  `rested`, which only actions make true, the goals' ends. D3's `hurt` and `holds_item`
  weren't needed.
- **The actions** are `chase`, `bite`, `throw`, `goto_item`, `pick_up`, `flee` and
  `wander`. A throw costs 1.5, so a goblin with a potion throws from afar (1.5 against
  chasing and biting, 2) and bites when near (1).
- **A finished action's successor starts at the next think,** from fresh facts. Started
  at once, it was checked against the facts sensed before the last action ran, which it
  had changed: a `pick_up` after `goto_item` found `near_item` still false.
- **The hierarchy in use:** `bite` handles `hurt` itself and bites on; every other action
  leaves it to `awake`, which plans again. A rat hurt badly still flees, by its goal
  changing, not by the event.
- **Design 0013's states** became goals and actions: hunting is the goal `kill`,
  fighting the action `bite`, fleeing the goal `survive`, searching a `chase` to where
  the player was seen, then `wander`. Four checks in `test_monsters.cpp` changed from
  the state's name to the goal's or action's; "a goblin comes after the player, and
  bites" waits one think for the next bite, as between two actions the path is only
  `awake`.
- **What it costs.** In the `ci` preset's Debug build, 600 ticks of the first level took
  0.52 ms a tick with no monsters, 2.24 ms with twenty goblins asleep, and 3.23 ms with
  them awake and thinking: about 1 ms for twenty minds, their walking included. That is
  at the edge of the goal's millisecond, in a build without optimisation; the search
  stays in Lua.
- **Through Sonde,** a goblin woken near the player with a potion of oil planned `kill`
  by `throw`, threw it, and the player learned what it was from seeing it break ("A
  dark potion was oil."). With nothing left to throw, it planned `chase, bite`, came and
  bit.

## Open questions

- Should the player be able to see what a monster carries, as NetHack shows?
- Should monsters learn what a potion is when they see one break, as the player does
  (design 0012, D4)? It would make a goblin's throws less random as it goes.
- Monsters that follow the player up and down the stairs: with kept floors (design
  0016), the floor left is saved with the monster gone from it.

## References

- `examples/roguelike/scripts/monsters.lua`: the state machine this replaces, and the
  senses, `go` and the bite it keeps.
- `examples/roguelike/scripts/potions.lua`: `potions.throw`, which a goblin uses.
- `examples/roguelike/scripts/items.lua`: what lies about, and picking it up.
- [Design 0013](0013-monsters.md), D2: the decision this updates.
