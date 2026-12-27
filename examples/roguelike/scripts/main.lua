-- The roguelike: its first level, and a player who walks, jumps and swims (design 0008),
-- is stained by what they touch, swings a sword, and drinks and throws potions (design
-- 0009), goes down the dungeon's floors (design 0011), and finds items (design 0012)
-- and monsters (design 0013) there. They dive, and the fountains have drains (design
-- 0014).
--
--   A and D, or the arrows: walk left and right
--   Space, W or Up: jump; in liquid, swim up
--   F: swing the sword toward the pointer
--   1 to 9: choose a slot of the pack; G: pick up the item nearest
--   E: use the chosen item (drink a potion, read a scroll); Q: throw it at the pointer
--   Down or S, at the stairs: go down; elsewhere, in liquid, dive (design 0014)
--   R, once dead: start again
--
-- Edit a script and press F5: the change takes effect, and the world stays as it is.

local level = require("level")
local stains = require("stains")
local sword = require("sword")
local potions = require("potions")
local floor = require("floor")
local items = require("items")
local scrolls = require("scrolls")
local monsters = require("monsters")

-- The game's state, for the scripts, and for agents through Sonde's lua.run. It lives in
-- keep, so a reload keeps it (design 0010): the player, their health and stains, and
-- the bottles in flight, and which floor they are on.
keep.game = keep.game or {}
game = keep.game

local player = {
    material = "flesh",
    width = 6,
    height = 16,
    step = 4,
}

local left = { A = true, Left = true }
local right = { D = true, Right = true }
local up = { Space = true, W = true, Up = true }
local picks = {}
for slot = 1, items.slots do
    picks[tostring(slot)] = slot
end
local down = { Down = true, S = true }

-- What isn't in the world: health, stains, the pack, input. The pack starts with a
-- labelled potion of each kind (design 0012, D7).
local function fresh()
    game.held = {}
    game.health = 100
    game.stains = stains.new()
    game.pack = {}
    for slot, kind in ipairs(potions.kinds) do
        game.pack[slot] = { class = "potion", kind = kind.name, labelled = true }
    end
    game.chosen = 1
    game.known = {}
    game.appearances = items.appearances(world.seed())
    game.bottles = {} -- the bottles in the world, lying or flying, by id
    game.scrolls = {} -- the scrolls in the world, by id
    game.monsters = {} -- the monsters, by their characters' ids
    game.facing = 1
    game.pointer = nil
    game.swing = nil
    game.broken = nil -- where the last bottle broke, and its potion
    game.message = nil
end

function on_start()
    level.build()
    game.player = world.spawn_character(level.start.x, level.start.y, player)
    game.door = level.door.id
    game.depth = 0 -- floor 0 is the first level; the dungeon is below it (design 0011)
    game.floor = nil
    game.stairs = level.stairs
    fresh()
    print("roguelike started: A and D to walk, Space to jump, F to swing, 1 to 9 to choose, "
        .. "G to pick up, E to use, Q to throw, Down at the stairs")
end

function on_reload()
    print("roguelike reloaded at tick " .. world.tick() .. ", health " .. game.health)
end

-- Toward the pointer, or ahead, as an angle (y downwards).
local function aim()
    local me = world.character(game.player)
    if game.pointer and me then
        return math.atan2(game.pointer.y - me.y, game.pointer.x - me.x)
    end
    return game.facing > 0 and 0 or math.pi
end

local function alive()
    return game.health > 0
end

-- Down the stairs, to a new floor: the world is made again, and the player keeps their
-- health and stains (design 0011, D4).
local function descend()
    game.depth = game.depth + 1
    world.clear()
    game.floor = floor.make(game.depth, world.seed())
    game.stairs = game.floor.stairs
    game.player = world.spawn_character(game.floor.start.x, game.floor.start.y, player)
    game.door = nil
    game.bottles = {}
    game.scrolls = {}
    items.place(game, game.floor.items, world.seed(), game.depth)
    game.monsters = {}
    monsters.place(game, game.floor.monsters, world.seed(), game.depth, game.floor.start)
    game.swing = nil
    game.broken = nil
    game.message = "You go down to floor " .. game.depth .. "."
end

-- "a murky potion" to "A murky potion", to start a sentence.
local function capital(s)
    return s:sub(1, 1):upper() .. s:sub(2)
end

local function spawn_player(x, y)
    game.player = world.spawn_character(x, y, player)
end

-- A bottle broke at (x, y): seeing what it spilled identifies its kind (D4).
local function broke(item, x, y)
    game.broken = { x = x, y = y, potion = item.kind }
    local was = items.name(game, item)
    if items.learn(game, item) then
        game.message = capital(was) .. " was " .. item.kind .. "."
    else
        game.message = "A bottle of " .. item.kind .. " breaks."
    end
end

-- Uses the chosen item (D2): drinks a potion, reads a scroll. Either identifies it.
local function use()
    local item = game.pack[game.chosen]
    if not item then
        game.message = "Slot " .. game.chosen .. " is empty."
        return
    end
    game.pack[game.chosen] = nil
    local was = items.name(game, item)
    if item.class == "potion" then
        game.health = game.health - potions.drink(potions.kind(item.kind), game.stains)
        items.learn(game, item)
        game.message = "You drink " .. was .. ": " .. item.kind .. "."
    else
        items.learn(game, item)
        game.message = "You read " .. was .. ". "
            .. scrolls.read(item.kind, game, spawn_player, items)
    end
end

local function throw()
    local item = game.pack[game.chosen]
    if not item then
        game.message = "Slot " .. game.chosen .. " is empty."
        return
    end
    game.pack[game.chosen] = nil
    if item.class == "potion" then
        potions.throw(game.bottles, item, game.player, aim())
    else
        scrolls.throw(game.scrolls, item, game.player, aim())
    end
end

local function at_stairs()
    local me = world.character(game.player)
    return me ~= nil and floor.at_stairs(game.stairs, me, player.height)
end

function on_event(e)
    if e.type == "mouse_move" or e.type == "mouse_down" then
        game.pointer = { x = e.x, y = e.y }
    elseif e.type == "key_down" then
        game.held[e.key] = true
        if not alive() then
            if e.key == "R" then
                world.clear()
                on_start()
            end
            return
        end
        if e.key == "F" then
            game.swing = sword.start(game.swing, aim())
        elseif picks[e.key] then
            game.chosen = picks[e.key]
        elseif e.key == "G" then
            game.message = items.pick_up(game, game.player)
        elseif e.key == "Q" then
            throw()
        elseif e.key == "E" then
            use()
        elseif down[e.key] and at_stairs() then
            descend()
        end
    elseif e.type == "key_up" then
        game.held[e.key] = nil
    end
end

function on_hit(e)
    local item = potions.on_hit(game.bottles, e)
    if item then
        broke(item, e.x, e.y)
    end
end

local function any(keys)
    for key in pairs(keys) do
        if game.held[key] then
            return true
        end
    end
    return false
end

function on_tick()
    if game.depth == 0 then
        level.tick()
    else
        floor.tick(game.floor)
    end
    if world.tick() % 10 == 0 then
        for _, b in ipairs(items.tidy(game)) do
            broke(b.item, b.x, b.y)
        end
    end
    monsters.tick(game, player)
    local me = world.character(game.player)
    if not me then
        return
    end

    game.health = math.max(0, game.health - stains.update(game.stains, me.touching))
    if not alive() then
        world.steer(game.player, 0, false, false)
        return
    end
    -- Burning, the player sets fire above their head: clear of it, or they would touch it.
    if game.stains.burning > 0 and world.tick() % 6 == 0 then
        local x, y = math.floor(me.x), math.floor(me.y) - 12
        if world.material_at(x, y) == "air" then
            world.spawn_circle(x, y, 0, "fire")
        end
    end

    local throttle = (any(right) and 1 or 0) - (any(left) and 1 or 0)
    if throttle ~= 0 then
        game.facing = throttle
    end
    -- Down dives, held, away from the stairs (design 0014, D2); in the air it does nothing.
    world.steer(game.player, throttle, any(up), any(down) and not at_stairs())
    -- The sword hurts a monster once a swing (design 0013, D5).
    for _, id in ipairs(sword.update(game.swing, game.player)) do
        game.swing.hurt = game.swing.hurt or {}
        if not game.swing.hurt[id] then
            game.swing.hurt[id] = true
            monsters.hurt(game, id, monsters.sword)
        end
    end
end

-- The HUD (design 0009, D6).
function on_ui()
    ui.window("You", 10, 10)
    ui.text(game.depth == 0 and "The first level" or ("Floor " .. game.depth))
    ui.bar("Health", game.health / 100)
    local on = stains.on(game.stains)
    ui.text(#on > 0 and ("Stains: " .. table.concat(on, ", ")) or "Stains: none")
    for slot = 1, items.slots do
        local item = game.pack[slot]
        if item or slot == game.chosen then
            ui.text((slot == game.chosen and "> " or "  ") .. slot .. " "
                .. (item and items.name(game, item) or "(empty)"))
        end
    end
    ui.text("1-9 choose, G picks up, E uses, Q throws")
    if game.message then
        ui.text(game.message)
    end
    if at_stairs() then
        ui.text("Stairs down: press Down or S.")
    end
    if not alive() then
        ui.text("You died. Press R to start again.")
    end
end
