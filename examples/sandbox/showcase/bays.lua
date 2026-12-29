-- The showcase's bays (design 0032, D3 and D4): storeys of four, walled in stone, each
-- 150 × 176 cells inside; a third storey holds the effects (design 0040). x and y are
-- cells, y downwards. A bay's `build` makes it from
-- air; its `tick`, if it has one, keeps it going, given the ticks since the scene was
-- built.

local bays = {}

local wall = 8 -- the outer walls, the walls between bays, and the shelf between storeys
bays.width = 150
bays.height = 176

local across = 4

-- The ambient light is the first level's daylight, a little less, and each bay but the one
-- about light has a lamp of its own under its ceiling. Design 0032 asked for the dungeon's
-- dark, but in it the solids under the lamps were all in shadow; see its implementation
-- notes.
local ambient = { r = 0.5, g = 0.5, b = 0.5 }
local lamp = { r = 1, g = 0.9, b = 0.75 }

--- A bay's inside: its left, top, right and bottom cells, and its floor, the row below it.
local function inside(column, storey)
    local x0 = wall + column * (bays.width + wall)
    local y0 = wall + storey * (bays.height + wall)
    return x0, y0, x0 + bays.width - 1, y0 + bays.height - 1
end

--- Keeps a bed of embers burning: each cell of the rectangle that isn't embers becomes
--- embers again, so the fire on it never goes out.
local function feed(x0, y0, x1, y1)
    for y = y0, y1 do
        for x = x0, x1 do
            if world.material_at(x, y) ~= "embers" then
                world.fill_rect(x, y, x, y, "embers")
            end
        end
    end
end

-- Each bay, in the order of its key. `at` is filled in from its column and storey.
local list = {
    {
        name = "Water and oil", -- designs 0028 and 0031
        build = function(b)
            local floor = b.y1
            world.fill_rect(b.x0, floor - 43, b.x1, floor, "water")
            world.fill_rect(b.x0, floor - 55, b.x1, floor - 44, "oil")
            world.spawn_box(b.x0 + 20, floor - 14, 14, 14, "stone") -- sunk
            world.spawn_box(b.x0 + 60, floor - 75, 20, 14, "wood") -- floats in the oil
            world.spawn_ball(b.x0 + 115, floor - 80, 8, "wood")
        end,
    },
    {
        name = "Fire", -- designs 0022, 0025 and 0027
        build = function(b)
            local c, floor = b.cx, b.y1
            -- The brazier: a stone block with a bed of embers in its top, inside a rim.
            world.fill_rect(c - 14, floor - 15, c + 14, floor, "stone")
            world.fill_rect(c - 12, floor - 15, c + 12, floor - 13, "embers")
            -- The hood, open on its left, so the smoke spills out and rises past it.
            world.fill_rect(c - 10, b.y0 + 70, c + 40, b.y0 + 75, "stone")
            world.fill_rect(c + 35, b.y0 + 76, c + 40, b.y0 + 95, "stone")
        end,
        tick = function(b, t)
            local c, floor = b.cx, b.y1
            feed(c - 12, floor - 15, c + 12, floor - 13)
            -- A gust from the right every four seconds, for the wind.
            if t % 240 == 120 then
                world.push_wind(c + 50, floor - 40, 30, -20, 0)
            end
        end,
    },
    {
        name = "Burning",
        build = function(b)
            local c, floor = b.cx, b.y1
            -- A wooden rack: two posts and three bars, over a few embers that light it.
            world.fill_rect(c - 40, floor - 70, c - 35, floor, "wood")
            world.fill_rect(c + 35, floor - 70, c + 40, floor, "wood")
            for i = 0, 2 do
                local y = floor - 70 + i * 25
                world.fill_rect(c - 40, y, c + 40, y + 3, "wood")
            end
            world.fill_rect(c - 8, floor - 2, c + 8, floor, "embers")
            -- A trough of oil by the wall, which burns at its surface (design 0035, D3).
            world.fill_rect(c + 48, floor - 9, c + 49, floor, "stone")
            world.fill_rect(c + 50, floor - 6, b.x1, floor, "oil")
        end,
        tick = function(b, t)
            local c, floor = b.cx, b.y1
            -- Lit a second after it is filled, by fire held over it for a sixth of a second
            -- (a flame that touches oil only for a tick may not light it), and filled
            -- again every twenty seconds.
            if t % 1200 == 0 and t > 0 then
                world.fill_rect(c + 50, floor - 6, b.x1, floor, "oil")
            elseif t % 1200 >= 60 and t % 1200 < 70 then
                world.fill_rect(c + 52, floor - 9, c + 56, floor - 7, "fire")
            end
        end,
    },
    {
        name = "Acid",
        build = function(b)
            local floor = b.y1
            world.fill_rect(b.x0 + 20, floor - 40, b.x0 + 60, floor, "stone")
            world.fill_rect(b.x1 - 60, floor - 40, b.x1 - 20, floor, "wood")
        end,
        tick = function(b, t)
            -- Drops anywhere over each block for the first fifteen seconds; then it stops.
            -- Each drop eats a cell and is gone, so drops in one column would drill
            -- through the block and the shelf into the bay below.
            if t < 900 and t % 6 == 0 then
                world.spawn_circle(b.x0 + 20 + math.random(0, 40), b.y0 + 30, 0, "acid")
                world.spawn_circle(b.x1 - 60 + math.random(0, 40), b.y0 + 30, 0, "acid")
            end
        end,
    },
    {
        name = "Steam",
        build = function(b)
            local c, floor = b.cx, b.y1
            world.fill_rect(c - 14, floor - 3, c + 14, floor, "embers")
            -- A basin under the ceiling, with a hole in its floor.
            world.fill_rect(c - 12, b.y0 + 40, c + 12, b.y0 + 42, "stone")
            world.fill_rect(c - 12, b.y0 + 30, c - 10, b.y0 + 39, "stone")
            world.fill_rect(c + 10, b.y0 + 30, c + 12, b.y0 + 39, "stone")
            world.fill_rect(c, b.y0 + 40, c, b.y0 + 42, "air")
            world.fill_rect(c - 9, b.y0 + 34, c + 9, b.y0 + 39, "water")
        end,
        tick = function(b, t)
            local c, floor = b.cx, b.y1
            feed(c - 14, floor - 3, c + 14, floor)
            if t % 3 == 0 then
                world.spawn_circle(c - 5, b.y0 + 34, 0, "water")
            end
        end,
    },
    {
        name = "Surfaces", -- design 0023
        build = function(b)
            local floor = b.y1
            world.fill_rect(b.x0 + 10, floor - 50, b.x0 + 45, floor, "stone")
            world.fill_rect(b.x0 + 55, floor - 50, b.x0 + 90, floor, "wood")
            -- An arch, for the rims under stone.
            world.fill_rect(b.x0 + 10, b.y0 + 40, b.x0 + 90, b.y0 + 52, "stone")
            world.fill_rect(b.x0 + 10, b.y0 + 53, b.x0 + 16, b.y0 + 90, "stone")
            world.fill_rect(b.x0 + 84, b.y0 + 53, b.x0 + 90, b.y0 + 90, "stone")
            -- A sand pile, two cells across for each up.
            for i = 0, 19 do
                world.fill_rect(b.x1 - 28 - 2 * i, floor - 19 + i, b.x1 - 28 + 2 * i,
                    floor - 19 + i, "sand")
            end
        end,
    },
    {
        name = "Light", -- designs 0020, 0021 and 0042
        lamp = false, -- the only dark bay
        build = function(b)
            local floor = b.y1
            -- A wooden back wall, lit by the light in front of it, and shadowed with it.
            world.paint_back(b.x0, b.y0, b.x1, b.y1, "wood")
            -- A pillar and a box, each throwing a shadow from the lamp on the left.
            world.fill_rect(b.cx - 4, floor - 70, b.cx + 4, floor, "stone")
            world.spawn_box(b.cx + 30, floor - 20, 20, 20, "wood")
            world.add_light({ x = b.x0 + 20, y = floor - 60, radius = 140 })
            -- A cold light high on the right, where the warm one doesn't reach.
            world.add_light({ x = b.x1 - 15, y = b.y0 + 20, radius = 90,
                colour = { r = 0.4, g = 0.6, b = 1.2 } })
        end,
    },
    {
        name = "Bodies", -- design 0005
        build = function(b)
            local floor = b.y1
            -- A stack of boxes.
            for i = 0, 3 do
                world.spawn_box(b.x0 + 10, floor - 15 - i * 15, 14, 14, "wood")
            end
            -- A ramp down into a pit of sand, and a ball at its top.
            for x = 0, 59 do
                world.fill_rect(b.x0 + 40 + x, floor - 60 + x, b.x0 + 40 + x, floor, "stone")
            end
            world.fill_rect(b.x0 + 100, floor - 10, b.x1, floor, "sand")
            world.spawn_ball(b.x0 + 46, floor - 72, 6, "stone")
            -- A cart, drawn in rows, on the sand.
            world.spawn_body(b.x1 - 30, floor - 30, {
                "##########",
                "#        #",
                "##########",
                " ##    ## ",
                " ##    ## ",
            }, { ["#"] = "wood" })
            -- A character on a ledge, walking to and fro, and jumping now and then: its
            -- figure's frames (design 0043).
            world.fill_rect(b.x0 + 60, floor - 100, b.x1, floor - 97, "stone")
            -- A lamp under it, for the bodies in its shadow.
            world.add_light({ x = b.cx, y = floor - 80, radius = 140 })
            b.walker = world.spawn_character(b.x0 + 100, floor - 100,
                { material = "wood", width = 6, height = 16, step = 4, max_speed = 30,
                  figure = "walker" })
            b.dir = 1
        end,
        tick = function(b, t)
            local me = world.character(b.walker)
            if not me then
                return
            end
            if (b.dir > 0 and me.x > b.x1 - 10) or (b.dir < 0 and me.x < b.x0 + 70) then
                b.dir = -b.dir
            end
            world.steer(b.walker, b.dir, t % 240 == 120, false)
        end,
    },
    {
        name = "Effects", -- design 0040
        build = function(b)
            local floor = b.y1
            -- A wall of stone with softer wood behind it, and a bed of sand.
            world.fill_rect(b.x0 + 80, floor - 70, b.x0 + 83, floor, "stone")
            world.fill_rect(b.x0 + 84, floor - 70, b.x0 + 120, floor, "wood")
            world.fill_rect(b.x0, floor - 8, b.x0 + 50, floor, "sand")
        end,
        -- The effects in turn, every six seconds, and the bay built again before them.
        tick = function(b, t)
            local floor, k = b.y1, t % 360
            if k == 0 and t > 0 then
                world.fill_rect(b.x0, b.y0, b.x1, b.y1, "air")
                b.build(b)
            elseif k == 30 then
                world.play("bolt", b.x0 + 10, floor - 40, { vx = 1, vy = 0 }) -- at the wall
            elseif k == 150 then
                world.play("cluster", b.x0 + 20, floor - 100, { vx = 1, vy = -0.6 })
            elseif k == 270 then
                world.play("blast", b.x0 + 25, floor - 6) -- in the sand
            end
        end,
    },
}

for i, bay in ipairs(list) do
    local column, storey = (i - 1) % across, math.floor((i - 1) / across)
    bay.number = i
    bay.x0, bay.y0, bay.x1, bay.y1 = inside(column, storey)
    bay.cx = math.floor((bay.x0 + bay.x1) / 2)
    bay.x, bay.y = bay.cx, math.floor((bay.y0 + bay.y1) / 2)
end
bays.list = list

--- A bay by its number or its name, or nil.
function bays.find(which)
    for _, bay in ipairs(list) do
        if bay.number == which or bay.name == which then
            return bay
        end
    end
    return nil
end

--- The backdrops (design 0042, D11), made by tools/make_backdrops.py: a sky and far
--- mountains behind the top storey, as if it were above the ground, and a far cave wall
--- behind the two below it. They are lit by the ambient light alone, so their tints make
--- up for its half.
local function backdrops()
    local top = { x0 = 0, y0 = 0, x1 = world.width() - 1, y1 = wall + bays.height - 1 }
    local below = { x0 = 0, y0 = top.y1 + 1, x1 = world.width() - 1, y1 = world.height() - 1 }
    world.set_backdrops({
        { image = "backdrops/sky.png", scroll = { x = 0, y = 1 }, at = { y = wall },
          texel = 4, area = top, tint = { r = 1.8, g = 1.8, b = 1.8 } },
        { image = "backdrops/mountains.png", scroll = { x = 0.3, y = 1 },
          at = { y = top.y1 + 1 - 48 }, texel = 2, area = top,
          tint = { r = 1.6, g = 1.6, b = 1.6 } },
        { image = "backdrops/cave.png", scroll = { x = 0.4, y = 0.4 }, texel = 3,
          repeat_y = true, area = below, tint = { r = 1.4, g = 1.4, b = 1.4 } },
    })
end

--- The scene, from air: the stone, then each bay.
function bays.build()
    backdrops()
    -- The Effects bay's effects, each a file in effects/ (designs 0040 and 0041).
    world.load_effects()
    world.load_figures() -- the Bodies bay's walker's, in figures/ (design 0043)
    local w, h = world.width(), world.height()
    world.fill_rect(0, 0, w - 1, h - 1, "stone")
    world.set_ambient(ambient)
    for _, bay in ipairs(list) do
        world.fill_rect(bay.x0, bay.y0, bay.x1, bay.y1, "air")
        if bay.lamp ~= false then
            world.add_light({ x = bay.cx, y = bay.y0 + 12, radius = 200, colour = lamp })
        end
        bay.build(bay)
    end
end

--- Keeps the bays going, `t` ticks after the scene was built.
function bays.tick(t)
    for _, bay in ipairs(list) do
        if bay.tick then
            bay.tick(bay, t)
        end
    end
end

return bays
