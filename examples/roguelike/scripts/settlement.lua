-- Settlements (design 0050): a place of its own, a street in daylight with a guild hall,
-- a shop and houses along it (D1), made from the world's seed and the settlement's
-- number. Its summary, in the world's index, says who lives there and how it fares (D3);
-- on entering, its people are made to agree with it (D8).

local random = require("random")
local creatures = require("creatures")
local items = require("items")
local map = require("map")

local settlement = {}

settlement.chunks_x, settlement.chunks_y = 10, 4 -- 640 x 256 cells (D1)
settlement.ground = 224 -- the street's top
settlement.edge = 12 -- the road out: this near either end, the player leaves to the map
settlement.door = 24 -- a doorway's height, in cells

local givens = { "Ada", "Bram", "Cora", "Dag", "Edda", "Finn", "Greta", "Hob", "Ines", "Jory",
                 "Kett", "Lina", "Mabe", "Ned", "Odo", "Pia", "Quill", "Rolf", "Sela", "Tam",
                 "Una", "Vin", "Wren" }
settlement.givens = givens -- for the adventurers' names too (design 0051, D1)
local trades = { "miller", "smith", "baker", "weaver", "cooper", "farmer", "shepherd", "potter",
                 "tanner", "brewer", "carter", "fisher" }

-- The settlement's summary when the world is made (D3): its people, named, each with a
-- house; its stores and safety; no troubles or news yet. `near`, the dungeons within
-- reach and the days to each, and `neighbours`, the settlements within a day, from the
-- map's travel.
function settlement.summary(seed, p)
    local r = random.new(seed, 0x41000 + p.number)
    local s = { name = p.name, number = p.number, people = r:int(6, 10), stores = 5, safety = 8,
                stocked = 5, named = {}, troubles = {}, news = {}, told = {}, jobs = {} }
    s.houses = math.max(2, math.min(4, math.ceil((s.people - 2) / 2)))
    local used = {}
    for i = 1, s.people - 2 do
        local name
        repeat
            name = r:pick(givens) .. " the " .. r:pick(trades)
        until not used[name]
        used[name] = true
        s.named[#s.named + 1] = { name = name, home = (i - 1) % s.houses + 1, alive = true }
    end
    return s
end

-- The summaries of a world's settlements and dungeons, added to its index if it has none
-- (a world made before design 0050 gets them when it is opened).
function settlement.summaries(w)
    local index = w.index
    if index.settlements then
        return
    end
    index.settlements, index.dungeons, index.jobs, index.next_job = {}, {}, {}, 1
    local towns, dungeons = {}, {}
    for _, p in ipairs(w.map.places) do
        if p.kind == "settlement" then
            towns[#towns + 1] = p
            index.settlements[p.number] = settlement.summary(index.seed, p)
        elseif p.kind == "dungeon" then -- not a temple (design 0052)
            dungeons[#dungeons + 1] = p
            index.dungeons[p.number] = { threat = 2, slain = 0 }
        end
    end
    for _, p in ipairs(towns) do
        local s = index.settlements[p.number]
        local cost = map.travel(w.map, p.x, p.y)
        s.near, s.neighbours, s.tells = {}, {}, {}
        for _, d in ipairs(dungeons) do
            local days = (cost[map.index(d.x, d.y)] or math.huge) / (24 * 60)
            if days <= 2 then
                s.near[#s.near + 1] = { dungeon = d.number, days = days }
            end
        end
        for _, o in ipairs(towns) do
            local minutes = o ~= p and cost[map.index(o.x, o.y)] or math.huge
            if minutes <= 2 * 24 * 60 then -- they trade (D5)
                s.neighbours[#s.neighbours + 1] = o.number
            end
            if minutes <= 24 * 60 then -- the news reaches them (D10)
                s.tells[#s.tells + 1] = o.number
            end
        end
    end
end

-- The necromancer's tower's entry in the world's index (design 0072, D5), added if it has
-- none (a world made before design 0072 gets it when it is opened), or nil where the map
-- has no tower: its tile; the tiles its blight can take, within its reach, in the order
-- the day's step looks at them; each settlement's tile, by its number; and, as the days
-- go, the tiles blighted, by the day each was, when the grace ended (`woke`), and when
-- the necromancer was slain.
function settlement.tower(w)
    local index, t = w.index, w.map
    if index.tower then
        return index.tower
    end
    local p
    for _, q in ipairs(t.places) do
        if q.kind == "tower" then
            p = q
        end
    end
    if not p then
        return nil
    end
    local tiles, towns = {}, {}
    for y = math.max(0, p.y - map.blight_reach), math.min(t.height - 1, p.y + map.blight_reach) do
        for x = math.max(0, p.x - map.blight_reach), math.min(t.width - 1, p.x + map.blight_reach) do
            if math.abs(x - p.x) + math.abs(y - p.y) <= map.blight_reach and map.blights(t, x, y) then
                tiles[#tiles + 1] = map.index(x, y)
            end
        end
    end
    for _, q in ipairs(t.places) do
        if q.kind == "settlement" then
            towns[q.number] = map.index(q.x, q.y)
        end
    end
    index.tower = { tile = map.index(p.x, p.y), tiles = tiles, towns = towns, blight = {} }
    return index.tower
end

-- A building: a back wall of wood, a roof, and a wall at each end with a doorway under it
-- where `doors` says. Returns its left and right, in cells.
local function building(x0, width, height, doors)
    local g = settlement.ground
    local x1 = x0 + width - 1
    local y0 = g - height
    world.paint_back(x0, y0, x1, g - 1, "wood")
    world.fill_rect(x0 - 2, y0 - 4, x1 + 2, y0 - 1, "wood")
    local door_top = g - settlement.door - 1
    world.fill_rect(x0, y0, x0 + 2, doors.left and door_top or g - 1, "wood")
    world.fill_rect(x1 - 2, y0, x1, doors.right and door_top or g - 1, "wood")
    world.add_light({ x = (x0 + x1) / 2, y = y0 + 8, colour = { r = 1, g = 0.85, b = 0.6 },
                      radius = 70 })
    return x0, x1
end

-- The sky and far mountains behind the street: the sandbox showcase's pictures, which
-- tools/make_backdrops.py made. They are lit by the ambient light alone, so their tints
-- make up for the daylight's 0.6. Every other place sets none.
function settlement.backdrops()
    local g = settlement.ground
    local top = { x0 = 0, y0 = 0, x1 = world.width() - 1, y1 = g - 1 }
    world.set_backdrops({
        { image = "backdrops/sky.png", scroll = { x = 0, y = 1 }, at = { y = g - 176 },
          texel = 4, area = top, tint = { r = 1.6, g = 1.6, b = 1.6 } },
        { image = "backdrops/mountains.png", scroll = { x = 0.3, y = 1 }, at = { y = g - 48 },
          texel = 2, area = top, tint = { r = 1.5, g = 1.5, b = 1.5 } },
    })
end

-- Makes the settlement in the cleared world (D1): its ground, its buildings in an order
-- from its own random, and returns what the game keeps of it as `game.floor`: the shop
-- (as design 0018's floors have one), the guild hall, the houses and where the player
-- starts.
function settlement.make(seed, number, s)
    world.clear(settlement.chunks_x, settlement.chunks_y)
    local w, h, g = world.width(), world.height(), settlement.ground
    local r = random.new(seed, 0x42000 + number)
    world.fill_rect(0, g, w - 1, h - 1, "stone")
    world.fill_rect(0, 0, 3, h - 1, "stone")
    world.fill_rect(w - 4, 0, w - 1, h - 1, "stone")

    local order = { "guild", "shop" }
    for i = 1, s.houses do
        order[#order + 1] = "house " .. i
    end
    for i = #order, 2, -1 do
        local j = r:int(1, i)
        order[i], order[j] = order[j], order[i]
    end
    local info = { settlement = number, fountains = {}, items = {}, monsters = {}, houses = {} }
    local x = 40 + r:int(0, 16)
    for _, what in ipairs(order) do
        if what == "guild" then
            local x0, x1 = building(x, 100, 44, { left = true, right = true })
            info.guild = { x0 = x0, x1 = x1, post = { x = x0 + 70, y = g } }
            info.start = { x = x0 + 24, y = g }
            x = x1 + 1
        elseif what == "shop" then
            local x0, x1 = building(x, 84, 38, { left = true })
            info.shop = { x0 = x0 + 3, x1 = x1 - 3, y0 = g - 38, y1 = g - 1,
                          door = { x = x0 + 1 }, post = { x = x1 - 12, y = g }, goods = {} }
            for i = 0, 3 do
                info.shop.goods[#info.shop.goods + 1] = { x = x0 + 14 + i * 12, y = g }
            end
            x = x1 + 1
        else
            local x0, x1 = building(x, 56, 36, { left = true, right = true })
            info.houses[#info.houses + 1] = { x = (x0 + x1) / 2, y = g }
            x = x1 + 1
        end
        x = x + r:int(14, 30)
    end
    world.set_ambient({ r = 0.6, g = 0.6, b = 0.6 }) -- daylight, as the first level's
    return info
end

-- The shop's wares (design 0018, D7), on its empty marks: what the shopkeeper sells.
local function stock(game, info, seed, number, round)
    local shop = info.shop
    local g = random.new(seed, 0x43000 + number * 64 + round)
    local taken = {}
    for _, list in ipairs({ game.bottles, game.scrolls, game.torches, game.gear or {} }) do
        for id, item in pairs(list) do
            local b = world.body(id)
            if item.owner == shop.keeper and b then
                for i, m in ipairs(shop.goods) do
                    if math.abs(b.x - m.x) < 6 then
                        taken[i] = true
                    end
                end
            end
        end
    end
    for i, m in ipairs(shop.goods) do
        if not taken[i] then
            local item = items.draw(g, g:next())
            item.owner, item.price, item.shop = shop.keeper, items.price(item), game.at
            items.spawn(game, item, m.x, m.y)
        end
    end
end

-- A named villager at their house's door.
local function spawn_villager(game, info, number, person)
    local house = info.houses[(person.home - 1) % #info.houses + 1]
    return creatures.spawn(game, "villager", house.x, house.y,
        { named = person.name, settlement = number })
end

-- The settlement's people the first time it is made (D9): the guildmaster, the
-- shopkeeper and its wares, and the villagers who are at home.
function settlement.populate(game, info, s, seed, number)
    creatures.spawn(game, "guildmaster", info.guild.post.x, info.guild.post.y,
        { settlement = number })
    info.shop.keeper = creatures.spawn(game, "shopkeeper", info.shop.post.x, info.shop.post.y,
        { damages = 0 })
    stock(game, info, seed, number, 0)
    for _, person in ipairs(s.named) do
        if person.alive and not person.lost then
            spawn_villager(game, info, number, person)
        end
    end
end

-- Makes the settlement agree with its summary (D8): a villager who died or was lost
-- since is gone, one at home who isn't here is at their door, and the shop is stocked
-- again if the stores rose since it was last.
function settlement.agree(game, info, s, seed, number)
    local here = {}
    for id, c in pairs(game.creatures) do
        if c.named and c.settlement == number and c.leader ~= "player" then
            local person
            for _, p in ipairs(s.named) do
                if p.name == c.named then
                    person = p
                end
            end
            if not person or not person.alive or person.lost then
                creatures.forget(game, id)
                world.remove_body(id)
            else
                here[c.named] = true
            end
        end
    end
    for _, person in ipairs(s.named) do
        if person.alive and not person.lost and not here[person.name] then
            spawn_villager(game, info, number, person)
        end
    end
    if s.stores > (s.stocked or 0) and info.shop.keeper and game.creatures[info.shop.keeper] then
        stock(game, info, seed, number, s.stores * 16 + (s.restocked or 0))
        s.restocked = (s.restocked or 0) + 1
    end
    s.stocked = s.stores
end

return settlement
