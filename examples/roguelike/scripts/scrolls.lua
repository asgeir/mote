-- Scrolls (design 0012, D5): a roll of paper, read once. Reading one shows what it is.

local floor = require("floor")

local scrolls = {}

scrolls.kinds = {
    { name = "fire" },
    { name = "teleportation" },
    { name = "identify" },
    { name = "magic_mapping" }, -- design 0020
    { name = "clairvoyance" },
    { name = "fire_bolt" }, -- design 0040
}

scrolls.roll = { "pppp", "pppp" }
local paper = { p = "paper" }
scrolls.clairvoyance = { radius = 40, seconds = 12 }

-- A scroll of the item lying with its foot's middle at (x, y), recorded in `lying`, the
-- scrolls in the world by id. Returns its id, or 0.
function scrolls.spawn(lying, item, x, y)
    local id = world.spawn_body(math.floor(x) - 2, math.floor(y) - #scrolls.roll, scrolls.roll, paper)
    if id ~= 0 then
        lying[id] = item
    end
    return id
end

-- Throws a scroll from the character `self`, toward `angle`: light, it goes a short way.
function scrolls.throw(lying, item, self, angle)
    local me = world.character(self)
    local dx, dy = math.cos(angle), math.min(math.sin(angle), 0.3)
    local id = scrolls.spawn(lying, item, me.x + dx * 9, me.y + 4)
    if id ~= 0 then
        local b = world.body(id)
        world.push_body(id, dx * 40 * b.mass, dy * 40 * b.mass)
    end
    return id
end

local read = {}

-- Flames thrown out all round the reader (design 0040): effects/fire_burst.lua. They
-- miss the reader as they go, but not the fire they leave.
function read.fire(game)
    local me = world.character(game.player)
    world.play("fire_burst", me.x, me.y - 6, { by = game.player })
    return "Flames burst out around you!"
end

-- A bolt of fire toward `angle` (design 0040): effects/fire_bolt.lua.
function read.fire_bolt(game, _, _, angle)
    local me = world.character(game.player)
    local dx, dy = math.cos(angle), math.sin(angle)
    -- From the player's middle, where `angle` is aimed from, as a spell's bolt (design
    -- 0057): from 6 cells higher it passed over what was low and near. The effect passes
    -- through the player's own cells until it has left them.
    world.play("fire_bolt", me.x + dx * 5, me.y + dy * 5, { angle = angle, by = game.player })
    return "A bolt of fire flies from your hands!"
end

-- To a place on the floor that the stairs can be reached from: the character is made
-- again there, with a new id.
function read.teleportation(game, spawn_player)
    if not game.depth or game.depth == 0 then -- the first level, or a settlement
        return "You feel a wrench, and stay where you are."
    end
    local places = floor.safe_places(game.seed, game.depth)
    local to = places[math.random(#places)]
    world.remove_body(game.player)
    spawn_player(to.x, to.y)
    return "You are somewhere else."
end

-- One unknown thing becomes known: a kind in the pack, or a piece of gear worn or in the
-- pack, each by itself (design 0055, D6).
function read.identify(game, _, items)
    local unknown, seen = {}, {}
    local carried = {}
    for slot = 1, 9 do
        carried[#carried + 1] = game.pack[slot]
    end
    for _, slot in ipairs({ "weapon", "armour", "cloak" }) do
        carried[#carried + 1] = game.worn and game.worn[slot]
    end
    for n, item in ipairs(carried) do
        if item and not item.labelled and not items.known(game, item) then
            local k = item.known ~= nil and ("piece:" .. n) or (item.class .. ":" .. item.kind)
            if not seen[k] then
                seen[k] = true
                unknown[#unknown + 1] = item
            end
        end
    end
    if #unknown == 0 then
        return "You feel knowledgeable, but about nothing you carry."
    end
    table.sort(unknown, function(a, b)
        return a.class .. a.kind < b.class .. b.kind
    end)
    local item = unknown[math.random(#unknown)]
    local was = items.name(game, item)
    items.learn(game, item)
    return was:sub(1, 1):upper() .. was:sub(2) .. " is " .. items.name(game, item) .. "."
end

-- The whole floor, remembered as it is now (design 0020).
function read.magic_mapping()
    sight:reveal()
    return "A map of the floor forms in your mind."
end

-- A glimpse of the way on, through the rock, for a few seconds (design 0020): of the
-- stairs down, or on the deepest floor, of the amulet.
function read.clairvoyance(game)
    local to = game.stairs or (game.floor and game.floor.amulet)
    if not to then
        return "You see nothing beyond what is here."
    end
    local c = scrolls.clairvoyance
    sight:viewpoint({ x = to.x, y = to.y - 8, radius = c.radius, seconds = c.seconds,
        through_walls = true })
    return game.stairs and "You see the way down." or "You see where the amulet lies."
end

-- Reads a scroll of `kind`: its effect, and a message. spawn_player(x, y) makes the
-- player anew; `items` is the items module, for identify; `angle` is toward the pointer.
function scrolls.read(kind, game, spawn_player, items, angle)
    return read[kind](game, spawn_player, items, angle)
end

return scrolls
