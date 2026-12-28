-- Torches (design 0020): a stick of wood with a burning head. Lying or thrown, it is a
-- body, and a light rides on it; carried, its light rides on the one who carries it. Its
-- head is pitch, which glows and flickers but doesn't burn away.

local torches = {}

torches.shape = { "pp", "ww", "ww", "ww", "ww" }
local parts = { p = "pitch", w = "wood" }

-- The light a torch gives: warm, flickering, and as far as the head's glow and more.
torches.light = {
    colour = { r = 1.0, g = 0.72, b = 0.4 },
    radius = 56,
    -- Design 0021, D5: as strong and as slow as fire.
    flicker = { amount = 0.4, colour = { r = 1.0, g = 0.5, b = 0.2 }, rate = 6, size = 8 },
}

local function light_on(body, y)
    local l = torches.light
    return world.add_light({ body = body, x = 0, y = y, colour = l.colour, radius = l.radius,
        flicker = l.flicker })
end

-- A torch of the item lying with its foot's middle at (x, y), recorded in `lying`, the
-- torches in the world by id, with its light. Returns its id, or 0.
function torches.spawn(lying, item, x, y)
    local id = world.spawn_body(math.floor(x) - 1, math.floor(y) - #torches.shape, torches.shape, parts)
    if id ~= 0 then
        lying[id] = item
        light_on(id, -2) -- at the head
    end
    return id
end

-- Throws a torch from the character `self`, toward `angle`: it goes a fair way, lighting
-- where it lands.
function torches.throw(lying, item, self, angle)
    local me = world.character(self)
    local dx, dy = math.cos(angle), math.min(math.sin(angle), 0.3)
    local id = torches.spawn(lying, item, me.x + dx * 9, me.y + 2)
    if id ~= 0 then
        local b = world.body(id)
        world.push_body(id, dx * 90 * b.mass, (dy - 0.3) * 90 * b.mass)
    end
    return id
end

-- Whether the pack holds a torch.
function torches.carried(pack)
    for slot = 1, 9 do
        if pack[slot] and pack[slot].class == "torch" then
            return true
        end
    end
    return false
end

-- Each tick: the player's light, while they carry a torch and live. `game.held_light` is
-- its id, on the body `game.held_light_on`.
function torches.update(game)
    local wanted = game.health > 0 and torches.carried(game.pack) and world.character(game.player)
    if game.held_light and (not wanted or game.held_light_on ~= game.player) then
        torches.put_out(game)
    end
    if wanted and not game.held_light then
        game.held_light = light_on(game.player, -6) -- held up, by the head
        game.held_light_on = game.player
    end
end

-- Puts the player's light out: before the floor it is on is saved, so that it isn't
-- saved with it.
function torches.put_out(game)
    if game.held_light then
        world.remove_light(game.held_light)
    end
    game.held_light, game.held_light_on = nil, nil
end

return torches
