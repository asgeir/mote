-- A place as a structure in a setting (design 0071, D4). The structure is a floor's
-- layout: its grid of rooms, their tiles, its path (floor.layout). The setting is what
-- the land makes of it: which material each tile is, where it is outdoors, the back wall,
-- and how the drawn place is dressed (snow on a mountain; moss, vines and pools in the
-- jungle). place.draw() draws any structure in any setting.
--
-- A setting is a table:
--   outdoors   rows of rooms that are outdoors, and `at` "top" or "bottom"
--   tiles      { outdoors = { [tile] = material }, indoors = { ... } }
--   rock       the material to the right of the rooms, where the world is wider
--   back       the back wall's material, indoors
--   open       (optional) rows of tiles at the top of the outdoors left open to the sky:
--              not drawn, rough or dressed, whatever the rooms have there
--   dress_tile (optional) function(c, row, tile, get, r, indoors): each tile no mark took
--   dress      (optional) function(info, layout, r): after the tiles and marks
-- What it looks like and how it is lit (backdrops, light) is the game's, by the setting's
-- name, where the place is entered.

local floor = require("floor")

local place = {}

-- The row of cells where the outdoors meets the indoors, and which side is outdoors.
function place.edge(layout, s)
    local down = layout.shape.down
    local rows = s.outdoors.rows
    if s.outdoors.at == "bottom" then
        return (down - rows) * floor.rows * floor.tile
    end
    return rows * floor.rows * floor.tile
end

-- Whether the row of tiles `row` is outdoors.
local function outdoors(layout, s, row)
    local first = place.edge(layout, s) / floor.tile + 1
    if s.outdoors.at == "bottom" then
        return row >= first
    end
    return row < first
end
place.outdoors = outdoors

-- A brazier standing on the foot of a tile (design 0022's coals, as the first level's):
-- a block of stone with a bed of coals in its top.
local function brazier(x, y)
    world.fill_rect(x - 3, y - 5, x + 2, y - 1, "stone")
    world.fill_rect(x - 2, y - 5, x + 1, y - 5, "coals")
end

-- Draws the layout in the setting, in a world already cleared to its size, with `r` for
-- the look. Returns the marks: { items, monsters, vault, chief, vents, edge }, in cells,
-- the feet of each, but a vent's is the top of its tile, where lava pours from (design
-- 0081, D2); `edge` is place.edge's row.
function place.draw(layout, s, r)
    local get, t = layout.get, floor.tile
    local w, h = floor.cols * layout.shape.across, floor.rows * layout.shape.down
    local edge = place.edge(layout, s)
    local info = { items = {}, monsters = {}, vault = {}, chief = {}, vents = {}, edge = edge }

    -- Whether the row of tiles is open to the sky.
    local function open(row)
        return s.open ~= nil and s.outdoors.at == "top" and row <= s.open
    end
    for row = 1, h do
        local tiles = outdoors(layout, s, row) and s.tiles.outdoors or s.tiles.indoors
        local c = open(row) and w + 1 or 1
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
    world.fill_rect(w * t, 0, world.width() - 1, world.height() - 1, s.rock)
    if s.outdoors.at == "bottom" then
        world.paint_back(0, 0, w * t - 1, edge - 1, s.back)
    else
        world.paint_back(0, edge, w * t - 1, h * t - 1, s.back)
    end

    -- Rough walls where they meet the air, as the dungeon's (a step of 8 cells grows to at
    -- most 11).
    for row = 2, h - 1 do
        local rough = (outdoors(layout, s, row) and s.tiles.outdoors or s.tiles.indoors)["#"]
        for c = 2, w - 1 do
            if get(c, row) == "#" and not open(row) then
                for _, d in ipairs({ { 0, -1 }, { 0, 1 }, { -1, 0 }, { 1, 0 } }) do
                    if floor.passable(get(c + d[1], row + d[2])) and r:next() < 0.4 then
                        local along = r:int(1, t - 2)
                        local x = (c - 1) * t + (d[1] == 0 and along or (d[1] > 0 and t - 1 or 0))
                        local y = (row - 1) * t + (d[2] == 0 and along or (d[2] > 0 and t - 1 or 0))
                        if r:next() < 0.6 then
                            world.carve_circle(x, y, r:int(1, 2))
                        else
                            world.spawn_circle(x + d[1], y + d[2], 1, rough)
                        end
                    end
                end
            end
        end
    end

    -- What the rooms mark; and the setting's dressing of the rest.
    for row = 1, h do
        local inside = not outdoors(layout, s, row)
        for c = 1, w do
            local tile = get(c, row)
            local x, y = floor.feet(c, row)
            if tile == "i" then
                info.items[#info.items + 1] = { x = x, y = y }
            elseif tile == "m" then
                info.monsters[#info.monsters + 1] = { x = x, y = y }
            elseif tile == "v" then
                info.vault[#info.vault + 1] = { x = x, y = y }
            elseif tile == "c" then
                info.chief[#info.chief + 1] = { x = x, y = y }
            elseif tile == "^" then -- a vent (design 0081, D2): the top of its tile
                info.vents[#info.vents + 1] = { x = x, y = (row - 1) * t }
            elseif tile == "b" and inside then -- none outdoors
                brazier(x, y)
            elseif s.dress_tile and not open(row) then
                s.dress_tile(c, row, tile, get, r, inside)
            end
        end
    end

    if s.dress then
        s.dress(info, layout, r)
    end
    return info
end

-- Whether the cell is one of these materials.
local function is(x, y, set)
    return set[world.material_at(x, y)] == true
end

-- The mountain (design 0052, D6): the bottom row of rooms is its flank, outdoors, with
-- snow on the rock and ice for ledges; above it, the temple's halls, of stone, with a few
-- drifts of snow blown in, and a back wall.
local mountain_solid = { stone = true, ice = true, wood = true }
local mountain = {
    name = "mountain",
    outdoors = { rows = 1, at = "bottom" },
    tiles = {
        -- A pool of the volcano's rooms (design 0081) is ice on the mountain.
        outdoors = { ["#"] = "stone", ["="] = "ice", ["%"] = "ice", ["~"] = "ice" },
        indoors = { ["#"] = "stone", ["="] = "wood", ["%"] = "ice", ["~"] = "ice" },
    },
    rock = "stone",
    back = "stone",
    snow = 3, -- cells of loose snow on the flank's rock
    drifts = 0.12, -- the chance of a drift on a tile of a hall's floor
}
function mountain.dress_tile(c, row, tile, get, r, inside)
    if inside and tile == "." and get(c, row + 1) == "#" and r:next() < mountain.drifts then
        local x, y = floor.feet(c, row)
        world.spawn_circle(x, y - 1, 2, "snow")
    end
end
-- Snow on the flank's rock and ice, where the sky falls on it.
function mountain.dress(info, layout)
    local w = floor.cols * layout.shape.across * floor.tile
    local h = floor.rows * layout.shape.down * floor.tile
    for x = 0, w - 1 do
        for y = info.edge + 1, h - 1 do
            if world.material_at(x, y - 1) == "air" and is(x, y, mountain_solid) then
                world.fill_rect(x, y - mountain.snow, x, y - 1, "snow")
                break
            end
        end
    end
end

-- The jungle (design 0071, D5): the top row of rooms is the canopy, outdoors, of earth and
-- branches under the trees, its top open to them; below it, the ruins of the city, of
-- brick, dark, with a back wall. Moss grows thick on its walls, vines hang from its
-- ceilings and from the trees above the canopy, and pools of water lie in its hollows
-- (the rooms' "~").
local jungle = {
    name = "jungle",
    outdoors = { rows = 1, at = "top" },
    tiles = {
        outdoors = { ["#"] = "stone", ["="] = "wood", ["~"] = "water" },
        indoors = { ["#"] = "brick", ["="] = "wood", ["~"] = "water" },
    },
    rock = "stone",
    back = "brick",
    open = 3, -- rows of tiles: the canopy's top, under the trees
    moss = 0.6, -- the chance of moss on a wall's cell that faces the air
    vines = 0.3, -- the chance of a curtain of vines under a tile of ceiling
}
local walls = { brick = true, stone = true }
-- A curtain of vines hanging from under the tile at (c, row - 1): strands a cell wide, a
-- cell apart, as long as the fall below allows, at most `most` cells.
local function curtain(c, row, r, most)
    local t = floor.tile
    local x0, y0 = (c - 1) * t, (row - 1) * t
    for x = x0, x0 + t - 1, 2 do
        local long = r:int(math.floor(most / 2), most)
        for y = y0, y0 + long - 1 do
            if world.material_at(x, y) ~= "air" then
                break
            end
            world.fill_rect(x, y, x, y, "vine")
        end
    end
end
function jungle.dress_tile(c, row, tile, get, r)
    if tile == "." and get(c, row - 1) == "#" and r:next() < jungle.vines then
        curtain(c, row, r, r:next() < 0.3 and 40 or 16)
    end
end
function jungle.dress(info, layout, r)
    local get, t = layout.get, floor.tile
    local w, h = floor.cols * layout.shape.across, floor.rows * layout.shape.down
    -- Vines from the trees over the canopy's open top.
    for c = 1, w do
        if r:next() < jungle.vines then
            curtain(c, 1, r, r:next() < 0.5 and 48 or 24)
        end
    end
    -- Only the tiles where wall and air meet: their cells, and none deep in the rock.
    local function meets(c, row)
        local wall = get(c, row) == "#"
        for dy = -1, 1 do
            for dx = -1, 1 do
                local n = get(c + dx, row + dy)
                if n ~= nil and (n == "#") ~= wall then
                    return true
                end
            end
        end
        return false
    end
    for row = 1, h do
        for c = 1, w do
            if meets(c, row) then
                for y = (row - 1) * t, row * t - 1 do
                    for x = (c - 1) * t, c * t - 1 do
                        if is(x, y, walls) and (world.material_at(x, y - 1) == "air"
                            or world.material_at(x, y + 1) == "air"
                            or world.material_at(x - 1, y) == "air"
                            or world.material_at(x + 1, y) == "air") and r:next() < jungle.moss then
                            world.coat(x, y, "moss", r:int(1, 4))
                        end
                    end
                end
            end
        end
    end
end

-- The blighted marsh (design 0072, D3): the bottom row of rooms is the marsh at the
-- tower's foot, outdoors, of stone and still water; above it, the tower, of brick, dark,
-- with a back wall. Heaps of bone lie at the rooms' "o" marks, indoors and out: what the
-- necromancer raises the dead from.
local blight = {
    name = "blight",
    outdoors = { rows = 1, at = "bottom" },
    tiles = {
        outdoors = { ["#"] = "stone", ["="] = "wood", ["~"] = "water" },
        indoors = { ["#"] = "brick", ["="] = "wood", ["~"] = "water" },
    },
    rock = "stone",
    back = "brick",
    heap = 5, -- rows of a heap of bone, 14 cells wide at its foot, 2 fewer a row: 50 cells
}
-- A heap of bone on the foot of the tile at (c, row).
function blight.dress_tile(c, row, tile)
    if tile == "o" then
        local x, y = floor.feet(c, row)
        for k = 0, blight.heap - 1 do
            world.fill_rect(x - 7 + k, y - 1 - k, x + 6 - k, y - 1 - k, "bone")
        end
    end
end

-- The volcano (design 0081, D1): the temple's rooms on a volcano, where its site on the
-- map is hills. The bottom row of rooms is its flank, outdoors, of basalt with ash where
-- the sky falls on it; above it, the temple's halls, of basalt, with a back wall. Ledges
-- are basalt, which doesn't burn; ice is basalt too; the rooms' pools ("~") are lava that
-- holds its heat (D2). The rooms' vents ("^") are the game's to pour from: see
-- place.draw's `vents`.
local volcano_solid = { basalt = true, stone = true }
local volcano = {
    name = "volcano",
    outdoors = { rows = 1, at = "bottom" },
    tiles = {
        outdoors = { ["#"] = "basalt", ["="] = "basalt", ["%"] = "basalt", ["~"] = "held lava" },
        indoors = { ["#"] = "basalt", ["="] = "basalt", ["%"] = "basalt", ["~"] = "held lava" },
    },
    rock = "basalt",
    back = "basalt",
    ash = 2, -- cells of ash on the flank's rock
}
function volcano.dress(info, layout)
    local w = floor.cols * layout.shape.across * floor.tile
    local h = floor.rows * layout.shape.down * floor.tile
    for x = 0, w - 1 do
        for y = info.edge + 1, h - 1 do
            if world.material_at(x, y - 1) == "air" and is(x, y, volcano_solid) then
                world.fill_rect(x, y - volcano.ash, x, y - 1, "ash")
                break
            end
        end
    end
end

place.settings = { mountain = mountain, jungle = jungle, blight = blight, volcano = volcano }

return place
