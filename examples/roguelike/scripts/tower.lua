-- The necromancer's tower (design 0072): a place taller than any other, climbed from the
-- blighted marsh at its foot, through its halls, to the necromancer's room at its top
-- (D2). It is laid out by the floor's generator with a shape of its own: 2 rooms across
-- and 10 up, of tower_rooms.lua, its path climbing, and its search rising as far as the
-- guild's amulet lifts the player (design 0053, D6). It is drawn in the blighted marsh,
-- place.settings.blight (D3): heaps of bone in its rooms. Skeletons hold it, and the
-- necromancer at the top raises more from the bone (D4). At the top are his tablet and
-- himself (D7).

local floor = require("floor")
local place = require("place")
local random = require("random")
local tower_rooms = require("tower_rooms")

local tower = {}

tower.shape = { across = 2, down = 10, rooms = tower_rooms, ends = tower_rooms.ends, path = "up",
                rise = 8 }
tower.chunks = { x = 6, y = 15 } -- 384 by 960 cells: the rooms, and rock to their right
tower.stream = 0x72000 -- the layout's own random numbers, apart from any other place's
tower.threat = 2 -- the items are those of a dungeon's floor this deep, as the temple's
tower.worth = 150 -- the necromancer slain, in the honours (design 0051, D2)
tower.blight = place.settings.blight

function tower.layout(seed)
    return floor.layout(seed, tower.stream, tower.shape)
end

-- The row of cells where the marsh at the foot starts: below it is outdoors.
function tower.foot_top()
    return (tower.shape.down - tower.blight.outdoors.rows) * floor.rows * floor.tile
end

-- Makes the tower in a cleared world, from its seed. Returns what the game keeps of it:
-- where the player starts, which is the way out; the top, where the tablet is; and the
-- marks for items, monsters and the necromancer, in cells.
function tower.make(seed)
    world.clear(tower.chunks.x, tower.chunks.y)
    local layout = tower.layout(seed)
    local r = random.new(seed, tower.stream + 0x10000)
    local drawn = place.draw(layout, tower.blight, r)
    local info = { items = drawn.items, monsters = drawn.monsters, necromancer = drawn.chief[1],
                   foot = drawn.edge }
    local sx, sy = floor.feet(layout.start.c, layout.start.r)
    info.start = { x = sx, y = sy }
    floor.archway(sx, sy)
    local tx, ty = floor.feet(layout.stairs.c, layout.stairs.r)
    info.top = { x = tx, y = ty }
    return info
end

return tower
