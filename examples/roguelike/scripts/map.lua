-- The world map (design 0049): 128 x 64 tiles, made from the world's seed by noise and
-- rules (D3), and drawn as a world of its own, 4 x 4 cells a tile (D1, D2).
--
-- A map is plain data, written once when the world is made (D4):
--   { width, height, land = { row, ... }, road = { row, ... }, places = { place, ... } }
-- Each row is a string, a character a tile: land by `map.kinds`' codes, road "#" or " ".
-- A place is { kind = "dungeon", "settlement", "temple", "city" or "tower", x, y, name,
-- number, ... }; a
-- settlement also has its `land` and the `line` of what it gives (design 0050).

local random = require("random")
local noise = require("noise")

local map = {}

map.width, map.height, map.scale = 128, 64, 4
map.chunks_x, map.chunks_y = map.width * map.scale / 64, map.height * map.scale / 64

-- The kinds of land: a code for the map's rows, the material drawn, and the minutes a
-- step onto it takes (D6), or none where it can't be crossed on foot.
map.kinds = {
    ["~"] = { name = "water", material = "map water" },
    ["."] = { name = "sand", material = "map sand", minutes = 60 },
    ['"'] = { name = "grass", material = "map grass", minutes = 60 },
    ["f"] = { name = "forest", material = "map forest", minutes = 120 },
    ["j"] = { name = "jungle", material = "map jungle", minutes = 180 },
    ["m"] = { name = "marsh", material = "map marsh", minutes = 180 },
    ["h"] = { name = "hills", material = "map hills", minutes = 120 },
    ["M"] = { name = "mountain", material = "map mountain" },
    ["*"] = { name = "snow", material = "map snow", minutes = 180 },
}

-- What each kind of settlement gives the adventurer who starts there (design 0049, D5):
-- the camps of design 0049 are settlements (design 0050, D2), and keep their gifts.
map.camps = {
    grass = { name = "a meadow village", line = "open country: more gold", gold = 80 },
    forest = { name = "a forest village", line = "woodcutters' torches: two more torches",
               torches = 2 },
    sand = { name = "a desert village", line = "an oasis: two more potions of water",
             potions = { "water", "water" } },
    hills = { name = "a hill village", line = "close to a dungeon, but less gold", gold = 20 },
    jungle = { name = "a jungle village", line = "hunters' stores: a potion of acid, less gold",
               potions = { "acid" }, gold = 30 },
    marsh = { name = "a marsh village", line = "fen-folk's oil: two more potions of oil",
              potions = { "oil", "oil" } },
    snow = { name = "a snow village", line = "hardy folk: no more than the others, and cold",
             gold = 50 },
}

map.dungeons = 3 -- design 0049, D10

local function index(x, y)
    return y * map.width + x + 1
end

function map.land(t, x, y)
    if x < 0 or y < 0 or x >= t.width or y >= t.height then
        return "~"
    end
    return t.land[y + 1]:sub(x + 1, x + 1)
end

function map.road(t, x, y)
    return t.road[y + 1]:sub(x + 1, x + 1) == "#"
end

-- The minutes a step onto (x, y) takes, or nil where it can't be stepped on: half on a
-- road (D6).
function map.minutes(t, x, y)
    local m = map.kinds[map.land(t, x, y)].minutes
    if m and map.road(t, x, y) then
        return m / 2
    end
    return m
end

-- The place on a tile, if any.
function map.place_at(t, x, y)
    for _, p in ipairs(t.places) do
        if p.x == x and p.y == y then
            return p
        end
    end
end

-- The land's kind from height and wetness, from 0 to 1 each: in the manner of
-- Whittaker's diagram, as Red Blob's article draws it, with thresholds for this map.
local function kind_of(e, m)
    if e < 0.36 then
        return "~"
    elseif e < 0.38 then
        return "."
    elseif e > 0.9 then
        return "*"
    elseif e > 0.8 then
        return "M"
    elseif e > 0.7 then
        return "h"
    elseif m < 0.22 then
        return "."
    elseif m < 0.5 then
        return '"'
    elseif m < 0.6 then
        return "f"
    elseif e < 0.46 then
        return "m"
    else
        return "j"
    end
end

-- The land, from two noise fields: height lowered toward the edges, so the world is an
-- island, and wetness.
local function make_land(seed)
    local height, wet = noise.new(seed, 1), noise.new(seed, 2)
    local rows = {}
    for y = 0, map.height - 1 do
        local row = {}
        for x = 0, map.width - 1 do
            local nx, ny = 2 * x / (map.width - 1) - 1, 2 * y / (map.height - 1) - 1
            -- Octaves bunch round a half: spread them out, then lower toward the edge.
            local e = (height:octaves(x / 16, y / 16, 4) - 0.5) * 2.4 + 0.5
            e = math.max(0, math.min(1, e))
            local d = 1 - (1 - nx * nx) * (1 - ny * ny) -- 0 in the middle, 1 at the edge
            e = e * (1 - d * d)
            local m = (wet:octaves(x / 12 + 100, y / 12 + 100, 3) - 0.5) * 2.4 + 0.5
            row[#row + 1] = kind_of(e, m)
        end
        rows[#rows + 1] = table.concat(row)
    end
    return rows
end

-- A small heap of { cost, i }, for the cheapest paths.
local function push(heap, cost, i)
    heap[#heap + 1] = { cost, i }
    local n = #heap
    while n > 1 do
        local p = math.floor(n / 2)
        if heap[p][1] <= heap[n][1] then
            break
        end
        heap[p], heap[n] = heap[n], heap[p]
        n = p
    end
end

local function pop(heap)
    local top, last = heap[1], heap[#heap]
    heap[#heap] = nil
    if #heap > 0 then
        heap[1] = last
        local n = 1
        while true do
            local l, r, s = 2 * n, 2 * n + 1, n
            if heap[l] and heap[l][1] < heap[s][1] then
                s = l
            end
            if heap[r] and heap[r][1] < heap[s][1] then
                s = r
            end
            if s == n then
                break
            end
            heap[s], heap[n] = heap[n], heap[s]
            n = s
        end
    end
    return top
end

-- The cheapest way to each tile from the nearest of `from`, over the land's minutes:
-- each tile's cost and the tile it is reached from.
local function cheapest(t, from)
    local cost, back, heap = {}, {}, {}
    for _, p in ipairs(from) do
        cost[index(p.x, p.y)] = 0
        push(heap, 0, index(p.x, p.y))
    end
    while #heap > 0 do
        local c, i = unpack(pop(heap))
        if c <= cost[i] then
            local x, y = (i - 1) % map.width, math.floor((i - 1) / map.width)
            for _, d in ipairs({ { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } }) do
                local nx, ny = x + d[1], y + d[2]
                local m = map.kinds[map.land(t, nx, ny)].minutes
                if m then
                    local j = index(nx, ny)
                    if not cost[j] or c + m < cost[j] then
                        cost[j], back[j] = c + m, i
                        push(heap, c + m, j)
                    end
                end
            end
        end
    end
    return cost, back
end

local function far_from(places, x, y, distance)
    for _, p in ipairs(places) do
        if math.abs(p.x - x) + math.abs(p.y - y) < distance then
            return false
        end
    end
    return true
end

-- Tiles of these kinds, in a random order.
local function tiles_of(t, r, kinds)
    local out = {}
    for y = 1, map.height - 2 do
        for x = 1, map.width - 2 do
            if kinds[map.land(t, x, y)] then
                out[#out + 1] = { x = x, y = y }
            end
        end
    end
    for i = #out, 2, -1 do
        local j = r:int(1, i)
        out[i], out[j] = out[j], out[i]
    end
    return out
end

local syllables = { "am", "ber", "cal", "dor", "el", "fen", "gar", "hal", "ith", "kor", "lun",
                    "mar", "nor", "or", "pel", "quen", "ros", "sil", "tor", "ul", "ven", "wyr" }
local lands = { "Reach", "Marches", "Vale", "Expanse", "Wilds", "Dominion", "Barrens", "Holds" }

local firsts = { "Ash", "Bram", "Cole", "Dun", "Elm", "Fair", "Glen", "Hart", "Ivy", "Kirk",
                 "Lark", "Moss", "Nor", "Oak", "Pen", "Rush", "Stone", "Thorn", "Wil", "Yew" }
local endings = { "ford", "holm", "by", "wick", "stead", "ton", "mere", "dale" }

-- A settlement's name, from the world's seed and its number (design 0050, D2): by a
-- random of its own, so the map's other draws are as design 0049 made them.
function map.settlement_name(seed, number)
    local r = random.new(seed, 0x30100 + number)
    return r:pick(firsts) .. r:pick(endings)
end

-- The temple (design 0052, D2): one a world, on snow or hills beside a mountain, at least
-- 24 tiles from each dungeon, on a tile the settlements can reach on foot; by a random of
-- its own, so the map's other draws are as they were. None, if no tile fits. On hills it
-- stands on a volcano, as the fire temple (design 0081, D1): its `setting`.
map.temple_name = "the mountain temple"
map.fire_temple_name = "the fire temple"
local function place_temple(t)
    local dungeons, settlements = {}, {}
    for _, p in ipairs(t.places) do
        if p.kind == "temple" then
            return
        elseif p.kind == "dungeon" then
            dungeons[#dungeons + 1] = p
        elseif p.kind == "settlement" then -- and not the city, placed after it
            settlements[#settlements + 1] = p
        end
    end
    local cost = cheapest(t, settlements)
    local r = random.new(t.seed, 0x52001)
    for _, at in ipairs(tiles_of(t, r, { ["*"] = true, h = true })) do
        local x, y = at.x, at.y
        local mountain = map.land(t, x - 1, y) == "M" or map.land(t, x + 1, y) == "M"
            or map.land(t, x, y - 1) == "M" or map.land(t, x, y + 1) == "M"
        if mountain and cost[index(x, y)] and not map.place_at(t, x, y)
            and far_from(dungeons, x, y, 24) then
            local volcano = map.land(t, x, y) == "h"
            t.places[#t.places + 1] = { kind = "temple", x = x, y = y, number = 1,
                                        name = volcano and map.fire_temple_name or map.temple_name,
                                        setting = volcano and "volcano" or "mountain" }
            return
        end
    end
end

-- The lost city (design 0071, D1): one a world, on a jungle tile at least 24 tiles from
-- each dungeon, that the settlements can reach on foot; by a random of its own, so the
-- map's other draws are as they were. None, if no tile fits.
map.city_name = "the lost city"
local function place_city(t)
    local dungeons, settlements = {}, {}
    for _, p in ipairs(t.places) do
        if p.kind == "city" then
            return
        elseif p.kind == "dungeon" then
            dungeons[#dungeons + 1] = p
        elseif p.kind == "settlement" then
            settlements[#settlements + 1] = p
        end
    end
    local cost = cheapest(t, settlements)
    local r = random.new(t.seed, 0x71001)
    for _, at in ipairs(tiles_of(t, r, { j = true })) do
        local x, y = at.x, at.y
        if cost[index(x, y)] and not map.place_at(t, x, y) and far_from(dungeons, x, y, 24) then
            t.places[#t.places + 1] = { kind = "city", x = x, y = y, number = 1,
                                        name = map.city_name }
            return
        end
    end
end

-- The necromancer's tower (design 0072, D1): one a world, on a marsh or forest tile 8 to
-- 16 tiles from the nearest settlement, at least 24 from each dungeon, the temple and the
-- city, that the settlements can reach on foot; a tile from which the blight can reach a
-- settlement over land, within its reach (map.blight_reach), is taken first. By a random
-- of its own, so the map's other draws are as they were. None, if no tile fits.
map.tower_name = "the necromancer's tower"
map.blight_reach = 16 -- tiles from the tower, by steps across and down (design 0072, D5)

-- Whether the blight spreads over the land at (x, y): not water or mountain.
function map.blights(t, x, y)
    local land = map.land(t, x, y)
    return land ~= "~" and land ~= "M"
end

-- Whether land the blight spreads over joins (x, y) to one of `towns` within the reach.
local function blight_reaches(t, x, y, towns)
    local town = {}
    for _, p in ipairs(towns) do
        town[index(p.x, p.y)] = true
    end
    local seen, todo = { [index(x, y)] = true }, { { x = x, y = y } }
    while #todo > 0 do
        local q = table.remove(todo)
        for _, d in ipairs({ { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } }) do
            local nx, ny = q.x + d[1], q.y + d[2]
            local i = index(nx, ny)
            if nx >= 0 and ny >= 0 and nx < t.width and ny < t.height and not seen[i]
                and math.abs(nx - x) + math.abs(ny - y) <= map.blight_reach and map.blights(t, nx, ny) then
                if town[i] then
                    return true
                end
                seen[i] = true
                todo[#todo + 1] = { x = nx, y = ny }
            end
        end
    end
    return false
end

local function place_tower(t)
    local far, settlements = {}, {}
    for _, p in ipairs(t.places) do
        if p.kind == "tower" then
            return
        elseif p.kind == "settlement" then
            settlements[#settlements + 1] = p
        else -- the dungeons, the temple and the city
            far[#far + 1] = p
        end
    end
    local cost = cheapest(t, settlements)
    local r = random.mixed(t.seed, 0x72001)
    local first
    for _, at in ipairs(tiles_of(t, r, { m = true, f = true })) do
        local x, y = at.x, at.y
        local nearest = math.huge
        for _, s in ipairs(settlements) do
            nearest = math.min(nearest, math.abs(s.x - x) + math.abs(s.y - y))
        end
        if cost[index(x, y)] and not map.place_at(t, x, y) and far_from(far, x, y, 24)
            and nearest >= 8 and nearest <= 16 then
            if blight_reaches(t, x, y, settlements) then
                first = at
                break
            end
            first = first or at
        end
    end
    if first then
        t.places[#t.places + 1] = { kind = "tower", x = first.x, y = first.y, number = 1,
                                    name = map.tower_name }
    end
end

-- The camps of a map made before design 0050 become settlements, in place: numbered in
-- the order they were placed, and named. A map made before design 0052 gets its temple,
-- one made before design 0071 its city, and one made before design 0072 its tower. A
-- temple placed before design 0081 stays on the mountain, wherever it stands.
function map.settle(t)
    local n = 0
    for _, p in ipairs(t.places) do
        if p.kind == "temple" and not p.setting then
            p.setting = "mountain"
        end
        if p.kind == "camp" or p.kind == "settlement" then
            n = n + 1
            p.kind, p.number = "settlement", n
            p.name = map.settlement_name(t.seed, n)
        end
    end
    place_temple(t)
    place_city(t)
    place_tower(t)
end

-- A name for the world, from its seed (D9): letters and spaces, so it names a folder.
function map.name(seed)
    local r = random.new(seed, 0x30000)
    local word = r:pick(syllables) .. r:pick(syllables)
    if r:next() < 0.4 then
        word = word .. r:pick(syllables)
    end
    return "The " .. word:sub(1, 1):upper() .. word:sub(2) .. " " .. r:pick(lands)
end

-- Places and roads on the land, by rules; nil if they can't all be placed, or a camp
-- can't reach a dungeon.
local function place(t, seed)
    local r = random.new(seed, 0x30001)
    local places = {}
    for _, at in ipairs(tiles_of(t, r, { h = true })) do
        if #places == map.dungeons then
            break
        end
        if far_from(places, at.x, at.y, 24) then
            places[#places + 1] = { kind = "dungeon", x = at.x, y = at.y,
                                    number = #places + 1, name = "dungeon " .. (#places + 1) }
        end
    end
    if #places < map.dungeons then
        return nil
    end
    local dungeons = { unpack(places) }
    local cost, back = cheapest(t, dungeons)
    -- Camps on open land, one of each kind first, each a few days from a dungeon.
    local taken = {}
    for _, at in ipairs(tiles_of(t, r, { ["."] = true, ['"'] = true, f = true, j = true,
                                          m = true, h = true, ["*"] = true })) do
        local kind = map.kinds[map.land(t, at.x, at.y)].name
        local c = cost[index(at.x, at.y)]
        local near = kind == "hills" and 6 or 10
        if not taken[kind] and c and c <= 60 * 24 * 3 and far_from(places, at.x, at.y, near) then
            taken[kind] = true
            local camp = map.camps[kind]
            places[#places + 1] = { kind = "camp", x = at.x, y = at.y, land = kind, line = camp.line }
        end
        if #places == map.dungeons + 5 then
            break
        end
    end
    if #places < map.dungeons + 3 then
        return nil
    end
    -- Roads: from each settlement, the cheapest way to its nearest dungeon.
    local road = {}
    for _, p in ipairs(places) do
        if p.kind ~= "dungeon" then
            local i = index(p.x, p.y)
            while i do
                road[i] = true
                i = back[i]
            end
        end
    end
    local rows = {}
    for y = 0, map.height - 1 do
        local row = {}
        for x = 0, map.width - 1 do
            row[#row + 1] = road[index(x, y)] and "#" or " "
        end
        rows[#rows + 1] = table.concat(row)
    end
    return places, rows
end

-- A map for the seed. One that fails its rules tries the next seed drawn from it, so a
-- world is always playable.
function map.make(seed)
    local s = seed
    for _ = 1, 50 do
        local t = { width = map.width, height = map.height, land = make_land(s) }
        local places, road = place(t, s)
        if places then
            t.places, t.road, t.seed = places, road, s
            map.settle(t)
            return t
        end
        s = s + 7919
    end
    error("no playable map from the seed " .. seed)
end

-- The map's world: the cells of each tile, its road and its place (D1). `blighted`, that
-- the necromancer's blight has the tile (design 0072, D5): drawn in place of its land.
function map.draw_tile(t, x, y, party, blighted)
    local x0, y0, s = x * map.scale, y * map.scale, map.scale
    local p = map.place_at(t, x, y)
    local material = p and ((p.kind == "dungeon" and "map dungeon")
        or (p.kind == "temple" and "map temple") or (p.kind == "city" and "map city")
        or (p.kind == "tower" and "map tower") or "map camp")
        or (blighted and "map blight") or map.kinds[map.land(t, x, y)].material
    world.fill_rect(x0, y0, x0 + s - 1, y0 + s - 1, material)
    if not p and map.road(t, x, y) then
        world.fill_rect(x0 + 1, y0 + 1, x0 + 2, y0 + 2, "map road")
    end
    if party then
        world.fill_rect(x0 + 1, y0 + 1, x0 + 2, y0 + 2, "map party")
    end
end

function map.draw(t)
    world.clear(map.chunks_x, map.chunks_y)
    for y = 0, t.height - 1 do
        for x = 0, t.width - 1 do
            map.draw_tile(t, x, y)
        end
    end
end

-- A tile's middle, in cells.
-- The minutes of the cheapest way from (x, y) to each tile, by tile index.
function map.travel(t, x, y)
    return (cheapest(t, { { x = x, y = y } }))
end

-- A tile's index in map.travel's answer.
function map.index(x, y)
    return index(x, y)
end

function map.cell(x, y)
    return x * map.scale + map.scale / 2, y * map.scale + map.scale / 2
end

return map
