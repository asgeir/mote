-- The roguelike: its first level, and a player who walks, jumps and swims (design 0008),
-- is stained by what they touch, swings a sword, and drinks and throws potions (design
-- 0009).
--
--   A and D, or the arrows: walk left and right
--   Space, W or Up: jump; in liquid, swim up
--   F: swing the sword toward the pointer
--   1 to 4: pick a potion (water, oil, acid, poison)
--   Q: throw it toward the pointer; E: drink it
--   R, once dead: start again
--
-- Edit a script and press F5: the change takes effect, and the world stays as it is.

local level = require("level")
local stains = require("stains")
local sword = require("sword")
local potions = require("potions")

-- The game's state, for the scripts, and for agents through Sonde's lua.run. A reload
-- starts it afresh, as it does all of Lua (design 0006, D6): on_reload finds the player
-- again in the world.
game = {}

local player = {
    material = "flesh",
    width = 6,
    height = 16,
    step = 4,
}

local left = { A = true, Left = true }
local right = { D = true, Right = true }
local up = { Space = true, W = true, Up = true }
local picks = { ["1"] = 1, ["2"] = 2, ["3"] = 3, ["4"] = 4 }

-- What isn't in the world: health, stains, input.
local function fresh()
    game.held = {}
    game.health = 100
    game.stains = stains.new()
    game.potion = 1
    game.bottles = {}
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
    fresh()
    print("roguelike started: A and D to walk, Space to jump, F to swing, Q to throw, E to drink")
end

-- After a reload, the player is the world's one character. Bottles in flight stay as
-- glass, and break no more.
function on_reload()
    local w, h = world.width(), world.height()
    for _, id in ipairs(world.bodies_in(math.floor(w / 2), math.floor(h / 2), w + h)) do
        if world.body(id).character then
            game.player = id
        end
    end
    fresh()
    print("roguelike reloaded at tick " .. world.tick() .. ": health and stains start afresh")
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
            game.potion = picks[e.key]
        elseif e.key == "Q" then
            potions.throw(game.bottles, potions.kinds[game.potion], game.player, aim())
        elseif e.key == "E" then
            game.health = game.health - potions.drink(potions.kinds[game.potion], game.stains)
        end
    elseif e.type == "key_up" then
        game.held[e.key] = nil
    end
end

function on_hit(e)
    local kind = potions.on_hit(game.bottles, e)
    if kind then
        game.broken = { x = e.x, y = e.y, potion = kind.name }
        game.message = "A bottle of " .. kind.name .. " breaks."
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
    level.tick()
    local me = world.character(game.player)
    if not me then
        return
    end

    game.health = math.max(0, game.health - stains.update(game.stains, me.touching))
    if not alive() then
        world.steer(game.player, 0, false)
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
    world.steer(game.player, throttle, any(up))
    sword.update(game.swing, game.player)
end

-- The HUD (design 0009, D6).
function on_ui()
    ui.window("You", 10, 10)
    ui.bar("Health", game.health / 100)
    local on = stains.on(game.stains)
    ui.text(#on > 0 and ("Stains: " .. table.concat(on, ", ")) or "Stains: none")
    ui.text("Potion: " .. potions.kinds[game.potion].name .. " (1-4, Q throws, E drinks)")
    if game.message then
        ui.text(game.message)
    end
    if not alive() then
        ui.text("You died. Press R to start again.")
    end
end
