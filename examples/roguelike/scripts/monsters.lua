-- Monsters (design 0013): characters with a mind of plain data.
--
-- A monster is a character (D1), and its record in game.monsters, by the character's id:
-- { kind, state, health, stains, seen, deadline, goal, plan, path, pack }, all plain
-- data, so `keep` holds it across a reload (D2). `state` is "asleep" or "awake"; awake,
-- it thinks with the mind of design 0017: goals, a planner and actions, each kind's
-- named in its table.

local random = require("random")
local stains = require("stains")
local mind = require("mind")
local items = require("items")

local monsters = {}

monsters.every = 4 -- a monster thinks once in this many ticks, staggered by its id
monsters.sword = 20 -- what a sword's hit takes
monsters.search = 300 -- how long a monster searches where it last saw the player, in ticks
monsters.calm = 300 -- how long a fleeing monster must not see the player to hunt again
monsters.bite_every = 60 -- ticks between bites

-- The kinds (D6). `def` is the character's; `reach` is in cells between their bodies;
-- `harm` is what a bite takes, or `stain` the stain it gives instead; `sight` is in
-- cells; it flees at `flee` health or less; `ignores` are materials it doesn't feel;
-- `drop` is the deepest drop it walks off, what it could climb back up (design 0014, D6);
-- `gathers`, that it picks up what lies about; `mind`, its goals and actions (design 0017).
monsters.kinds = {
    rat = {
        name = "rat",
        def = { material = "flesh", width = 4, height = 6, step = 2, max_speed = 70, jump_speed = 45 },
        health = 10, reach = 2, harm = 3, sight = 120, flee = 5, drop = 10,
        mind = { goals = { "kill", "survive", "rest" }, actions = { "chase", "bite", "flee", "wander" } },
    },
    goblin = {
        name = "goblin",
        def = { material = "flesh", width = 6, height = 14, step = 4, max_speed = 45 },
        health = 30, reach = 3, harm = 8, sight = 160, flee = 0, drop = 14, gathers = true,
        mind = {
            goals = { "kill", "survive", "gather", "rest" },
            actions = { "chase", "bite", "throw", "goto_item", "pick_up", "flee", "wander" },
        },
    },
    slime = {
        name = "acid slime",
        def = { material = "slime", width = 6, height = 8, step = 2, max_speed = 20, jump_speed = 30 },
        health = 25, reach = 2, stain = "acid", sight = 80, flee = 0, drop = 6,
        ignores = { acid = true }, spills = "acid",
        mind = { goals = { "kill", "survive", "rest" }, actions = { "chase", "bite", "flee", "wander" } },
    },
}

-- Which kinds a floor holds, by depth (D7), and how likely each is.
local function kinds_at(depth)
    local list = { "rat", "rat", "rat", "goblin", "goblin" }
    if depth >= 2 then
        list[#list + 1] = "slime"
        list[#list + 1] = "slime"
    end
    return list
end

-- The monster of `kind` standing with its feet at (x, y), asleep. Returns its id.
function monsters.spawn(game, kind, x, y)
    local k = monsters.kinds[kind]
    local id = world.spawn_character(math.floor(x), math.floor(y), k.def)
    game.monsters[id] = { kind = kind, state = "asleep", health = k.health, stains = stains.new(),
        pack = {} }
    return id
end

monsters.clear_of_start = 96 -- no monster this near where the player arrives, in cells

-- The floor's monsters, at its marks (D7): each mark holds one with a chance that grows
-- with depth, by the floor's own random numbers, so the same floor holds the same ones.
-- None are near `start`, so that the player isn't bitten as they arrive.
function monsters.place(game, marks, seed, depth, start)
    local r = random.new(seed, depth + 0x40000)
    local chance = math.min(1, 0.4 + 0.1 * depth)
    local kinds = kinds_at(depth)
    for _, m in ipairs(marks) do
        local here, kind = r:next(), r:pick(kinds)
        local dx, dy = m.x - start.x, m.y - start.y
        local near = dx * dx + dy * dy < monsters.clear_of_start ^ 2
        if here < chance and not near then
            monsters.spawn(game, kind, m.x, m.y)
        end
    end
end

-- Whether the monster `id` sees the player (D3): a line from its eye, a cell below its
-- top, to the player's middle meets the player first, within its sight.
function monsters.sees(game, id, me, you, range)
    if game.health <= 0 or not you then
        return false
    end
    local dx, dy = you.x - me.x, you.y - me.y
    if dx * dx + dy * dy > range * range then
        return false
    end
    local k = monsters.kinds[game.monsters[id].kind]
    local eye = math.floor(me.y - k.def.height / 2 + 1)
    local _, _, _, body = world.cast(math.floor(me.x), eye, math.floor(you.x), math.floor(you.y),
        { through = id })
    return body == game.player
end

monsters.swimming = 0.5 -- as much of it beside liquid as the engine's swimming takes

-- What stops a monster: the terrain and bodies, not characters (design 0014, D5).
local walls = { mask = 3 }

local function sign(v)
    return v > 0 and 1 or (v < 0 and -1 or 0)
end

-- Whether there is a drop deeper than the kind's `drop` just ahead of it, going the way
-- `throttle` says (design 0014, D6): in any column from its front to as far as it goes
-- before it thinks again, and a little more. Liquid isn't ground: a deep pool is a drop.
local function drop_ahead(id, k, me, throttle)
    local feet = math.floor(me.y + k.def.height / 2)
    local front = me.x + throttle * k.def.width / 2
    local reach = math.ceil(k.def.max_speed * monsters.every / 60) + 2
    walls.through = id
    local drop = false
    for i = 1, reach do
        local x = math.floor(front + throttle * i)
        if world.cast(x, feet - 1, x, feet + k.drop, walls) == nil then
            drop = true
            break
        end
    end
    walls.through = nil
    return drop
end

-- Toward x, jumping what is in the way (D4), and diving or swimming up in liquid (design
-- 0014, D1). `y` is where the target's feet are, or nil to keep to its own level.
-- Returns false if it stopped at a drop.
local function go(id, k, me, x, y)
    local feet = me.y + k.def.height / 2
    local up = y and feet - y or 0 -- how far above its feet the target's are
    local dx = x - me.x
    local throttle = math.abs(dx) > 2 and sign(dx) or 0
    local jump, dive = false, false
    if me.submerged >= monsters.swimming then
        jump = up > 0
        dive = up < -4
    elseif throttle ~= 0 and (me.on_ground or me.vy >= 0) and up > -k.drop
        and drop_ahead(id, k, me, throttle) then
        -- A drop ahead it couldn't climb back up, and nothing it is after below: on the
        -- ground or coming down, not rising in a jump, which would end on what it jumps to.
        world.steer(id, 0, false, false)
        return false
    elseif me.on_ground and throttle ~= 0 then
        -- A wall ahead, above the step its legs take: the terrain, or a body that isn't a
        -- character, such as a door or a crate. A character in the way is no wall.
        local wall = math.floor(feet) - (k.def.step or 4) - 1
        local ahead = math.floor(me.x + throttle * (k.def.width / 2 + 2))
        walls.through = id
        jump = world.cast(math.floor(me.x), wall, ahead, wall, walls) ~= nil
        walls.through = nil
    end
    if me.on_ground and up > (k.def.step or 4) and math.abs(dx) < 24 then
        jump = true
    end
    world.steer(id, throttle, jump, dive)
    return true
end

-- Whether the player is within the monster's reach: the gap between their bodies.
local function within(k, me, you, player)
    local gap_x = math.abs(you.x - me.x) - (k.def.width + player.width) / 2
    local gap_y = math.abs(you.y - me.y) - (k.def.height + player.height) / 2
    return gap_x <= k.reach and gap_y <= k.reach
end

-- ---- The mind (design 0017) ----
--
-- A monster awake thinks with mind.lua: its kind's goals and actions are below, its
-- facts come from monsters.senses. A monster asleep doesn't think: it wakes when it sees
-- the player near, or is hurt.

monsters.pack = 3 -- what a goblin carries (design 0017, D7)
monsters.aim = 20 -- ticks a monster takes to aim a throw

-- The items lying in the world, still, by list and id: what a monster may pick up.
local function lying_items(game)
    local out = {}
    for _, list in ipairs({ game.bottles, game.scrolls, game.amulets }) do
        local ids = {}
        for id in pairs(list) do
            ids[#ids + 1] = id
        end
        table.sort(ids)
        for _, id in ipairs(ids) do
            local b = world.body(id)
            if b and math.abs(b.vx) + math.abs(b.vy) < 5 then
                out[#out + 1] = { id = id, list = list, x = b.x, y = b.y }
            end
        end
    end
    return out
end

-- The nearest item lying where the monster `id` sees it, within its sight; nil if none.
local function item_in_sight(game, id, k, me)
    local eye = math.floor(me.y - k.def.height / 2 + 1)
    local best, best_d
    for _, item in ipairs(lying_items(game)) do
        local d = (item.x - me.x) ^ 2 + (item.y - me.y) ^ 2
        if d <= k.sight * k.sight and (not best_d or d < best_d) then
            local _, _, _, body = world.cast(math.floor(me.x), eye, math.floor(item.x),
                math.floor(item.y), { through = id })
            if body == item.id then
                best, best_d = item, d
            end
        end
    end
    return best
end

local function holds_throwable(m)
    for _, item in ipairs(m.pack or {}) do
        if item.class == "potion" then
            return true
        end
    end
    return false
end

-- What the monster knows, as facts for the planner (D3).
function monsters.senses(s)
    local m, k = s.m, s.kind
    local facts = {
        sees_player = s.sees,
        knows_player = m.seen ~= nil and world.tick() < (m.deadline or 0),
        near_player = s.sees and within(k, s.me, s.you, s.player),
        holds_throwable = holds_throwable(m),
        hurt_badly = m.health <= k.flee,
    }
    if k.gathers and #(m.pack or {}) < monsters.pack then
        local item = item_in_sight(s.game, s.id, k, s.me)
        m.target = item and item.id or nil
        facts.item_seen = item ~= nil
        facts.near_item = item ~= nil
            and (item.x - s.me.x) ^ 2 + (item.y - s.me.y) ^ 2 <= (k.def.width + 6) ^ 2
    end
    return facts
end

-- The goals (D4): what each wants, and how much it matters now.
monsters.goals = {
    kill = {
        wants = { player_hurt = true },
        relevance = function(f)
            return f.sees_player and 80 or (f.knows_player and 60 or 0)
        end,
    },
    survive = {
        wants = { safe = true },
        relevance = function(f)
            return f.hurt_badly and (f.sees_player or f.knows_player) and 90 or 0
        end,
    },
    gather = {
        wants = { item_taken = true },
        relevance = function(f)
            return f.item_seen and not f.sees_player and 40 or 0
        end,
    },
    rest = {
        wants = { rested = true },
        relevance = function()
            return 1
        end,
    },
}

local actions = {}
monsters.actions = actions

-- After the player: to where it last saw them. It fails there if they aren't to be seen.
actions.chase = {
    needs = { knows_player = true },
    gives = { near_player = true, sees_player = true },
    cost = 1,
    start = "walking",
    states = {
        walking = {
            run = function(s)
                local m = s.m
                if s.sees and within(s.kind, s.me, s.you, s.player) then
                    return "done"
                end
                if not s.sees and math.abs(m.seen.x - s.me.x) <= 4 then
                    m.seen = nil -- not here: forgotten
                    return "failed"
                end
                go(s.id, s.kind, s.me, m.seen.x, m.seen.y)
            end,
        },
    },
}

-- A bite (design 0013, D5), once its last has worn off.
actions.bite = {
    needs = { near_player = true, sees_player = true },
    gives = { player_hurt = true },
    cost = 1,
    start = "biting",
    -- Hurt while it bites, it bites on: what "awake" would do, plan again, is for the
    -- other actions. A rat hurt badly enough still flees: its goal changes.
    on = {
        hurt = function()
            return nil
        end,
    },
    states = {
        biting = {
            run = function(s)
                if not s.sees or not within(s.kind, s.me, s.you, s.player) then
                    return "failed"
                end
                world.steer(s.id, 0, false, false)
                local m = s.m
                if world.tick() >= (m.bite_at or 0) then
                    m.bite_at = world.tick() + monsters.bite_every
                    monsters.bite(s.game, s.id, s.kind, s.me, s.you)
                    return "done"
                end
            end,
        },
    },
}

-- A potion from its pack, thrown at the player as the player throws (D7). It doesn't know
-- what the potion is.
actions.throw = {
    needs = { sees_player = true, holds_throwable = true },
    gives = { player_hurt = true },
    cost = 1.5,
    start = "aiming",
    states = {
        aiming = {
            run = function(s)
                if not s.sees then
                    return "failed"
                end
                world.steer(s.id, 0, false, false)
                local m = s.m
                m.aim_at = m.aim_at or world.tick() + monsters.aim
                if world.tick() >= m.aim_at then
                    m.aim_at = nil
                    return "throwing"
                end
            end,
        },
        throwing = {
            run = function(s)
                local m = s.m
                for i, item in ipairs(m.pack) do
                    if item.class == "potion" then
                        table.remove(m.pack, i)
                        -- A little above the player, more the further they are: an arc.
                        local dx, dy = s.you.x - s.me.x, s.you.y - s.me.y
                        local angle = math.atan2(dy - math.abs(dx) * 0.3, dx)
                        require("potions").throw(s.game.bottles, item, s.id, angle)
                        s.game.message = "The " .. s.kind.name .. " throws a potion!"
                        return "done"
                    end
                end
                return "failed"
            end,
        },
    },
}

-- Away from the player, until it hasn't seen them for a while.
actions.flee = {
    needs = {},
    gives = { safe = true },
    cost = 1,
    start = "running",
    states = {
        running = {
            run = function(s)
                local m = s.m
                if s.sees then
                    m.calm_at = world.tick() + monsters.calm
                    go(s.id, s.kind, s.me, s.me.x - sign(s.you.x - s.me.x) * 32)
                    return nil
                end
                if world.tick() >= (m.calm_at or 0) then
                    m.seen = nil
                    return "done"
                end
                world.steer(s.id, 0, false, false)
            end,
        },
    },
}

-- To the item it saw.
actions.goto_item = {
    needs = { item_seen = true },
    gives = { near_item = true },
    cost = 1,
    start = "walking",
    states = {
        walking = {
            run = function(s)
                local b = s.m.target and world.body(s.m.target)
                if not b then
                    return "failed"
                end
                if (b.x - s.me.x) ^ 2 + (b.y - s.me.y) ^ 2 <= (s.kind.def.width + 6) ^ 2 then
                    return "done"
                end
                if not go(s.id, s.kind, s.me, b.x, b.y + 2) then
                    return "failed" -- a drop between
                end
            end,
        },
    },
}

-- Into its pack.
actions.pick_up = {
    needs = { near_item = true },
    gives = { item_taken = true },
    cost = 1,
    start = "taking",
    states = {
        taking = {
            run = function(s)
                world.steer(s.id, 0, false, false)
                local game, m = s.game, s.m
                local id = m.target
                for _, list in ipairs({ game.bottles, game.scrolls, game.amulets }) do
                    local item = id and list[id]
                    if item then
                        list[id] = nil
                        world.remove_body(id)
                        item.cells = nil
                        m.pack[#m.pack + 1] = item
                        m.target = nil
                        return "done"
                    end
                end
                return "failed"
            end,
        },
    },
}

-- About, a new way every two seconds or so, turning at drops.
actions.wander = {
    needs = {},
    gives = { rested = true },
    cost = 1,
    start = "walking",
    states = {
        walking = {
            run = function(s)
                local m = s.m
                if not m.wander_until then
                    m.wander = math.random(2) == 1 and -1 or 1
                    m.wander_until = world.tick() + 90 + math.random(60)
                end
                if world.tick() >= m.wander_until then
                    m.wander_until = nil
                    return "done"
                end
                if not go(s.id, s.kind, s.me, s.me.x + m.wander * 16) then
                    m.wander = -m.wander -- a drop: the other way
                end
            end,
        },
    },
}

-- A bite (D5): harm and a push, or the kind's stain.
function monsters.bite(game, id, kind, me, you)
    local b = world.body(game.player)
    world.push_body(game.player, sign(you.x - me.x) * b.mass * 40, -b.mass * 20)
    if kind.stain then
        game.stains[kind.stain] = 1
        game.message = "The " .. kind.name .. " burns you."
    else
        game.health = math.max(0, game.health - kind.harm)
        game.message = "The " .. kind.name .. " bites you."
    end
end

-- The monster `id` thinks: asleep, it may wake; awake, its mind (design 0017).
function monsters.think(game, id, player)
    local m = game.monsters[id]
    local k = monsters.kinds[m.kind]
    local s = {
        game = game, id = id, m = m, kind = k, player = player,
        me = world.character(id), you = world.character(game.player),
    }
    local events = {}
    if m.hurt then
        events[#events + 1] = "hurt"
    end
    m.hurt = nil
    if m.state == "asleep" then
        if #events == 0 and not monsters.sees(game, id, s.me, s.you, k.sight / 2) then
            world.steer(id, 0, false, false)
            return
        end
        m.state = "awake"
    end
    s.sees = monsters.sees(game, id, s.me, s.you, k.sight)
    if s.sees then
        -- Where the player's feet were (design 0014): heights are compared at the feet.
        m.seen = { x = s.you.x, y = s.you.y + player.height / 2 }
        m.deadline = world.tick() + monsters.search
    end
    m.pack = m.pack or {}
    local facts = monsters.senses(s)
    mind.think(m, facts, events, s, k.mind, monsters.goals, actions)
    if not m.path[2] then
        world.steer(id, 0, false, false)
    end
end

-- The monster dies (D5): its body breaks into its cells, and a slime spills its acid.
function monsters.die(game, id, message)
    local m = game.monsters[id]
    local k = monsters.kinds[m.kind]
    local me = world.character(id)
    game.monsters[id] = nil
    world.shatter_body(id)
    -- What it carried falls where it was (design 0017, D7).
    for i, item in ipairs(m.pack or {}) do
        if me then
            items.spawn(game, item, me.x + (i - 2) * 5, me.y + k.def.height / 2)
        end
    end
    if k.spills and me then
        for cy = -3, 3 do
            for cx = -3, 3 do
                local x, y = math.floor(me.x) + cx, math.floor(me.y) + cy
                if cx * cx + cy * cy <= 9 and world.material_at(x, y) == "air" then
                    world.spawn_circle(x, y, 0, k.spills)
                end
            end
        end
    end
    game.message = message or ("The " .. k.name .. " dies.")
end

-- The sword's hit on a monster: harm, and it wakes. False if `id` isn't a monster.
function monsters.hurt(game, id, harm)
    local m = game.monsters[id]
    if not m then
        return false
    end
    m.health = m.health - harm
    m.hurt = true
    if m.health <= 0 then
        monsters.die(game, id, "You kill the " .. monsters.kinds[m.kind].name .. ".")
    end
    return true
end

-- Every tick: each monster's stains and health, and, every few ticks, its mind.
-- `player` is the player's character def, for their size.
function monsters.tick(game, player)
    local ids = {}
    for id in pairs(game.monsters) do
        ids[#ids + 1] = id
    end
    table.sort(ids)
    for _, id in ipairs(ids) do
        local m = game.monsters[id]
        local k = monsters.kinds[m.kind]
        local me = world.character(id)
        if not me then
            game.monsters[id] = nil -- gone, as a floor is cleared
        else
            local touching = me.touching
            if k.ignores then
                touching = {}
                for material, cells in pairs(me.touching) do
                    if not k.ignores[material] then
                        touching[material] = cells
                    end
                end
            end
            local lost = stains.update(m.stains, touching)
            if lost > 0 then
                m.health = m.health - lost
                m.hurt = true
            end
            if m.health <= 0 then
                monsters.die(game, id)
            elseif (world.tick() + id) % monsters.every == 0 then
                monsters.think(game, id, player)
            end
        end
    end
end

return monsters
