-- The roguelike (design 0008): its first level, and a player who walks, jumps and swims.
--
--   A and D, or the arrows: walk left and right
--   Space, W or Up: jump; in liquid, swim up
--
-- Edit a script and press F5: the change takes effect, and the world stays as it is.

local level = require("level")

-- The game's state, for the scripts, and for agents through Sonde's lua.run.
game = game or { player = nil, held = {} }

local player = {
    material = "flesh",
    width = 6,
    height = 16,
    step = 4,
}

local left = { A = true, Left = true }
local right = { D = true, Right = true }
local up = { Space = true, W = true, Up = true }

function on_start()
    level.build()
    game.player = world.spawn_character(level.start.x, level.start.y, player)
    game.held = {}
    print("roguelike started: A and D to walk, Space to jump")
end

function on_reload()
    print("roguelike reloaded at tick " .. world.tick())
end

function on_event(e)
    if e.type == "key_down" then
        game.held[e.key] = true
    elseif e.type == "key_up" then
        game.held[e.key] = nil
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
    local throttle = (any(right) and 1 or 0) - (any(left) and 1 or 0)
    world.steer(game.player, throttle, any(up))
end
