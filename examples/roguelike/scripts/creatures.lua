-- Creatures (design 0018): every character but the player, monsters and people alike.
-- A kind is data, in monsters.lua or people.lua; what they do is here: how they see and
-- move, the senses, goals and actions of their minds (design 0017), harm and death.
--
-- A creature is a character, and its record in game.creatures, by the character's id,
-- all plain data, so `keep` holds it (design 0010):
--   { kind, side, state, health, stains, pack, gold, grudges, foe, seen, deadline,
--     goal, plan, path, leader, waiting, ... }
-- `state` is "asleep" or "awake". `side` is "player", "monsters" or "people" (D2). Who
-- another creature is, in `grudges`, `foe` and `leader`, is its id, or "player" for the
-- player, whose id changes on every floor.

local stains = require("stains")
local mind = require("mind")
local items = require("items")
local gear = require("gear")
local magic = require("magic")

local creatures = {}

creatures.kinds = {} -- by name, from monsters.lua and people.lua
creatures.every = 4 -- a creature thinks once in this many ticks, staggered by its id
creatures.search = 300 -- how long it looks where it last saw its foe, in ticks
creatures.calm = 300 -- how long one fleeing must not see its foe to stop
creatures.bite_every = 60 -- ticks between blows
creatures.pack = 3 -- what one that gathers carries (design 0017, D7)
creatures.aim = 20 -- ticks it takes to aim a throw
creatures.swimming = 0.5 -- as much of it beside liquid as the engine's swimming takes
creatures.close = 24 -- how near a follower keeps to its leader, in cells
creatures.player = { width = 6, height = 16 } -- the player's size: main.lua sets its def

-- Which sides are foes (D2): the player's and the monsters', both ways.
creatures.foes = {
    player = { monsters = true },
    monsters = { player = true },
    people = {},
}

-- Where an attack of the character `id` starts (design 0058, D5): the torso's middle, a
-- cell above the capsule's, and the arm's reach along `angle`; nearer where something
-- solid is in the way, the last cell before it. For a thrown thing `size` cells wide and
-- high ({ w, h }), out along `angle` until its box is clear of the thrower's capsule
-- (D6), so that it doesn't hit them as it starts. Returns x, y, or nil if `id` is gone.
creatures.arm = 7
function creatures.hand(game, id, angle, size)
    local me = world.character(id)
    if not me then
        return nil
    end
    local c = game.creatures[id]
    local def = c and creatures.kinds[c.kind].def or creatures.player
    local dx, dy = math.cos(angle), math.sin(angle)
    local tx, ty = me.x, me.y - 1
    local reach = creatures.arm
    local margin = 0
    if size then
        -- Clear of the capsule's box, a cell between, measured from the capsule's middle,
        -- which is a cell below the torso's.
        local need = math.huge
        if math.abs(dx) > 0.01 then
            need = (def.width / 2 + size.w / 2 + 1) / math.abs(dx)
        end
        if math.abs(dy) > 0.01 then
            local beyond = def.height / 2 + size.h / 2 + 1
            need = math.min(need, (beyond + (dy < 0 and -1 or 1)) / math.abs(dy))
        end
        reach = math.max(reach, need)
        margin = math.max(size.w, size.h) / 2
    end
    local x, y = tx + dx * reach, ty + dy * reach
    local hx, hy = world.cast(math.floor(tx), math.floor(ty), math.floor(x), math.floor(y),
        { through = id })
    if hx then
        local wall = math.sqrt((hx - tx) ^ 2 + (hy - ty) ^ 2)
        local back = math.max(0, wall - 1 - margin)
        x, y = tx + dx * back, ty + dy * back
    end
    return x, y
end

-- Who `id` is, to remember: "player" for the player.
function creatures.key(game, id)
    return id == game.player and "player" or id
end

-- The id of who `key` is.
function creatures.id(game, key)
    return key == "player" and game.player or key
end

-- The name to say: "you", or "the goblin".
function creatures.name(game, id)
    if id == game.player then
        return "you"
    end
    local c = game.creatures[id]
    return c and ("the " .. creatures.kinds[c.kind].name) or "something"
end

-- The size of the character `id`: its kind's def, or the player's.
local function size(game, id)
    if id == game.player then
        return creatures.player
    end
    local c = game.creatures[id]
    return c and creatures.kinds[c.kind].def or creatures.player
end

-- The creature of `kind` standing with its feet at (x, y), with `fields` added to its
-- record. Asleep if its kind sleeps. Returns its id; or nil, where rock fills the place
-- and all round it, and there is no room for it (design 0056).
function creatures.spawn(game, kind, x, y, fields)
    local k = creatures.kinds[kind]
    local id = world.spawn_character(math.floor(x), math.floor(y), k.def)
    if id == 0 then
        return nil
    end
    local c = { kind = kind, side = k.side, state = k.sleeps and "asleep" or "awake",
        health = k.health, stains = stains.new(), pack = {}, gold = k.gold or 0, grudges = {} }
    for f, v in pairs(fields or {}) do
        c[f] = v
    end
    game.creatures[id] = c
    return id
end

-- What sight stops at: the terrain and bodies, not characters, so that one creature
-- doesn't hide another behind it (design 0018).
local sight = { mask = 3 }

-- Whether the creature `id` sees `target` (design 0013, D3; design 0020, D6): a line
-- from its eye, a cell below its top, to the target's middle meets nothing but
-- characters, within `range`, and the target is lit or within the kind's darkvision.
function creatures.sees(game, id, target, range)
    if target == game.player and game.health <= 0 then
        return false
    end
    local me, you = world.character(id), world.character(target)
    if not me or not you then
        return false
    end
    local dx, dy = you.x - me.x, you.y - me.y
    if dx * dx + dy * dy > range * range then
        return false
    end
    local eye = math.floor(me.y - size(game, id).height / 2 + 1)
    local c = game.creatures[id]
    local k = c and creatures.kinds[c.kind]
    sight.range, sight.through = range, id
    sight.darkvision = k and k.darkvision or 0
    return world.sees(math.floor(me.x), eye, math.floor(you.x), math.floor(you.y), sight)
end

-- Whether `key` is a foe of the creature `c` (D2): by its side, or by a grudge.
function creatures.is_foe(game, c, key)
    if c.grudges[key] then
        return true
    end
    local side
    if key == "player" then
        side = "player"
    else
        local other = game.creatures[key]
        side = other and other.side
    end
    return side ~= nil and creatures.foes[c.side][side] == true
end

-- What stops a creature: the terrain and bodies, not characters (design 0014, D5).
local walls = { mask = 3 }
local others = { mask = 4 } -- characters

local function sign(v)
    return v > 0 and 1 or (v < 0 and -1 or 0)
end

-- Lava and its crust, which a creature keeps out of as it keeps off a drop (design 0081,
-- D4), unless its kind ignores them.
local molten = { "lava", "held lava", "lava crust" }

-- Whether lava or its crust is where a creature's feet would go in the column x: from a
-- cell above its feet to two below.
local function molten_at(k, x, feet)
    for y = feet - 1, feet + 2 do
        local m = world.material_at(x, y)
        for _, name in ipairs(molten) do
            if m == name and not (k.ignores and k.ignores[name]) then
                return true
            end
        end
    end
    return false
end

-- Whether there is a drop deeper than the kind's `drop` just ahead of it, going the way
-- `throttle` says (design 0014, D6): in any column from its front to as far as it goes
-- before it thinks again, and a little more. Liquid isn't ground: a deep pool is a drop.
-- Lava ahead is one too, however shallow (design 0081, D4).
local function drop_ahead(id, k, me, throttle)
    local feet = math.floor(me.y + k.def.height / 2)
    local front = me.x + throttle * k.def.width / 2
    local reach = math.ceil(k.def.max_speed * creatures.every / 60) + 2
    walls.through = id
    local drop = false
    for i = 1, reach do
        local x = math.floor(front + throttle * i)
        if world.cast(x, feet - 1, x, feet + k.drop, walls) == nil or molten_at(k, x, feet) then
            drop = true
            break
        end
    end
    walls.through = nil
    return drop
end

-- Toward x, jumping what is in the way (D4), and diving or swimming up in liquid (design
-- 0014, D1). `y` is where the target's feet are, or nil to keep to its own level. A
-- character in the way other than `target`, the one it goes to, it jumps over (design
-- 0018): a follower behind the player, a rat behind a goblin. Returns false if it stopped
-- at a drop.
local function go(id, k, me, x, y, target)
    local feet = me.y + k.def.height / 2
    local up = y and feet - y or 0 -- how far above its feet the target's are
    local dx = x - me.x
    local throttle = math.abs(dx) > 2 and sign(dx) or 0
    local jump, dive = false, false
    if me.submerged >= creatures.swimming then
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
        if not jump then
            others.through = id
            local _, _, _, body = world.cast(math.floor(me.x), math.floor(feet) - 2,
                ahead, math.floor(feet) - 2, others)
            others.through = nil
            jump = body ~= nil and body ~= target
        end
    end
    if me.on_ground and up > (k.def.step or 4) and math.abs(dx) < 24 then
        jump = true
    end
    world.steer(id, throttle, jump, dive)
    return true
end

creatures.go = go

-- Whether `you`, of size `your`, is within the kind's reach: the gap between bodies.
local function within(k, me, you, your)
    local gap_x = math.abs(you.x - me.x) - (k.def.width + your.width) / 2
    local gap_y = math.abs(you.y - me.y) - (k.def.height + your.height) / 2
    return gap_x <= k.reach and gap_y <= k.reach
end
creatures.within = within

local function near(a, b, d)
    return (a.x - b.x) ^ 2 + (a.y - b.y) ^ 2 <= d * d
end

-- The foe the creature `id` turns to (D3): one it holds a grudge against and sees, else
-- the nearest foe it sees, else the one it last saw while it remembers them. Returns its
-- id and whether it is seen, or nil.
local function choose_foe(game, id, c, k)
    local me = world.character(id)
    local ids = {}
    for other in pairs(game.creatures) do
        if other ~= id then
            ids[#ids + 1] = other
        end
    end
    table.sort(ids)
    if world.character(game.player) then
        table.insert(ids, 1, game.player)
    end
    local best, best_d, best_grudge
    for _, other in ipairs(ids) do
        local key = creatures.key(game, other)
        if creatures.is_foe(game, c, key) then
            local you = world.character(other)
            local d = you and (you.x - me.x) ^ 2 + (you.y - me.y) ^ 2
            local grudge = c.grudges[key] == true
            local better = not best or (grudge and not best_grudge)
                or (grudge == best_grudge and d < best_d)
            if you and d <= k.sight * k.sight and better and creatures.sees(game, id, other, k.sight) then
                best, best_d, best_grudge = other, d, grudge
            end
        end
    end
    if best then
        return best, true
    end
    local last = c.foe and creatures.id(game, c.foe)
    if last and world.character(last) and c.seen and world.tick() < (c.deadline or 0) then
        return last, false
    end
    return nil, false
end

-- ---- The mind (design 0017) ----

-- The items lying in the world, still, by list and id: what a creature may pick up.
local function lying_items(game)
    local out = {}
    for _, list in ipairs({ game.bottles, game.scrolls, game.amulets, game.torches, game.gear or {} }) do
        local ids = {}
        for id in pairs(list) do
            ids[#ids + 1] = id
        end
        table.sort(ids)
        for _, id in ipairs(ids) do
            local b = world.body(id)
            if b and math.abs(b.vx) + math.abs(b.vy) < 5 and not list[id].owner then
                out[#out + 1] = { id = id, list = list, x = b.x, y = b.y }
            end
        end
    end
    return out
end

-- The nearest item lying where the creature `id` sees it, within its sight; nil if none.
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

-- A caster's mana now (design 0057, D5), filled since it was last spent.
local function mana_of(c)
    local now = world.tick()
    c.mana = math.min(magic.mana, (c.mana or magic.mana) + (now - (c.mana_tick or now)) * magic.fill)
    c.mana_tick = now
    return c.mana
end

-- The spell a caster can cast now: the first in its tome its mana holds; or nil.
local function castable(c)
    for _, spell in ipairs(c.tome or {}) do
        if magic.cost(spell) <= mana_of(c) then
            return spell
        end
    end
    return nil
end

-- Raising the dead (design 0072, D4): the mana a raising costs, the cells of bone it
-- takes, how near they must be, in cells, and the most of a raiser's raised that walk at
-- once.
creatures.raising = { cost = 30, bone = 40, radius = 48, most = 6,
                      wait = 120 } -- ticks before it tries again, when the bone fell short

-- Those of the raiser's raised still walking: its list, pruned of the slain.
local function raised(game, c)
    local alive = {}
    for _, id in ipairs(c.raised or {}) do
        if game.creatures[id] then
            alive[#alive + 1] = id
        end
    end
    c.raised = alive
    return #alive
end

-- Whether the cell at (x, y) is loose bone: not a cell of a body, as a skeleton's are.
-- world.material_at and world.count read a body's cells too.
local function loose_bone(x, y)
    return world.material_at(x, y) == "bone" and world.body_at(x, y) == 0
end

-- The cells of loose bone within the radius of (x, y), leaving out the skeletons', which
-- are bone too (design 0074, D3).
local function bone_count(x, y, radius)
    return world.count(x, y, radius, "bone", { loose = true })
end

-- Whether the creature can raise one now: a raiser, with the mana, room for one more, and
-- bone enough near it.
local function can_raise(s)
    local c, raising = s.m, creatures.raising
    if not c.raised or mana_of(c) < raising.cost or raised(s.game, c) >= raising.most
        or world.tick() < (c.raise_after or 0) then
        return false
    end
    return bone_count(math.floor(s.me.x), math.floor(s.me.y), raising.radius)
        >= raising.bone
end

-- The nearest cell of loose bone to (x, y), within the radius, looked for every 2 cells;
-- nil if none.
local function bone_near(x, y, radius)
    local best, bx, by
    for dy = -radius, radius, 2 do
        for dx = -radius, radius, 2 do
            local d = dx * dx + dy * dy
            if d <= radius * radius and (not best or d < best) and loose_bone(x + dx, y + dy) then
                best, bx, by = d, x + dx, y + dy
            end
        end
    end
    return bx, by
end

local function holds_throwable(c)
    for _, item in ipairs(c.pack or {}) do
        if item.class == "potion" then
            return true
        end
    end
    return false
end

-- What the creature knows, as facts for the planner (design 0017, D3; design 0018, D3).
function creatures.senses(s)
    local c, k = s.m, s.kind
    local facts = {
        sees_foe = s.sees,
        knows_foe = s.foe ~= nil,
        near_foe = s.sees and within(k, s.me, s.you, s.your),
        holds_throwable = holds_throwable(c),
        can_cast = castable(c) ~= nil,
        can_raise = can_raise(s),
        hurt_badly = c.health <= k.flee,
        has_leader = s.lead ~= nil and not c.waiting,
        near_leader = s.lead ~= nil and near(s.me, s.lead, creatures.close),
    }
    if k.gathers and #c.pack < creatures.pack then
        local item = item_in_sight(s.game, s.id, k, s.me)
        c.target = item and item.id or nil
        facts.item_seen = item ~= nil
        facts.near_item = item ~= nil and near(item, s.me, k.def.width + 6)
    end
    if k.senses then
        k.senses(s, facts)
    end
    return facts
end

-- The goals (design 0017, D4): what each wants, and how much it matters now.
creatures.goals = {
    kill = {
        wants = { foe_hurt = true },
        relevance = function(f)
            return f.sees_foe and 80 or (f.knows_foe and 60 or 0)
        end,
    },
    survive = {
        wants = { safe = true },
        relevance = function(f)
            return f.hurt_badly and (f.sees_foe or f.knows_foe) and 90 or 0
        end,
    },
    follow = {
        wants = { near_leader = true },
        relevance = function(f)
            return f.has_leader and not f.near_leader and 50 or 0
        end,
    },
    gather = {
        wants = { item_taken = true },
        relevance = function(f)
            return f.item_seen and not f.sees_foe and 40 or 0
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
creatures.actions = actions

-- After its foe: to where it last saw them. It fails there if they aren't to be seen.
actions.chase = {
    needs = { knows_foe = true },
    gives = { near_foe = true, sees_foe = true },
    cost = 1,
    start = "walking",
    states = {
        walking = {
            run = function(s)
                local c = s.m
                if s.sees and within(s.kind, s.me, s.you, s.your) then
                    return "done"
                end
                if not s.foe or not c.seen then
                    return "failed"
                end
                if not s.sees and math.abs(c.seen.x - s.me.x) <= 4 then
                    c.seen, c.foe = nil, nil -- not here: forgotten
                    return "failed"
                end
                go(s.id, s.kind, s.me, c.seen.x, c.seen.y, s.foe)
            end,
        },
    },
}

-- A blow (design 0013, D5): a bite, or a person's strike, once its last has worn off.
actions.bite = {
    needs = { near_foe = true, sees_foe = true },
    gives = { foe_hurt = true },
    cost = 1,
    start = "biting",
    -- Hurt while it bites, it bites on: what "awake" would do, plan again, is for the
    -- other actions. One hurt badly enough still flees: its goal changes.
    on = {
        hurt = function()
            return nil
        end,
    },
    states = {
        biting = {
            run = function(s)
                if not s.sees or not within(s.kind, s.me, s.you, s.your) then
                    return "failed"
                end
                world.steer(s.id, 0, false, false)
                local c = s.m
                if world.tick() >= (c.bite_at or 0) then
                    c.bite_at = world.tick() + creatures.bite_every
                    creatures.bite(s.game, s.id, s.kind, s.foe)
                    return "done"
                end
            end,
        },
    },
}
actions.strike = actions.bite

-- A potion from its pack, thrown at its foe as the player throws (design 0017, D7). It
-- doesn't know what the potion is.
actions.throw = {
    needs = { sees_foe = true, holds_throwable = true },
    gives = { foe_hurt = true },
    cost = 1.5,
    start = "aiming",
    states = {
        aiming = {
            run = function(s)
                if not s.sees then
                    return "failed"
                end
                world.steer(s.id, 0, false, false)
                local c = s.m
                -- An aim is the plan's: one cut short, by a hurt that made the creature
                -- plan again, is begun again, not finished by the next throw.
                if c.aim_for ~= c.plan then
                    c.aim_at, c.aim_for = world.tick() + creatures.aim, c.plan
                end
                if world.tick() >= c.aim_at then
                    c.aim_at, c.aim_for = nil, nil
                    return "throwing"
                end
            end,
        },
        throwing = {
            run = function(s)
                local c = s.m
                for i, item in ipairs(c.pack) do
                    if item.class == "potion" then
                        table.remove(c.pack, i)
                        -- A little above its foe, more the further they are: an arc.
                        local dx, dy = s.you.x - s.me.x, s.you.y - s.me.y
                        local angle = math.atan2(dy - math.abs(dx) * 0.3, dx)
                        items.throw(s.game, item, s.id, angle)
                        s.game.message = "The " .. s.kind.name .. " throws a potion!"
                        return "done"
                    end
                end
                return "failed"
            end,
        },
    },
}

-- A bolt from its tome at its foe (design 0057, D9), aimed as a throw is, if its mana
-- holds the spell's cost.
actions.cast = {
    needs = { sees_foe = true, can_cast = true },
    gives = { foe_hurt = true },
    cost = 1.2,
    start = "aiming",
    states = {
        aiming = actions.throw.states.aiming,
        throwing = {
            run = function(s)
                local c = s.m
                local spell = castable(c)
                if not spell then
                    return "failed"
                end
                local angle = math.atan2(s.you.y - s.me.y, s.you.x - s.me.x)
                local mana = magic.cast(s.game, spell, s.id, angle, mana_of(c))
                if not mana then
                    return "failed"
                end
                c.mana = mana
                s.game.message = "The " .. s.kind.name .. " casts " .. magic.name(spell) .. "!"
                return "done"
            end,
        },
    },
}

-- A skeleton raised from the bone nearest the raiser (design 0072, D4): the bone's cells
-- round it, as many as a raising takes, turn to air, and the skeleton stands where they
-- were, on its side.
actions.raise = {
    needs = { sees_foe = true, can_raise = true },
    gives = { foe_hurt = true },
    cost = 1,
    start = "aiming",
    states = {
        aiming = actions.throw.states.aiming,
        throwing = {
            run = function(s)
                local c, raising = s.m, creatures.raising
                local x, y = math.floor(s.me.x), math.floor(s.me.y)
                local bx, by = bone_near(x, y, raising.radius)
                if not bx or mana_of(c) < raising.cost then
                    c.raise_after = world.tick() + raising.wait
                    return "failed"
                end
                -- The bone round (bx, by), nearest first, until enough is found; none is
                -- taken if there is too little.
                local found = {}
                for r = 0, 12 do
                    for dy = -r, r do
                        for dx = -r, r do
                            if math.max(math.abs(dx), math.abs(dy)) == r and #found < raising.bone
                                and loose_bone(bx + dx, by + dy) then
                                found[#found + 1] = { bx + dx, by + dy }
                            end
                        end
                    end
                end
                if #found < raising.bone then
                    c.raise_after = world.tick() + raising.wait
                    return "failed"
                end
                local feet = by
                for _, cell in ipairs(found) do
                    world.fill_rect(cell[1], cell[2], cell[1], cell[2], "air")
                    feet = math.max(feet, cell[2] + 1)
                end
                c.mana = mana_of(c) - raising.cost
                local id = creatures.spawn(s.game, "skeleton", bx, feet)
                if not id then
                    return "failed"
                end
                c.raised[#c.raised + 1] = id
                s.game.message = "The " .. s.kind.name .. " raises the dead!"
                return "done"
            end,
        },
    },
}

-- Away from its foe, until it hasn't seen them for a while.
actions.flee = {
    needs = {},
    gives = { safe = true },
    cost = 1,
    start = "running",
    states = {
        running = {
            run = function(s)
                local c = s.m
                if s.sees then
                    c.calm_at = world.tick() + creatures.calm
                    go(s.id, s.kind, s.me, s.me.x - sign(s.you.x - s.me.x) * 32)
                    return nil
                end
                if world.tick() >= (c.calm_at or 0) then
                    c.seen, c.foe = nil, nil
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
                if near(b, s.me, s.kind.def.width + 6) then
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
                local game, c = s.game, s.m
                local id = c.target
                for _, list in ipairs({ game.bottles, game.scrolls, game.amulets, game.torches,
                                        game.gear or {} }) do
                    local item = id and list[id]
                    if item then
                        list[id] = nil
                        world.remove_body(id)
                        item.cells, item.by = nil, nil
                        c.pack[#c.pack + 1] = item
                        c.target = nil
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
                local c = s.m
                if not c.wander_until then
                    c.wander = math.random(2) == 1 and -1 or 1
                    c.wander_until = world.tick() + 90 + math.random(60)
                end
                if world.tick() >= c.wander_until then
                    c.wander_until = nil
                    return "done"
                end
                if not go(s.id, s.kind, s.me, s.me.x + c.wander * 16) then
                    c.wander = -c.wander -- a drop: the other way
                end
            end,
        },
    },
}

-- Where it is, for a second.
actions.wait = {
    needs = {},
    gives = { rested = true },
    cost = 1,
    start = "standing",
    states = {
        standing = {
            run = function(s)
                world.steer(s.id, 0, false, false)
                local c = s.m
                c.wait_until = c.wait_until or world.tick() + 60
                if world.tick() >= c.wait_until then
                    c.wait_until = nil
                    return "done"
                end
            end,
        },
    },
}

-- To its leader (D1): a follower keeps up.
actions.keep_up = {
    needs = { has_leader = true },
    gives = { near_leader = true },
    cost = 1,
    start = "walking",
    states = {
        walking = {
            run = function(s)
                if not s.lead then
                    return "failed"
                end
                if near(s.me, s.lead, creatures.close / 2) then
                    return "done"
                end
                local feet = s.lead.y + size(s.game, s.leader).height / 2
                if not go(s.id, s.kind, s.me, s.lead.x, feet, s.leader) then
                    return "failed"
                end
            end,
        },
    },
}

-- A blow from the creature `id` of kind `k` on `target` (design 0013, D5): a push, and
-- harm or the kind's stain.
function creatures.bite(game, id, k, target)
    local b, me, you = world.body(target), world.character(id), world.character(target)
    if not b or not me or not you then
        return
    end
    world.push_body(target, sign(you.x - me.x) * b.mass * 40, -b.mass * 20)
    world.face(id, sign(you.x - me.x) >= 0 and 1 or -1)
    world.animate(id, "attack") -- its figure's (design 0043)
    sound.play("bite", { x = me.x, y = me.y }) -- design 0044
    local verb = k.stain and "burns" or (k.verb or "bites")
    if target == game.player then
        game.message = "The " .. k.name .. " " .. verb .. " you."
    else
        game.message = "The " .. k.name .. " " .. verb .. " " .. creatures.name(game, target) .. "."
    end
    if k.stain then
        local st = target == game.player and game.stains or game.creatures[target].stains
        st[k.stain] = 1
        -- A stain's harm has no one behind it (D9); the blow that gave it does.
        creatures.wrong(game, target, id)
    else
        creatures.hurt(game, target, k.harm, id)
    end
end

-- `by` wronged the creature `id` (D9): a grudge against them. A follower wronged by
-- its leader stops following.
function creatures.wrong(game, id, by)
    local c = game.creatures[id]
    if not c or not by or by == id then
        return
    end
    local key = creatures.key(game, by)
    c.grudges[key] = true
    if c.leader == key then
        c.leader, c.waiting = nil, nil
        c.side = creatures.kinds[c.kind].side
    end
end

-- Harm to `id`, the player or a creature, from `by`, or nil if no one is known to be
-- behind it. Returns false if `id` is neither.
function creatures.hurt(game, id, harm, by)
    if id == game.player then
        -- Armour takes a flat amount off each blow, which does at least 1 (design 0055, D3).
        harm = gear.blow(game, harm)
        game.health = math.max(0, game.health - harm)
        -- What last hurt the player, for the history if it kills them (design 0051, D2).
        local c = by and game.creatures[by]
        if c then
            local name = creatures.kinds[c.kind].name
            game.hurt_by = (name:match("^[aeiou]") and "an " or "a ") .. name
        elseif by == game.player then
            game.hurt_by = "their own hand"
        end
        return true
    end
    local c = game.creatures[id]
    if not c then
        return false
    end
    c.health = c.health - harm
    c.hurt = true
    creatures.wrong(game, id, by)
    if c.health <= 0 then
        local name = creatures.kinds[c.kind].name
        creatures.die(game, id, by == game.player and ("You kill the " .. name .. ".") or nil)
    end
    return true
end

-- The creature `id` thinks: asleep, it may wake; awake, its mind (design 0017).
function creatures.think(game, id)
    local c = game.creatures[id]
    local k = creatures.kinds[c.kind]
    local me = world.character(id)
    local events = {}
    if c.hurt then
        events[#events + 1] = "hurt"
    end
    c.hurt = nil
    local foe, sees = choose_foe(game, id, c, k)
    if c.state == "asleep" then
        local woken = sees and near(world.character(foe), me, k.sight / 2)
        if #events == 0 and not woken then
            world.steer(id, 0, false, false)
            return
        end
        c.state = "awake"
    end
    local s = { game = game, id = id, m = c, kind = k, me = me, foe = foe, sees = sees }
    if foe then
        s.you, s.your = world.character(foe), size(game, foe)
        if sees then
            -- Where its feet were (design 0014): heights are compared at the feet.
            c.foe = creatures.key(game, foe)
            c.seen = { x = s.you.x, y = s.you.y + s.your.height / 2 }
            c.deadline = world.tick() + creatures.search
        end
    else
        c.foe, c.seen = nil, nil
    end
    if c.leader then
        s.leader = creatures.id(game, c.leader)
        s.lead = s.leader and world.character(s.leader)
    end
    local facts = creatures.senses(s)
    mind.think(c, facts, events, s, k.mind, creatures.goals, actions)
    if not c.path[2] then
        world.steer(id, 0, false, false)
    end
end

-- The creature `id` is gone from the floor, however it went: its record is taken out, and
-- every other creature forgets it, its grudges, `foe` and `leader` (D9). Its body is the
-- caller's to take away, or already gone.
function creatures.forget(game, id)
    game.creatures[id] = nil
    for _, other in pairs(game.creatures) do
        other.grudges[id] = nil
        if other.foe == id then
            other.foe, other.seen = nil, nil
        end
        if other.leader == id then
            other.leader, other.waiting = nil, nil
        end
    end
end

-- The creature dies (design 0013, D5): its body breaks into its cells, what it carried
-- falls, and one that spills does. Others forget it (D9).
function creatures.die(game, id, message)
    local c = game.creatures[id]
    local k = creatures.kinds[c.kind]
    if creatures.on_die then
        creatures.on_die(game, id, c, k) -- the game's own count (design 0050: a clear job)
    end
    local me = world.character(id)
    creatures.forget(game, id)
    world.shatter_body(id)
    if me then
        local feet = me.y + k.def.height / 2
        -- What it carried falls where it was (design 0017, D7), and its gold (D6).
        for i, item in ipairs(c.pack) do
            items.spawn(game, item, me.x + (i - 2) * 5, feet)
        end
        if c.gold > 0 then
            items.spawn(game, { class = "gold", amount = c.gold }, me.x + 8, feet)
        end
        if k.spills then
            for cy = -3, 3 do
                for cx = -3, 3 do
                    local x, y = math.floor(me.x) + cx, math.floor(me.y) + cy
                    if cx * cx + cy * cy <= 9 and world.material_at(x, y) == "air" then
                        world.spawn_circle(x, y, 0, k.spills)
                    end
                end
            end
        end
    end
    game.message = message or ("The " .. k.name .. " dies.")
end

-- Every tick: each creature's stains and health, its kind's tick, and, every few ticks,
-- its mind.
function creatures.tick(game)
    local ids = {}
    for id in pairs(game.creatures) do
        ids[#ids + 1] = id
    end
    table.sort(ids)
    for _, id in ipairs(ids) do
        local c = game.creatures[id]
        local k = c and creatures.kinds[c.kind]
        local me = world.character(id)
        if not c then -- killed already this tick
        elseif not me then -- gone, and on_body_gone forgets it (design 0076)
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
            local lost = stains.update(c.stains, touching)
            if lost > 0 then
                c.health = c.health - lost
                c.hurt = true
            end
            if c.health <= 0 then
                creatures.die(game, id)
            else
                if k.tick then
                    k.tick(game, id, c)
                end
                if game.creatures[id] and (world.tick() + id) % creatures.every == 0 then
                    creatures.think(game, id)
                end
            end
        end
    end
end

return creatures
