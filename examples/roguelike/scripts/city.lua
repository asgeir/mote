-- The lost city in the jungle (design 0071): a place wider than it is tall, crossed from
-- its edge on the jungle floor, under the canopy, through the ruins below, to a sanctum at
-- its far side, and left the way the player came (D2). It is laid out by the floor's
-- generator with a shape of its own (D3): 9 rooms across and 4 down, of city_rooms.lua,
-- its path going across, with holes between its rows for more than one way, and its
-- search rising as far as the guild's amulet lifts the player. It is drawn in the jungle,
-- place.settings.jungle (D4): moss on every wall, vines, pools. A goblin warband holds it
-- (D5). At the sanctum are a tablet and a vault (D6).

local floor = require("floor")
local place = require("place")
local random = require("random")
local city_rooms = require("city_rooms")

local city = {}

city.shape = { across = 9, down = 4, rooms = city_rooms, ends = city_rooms.ends, path = "across",
               loops = 1 / 3, rise = 8 }
city.chunks = { x = 23, y = 6 } -- 1472 by 384 cells: the rooms, and rock to their right
city.stream = 0x71000 -- the layout's own random numbers, apart from any floor's or temple's
city.threat = 3 -- the monsters and items are those of a dungeon's floor this deep
city.vault_level = 6 -- the vault's: a floor of depth 5 in a dungeon of threat 3 (D6)
city.worth = 150 -- reaching the sanctum, in the honours (design 0051, D2)
city.jungle = place.settings.jungle

function city.layout(seed)
    return floor.layout(seed, city.stream, city.shape)
end

-- The row of cells where the canopy ends: above it is outdoors.
function city.canopy_bottom()
    return city.jungle.outdoors.rows * floor.rows * floor.tile
end

-- The sanctum: a plinth of stone, low enough to step onto, where the player stands to
-- reach it; and an idol of gold on its left end, clear of where they stand.
local function sanctum(x, y)
    world.fill_rect(x - 9, y - 2, x + 3, y - 1, "stone")
    world.fill_rect(x - 9, y - 10, x - 6, y - 3, "gold")
end

-- No vines where the player arrives or at the sanctum: the cells of a box over the feet
-- at (x, y).
local function clear_vines(x, y)
    for cy = y - 32, y - 1 do
        for cx = x - 16, x + 16 do
            if world.material_at(cx, cy) == "vine" then
                world.fill_rect(cx, cy, cx, cy, "air")
            end
        end
    end
end

-- Makes the city in a cleared world, from its seed. Returns what the game keeps of it:
-- where the player starts, which is the way out; the sanctum; and the marks for items,
-- monsters, the vault and the chief, in cells.
function city.make(seed)
    world.clear(city.chunks.x, city.chunks.y)
    local layout = city.layout(seed)
    local r = random.new(seed, city.stream + 0x10000)
    local drawn = place.draw(layout, city.jungle, r)
    local info = { items = drawn.items, monsters = drawn.monsters, vault = drawn.vault,
                   chief = drawn.chief[1], canopy = drawn.edge }
    local sx, sy = floor.feet(layout.start.c, layout.start.r)
    info.start = { x = sx, y = sy }
    floor.archway(sx, sy)
    clear_vines(sx, sy)
    local ax, ay = floor.feet(layout.stairs.c, layout.stairs.r)
    info.sanctum = { x = ax, y = ay }
    clear_vines(ax, ay)
    sanctum(ax, ay)
    return info
end

return city
