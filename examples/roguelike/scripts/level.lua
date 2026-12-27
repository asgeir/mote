-- The first level (design 0008): one room that tries the player's moves, from left to
-- right. Its floor's top is at y = 344; x and y are cells, y downwards.
--
--   left of the start, a wooden door to cut, and a brazier of fire beyond it (design 0009);
--   a 30° slope up to a ledge, and a 45° slope down from it;
--   steps of 1 and 3 cells, which the player walks up, and a sand pile;
--   a pool of water, which flesh floats in, and must swim out of;
--   a wall of 6 cells, which the player must jump;
--   a crate, to push into a pool of oil, which wood floats in and flesh sinks in;
--   beyond the oil, the stairs down to the first floor of the dungeon (design 0011).
--
-- It is floor 0: the game starts here.

local level = {}

level.floor = 344

-- Where things are, for the scripts and the tests.
level.start = { x = 30, y = level.floor }
level.brazier = { x0 = 8, x1 = 12, height = 10 }
level.door = { x = 17, width = 6, height = 23 }
level.ledge = { x0 = 100, x1 = 129, y = level.floor - 23 }
level.steps = { { x = 180, height = 1 }, { x = 200, height = 3 } }
level.sand = { x = 236, height = 8 }
level.water = { x0 = 260, x1 = 339, depth = 30 }
level.wall = { x = 420, height = 6 }
level.crate = { x = 500, size = 12 }
level.oil = { x0 = 540, x1 = 619, depth = 30 }
level.stairs = { x = 626, y = level.floor }

function level.build()
    local w, h = world.width(), world.height()
    local floor = level.floor
    world.fill_rect(0, floor, w - 1, h - 1, "stone")
    world.fill_rect(0, 0, 7, h - 1, "stone")
    world.fill_rect(w - 8, 0, w - 1, h - 1, "stone")

    -- The brazier: a stone block, with fire kept burning on it by level.tick().
    local brazier = level.brazier
    world.fill_rect(brazier.x0, floor - brazier.height, brazier.x1, floor - 1, "stone")
    -- The door, under a stone lintel that holds it upright.
    local door = level.door
    world.fill_rect(door.x - 2, floor - door.height - 3, door.x + door.width + 1,
        floor - door.height - 1, "stone")
    level.door.id = world.spawn_box(door.x, floor - door.height, door.width, door.height, "wood")

    -- The slopes: 30° up from x 60, flat on the ledge, 45° down after it.
    for x = 60, 99 do
        world.fill_rect(x, floor - math.floor((x - 60) * 0.577), x, floor - 1, "stone")
    end
    world.fill_rect(level.ledge.x0, level.ledge.y, level.ledge.x1, floor - 1, "stone")
    for x = 130, 152 do
        world.fill_rect(x, level.ledge.y + (x - 129), x, floor - 1, "stone")
    end

    -- Steps up, each to the end of the dry floor.
    for _, step in ipairs(level.steps) do
        world.fill_rect(step.x, floor - step.height, level.water.x0 - 1, floor - 1, "stone")
    end
    local dry = floor - level.steps[#level.steps].height

    -- The sand pile, two cells across for each up: gentler than sand would rest at.
    for i = 0, level.sand.height - 1 do
        world.fill_rect(level.sand.x - 2 * i, dry - level.sand.height + i, level.sand.x + 2 * i,
            dry - level.sand.height + i, "sand")
    end

    -- The water: a basin dug into the floor, filled to the brim of the steps.
    local water = level.water
    world.fill_rect(water.x0, dry, water.x1, floor + water.depth, "water")
    world.fill_rect(water.x1 + 1, dry, level.oil.x0 - 1, floor - 1, "stone")

    -- Beyond it, the wall, then the crate.
    world.fill_rect(level.wall.x, dry - level.wall.height, level.wall.x + 9, dry - 1, "stone")
    world.spawn_box(level.crate.x, dry - level.crate.size, level.crate.size, level.crate.size, "wood")

    -- The oil, dug as the water is.
    local oil = level.oil
    world.fill_rect(oil.x0, dry, oil.x1, floor + oil.depth, "oil")

    -- The stairs: an archway of stone over the floor, between the oil and the wall.
    local stairs = level.stairs
    world.fill_rect(stairs.x - 8, stairs.y - 27, w - 9, stairs.y - 26, "stone")
end

-- Each tick: the brazier's fire, in the air above it.
function level.tick()
    if world.tick() % 3 ~= 0 then
        return
    end
    local brazier = level.brazier
    local top = level.floor - level.brazier.height - 1
    for x = brazier.x0, brazier.x1 do
        if world.material_at(x, top) == "air" then
            world.spawn_circle(x, top, 0, "fire")
        end
    end
end

return level
