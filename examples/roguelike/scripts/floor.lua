-- A floor of the dungeon (design 0011): 4 by 4 rooms joined by a path, as in Spelunky,
-- each room drawn from a template of rooms.lua in tiles of 8 by 8 cells.
--
-- The path starts in a room of the top row and goes left, right or down, until it
-- leaves the bottom row: the stairs are in that room. Each room on the path is a
-- template that joins the way in to the way out, worked out from its tiles by search(),
-- with the moves the player can always make: walk, step up one tile, and fall.
-- The rooms off the path are any template, their holes in the floor filled in.
-- floor.check() searches the whole floor: the stairs can be reached from where the
-- player starts, and from everywhere the player can get to. Some floors have a shop
-- (design 0018, D7), in place of a room off the path.
--
-- A floor's shape (design 0052, D4) is its grid of rooms, their templates, and which way
-- its path goes (`path`): the dungeon's goes down, the temple's up, from the bottom row to
-- the top, and the lost city's across (design 0071, D3), from the left column to the
-- right, with its last room from a set of its own (`ends`). A shape may also give the
-- search a rise (design 0053, D6): straight up from where the player stands, as far as
-- the guild's amulet lifts them, onto a tile beside the column. The dungeon's has none, so
-- none of its floors needs one. And it may give `loops`: the chance that a room off the
-- path has the hole in its floor open, so there is more than one way (design 0071, D3).

local random = require("random")
local rooms = require("rooms")
local amulet = require("amulet")

local floor = {}

floor.tile = 8
floor.cols, floor.rows = 20, 12 -- tiles in a room
floor.across, floor.down = 4, 4 -- rooms in a floor

-- The dungeon's floors: 4 by 4 rooms of rooms.lua, the path going down, with no rise.
floor.dungeon = { across = floor.across, down = floor.down, rooms = rooms, path = "down", rise = 0,
                  shops = true }

-- Tiles of rise left, at the least, when a rise crosses into the room above: a rise out
-- of a room's top starts no lower than `rise - enter` tiles below it.
floor.enter = 4

-- "%" is ice (design 0052, D6).
local solid = { ["#"] = true, ["="] = true, ["_"] = true, ["%"] = true }
floor.solid = solid

local function passable(t)
    return t ~= nil and not solid[t]
end
floor.passable = passable

-- Where the side exits are stood in: inside the room's own edge, which may be the
-- floor's wall.
local side = { L = { c = 2, r = 9 }, R = { c = 19, r = 9 } }
local hole = { 10, 11 } -- the columns of the top and bottom exits

-- The moves from the tile (c, r), where the player stands: their feet in the tile, and
-- the two above clear. get(c, r) is the tile, or nil outside; a fall past `height` is out
-- through the bottom.
local function standing(get, c, r)
    return passable(get(c, r)) and passable(get(c, r - 1)) and passable(get(c, r - 2))
        and solid[get(c, r + 1)] == true
end

local function fall(get, height, c, r)
    while true do
        if r + 1 > height then
            return nil, true
        end
        local below = get(c, r + 1)
        if below == nil then
            return nil, false
        end
        if solid[below] then
            return r
        end
        r = r + 1
    end
end

local function key(c, r)
    return c * 1000 + r
end

-- Every tile the player can stand in from the starts, and the columns they can fall
-- out of the bottom at. With `edges`, also each move, as edges[from][to] = true. With a
-- `rise`, the player also rises from where they stand, up to that many tiles.
local function search(get, height, starts, edges, rise)
    local seen, queue, out = {}, {}, {}
    for _, s in ipairs(starts) do
        if not seen[key(s.c, s.r)] then
            seen[key(s.c, s.r)] = true
            queue[#queue + 1] = s
        end
    end
    local head = 1
    local n
    local function reached(to)
        local k = key(to.c, to.r)
        if edges then
            local from = key(n.c, n.r)
            edges[from] = edges[from] or {}
            edges[from][k] = true
        end
        if not seen[k] then
            seen[k] = true
            queue[#queue + 1] = to
        end
    end
    -- Off sideways from the column at row r, the feet's: onto a tile stood in, or into a
    -- fall.
    local function off(c, r)
        if standing(get, c, r) then
            reached({ c = c, r = r })
        elseif passable(get(c, r)) and passable(get(c, r - 1)) and passable(get(c, r - 2)) then
            local land, fell = fall(get, height, c, r)
            if land then
                reached({ c = c, r = land })
            elseif fell then
                out[c] = true
            end
        end
    end
    while head <= #queue do
        n = queue[head]
        head = head + 1
        for dc = -1, 1, 2 do
            local c, r = n.c + dc, n.r
            if not standing(get, c, r) and standing(get, c, r - 1) and passable(get(n.c, r - 3)) then
                reached({ c = c, r = r - 1 })
            else
                off(c, r)
            end
        end
        -- Rising (design 0053, D6): up the column while the tile over the head is clear.
        for k = 1, rise or 0 do
            local feet = n.r - k
            if not passable(get(n.c, feet - 2)) then
                break
            end
            off(n.c - 1, feet)
            off(n.c + 1, feet)
        end
    end
    return seen, out
end

-- Where a fall from the top exit lands, or nil.
local function landing(get, height)
    for _, c in ipairs(hole) do
        if passable(get(c, 1)) then
            local r = fall(get, height, c, 1)
            if r and standing(get, c, r) then
                return { c = c, r = r }
            end
        end
    end
    return nil
end

-- Where the player starts in the first room: where a fall from its top would land, or
-- else in its left or right exit; nil if none is stood in. A path going up starts at the
-- foot of its first room: its left or right exit first.
local function first_start(get, up)
    local start = not up and landing(get, floor.rows)
    if start then
        return start
    end
    for _, s in ipairs({ side.L, side.R }) do
        if standing(get, s.c, s.r) then
            return s
        end
    end
    return up and landing(get, floor.rows) or nil
end

-- A room's tiles, with its sides closed where they are the floor's wall, and its hole
-- in the floor filled in unless the path goes down through it.
local function room_get(template, closed)
    return function(c, r)
        if c < 1 or c > floor.cols or r < 1 or r > floor.rows then
            return nil
        end
        if (closed.left and c == 1) or (closed.right and c == floor.cols)
            or (closed.bottom and r == floor.rows) then
            return "#"
        end
        if closed.hole and r >= floor.rows - 2 and (c == hole[1] or c == hole[2])
            and passable(template[floor.rows]:sub(c, c)) then
            return "#"
        end
        return template[r]:sub(c, c)
    end
end

-- Whether the room, so closed, joins the way in ("L", "R", "T" or "B", or "S" for where
-- the player starts) to the way out ("L", "R", "B" or "T"), with the shape's `rise`. Up
-- through the top, the rise starts no more than `rise - floor.enter` tiles below it; in
-- through the bottom, it has floor.enter tiles left, to step off onto a tile stood in.
local function joins(template, closed, from, to, rise, up)
    rise = rise or 0
    local get = room_get(template, closed)
    local starts, through = {}, false
    if from == "B" then
        for _, c in ipairs(hole) do
            for feet = floor.rows, floor.rows - floor.enter, -1 do
                if not (passable(get(c, feet)) and passable(get(c, feet - 1))
                    and passable(get(c, feet - 2))) then
                    break
                end
                for dc = -1, 1, 2 do
                    if standing(get, c + dc, feet) then
                        starts[#starts + 1] = { c = c + dc, r = feet }
                    end
                end
            end
        end
    elseif from == "T" then
        -- Down from the top: onto a floor, or straight through the room.
        for _, c in ipairs(hole) do
            if passable(get(c, 1)) then
                local r, fell = fall(get, floor.rows, c, 1)
                if r and standing(get, c, r) then
                    starts[#starts + 1] = { c = c, r = r }
                end
                through = through or fell
            end
        end
    elseif from == "S" then
        starts[1] = first_start(get, up)
    elseif standing(get, side[from].c, side[from].r) then
        starts[1] = side[from]
    end
    if to == "B" and through then
        return true
    end
    if #starts == 0 then
        return false
    end
    local seen, out = search(get, floor.rows, starts, nil, rise)
    if to == "B" then
        return out[hole[1]] == true or out[hole[2]] == true
    elseif to == "T" then
        for _, c in ipairs(hole) do
            for r = 1, rise - floor.enter do
                local clear = true
                for above = 1, r - 1 do
                    clear = clear and passable(get(c, above))
                end
                if clear and seen[key(c, r)] then
                    return true
                end
            end
        end
        return false
    end
    return seen[key(side[to].c, side[to].r)] == true
end

-- The path of a shape going down or up: from a room of the top row to the bottom, or of
-- the bottom row to the top, moving left or right on the way.
local function lay_down_or_up(r, shape, grid)
    local up = shape.path == "up"
    local on = up and "T" or "B" -- the way on to the next row
    local rx, ry, from = r:int(1, shape.across), up and shape.down or 1, "S"
    local path = {}
    while true do
        local d = r:int(1, 5)
        local to = d <= 2 and "L" or d <= 4 and "R" or on
        if to == "L" and (rx == 1 or grid[ry][rx - 1]) then
            to = on
        elseif to == "R" and (rx == shape.across or grid[ry][rx + 1]) then
            to = on
        end
        local last = to == on and ry == (up and 1 or shape.down)
        if last then -- the stairs: across the room from the way in
            to = from == "L" and "R" or from == "R" and "L" or r:pick({ "L", "R" })
        end
        grid[ry][rx] = { from = from, to = to, last = last }
        path[#path + 1] = { rx = rx, ry = ry }
        if last then
            return path
        elseif to == "L" then
            rx, from = rx - 1, "R"
        elseif to == "R" then
            rx, from = rx + 1, "L"
        elseif to == "T" then
            ry, from = ry - 1, "B"
        else
            ry, from = ry + 1, "T"
        end
    end
end

-- The path of a shape going across (design 0071, D3): from the left room of the top row,
-- moving up, down or right, until it leaves the right column; its last room is there,
-- its end at the room's right.
local function lay_across(r, shape, grid)
    local rx, ry, from = 1, 1, "S"
    local path = {}
    while true do
        local d = r:int(1, 4)
        local to = d == 1 and "T" or d == 2 and "B" or "R"
        if to == "T" and (ry == 1 or grid[ry - 1][rx]) then
            to = "R"
        elseif to == "B" and (ry == shape.down or grid[ry + 1][rx]) then
            to = "R"
        end
        local last = to == "R" and rx == shape.across
        grid[ry][rx] = { from = from, to = to, last = last }
        path[#path + 1] = { rx = rx, ry = ry }
        if last then
            return path
        elseif to == "R" then
            rx, from = rx + 1, "L"
        elseif to == "T" then
            ry, from = ry - 1, "B"
        else
            ry, from = ry + 1, "T"
        end
    end
end

-- The set of templates a room is drawn from: the shape's `ends` for its last, if it has
-- them.
local function set_of(room, shape)
    return room.last and shape.ends or shape.rooms
end

-- The path, and a template for each room: a table of rows of rooms, each with its
-- template's index, and the way in and out of those on the path.
local function lay_out(r, shape)
    local grid = {}
    for ry = 1, shape.down do
        grid[ry] = {}
    end
    local path = shape.path == "across" and lay_across(r, shape, grid)
        or lay_down_or_up(r, shape, grid)
    local sides_first = shape.path ~= "down"
    for y = 1, shape.down do
        for x = 1, shape.across do
            local room = grid[y][x]
            -- The hole in a room's floor is open where the path goes through it; and in a
            -- room off the path, by the shape's chance of loops.
            local closed = { left = x == 1, right = x == shape.across, bottom = y == shape.down,
                hole = not room or (room.to ~= "B" and room.from ~= "B") }
            if room then
                local fits, set = {}, set_of(room, shape)
                for i, template in ipairs(set) do
                    if joins(template, closed, room.from, room.to, shape.rise, sides_first) then
                        fits[#fits + 1] = i
                    end
                end
                if #fits == 0 then
                    error("no room joins " .. room.from .. " to " .. room.to)
                end
                room.template = r:pick(fits)
            else
                grid[y][x] = { template = r:int(1, #shape.rooms) }
                if shape.loops and y < shape.down and r:next() < shape.loops then
                    closed.hole = false
                end
            end
            grid[y][x].closed = closed
        end
    end
    return grid, path
end

-- A room's tiles: a shop's, or its template's.
local function template_of(room, shape)
    return room.shop and rooms.shops[room.shop].tiles or set_of(room, shape)[room.template]
end

-- The tile at (c, r) of the whole floor: 80 by 48 tiles in the dungeon.
local function floor_get(grid, shape)
    local w, h = floor.cols * shape.across, floor.rows * shape.down
    return function(c, r)
        if c < 1 or c > w or r < 1 or r > h then
            return nil
        end
        if c == 1 or c == w or r == 1 or r == h then
            return "#"
        end
        local rx, ry = math.floor((c - 1) / floor.cols) + 1, math.floor((r - 1) / floor.rows) + 1
        local room = grid[ry][rx]
        return room_get(template_of(room, shape), room.closed)(c - (rx - 1) * floor.cols,
            r - (ry - 1) * floor.rows)
    end
end

-- A floor's tiles: its rooms, and where the player starts and the stairs are, in tiles
-- of the whole floor. The same for the same seed, depth and shape: the dungeon's, unless
-- another is given. In the temple, its shrine is where the stairs would be; in the lost
-- city, its sanctum.
function floor.layout(seed, depth, shape)
    shape = shape or floor.dungeon
    local r = random.new(seed, depth)
    for attempt = 1, 50 do
        local grid, path = lay_out(r, shape)
        local first, last = path[1], path[#path]
        local start_room, end_room = grid[first.ry][first.rx], grid[last.ry][last.rx]
        local start = first_start(room_get(template_of(start_room, shape), start_room.closed),
            shape.path ~= "down")
        local s = side[end_room.to]
        local layout = {
            seed = seed,
            depth = depth,
            shape = shape,
            grid = grid,
            path = path,
            attempts = attempt,
            get = floor_get(grid, shape),
            start = { c = (first.rx - 1) * floor.cols + start.c, r = (first.ry - 1) * floor.rows + start.r },
            stairs = { c = (last.rx - 1) * floor.cols + s.c, r = (last.ry - 1) * floor.rows + s.r },
        }
        if floor.check(layout) then
            if shape.shops then
                floor.place_shop(layout)
            end
            return layout
        end
    end
    error("no floor for seed " .. seed .. " at depth " .. depth)
end

-- How likely a floor is to have a shop (design 0018, D7): more, deeper; never the first
-- level or the last floor.
function floor.shop_chance(depth)
    if depth < 1 or depth >= amulet.depth then
        return 0
    end
    return math.min(0.8, 0.2 + 0.15 * depth)
end

-- The tiles the player can get to from the start, and those the stairs can be reached
-- from, each a set by key(c, r); and the stairs' key. Also, as a fourth, those the start
-- can be reached from.
local function reach(layout)
    local shape = layout.shape or floor.dungeon
    local get, height = layout.get, floor.rows * shape.down
    local edges = {}
    local seen = search(get, height, { layout.start }, edges, shape.rise)
    local stairs = key(layout.stairs.c, layout.stairs.r)
    -- Backwards from a tile, over the moves found.
    local back = {}
    for from, tos in pairs(edges) do
        for to in pairs(tos) do
            back[to] = back[to] or {}
            back[to][#back[to] + 1] = from
        end
    end
    local function leading_to(goal)
        local leads = { [goal] = true }
        local queue, head = { goal }, 1
        while head <= #queue do
            local n = queue[head]
            head = head + 1
            for _, from in ipairs(back[n] or {}) do
                if not leads[from] then
                    leads[from] = true
                    queue[#queue + 1] = from
                end
            end
        end
        return leads
    end
    return seen, leading_to(stairs), stairs, leading_to(key(layout.start.c, layout.start.r))
end

-- Perhaps a shop, by its own random numbers, so that a floor without one is as it was:
-- in place of a room off the path, opening on a room beside it, where the whole floor
-- still checks and the shopkeeper's place can be reached. Sets layout.shop to
-- { rx, ry, side }.
function floor.place_shop(layout)
    local r = random.new(layout.seed, layout.depth + 0x50000)
    if r:next() >= floor.shop_chance(layout.depth) then
        return
    end
    local grid, spots = layout.grid, {}
    for ry = 1, floor.dungeon.down do
        for rx = 1, floor.dungeon.across do
            if not grid[ry][rx].from then
                if rx > 1 then
                    spots[#spots + 1] = { rx = rx, ry = ry, side = "left" }
                end
                if rx < floor.dungeon.across then
                    spots[#spots + 1] = { rx = rx, ry = ry, side = "right" }
                end
            end
        end
    end
    for i = #spots, 2, -1 do
        local j = r:int(1, i)
        spots[i], spots[j] = spots[j], spots[i]
    end
    for _, spot in ipairs(spots) do
        local room = grid[spot.ry][spot.rx]
        room.shop = spot.side
        local tiles = rooms.shops[spot.side].tiles
        local kc = tiles[floor.rows - 3]:find("k", 1, true)
        local seen = reach(layout)
        local keeper = key((spot.rx - 1) * floor.cols + kc, (spot.ry - 1) * floor.rows + floor.rows - 3)
        if seen[keeper] and floor.check(layout) then
            layout.shop = spot
            return
        end
        room.shop = nil
    end
end

-- Whether the stairs can be reached from the start, and from every tile the player can
-- get to from it: a floor with no dead end to fall into. A floor whose path goes up or
-- across is left the way the player came (designs 0052, D3; 0071, D2), so the start must
-- be reached from every tile too. false and why, if not.
function floor.check(layout)
    local seen, leads, stairs, home = reach(layout)
    if not seen[stairs] then
        return false, "the stairs can't be reached"
    end
    local up = layout.shape and layout.shape.path ~= "down"
    for k in pairs(seen) do
        if not leads[k] then
            return false, "a dead end at tile " .. math.floor(k / 1000) .. ", " .. k % 1000
        end
        if up and not home[k] then
            return false, "no way back from tile " .. math.floor(k / 1000) .. ", " .. k % 1000
        end
    end
    return true
end

-- Whether the room joins the way in to the way out, closed at the floor's edges as
-- given, with a rise and the path going up or not: for the tests of a set of rooms.
function floor.joins(template, closed, from, to, rise, up)
    return joins(template, closed, from, to, rise, up)
end

-- Whether a template keeps rooms.lua's rules for exits, so that rooms meet: false and
-- why, if not.
function floor.lint(template)
    if #template ~= floor.rows then
        return false, #template .. " rows"
    end
    for r, row in ipairs(template) do
        if #row ~= floor.cols then
            return false, "row " .. r .. " is " .. #row .. " tiles"
        end
    end
    local function at(c, r)
        return template[r]:sub(c, c)
    end
    for _, r in ipairs({ 1, floor.rows }) do
        for c = 1, floor.cols do
            local exit = c == hole[1] or c == hole[2]
            if passable(at(c, r)) and not exit then
                return false, "row " .. r .. " is open at " .. c
            end
        end
        if passable(at(hole[1], r)) ~= passable(at(hole[2], r)) then
            return false, "row " .. r .. "'s exit is half open"
        end
    end
    for _, c in ipairs({ 1, floor.cols }) do
        for r = 1, floor.rows do
            if passable(at(c, r)) and (r < 7 or r > 9) then
                return false, "column " .. c .. " is open at " .. r
            end
        end
        local open = passable(at(c, 7))
        if passable(at(c, 8)) ~= open or passable(at(c, 9)) ~= open then
            return false, "column " .. c .. "'s exit is part open"
        end
        if open and not solid[at(c, 10)] then
            return false, "column " .. c .. "'s exit has no floor"
        end
    end
    -- A fountain has a drain (design 0014, D4).
    local fountain, drain = false, false
    for r = 1, floor.rows do
        fountain = fountain or template[r]:find("F", 1, true) ~= nil
        drain = drain or template[r]:find("_", 1, true) ~= nil
    end
    if fountain and not drain then
        return false, "a fountain with no drain"
    end
    -- An item or a monster stands on something, or it would fall: a bottle, and break.
    for r = 1, floor.rows do
        for c = 1, floor.cols do
            local t = at(c, r)
            if (t == "i" or t == "m" or t == "b" or t == "v" or t == "c" or t == "o")
                and (r == floor.rows or not solid[at(c, r + 1)]) then
                return false, "the " .. t .. " at " .. c .. ", " .. r .. " has nothing under it"
            end
        end
    end
    return true
end

-- The cell in the middle of a tile's foot: x, and y of the row below it.
local function feet(c, r)
    return (c - 1) * floor.tile + floor.tile / 2, r * floor.tile
end
floor.feet = feet

local materials = { ["#"] = "brick", ["="] = "wood", ["~"] = "water", ["_"] = "stone" }
floor.liquids = { "water", "water", "water", "oil", "acid", "poison_gas" }

-- An archway of stone over the tile whose foot's middle is (x, y): the stairs down, and
-- the way up at a floor's start (design 0016, D3).
local function archway(x, y)
    local t = floor.tile
    for ax = x - t - 4, x + t + 3 do
        for ay = y - 26, y - 25 do
            if world.material_at(ax, ay) == "air" then
                world.fill_rect(ax, ay, ax, ay, "stone")
            end
        end
    end
end
floor.archway = archway

-- Makes the floor in the world, which must be clear: its tiles, roughened, its doors,
-- and where things are, in cells: start, which is the way up, stairs, fountains, their
-- liquid, and the marks for items and monsters. Plain data, to keep (design 0010). The
-- `last` floor has no stairs: `amulet` is where they would be (design 0016, D1).
-- Whether a wall's cell faces the air, where a coating can grow (design 0024, D4).
local function facing_air(x, y)
    return world.material_at(x, y - 1) == "air" or world.material_at(x, y + 1) == "air"
        or world.material_at(x - 1, y) == "air" or world.material_at(x + 1, y) == "air"
end

local function wall(x, y)
    local m = world.material_at(x, y)
    return m == "brick" or m == "stone"
end

-- Coatings (design 0024, D9): moss on the walls' faces within a tile and a half of water,
-- a fountain or a drain, which spreads from there; and below the first floor, a few
-- patches of glowcaps. Their own randomness, so the rest of the look is as it was.
-- Returns the ceilings near water that drip (design 0025, D10): cells of wall with air
-- below them.
local function coat(layout, depth, seed)
    local drips = {}
    local r = random.new(seed, depth + 0x60000)
    local get, t = layout.get, floor.tile
    local w, h = floor.cols * floor.across, floor.rows * floor.down
    local reach = t + t / 2
    for row = 1, h do
        for c = 1, w do
            local tile = get(c, row)
            local x0, y0 = (c - 1) * t, (row - 1) * t
            if tile == "~" or tile == "F" or tile == "_" then
                for y = y0 - reach, y0 + t - 1 + reach do
                    for x = x0 - reach, x0 + t - 1 + reach do
                        if wall(x, y) and facing_air(x, y) and r:next() < 0.5 then
                            world.coat(x, y, "moss", r:int(1, 4))
                        end
                        if tile ~= "_" and wall(x, y) and world.material_at(x, y + 1) == "air"
                            and r:next() < 0.25 then
                            drips[#drips + 1] = { x = x, y = y + 1 }
                        end
                    end
                end
            elseif tile == "#" and depth > 1 and r:next() < 0.02 then
                for y = y0, y0 + t - 1 do
                    for x = x0, x0 + t - 1 do
                        if wall(x, y) and facing_air(x, y) then
                            world.coat(x, y, "glowcap", r:int(2, 5))
                        end
                    end
                end
            end
        end
    end
    return drips
end

function floor.make(depth, seed, last)
    local layout = floor.layout(seed, depth)
    local r = random.new(seed, depth + 0x10000) -- the look, apart from the layout
    local get, t = layout.get, floor.tile
    local w, h = floor.cols * floor.across, floor.rows * floor.down
    local info = { depth = depth, fountains = {}, items = {}, monsters = {}, doors = {} }
    if layout.shop then
        -- The shop's floor, in cells, and where its keeper stands to block the door.
        local shop = rooms.shops[layout.shop.side]
        local c0 = (layout.shop.rx - 1) * floor.cols
        local r0 = (layout.shop.ry - 1) * floor.rows
        info.shop = {
            x0 = (c0 + shop.inside.c0 - 1) * t, x1 = (c0 + shop.inside.c1) * t - 1,
            y0 = (r0 + shop.inside.r0 - 1) * t, y1 = (r0 + shop.inside.r1) * t - 1,
            door = { x = (c0 + shop.door - 1) * t + t / 2 },
            goods = {},
        }
    end
    info.liquid = r:pick(floor.liquids)

    -- The tiles, a run of the same tile at a time.
    for row = 1, h do
        local c = 1
        while c <= w do
            local m = materials[get(c, row)]
            local e = c
            while e < w and get(e + 1, row) == get(c, row) do
                e = e + 1
            end
            if m then
                world.fill_rect((c - 1) * t, (row - 1) * t, e * t - 1, row * t - 1, m)
            end
            c = e + 1
        end
    end
    -- The back walls (design 0042, D11): brick behind the rooms, drawn darker where the
    -- air is in front of it, and wood behind a shop. Moss and glowcaps grow onto them
    -- from the walls' faces.
    world.paint_back(0, 0, w * t - 1, h * t - 1, "brick")
    if info.shop then
        world.paint_back(info.shop.x0, info.shop.y0, info.shop.x1, info.shop.y1, "wood")
    end
    -- Rough stone: small bites and bumps where it meets the air, too small to change
    -- what the player can reach (a step of 8 cells grows to at most 11; a jump is 15).
    for row = 2, h - 1 do
        for c = 2, w - 1 do
            if get(c, row) == "#" then
                for _, d in ipairs({ { 0, -1 }, { 0, 1 }, { -1, 0 }, { 1, 0 } }) do
                    if passable(get(c + d[1], row + d[2])) and r:next() < 0.4 then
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
    -- What the templates mark.
    for row = 1, h do
        for c = 1, w do
            local tile = get(c, row)
            local x, y = feet(c, row)
            if tile == "_" then
                -- A drain's grate, along the top of its stone.
                local left = (c - 1) * t
                world.fill_rect(left, (row - 1) * t, left + t - 1, (row - 1) * t, "drain")
            elseif tile == "D" then
                -- Its frame cleared of the rough stone's bumps, which would move it out of
                -- its doorway (design 0056).
                world.fill_rect(x - 3, y - 23, x + 2, y - 1, "air")
                local id = world.spawn_box(x - 3, y - 23, 6, 23, "wood")
                info.doors[#info.doors + 1] = id
            elseif tile == "F" then
                info.fountains[#info.fountains + 1] = { x = x, y = y - t / 2 }
            elseif tile == "i" then
                info.items[#info.items + 1] = { x = x, y = y }
            elseif tile == "m" then
                info.monsters[#info.monsters + 1] = { x = x, y = y }
            elseif tile == "k" then
                info.shop.post = { x = x, y = y }
            elseif tile == "s" then
                info.shop.goods[#info.shop.goods + 1] = { x = x, y = y }
            end
        end
    end
    info.drips = coat(layout, depth, seed)
    local sx, sy = feet(layout.start.c, layout.start.r)
    info.start = { x = sx, y = sy }
    archway(sx, sy)
    local ax, ay = feet(layout.stairs.c, layout.stairs.r)
    if last then
        info.amulet = { x = ax, y = ay }
    else
        info.stairs = { x = ax, y = ay }
        archway(ax, ay)
    end
    return info
end

-- The places the player can stand on the floor of that seed and depth, which they can
-- get to from its start and reach the stairs from: each { x, y }, the middle of a tile's
-- foot, in order. For a scroll of teleportation (design 0012, D5).
function floor.safe_places(seed, depth)
    local layout = floor.layout(seed, depth)
    local seen, leads = reach(layout)
    local keys = {}
    for k in pairs(seen) do
        if leads[k] then
            keys[#keys + 1] = k
        end
    end
    table.sort(keys)
    local places = {}
    for _, k in ipairs(keys) do
        local x, y = feet(math.floor(k / 1000), k % 1000)
        places[#places + 1] = { x = x, y = y }
    end
    return places
end

floor.fountain_budget = 1200 -- the most a fountain gives, in cells (design 0014, D3)

-- Each tick: the fountains keep their basins full of the floor's liquid, until each has
-- given its budget. `given` is kept with the floor, so a reload doesn't refill it.
floor.drip_every = 3 -- ticks between drips from a wet floor's ceilings

function floor.tick(info)
    -- Drips from the ceilings near water (design 0025, D10): one now and then, from a
    -- ceiling picked by the tick, so a floor drips as it did each time.
    local drips = info.drips
    if drips and #drips > 0 and world.tick() % floor.drip_every == 0 then
        local d = drips[(world.tick() * 7919) % #drips + 1]
        if world.material_at(d.x, d.y) == "air" then
            world.emit(d.x + 0.5, d.y + 0.5, "drip", 1)
        end
    end
    if world.tick() % 4 ~= 0 then
        return
    end
    for _, f in ipairs(info.fountains) do
        local given = f.given or 0
        if given < floor.fountain_budget and world.material_at(f.x, f.y) == "air"
            and world.count(f.x, f.y + 12, 14, info.liquid) < 120 then
            local before = world.count(f.x, f.y, 1, info.liquid)
            world.spawn_circle(f.x, f.y, 1, info.liquid)
            f.given = given + world.count(f.x, f.y, 1, info.liquid) - before
        end
    end
end

-- Where a character stands at the stairs, as a trigger volume (design 0039): the seven
-- rows above the stairs' foot, three cells to each side, for characters only. A character
-- 6 cells wide with a cell in it has its middle within 6 cells of the stairs, and its feet
-- within a few cells of their foot.
function floor.stairs_area(stairs)
    return { x0 = stairs.x - 3, y0 = stairs.y - 7, x1 = stairs.x + 3, y1 = stairs.y - 1, mask = 4 }
end

return floor
