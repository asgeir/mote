-- The mountaintop temple (design 0052): a place taller than it is wide, climbed from the
-- mountain's snowy flank at its foot, through the temple's halls, to a shrine at its top.
-- It is laid out by the floor's generator with a shape of its own (D4): 3 rooms across and
-- 8 up, of temple_rooms.lua, its path climbing, and its search rising as far as the
-- guild's amulet lifts the player (design 0053, D6). At the shrine, the adventurer
-- chooses one of three blessings, for the rest of their life (D5).
--
-- What the mountain makes of the temple, its materials, its snow and its light, is kept
-- in `temple.mountain`, so that a later design can make it one setting of several.

local floor = require("floor")
local random = require("random")
local temple_rooms = require("temple_rooms")
local magic = require("magic")

local temple = {}

temple.shape = { across = 3, down = 8, rooms = temple_rooms, up = true, rise = 8 }
temple.chunks = { x = 8, y = 12 } -- 512 by 768 cells: the rooms, and rock to their right
temple.stream = 0x52000 -- the layout's own random numbers, apart from any floor's
temple.threat = 2 -- the monsters and items are those of a dungeon's floor this deep
temple.worth = 150 -- a blessing, in the honours (design 0051, D2)

-- The mountain (D6): the bottom row of rooms is its flank, outdoors, with snow on the
-- rock and ice for ledges; above it, the temple's halls, of stone, with a few drifts of
-- snow blown in, and a back wall.
temple.mountain = {
    flank = 1, -- rows of rooms
    flank_tiles = { ["#"] = "stone", ["="] = "ice", ["%"] = "ice" },
    hall_tiles = { ["#"] = "stone", ["="] = "wood", ["%"] = "ice" },
    back = "stone",
    snow = 3, -- cells of loose snow on the flank's rock
    drifts = 0.12, -- the chance of a drift on a tile of a hall's floor
}

-- The blessings (D5): what the stains and the sight read from game.blessing.
temple.blessings = {
    { key = "fireproof", said = "fire doesn't harm you" },
    { key = "poisonproof", said = "poison doesn't harm you" },
    { key = "darkvision", said = "you see further in the dark" },
}

function temple.said(key)
    for _, b in ipairs(temple.blessings) do
        if b.key == key then
            return b.said
        end
    end
end

function temple.layout(seed)
    return floor.layout(seed, temple.stream, temple.shape)
end

-- The row of cells where the flank starts: below it is outdoors.
function temple.flank_top()
    return (temple.shape.down - temple.mountain.flank) * floor.rows * floor.tile
end

local function solid_at(x, y)
    local m = world.material_at(x, y)
    return m == "stone" or m == "ice" or m == "wood"
end

-- A brazier standing on the foot of a tile (design 0022's coals, as the first level's):
-- a block of stone with a bed of coals in its top.
local function brazier(x, y)
    world.fill_rect(x - 3, y - 5, x + 2, y - 1, "stone")
    world.fill_rect(x - 2, y - 5, x + 1, y - 5, "coals")
end

-- The shrine at the top: an altar of gold, low enough to step onto, under a lamp.
local function shrine(x, y)
    world.fill_rect(x - 4, y - 3, x + 3, y - 1, "gold")
    world.fill_rect(x - 1, y - 24, x, y - 23, "pitch")
end

-- Makes the temple in a cleared world, from its seed. Returns what the game keeps of it:
-- where the player starts, which is the way out, the shrine, and the marks for items and
-- monsters, in cells.
function temple.make(seed)
    world.clear(temple.chunks.x, temple.chunks.y)
    local layout = temple.layout(seed)
    local m = temple.mountain
    local get, t = layout.get, floor.tile
    local w, h = floor.cols * temple.shape.across, floor.rows * temple.shape.down
    local flank = temple.flank_top()
    local flank_row = flank / t + 1 -- the first row of tiles in the flank
    local r = random.new(seed, temple.stream + 0x10000)
    local info = { items = {}, monsters = {}, flank = flank }

    for row = 1, h do
        local tiles = row >= flank_row and m.flank_tiles or m.hall_tiles
        local c = 1
        while c <= w do
            local e = c
            while e < w and get(e + 1, row) == get(c, row) do
                e = e + 1
            end
            local material = tiles[get(c, row)]
            if material then
                world.fill_rect((c - 1) * t, (row - 1) * t, e * t - 1, row * t - 1, material)
            end
            c = e + 1
        end
    end
    world.fill_rect(w * t, 0, world.width() - 1, world.height() - 1, "stone")
    world.paint_back(0, 0, w * t - 1, flank - 1, m.back)

    -- Rough rock where it meets the air, as the dungeon's (a step of 8 cells grows to at
    -- most 11).
    for row = 2, h - 1 do
        for c = 2, w - 1 do
            if get(c, row) == "#" then
                for _, d in ipairs({ { 0, -1 }, { 0, 1 }, { -1, 0 }, { 1, 0 } }) do
                    if floor.passable(get(c + d[1], row + d[2])) and r:next() < 0.4 then
                        local along = r:int(1, t - 2)
                        local x = (c - 1) * t + (d[1] == 0 and along or (d[1] > 0 and t - 1 or 0))
                        local y = (row - 1) * t + (d[2] == 0 and along or (d[2] > 0 and t - 1 or 0))
                        if r:next() < 0.6 then
                            world.carve_circle(x, y, r:int(1, 2))
                        else
                            world.spawn_circle(x + d[1], y + d[2], 1, "stone")
                        end
                    end
                end
            end
        end
    end

    -- What the rooms mark; and drifts on the halls' floors.
    for row = 1, h do
        for c = 1, w do
            local tile = get(c, row)
            local x, y = floor.feet(c, row)
            if tile == "i" then
                info.items[#info.items + 1] = { x = x, y = y }
            elseif tile == "m" then
                info.monsters[#info.monsters + 1] = { x = x, y = y }
            elseif tile == "b" and row < flank_row then -- none outdoors
                brazier(x, y)
            elseif row < flank_row and tile == "." and get(c, row + 1) == "#"
                and r:next() < m.drifts then
                world.spawn_circle(x, y - 1, 2, "snow")
            end
        end
    end

    -- Snow on the flank's rock and ice, where the sky falls on it.
    for x = 0, w * t - 1 do
        for y = flank + 1, h * t - 1 do
            if world.material_at(x, y - 1) == "air" and solid_at(x, y) then
                world.fill_rect(x, y - m.snow, x, y - 1, "snow")
                break
            end
        end
    end

    local sx, sy = floor.feet(layout.start.c, layout.start.r)
    info.start = { x = sx, y = sy }
    floor.archway(sx, sy)
    local ax, ay = floor.feet(layout.stairs.c, layout.stairs.r)
    info.shrine = { x = ax, y = ay }
    shrine(ax, ay)
    return info
end

-- The shrine's window (D5): the three blessings to choose from, once in an adventurer's
-- life, and the tome. What was asked, or nil: { what = "bless", blessing }, what the tome
-- asked, or { what = "close" }. `slots`: the pack's.
function temple.window(game, slots)
    local asked
    ui.window("The shrine", 340, 10)
    -- The tome is written at a shrine too (design 0057, D7), in a tab of its own (design
    -- 0064, D3).
    if ui.tabs("shrine", { "Shrine", "Tome" }) == "Tome" then
        asked = magic.window(game, false, slots)
    elseif game.blessing then
        ui.text("You are blessed: " .. temple.said(game.blessing) .. ".")
    else
        ui.text("Choose one blessing. It lasts the rest of your life.")
        for _, b in ipairs(temple.blessings) do
            if ui.button(b.said:sub(1, 1):upper() .. b.said:sub(2)) then
                asked = { what = "bless", blessing = b.key }
            end
        end
    end
    if ui.button("Leave the shrine") then
        asked = { what = "close" }
    end
    return asked
end

return temple
