-- Monsters (design 0013): the kinds of creature that are after the player, and where
-- they are placed. What they do is creatures.lua's, shared with people (design 0018).

local random = require("random")
local gear = require("gear")
local creatures = require("creatures")
local magic = require("magic")

local monsters = {}

-- The kinds (D6). `def` is the character's; `reach` is in cells between their bodies;
-- `harm` is what a bite takes, or `stain` the stain it gives instead; `sight` is in
-- cells; it flees at `flee` health or less; `ignores` are materials it doesn't feel;
-- `drop` is the deepest drop it walks off, what it could climb back up (design 0014, D6);
-- `gathers`, that it picks up what lies about; `mind`, its goals and actions (design 0017);
-- `side`, `sleeps` and the `gold` it carries (design 0018); `darkvision`, how near it
-- sees in the dark, in cells (design 0020).
monsters.kinds = {
    rat = {
        name = "rat",
        def = { material = "flesh", width = 4, height = 6, step = 2, max_speed = 70, jump_speed = 45,
                figure = "rat" },
        side = "monsters", sleeps = true,
        health = 10, reach = 2, harm = 3, sight = 120, darkvision = 40, flee = 5, drop = 10,
        mind = { goals = { "kill", "survive", "rest" }, actions = { "chase", "bite", "flee", "wander" } },
    },
    goblin = {
        name = "goblin",
        def = { material = "flesh", width = 6, height = 14, step = 4, max_speed = 45, figure = "goblin" },
        side = "monsters", sleeps = true, gold = 10,
        health = 30, reach = 3, harm = 8, sight = 160, darkvision = 100, flee = 0, drop = 14,
        gathers = true,
        mind = {
            goals = { "kill", "survive", "gather", "rest" },
            actions = { "chase", "bite", "throw", "goto_item", "pick_up", "flee", "wander" },
        },
    },
    -- The goblin chief (design 0054, D4): guards a dungeon's amulet. Its health is set by
    -- the dungeon's threat when it is placed (`monsters.place_chief`).
    chief = {
        name = "goblin chief",
        def = { material = "flesh", width = 8, height = 18, step = 4, max_speed = 40, figure = "chief" },
        side = "monsters", sleeps = true, gold = 20,
        health = 60, reach = 4, harm = 12, sight = 160, darkvision = 100, flee = 0, drop = 18,
        mind = { goals = { "kill", "survive", "rest" }, actions = { "chase", "bite", "wander" } },
    },
    -- The goblin shaman (design 0057, D9): casts bolts from a short tome of its own, through
    -- its mind's `cast` (creatures.lua), and carries a scroll of fire bolts, which falls
    -- where it dies, for a guild to copy into the player's tome.
    shaman = {
        name = "goblin shaman",
        def = { material = "flesh", width = 6, height = 14, step = 4, max_speed = 40, figure = "goblin" },
        side = "monsters", sleeps = true, gold = 15,
        health = 24, reach = 3, harm = 4, sight = 160, darkvision = 100, flee = 8, drop = 14,
        mind = {
            goals = { "kill", "survive", "rest" },
            actions = { "chase", "cast", "bite", "flee", "wander" },
        },
    },
    slime = {
        name = "acid slime",
        def = { material = "slime", width = 6, height = 8, step = 2, max_speed = 20, jump_speed = 30,
                figure = "slime" },
        side = "monsters", sleeps = true,
        health = 25, reach = 2, stain = "acid", sight = 80, darkvision = 24, flee = 0, drop = 6,
        ignores = { acid = true }, spills = "acid",
        mind = { goals = { "kill", "survive", "rest" }, actions = { "chase", "bite", "flee", "wander" } },
    },
    -- The necromancer's tower's dead (design 0072, D4). A skeleton is bone, so it shatters
    -- into bone, which the necromancer raises from; it never sleeps, sees in the dark, and
    -- poison doesn't touch it.
    skeleton = {
        name = "skeleton",
        def = { material = "bone", width = 6, height = 14, step = 4, max_speed = 35, figure = "skeleton" },
        side = "monsters", sleeps = false,
        health = 20, reach = 3, harm = 6, sight = 140, darkvision = 140, flee = 0, drop = 14,
        ignores = { poison_gas = true },
        mind = { goals = { "kill", "rest" }, actions = { "chase", "bite", "wander" } },
    },
    -- The necromancer at the tower's top (design 0072, D4): a caster, as the shaman is, who
    -- raises the dead from the bone in sight (creatures.lua's `raise`); asleep until woken.
    necromancer = {
        name = "necromancer",
        def = { material = "flesh", width = 8, height = 18, step = 4, max_speed = 35,
                figure = "necromancer" },
        side = "monsters", sleeps = true, gold = 40,
        health = 60, reach = 3, harm = 4, sight = 180, darkvision = 180, flee = 0, drop = 18,
        mind = {
            goals = { "kill", "rest" },
            actions = { "raise", "cast", "chase", "bite", "wander" },
        },
    },
}

-- Which kinds a floor holds, by depth (D7), and how likely each is.
local function kinds_at(depth)
    local list = { "rat", "rat", "rat", "goblin", "goblin" }
    if depth >= 2 then
        list[#list + 1] = "slime"
        list[#list + 1] = "slime"
    end
    if depth >= 3 then
        list[#list + 1] = "shaman" -- design 0057, D9
    end
    return list
end

-- The monster of `kind` standing with its feet at (x, y), asleep. Returns its id, or nil
-- where there is no room for it.
function monsters.spawn(game, kind, x, y)
    return creatures.spawn(game, kind, x, y)
end

-- A shaman's tome, by the level it is drawn for (design 0057, D9): a bolt of fire, and from
-- level 5 a bolt of acid; full mana; and a scroll of fire bolts in its pack.
function monsters.equip_shaman(c, level)
    c.tome = { magic.spell("bolt", "fire") }
    if level >= 5 then
        c.tome[2] = magic.spell("bolt", "acid")
    end
    c.mana, c.mana_tick = magic.mana, world.tick()
    c.pack[#c.pack + 1] = { class = "scroll", kind = "fire_bolt" }
end

monsters.clear_of_start = 96 -- no monster this near where the player arrives, in cells

-- The floor's monsters, at its marks (D7): each mark holds one with a chance that grows
-- with depth, by the floor's own random numbers, so the same floor holds the same ones.
-- None are near `start`, so that the player isn't bitten as they arrive, and none at a
-- mark in `taken`, by index: where a person stands (design 0018). `level`, if given, is
-- the depth they are drawn for, deeper in a dungeon of greater threat, and their gold
-- grows a fifth a level (design 0054, D3, D5); the random numbers stay the depth's.
-- `kinds`, if given, are drawn from in place of the depth's: the tower's skeletons
-- (design 0072, D4).
function monsters.place(game, marks, seed, depth, start, taken, level, kinds)
    level = level or depth
    local r = random.new(seed, depth + 0x40000)
    local chance = math.min(1, 0.4 + 0.1 * level)
    kinds = kinds or kinds_at(level)
    for i, m in ipairs(marks) do
        local here, kind = r:next(), r:pick(kinds)
        local dx, dy = m.x - start.x, m.y - start.y
        local near = dx * dx + dy * dy < monsters.clear_of_start ^ 2
        if here < chance and not near and not (taken and taken[i]) then
            local id = monsters.spawn(game, kind, m.x, m.y)
            if id then
                local c = game.creatures[id]
                c.gold = math.floor(c.gold * (1 + level / 5))
                if kind == "shaman" then
                    monsters.equip_shaman(c, level)
                end
            end
        end
    end
end

-- The necromancer's tome (design 0072, D4): a bolt of fire, as a shaman's, and a bolt of
-- acid; full mana; and a scroll of fire bolts in his pack, a spell he casts.
function monsters.equip_necromancer(c)
    c.tome = { magic.spell("bolt", "acid"), magic.spell("bolt", "fire") }
    c.mana, c.mana_tick = magic.mana, world.tick()
    c.raised = {}
    c.pack[#c.pack + 1] = { class = "scroll", kind = "fire_bolt" }
end

monsters.chief_worth = 50 -- a chief slain, a point of its dungeon's threat (design 0054, D4)

-- The goblin chief beside the amulet, asleep, with two goblins (design 0054, D4): its
-- health 60 and 10 a point of the dungeon's threat, its gold 20 and 5 a point. Returns
-- its id, or nil where there is no room for it.
function monsters.place_chief(game, floor, dungeon, threat, level)
    local at = floor.amulet
    -- All on the amulet's side toward the floor's middle: an amulet by the world's edge had
    -- its chief in the wall there, and a goblin beyond the edge.
    local toward = at.x < world.width() / 2 and 1 or -1
    local id = monsters.spawn(game, "chief", at.x + 12 * toward, at.y)
    if id then
        local c = game.creatures[id]
        c.health = 60 + 10 * threat
        c.gold = 20 + 5 * threat
        -- A piece of gear drawn two levels deeper than its floor, which falls where it dies
        -- (design 0055, D9).
        c.pack = c.pack or {}
        c.pack[#c.pack + 1] = gear.draw(random.new(game.seed, 0x55000 + dungeon), (level or 0) + 2)
        c.dungeon, c.threat = dungeon, threat
    end
    monsters.spawn(game, "goblin", at.x + 24 * toward, at.y)
    monsters.spawn(game, "goblin", at.x + 36 * toward, at.y)
    return id
end

-- Whether the monster `id` sees the player, within `range`.
function monsters.sees(game, id, range)
    return creatures.sees(game, id, game.player, range)
end

-- Harm to the monster `id` from `by` (design 0018, D9). False if it isn't one.
function monsters.hurt(game, id, harm, by)
    if not game.creatures[id] then
        return false
    end
    return creatures.hurt(game, id, harm, by)
end

for name, k in pairs(monsters.kinds) do
    creatures.kinds[name] = k
end

return monsters
