-- Items (design 0012): potions and scrolls, which lie on the floors as bodies, are
-- carried in a pack of nine, and are unknown until what they do is seen. The amulet
-- (design 0016, D5) is an item too, always known. Gold coins (design 0018, D6) are an
-- item that goes into the purse, `game.gold`, not the pack. A torch (design 0020) is an
-- item too, always known: { class = "torch", kind = "torch", labelled = true }.
--
-- An item is plain data, to keep (design 0010): { class = "potion", kind = "oil" },
-- with `labelled = true` for one whose label names it, as the first level's potions do
-- (D7): it is known itself, but tells nothing of other items of its kind. An item of a
-- shop has `owner`, its shopkeeper's id, and `price`; in the pack, it is unpaid for
-- (design 0018, D7). Coins are { class = "gold", amount = 12 }. Weapons, armour and
-- cloaks (design 0055) are items too, each piece known by itself: gear.lua.

local random = require("random")
local potions = require("potions")
local scrolls = require("scrolls")
local amulet = require("amulet")
local torches = require("torches")
local gear = require("gear")

local items = {}

items.slots = 9
items.reach = 14 -- how near an item must be to pick up, in cells

-- What an item costs in a shop, by its kind, not how it looks (design 0018, D6): so a
-- price says something of an item not yet known. A shop buys for half.
items.prices = {
    potion = { water = 5, oil = 20, poison = 25, acid = 30, darkvision = 40 },
    scroll = { identify = 20, fire = 30, teleportation = 60, magic_mapping = 50, clairvoyance = 40,
        fire_bolt = 40 },
    torch = { torch = 10 },
}

function items.price(item)
    if gear.is(item) then
        return gear.price(item)
    end
    local p = items.prices[item.class]
    return p and p[item.kind]
end

items.coins = { "gg", "gg" }
local gold = { g = "gold" }

local looks = { "murky", "fizzy", "milky", "smoky", "bubbling", "cloudy", "golden",
    "dark", "sparkling", "oily-looking" }
local syllables = { "xor", "andu", "zel", "go", "mer", "fo", "ob", "ra", "ve", "kli",
    "ta", "nu", "pri", "ju", "sa", "elb", "im", "dro" }

local function shuffled(list, r)
    local out = {}
    for i, v in ipairs(list) do
        out[i] = v
    end
    for i = #out, 2, -1 do
        local j = r:int(1, i)
        out[i], out[j] = out[j], out[i]
    end
    return out
end

-- The run's appearances, from the world's seed (D3): { potion = { oil = "murky", ... },
-- scroll = { fire = "XOR ANDU", ... } }, each different.
function items.appearances(seed)
    local r = random.new(seed, 0x20000)
    local out = { potion = {}, scroll = {} }
    local l = shuffled(looks, r)
    for i, k in ipairs(potions.kinds) do
        out.potion[k.name] = l[i]
    end
    local used = {}
    for _, k in ipairs(scrolls.kinds) do
        local label
        repeat
            local words = {}
            for w = 1, 2 do
                local word = ""
                for _ = 1, r:int(1, 2) do
                    word = word .. r:pick(syllables)
                end
                words[w] = word:upper()
            end
            label = table.concat(words, " ")
        until not used[label]
        used[label] = true
        out.scroll[k.name] = label
    end
    return out
end

function items.known(game, item)
    if gear.is(item) then
        return item.known == true -- each piece its own (design 0055, D6)
    end
    return game.known[item.class .. ":" .. item.kind] == true
end

-- The item's kind becomes known (D4). True if it wasn't.
function items.learn(game, item)
    if item.labelled or items.known(game, item) then
        return false
    end
    if gear.is(item) then
        item.known = true
        return true
    end
    game.known[item.class .. ":" .. item.kind] = true
    return true
end

-- A kind as it is written: "magic_mapping" as "magic mapping".
local function words(kind)
    return (kind:gsub("_", " "))
end

-- The name to show: "a potion of oil", or "a murky potion" while it is unknown.
function items.name(game, item)
    if item.class == "amulet" then
        return "the amulet"
    elseif item.class == "keepsake" then
        return item.name
    elseif item.class == "torch" then
        return "a torch"
    elseif gear.is(item) then
        return gear.name(item)
    end
    local known = item.labelled or items.known(game, item)
    if item.class == "potion" then
        return known and ("a potion of " .. words(item.kind)) or ("a " .. game.appearances.potion[item.kind] .. " potion")
    end
    return known and ("a scroll of " .. words(item.kind))
        or ("a scroll labelled " .. game.appearances.scroll[item.kind])
end

-- The item's body, lying with its foot's middle at (x, y), kept inside the world: what a
-- creature dies with by the world's edge falls in it. Returns its id, or 0.
function items.spawn(game, item, x, y)
    x = math.max(4, math.min(world.width() - 4, x))
    if item.class == "gold" then
        local id = world.spawn_body(math.floor(x) - 1, math.floor(y) - #items.coins, items.coins, gold)
        if id ~= 0 then
            game.coins[id] = item
        end
        return id
    elseif item.class == "potion" then
        return potions.spawn(game.bottles, item, x, y)
    elseif item.class == "amulet" or item.class == "keepsake" then
        return amulet.spawn(game.amulets, item, x, y)
    elseif item.class == "torch" then
        return torches.spawn(game.torches, item, x, y)
    elseif gear.is(item) then
        local shape = items.gear_shapes[item.class == "cloak" and "cloak" or item.kind]
        local id = world.spawn_body(math.floor(x) - 1, math.floor(y) - #shape, shape,
            { i = item.material, w = "wood", m = item.material })
        if id ~= 0 then
            game.gear = game.gear or {}
            game.gear[id] = item
        end
        return id
    end
    return scrolls.spawn(game.scrolls, item, x, y)
end

-- How each kind of thing flies when thrown: its speed, in cells a second, and how much
-- more upward it goes, as a part of that speed: a torch goes a fair way, the amulet a
-- short way.
items.throws = {
    potion = { speed = potions.speed, lift = 0 },
    torch = { speed = 90, lift = 0.3 },
    amulet = { speed = 30, lift = 0 },
    keepsake = { speed = 30, lift = 0 },
    gear = { speed = 70, lift = 0.3 },
    scroll = { speed = 40, lift = 0 },
}

local function throw_kind(item)
    if gear.is(item) then
        return "gear"
    end
    return items.throws[item.class] and item.class or "scroll"
end

-- The rows a thing lies in, as `items.spawn` makes it.
function items.shape(item)
    if item.class == "gold" then
        return items.coins
    elseif item.class == "potion" then
        return potions.bottle
    elseif item.class == "keepsake" then
        return amulet.keepsake
    elseif item.class == "amulet" then
        return amulet.shape
    elseif item.class == "torch" then
        return torches.shape
    elseif gear.is(item) then
        return items.gear_shapes[item.class == "cloak" and "cloak" or item.kind]
    end
    return scrolls.roll
end

-- Where a throw of `item` by the character `self` toward `angle` starts, its middle, and
-- its velocity, in cells a second (design 0058, D5, D6): from the hand, clear of the
-- thrower; never steeper down than a little below level, so that it starts clear of the
-- floor. Returns nil if `self` is gone.
function items.throw_start(game, item, self, angle)
    local dx, dy = math.cos(angle), math.sin(angle)
    if dy > 0.3 then
        dx, dy = (dx < 0 and -1 or 1) * math.sqrt(1 - 0.09), 0.3
    end
    local rows = items.shape(item)
    local x, y = require("creatures").hand(game, self, math.atan2(dy, dx),
        { w = #rows[1], h = #rows })
    if not x then
        return nil
    end
    local t = items.throws[throw_kind(item)]
    return x, y, dx * t.speed, (dy - t.lift) * t.speed
end

-- Throws `item` from the character `self` toward `angle`: made at the throw's start and
-- given its speed. Returns its id, or 0.
function items.throw(game, item, self, angle)
    local x, y, vx, vy = items.throw_start(game, item, self, angle)
    if not x then
        return 0
    end
    local id = items.spawn(game, item, x, y + #items.shape(item) / 2)
    if id ~= 0 then
        local b = world.body(id)
        world.push_body(id, vx * b.mass, vy * b.mass)
        if item.class == "potion" then
            item.by = self -- who threw it: a creature it hits holds a grudge (design 0018, D9)
        end
    end
    return id
end

-- How a piece lies (design 0055), flat, so it settles where it falls: a blade on a
-- wooden grip, an axe's head on its haft, a folded coat or cloak; `i` and `m` are its
-- material.
items.gear_shapes = {
    dagger = { "wii" },
    sword = { "wiiii" },
    axe = { "wwwi", "wwwi" },
    leather = { "mmm", "mmm" },
    mail = { "mmm", "mmm" },
    cloak = { "mmmm", "mmmm" },
}

-- One of `kinds`, by `r`: each as likely as the next, or, at `level`, weighted by its
-- price to the power of a fifth of the level, so the costlier are likelier deeper
-- (design 0054, D5). Draws one number from `r` either way.
local function pick_kind(r, class, kinds, level)
    if not level or level <= 0 then
        return r:pick(kinds).name
    end
    local total, weights = 0, {}
    for i, k in ipairs(kinds) do
        weights[i] = (items.prices[class][k.name] or 1) ^ (level / 5)
        total = total + weights[i]
    end
    local at = r:next() * total
    for i, k in ipairs(kinds) do
        at = at - weights[i]
        if at < 0 then
            return k.name
        end
    end
    return kinds[#kinds].name
end

-- A new item, by a draw from 0 to 1: almost half a potion, a fifth a scroll, an eighth a
-- torch (design 0020), and a fifth gear (design 0055, D9); its kind by `r`, weighted by
-- `level` if given.
function items.draw(r, draw, level)
    if draw < 0.48 then
        return { class = "potion", kind = pick_kind(r, "potion", potions.kinds, level) }
    elseif draw < 0.68 then
        return { class = "scroll", kind = pick_kind(r, "scroll", scrolls.kinds, level) }
    elseif draw < 0.8 then
        return { class = "torch", kind = "torch", labelled = true }
    end
    return gear.draw(r, level)
end

-- What lies at a floor's marks (D6), by the floor's own random numbers, so the same seed
-- and depth hold the same items.
function items.place(game, marks, seed, depth, level)
    local r = random.new(seed, depth + 0x30000)
    for _, m in ipairs(marks) do
        items.spawn(game, items.draw(r, r:next(), level), m.x, m.y)
    end
end

-- The item body nearest the character, within reach: its id and item, or nil.
function items.nearest(game, self)
    local me = world.character(self)
    local best, best_d
    for _, id in ipairs(world.bodies_in(math.floor(me.x), math.floor(me.y), items.reach)) do
        if game.bottles[id] or game.scrolls[id] or game.amulets[id] or game.coins[id]
            or game.torches[id] or (game.gear and game.gear[id]) then
            local b = world.body(id)
            local d = (b.x - me.x) ^ 2 + (b.y - me.y) ^ 2
            if not best_d or d < best_d then
                best, best_d = id, d
            end
        end
    end
    if best then
        return best, game.bottles[best] or game.scrolls[best] or game.amulets[best] or game.coins[best]
            or game.torches[best] or game.gear[best]
    end
    return nil
end

-- Picks up the item nearest the character into the first free slot (D2). Returns a
-- message.
function items.pick_up(game, self)
    local id, item = items.nearest(game, self)
    if not id then
        return "There is nothing here to pick up."
    end
    if item.class == "gold" then
        game.coins[id] = nil
        world.remove_body(id)
        game.gold = game.gold + item.amount
        return "You pick up " .. item.amount .. " gold."
    end
    for slot = 1, items.slots do
        if not game.pack[slot] then
            game.bottles[id], game.scrolls[id], game.amulets[id], game.torches[id] = nil, nil, nil, nil
            game.gear[id] = nil
            world.remove_body(id)
            item.cells, item.by = nil, nil
            game.pack[slot] = item
            local name = "You pick up " .. items.name(game, item) .. " (" .. slot .. ")."
            if item.owner then
                return name .. " For you, " .. item.price .. " gold."
            end
            return name
        end
    end
    return "Your pack is full."
end

-- Bodies that are gone, burnt away or dissolved, leave the lists; a bottle that lost
-- cells, cut by a sword, breaks. Returns the items of the bottles that broke, with where.
function items.tidy(game)
    local broke = {}
    for _, lying in ipairs({ game.scrolls, game.amulets, game.coins, game.torches, game.gear or {} }) do
        for id in pairs(lying) do
            if not world.body(id) then
                lying[id] = nil
            end
        end
    end
    local ids = {}
    for id in pairs(game.bottles) do
        ids[#ids + 1] = id
    end
    table.sort(ids)
    for _, id in ipairs(ids) do
        local b = world.body(id)
        if not b then
            game.bottles[id] = nil
        elseif b.cells < game.bottles[id].cells then
            broke[#broke + 1] = { item = potions.break_bottle(game.bottles, id, b.x, b.y), x = b.x, y = b.y }
        end
    end
    return broke
end

return items
