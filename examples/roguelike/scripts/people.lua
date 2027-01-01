-- People (design 0018): a lost adventurer, who follows the player once asked, and a
-- shopkeeper, who sells and buys and turns on a thief. They are creatures, with the
-- same mind as monsters (creatures.lua); what is theirs is here: their kinds, their
-- shop's goals and actions, what T says to them, and where they are placed.

local random = require("random")
local creatures = require("creatures")
local items = require("items")

local people = {}

people.reach = 20 -- how near the player must be to talk, from middle to middle, in cells
people.adventurer_chance = 0.35 -- that a floor has a lost adventurer
people.clear_of_start = 96 -- no person this near where the player arrives, in cells

local person = { material = "flesh", width = 6, height = 14, step = 4, max_speed = 55, figure = "person" }

-- ---- The shop (D7) ----

-- Whether the character `me` is inside the shop.
local function inside(shop, me)
    return me ~= nil and me.x >= shop.x0 and me.x <= shop.x1 and me.y >= shop.y0 and me.y <= shop.y1
end
people.inside = inside

-- Whether the item is the shopkeeper `id`'s, of this place: an id is only a place's.
local function owns(game, id, item)
    return item.owner == id and item.shop == game.at
end

-- What the player owes the shopkeeper `id`: its items in their pack, and what they used
-- or broke (D7). Nothing, once it is dead.
function people.owed(game, id)
    local c = id and game.creatures[id]
    if not c or not c.damages then
        return 0
    end
    local owed = c.damages
    for slot = 1, items.slots do
        local item = game.pack[slot]
        if item and owns(game, id, item) then
            owed = owed + item.price
        end
    end
    return owed
end

-- The unpaid item, of a shop, was used or broke: on its shopkeeper's bill (D7).
function people.charge(game, item)
    local c = item.owner and game.creatures[item.owner]
    if c and c.damages and owns(game, item.owner, item) then
        c.damages = c.damages + item.price
    end
end

-- The shopkeeper's facts: at its post, owed by a player inside, standing in the door.
local function shop_senses(s, facts)
    local shop = s.game.floor and s.game.floor.shop
    if not shop then
        return
    end
    facts.at_post = math.abs(s.me.x - shop.post.x) <= 3
    facts.owed = inside(shop, world.character(s.game.player)) and people.owed(s.game, s.id) > 0
    facts.door_blocked = math.abs(s.me.x - shop.door.x) <= 3
end

-- Each tick, a shopkeeper watches the door: one who leaves owing, seen, is a thief (D9).
local function shop_tick(game, id, c)
    local shop = game.floor and game.floor.shop
    if not shop then
        return
    end
    local now = inside(shop, world.character(game.player))
    if c.player_inside and not now and people.owed(game, id) > 0
        and creatures.sees(game, id, game.player, creatures.kinds.shopkeeper.sight) then
        creatures.wrong(game, id, game.player)
        game.message = "\"Thief!\" The shopkeeper comes after you."
    end
    c.player_inside = now
end

creatures.goals.keep_shop = {
    wants = { at_post = true },
    relevance = function(f)
        return (f.owed or f.at_post == nil) and 0 or 10
    end,
}

creatures.goals.guard = {
    wants = { door_blocked = true },
    relevance = function(f)
        return f.owed and 70 or 0
    end,
}

-- Walks to `x`, its own level; done within 3 cells.
local function walk_to(x)
    return function(s)
        if math.abs(s.me.x - x(s)) <= 3 then
            return "done"
        end
        creatures.go(s.id, s.kind, s.me, x(s))
    end
end

creatures.actions.go_to_post = {
    needs = {},
    gives = { at_post = true },
    cost = 1,
    start = "walking",
    states = {
        walking = { run = walk_to(function(s)
            return s.game.floor.shop.post.x
        end) },
    },
}

-- Into the doorway, while the player is inside and owes (D7).
creatures.actions.block_door = {
    needs = { owed = true },
    gives = { door_blocked = true },
    cost = 1,
    start = "walking",
    states = {
        walking = { run = walk_to(function(s)
            return s.game.floor.shop.door.x
        end) },
    },
}

-- ---- The kinds ----

people.kinds = {
    adventurer = {
        name = "adventurer",
        def = person,
        side = "people", gold = 25, verb = "hits",
        health = 40, reach = 3, harm = 10, sight = 160, darkvision = 10, flee = 12, drop = 14,
        gathers = true,
        mind = {
            goals = { "kill", "survive", "follow", "gather", "rest" },
            actions = { "chase", "strike", "throw", "flee", "keep_up", "goto_item", "pick_up", "wait" },
        },
    },
    shopkeeper = {
        name = "shopkeeper",
        def = { material = "flesh", width = 6, height = 14, step = 4, max_speed = 50, figure = "person" },
        side = "people", gold = 100, verb = "hits",
        health = 80, reach = 3, harm = 15, sight = 200, darkvision = 10, flee = 0, drop = 14,
        mind = {
            goals = { "kill", "guard", "keep_shop", "rest" },
            actions = { "chase", "strike", "go_to_post", "block_door", "wait" },
        },
        senses = shop_senses,
        tick = shop_tick,
    },
}

for name, k in pairs(people.kinds) do
    creatures.kinds[name] = k
end

-- ---- Talking (D5) ----

local function to_adventurer(game, id, c)
    if c.grudges.player then
        return "\"Get away from me!\""
    end
    if c.leader ~= "player" then
        c.leader, c.side, c.waiting = "player", "player", nil
        return "The adventurer: \"I'll come with you.\""
    end
    if c.waiting then
        c.waiting = nil
        return "The adventurer: \"I'll come with you.\""
    end
    c.waiting = true
    return "The adventurer: \"I'll wait here.\""
end

local function to_shopkeeper(game, id, c)
    local owed = people.owed(game, id)
    if owed > 0 then
        if game.gold < owed then
            return "The shopkeeper: \"You owe " .. owed .. " gold, and have " .. game.gold .. ".\""
        end
        game.gold = game.gold - owed
        c.gold = c.gold + owed
        c.damages = 0
        for slot = 1, items.slots do
            local item = game.pack[slot]
            if item and owns(game, id, item) then
                item.owner, item.price, item.shop = nil, nil, nil
            end
        end
        c.grudges.player = nil -- paid: the grudge for theft ends (D9)
        return "The shopkeeper: \"" .. owed .. " gold. Thank you.\""
    end
    if c.grudges.player then
        return "The shopkeeper: \"Get away from me!\""
    end
    -- The player's items lying in the shop: it buys them, for half (D6). In the order of
    -- their ids, as the gold may run out: pairs' order changes when a place is read again.
    local shop, paid, bought = game.floor.shop, 0, 0
    for _, list in ipairs({ game.bottles, game.scrolls, game.torches, game.gear or {} }) do
        for item_id, item in sorted_pairs(list) do
            local b = world.body(item_id)
            local price = items.price(item)
            if not item.owner and price and b and inside(shop, b) and c.gold >= math.floor(price / 2) then
                item.owner, item.price, item.shop = id, price, game.at
                paid = paid + math.floor(price / 2)
                c.gold = c.gold - math.floor(price / 2)
                bought = bought + 1
            end
        end
    end
    if bought > 0 then
        game.gold = game.gold + paid
        return "The shopkeeper: \"" .. paid .. " gold for " .. (bought == 1 and "that" or "those") .. ".\""
    end
    return "The shopkeeper: \"Welcome! Pick up what you like, and talk to me to pay.\""
end

people.kinds.adventurer.talk = to_adventurer
people.kinds.shopkeeper.talk = to_shopkeeper

-- T: talks to the nearest person within reach (D5). Returns a message.
function people.talk(game)
    local me = world.character(game.player)
    local best, best_d
    for id, c in pairs(game.creatures) do
        local you = world.character(id)
        if creatures.kinds[c.kind].talk and you then
            local d = (you.x - me.x) ^ 2 + (you.y - me.y) ^ 2
            if d <= people.reach ^ 2 and (not best_d or d < best_d or (d == best_d and id < best)) then
                best, best_d = id, d
            end
        end
    end
    if not best then
        return "There is no one here to talk to."
    end
    local c = game.creatures[best]
    return creatures.kinds[c.kind].talk(game, best, c)
end

-- ---- Placing them ----

-- The floor's people (D1, D7): its shopkeeper and its shop's goods, if it has a shop,
-- and perhaps a lost adventurer at one of its monster marks, far from `start`. By the
-- floor's own random numbers. Returns the marks taken, by index, for monsters.place.
function people.place(game, info, seed, depth)
    local taken = {}
    local r = random.new(seed, depth + 0x70000)
    if r:next() < people.adventurer_chance then
        local far = {}
        for i, m in ipairs(info.monsters) do
            local dx, dy = m.x - info.start.x, m.y - info.start.y
            if dx * dx + dy * dy >= people.clear_of_start ^ 2 then
                far[#far + 1] = i
            end
        end
        if #far > 0 then
            local i = far[r:int(1, #far)]
            creatures.spawn(game, "adventurer", info.monsters[i].x, info.monsters[i].y)
            taken[i] = true
        end
    end
    local shop = info.shop
    if shop then
        shop.keeper = creatures.spawn(game, "shopkeeper", shop.post.x, shop.post.y, { damages = 0 })
        local g = random.new(seed, depth + 0x60000)
        -- A shop is lit, so that its keeper sees who takes what (design 0020).
        world.add_light({ x = shop.post.x, y = shop.post.y - 24, colour = { r = 1, g = 0.9, b = 0.7 },
            radius = 90 })
        for _, m in ipairs(shop.goods) do
            local item = items.draw(g, g:next())
            item.owner, item.price, item.shop = shop.keeper, items.price(item), game.at
            items.spawn(game, item, m.x, m.y)
        end
    end
    return taken
end

return people
