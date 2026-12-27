-- Monsters (design 0013): characters steered by a small mind of plain data.
--
-- A monster is a character (D1), and its record in game.monsters, by the character's id:
-- { kind, state, health, stains, seen, deadline, bite_at }, all plain data, so `keep`
-- holds it across a reload (D2). Its mind is a flat state machine: each state is a
-- function in `monsters.states`, named by the record's `state`, and each kind's numbers
-- are data in its table. The machine is meant to be replaced by richer minds later
-- (the roadmap's "Later"), so all of it goes through monsters.think.

local random = require("random")
local stains = require("stains")

local monsters = {}

monsters.every = 4 -- a monster thinks once in this many ticks, staggered by its id
monsters.sword = 20 -- what a sword's hit takes
monsters.search = 300 -- how long a monster searches where it last saw the player, in ticks
monsters.calm = 300 -- how long a fleeing monster must not see the player to hunt again
monsters.bite_every = 60 -- ticks between bites

-- The kinds (D6). `def` is the character's; `reach` is in cells between their bodies;
-- `harm` is what a bite takes, or `stain` the stain it gives instead; `sight` is in
-- cells; it flees at `flee` health or less; `ignores` are materials it doesn't feel.
monsters.kinds = {
    rat = {
        name = "rat",
        def = { material = "flesh", width = 4, height = 6, step = 2, max_speed = 70, jump_speed = 45 },
        health = 10, reach = 2, harm = 3, sight = 120, flee = 5,
    },
    goblin = {
        name = "goblin",
        def = { material = "flesh", width = 6, height = 14, step = 4, max_speed = 45 },
        health = 30, reach = 3, harm = 8, sight = 160, flee = 0,
    },
    slime = {
        name = "acid slime",
        def = { material = "slime", width = 6, height = 8, step = 2, max_speed = 20, jump_speed = 30 },
        health = 25, reach = 2, stain = "acid", sight = 80, flee = 0,
        ignores = { acid = true }, spills = "acid",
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
    game.monsters[id] = { kind = kind, state = "asleep", health = k.health, stains = stains.new() }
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

-- The first thing the line from (x0, y0) to (x1, y1) meets that isn't the body `self`:
-- its body id, 0 for the terrain, or nil if nothing. world.cast stops at the caster's
-- own cells, so it is cast again from there.
local function first(self, x0, y0, x1, y1)
    for _ = 1, 16 do
        local x, y, _, body = world.cast(x0, y0, x1, y1)
        if x == nil then
            return nil
        end
        if body ~= self then
            return body
        end
        if x == x1 and y == y1 then
            return nil
        end
        x0, y0 = x, y
    end
    return nil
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
    return first(id, math.floor(me.x), eye, math.floor(you.x), math.floor(you.y)) == game.player
end

local function sign(v)
    return v > 0 and 1 or (v < 0 and -1 or 0)
end

-- Toward x, jumping what is in the way (D4): `up` is how far above the target is.
local function go(id, k, me, x, up)
    local dx = x - me.x
    local throttle = math.abs(dx) > 2 and sign(dx) or 0
    local jump = false
    if me.submerged then
        jump = up > 0
    elseif me.on_ground and throttle ~= 0 then
        -- A wall ahead, above the step its legs take.
        local feet = math.floor(me.y + k.def.height / 2)
        local y = feet - (k.def.step or 4) - 1
        local ahead = math.floor(me.x + throttle * (k.def.width / 2 + 2))
        -- The terrain, or a body that isn't a character: a door, a crate. A character in
        -- the way, the player or another monster, is no wall to jump.
        local hit = first(id, math.floor(me.x), y, ahead, y)
        jump = hit == 0 or (hit ~= nil and not world.body(hit).character)
    end
    if me.on_ground and up > k.def.height / 2 and math.abs(dx) < 24 then
        jump = true
    end
    world.steer(id, throttle, jump)
end

-- Whether the player is within the monster's reach: the gap between their bodies.
local function within(k, me, you, player)
    local gap_x = math.abs(you.x - me.x) - (k.def.width + player.width) / 2
    local gap_y = math.abs(you.y - me.y) - (k.def.height + player.height) / 2
    return gap_x <= k.reach and gap_y <= k.reach
end

monsters.states = {}
local states = monsters.states

-- Each state: what the monster does this think, given `s`, what it knows. Returns the
-- next state, or nil to stay.
function states.asleep(s)
    if s.hurt or monsters.sees(s.game, s.id, s.me, s.you, s.kind.sight / 2) then
        return "hunting"
    end
    world.steer(s.id, 0, false)
end

function states.hunting(s)
    local m = s.m
    if s.sees then
        m.seen = { x = s.you.x, y = s.you.y }
        if m.health <= s.kind.flee then
            return "fleeing"
        end
        if within(s.kind, s.me, s.you, s.player) then
            return "fighting"
        end
        go(s.id, s.kind, s.me, s.you.x, s.me.y - s.you.y)
        return nil
    end
    m.deadline = world.tick() + monsters.search
    return "searching"
end

function states.fighting(s)
    if not s.sees or not within(s.kind, s.me, s.you, s.player) then
        return "hunting"
    end
    world.steer(s.id, 0, false)
    local m = s.m
    if world.tick() >= (m.bite_at or 0) then
        m.bite_at = world.tick() + monsters.bite_every
        monsters.bite(s.game, s.id, s.kind, s.me, s.you)
    end
end

function states.searching(s)
    local m = s.m
    if s.sees then
        return "hunting"
    end
    if m.seen and world.tick() < m.deadline and math.abs(m.seen.x - s.me.x) > 4 then
        go(s.id, s.kind, s.me, m.seen.x, s.me.y - m.seen.y)
        return nil
    end
    -- Wandering: a new way every two seconds or so.
    m.seen = nil
    if not m.wander or world.tick() >= m.wander_until then
        m.wander = math.random(2) == 1 and -1 or 1
        m.wander_until = world.tick() + 90 + math.random(60)
    end
    go(s.id, s.kind, s.me, s.me.x + m.wander * 16, 0)
end

function states.fleeing(s)
    local m = s.m
    if s.sees then
        m.deadline = world.tick() + monsters.calm
        go(s.id, s.kind, s.me, s.me.x - sign(s.you.x - s.me.x) * 32, 0)
        return nil
    end
    if world.tick() >= (m.deadline or 0) then
        return "hunting"
    end
    world.steer(s.id, 0, false)
end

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

-- The monster `id` thinks: its state's function, and the state it moves to.
function monsters.think(game, id, player)
    local m = game.monsters[id]
    local s = {
        game = game, id = id, m = m, kind = monsters.kinds[m.kind], player = player,
        me = world.character(id), you = world.character(game.player), hurt = m.hurt,
    }
    m.hurt = nil
    s.sees = m.state ~= "asleep" and monsters.sees(game, id, s.me, s.you, s.kind.sight)
    local next = states[m.state](s)
    if next then
        m.state = next
    end
end

-- The monster dies (D5): its body breaks into its cells, and a slime spills its acid.
function monsters.die(game, id, message)
    local m = game.monsters[id]
    local k = monsters.kinds[m.kind]
    local me = world.character(id)
    game.monsters[id] = nil
    world.shatter_body(id)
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
