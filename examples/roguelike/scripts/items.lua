-- Items (design 0012): potions and scrolls, which lie on the floors as bodies, are
-- carried in a pack of nine, and are unknown until what they do is seen. The amulet
-- (design 0016, D5) is an item too, always known.
--
-- An item is plain data, to keep (design 0010): { class = "potion", kind = "oil" },
-- with `labelled = true` for one whose label names it, as the first level's potions do
-- (D7): it is known itself, but tells nothing of other items of its kind.

local random = require("random")
local potions = require("potions")
local scrolls = require("scrolls")
local amulet = require("amulet")

local items = {}

items.slots = 9
items.reach = 14 -- how near an item must be to pick up, in cells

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
    return game.known[item.class .. ":" .. item.kind] == true
end

-- The item's kind becomes known (D4). True if it wasn't.
function items.learn(game, item)
    if item.labelled or items.known(game, item) then
        return false
    end
    game.known[item.class .. ":" .. item.kind] = true
    return true
end

-- The name to show: "a potion of oil", or "a murky potion" while it is unknown.
function items.name(game, item)
    if item.class == "amulet" then
        return "the amulet"
    end
    local known = item.labelled or items.known(game, item)
    if item.class == "potion" then
        return known and ("a potion of " .. item.kind) or ("a " .. game.appearances.potion[item.kind] .. " potion")
    end
    return known and ("a scroll of " .. item.kind)
        or ("a scroll labelled " .. game.appearances.scroll[item.kind])
end

-- The item's body, lying with its foot's middle at (x, y). Returns its id, or 0.
function items.spawn(game, item, x, y)
    if item.class == "potion" then
        return potions.spawn(game.bottles, item, x, y)
    elseif item.class == "amulet" then
        return amulet.spawn(game.amulets, item, x, y)
    end
    return scrolls.spawn(game.scrolls, item, x, y)
end

-- What lies at a floor's marks (D6): seven in ten a potion, three a scroll, by the
-- floor's own random numbers, so the same seed and depth hold the same items.
function items.place(game, marks, seed, depth)
    local r = random.new(seed, depth + 0x30000)
    for _, m in ipairs(marks) do
        local item
        if r:next() < 0.7 then
            item = { class = "potion", kind = r:pick(potions.kinds).name }
        else
            item = { class = "scroll", kind = r:pick(scrolls.kinds).name }
        end
        items.spawn(game, item, m.x, m.y)
    end
end

-- The item body nearest the character, within reach: its id and item, or nil.
function items.nearest(game, self)
    local me = world.character(self)
    local best, best_d
    for _, id in ipairs(world.bodies_in(math.floor(me.x), math.floor(me.y), items.reach)) do
        if game.bottles[id] or game.scrolls[id] or game.amulets[id] then
            local b = world.body(id)
            local d = (b.x - me.x) ^ 2 + (b.y - me.y) ^ 2
            if not best_d or d < best_d then
                best, best_d = id, d
            end
        end
    end
    if best then
        return best, game.bottles[best] or game.scrolls[best] or game.amulets[best]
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
    for slot = 1, items.slots do
        if not game.pack[slot] then
            game.bottles[id], game.scrolls[id], game.amulets[id] = nil, nil, nil
            world.remove_body(id)
            item.cells = nil
            game.pack[slot] = item
            return "You pick up " .. items.name(game, item) .. " (" .. slot .. ")."
        end
    end
    return "Your pack is full."
end

-- Bodies that are gone, burnt away or dissolved, leave the lists; a bottle that lost
-- cells, cut by a sword, breaks. Returns the items of the bottles that broke, with where.
function items.tidy(game)
    local broke = {}
    for _, lying in ipairs({ game.scrolls, game.amulets }) do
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
