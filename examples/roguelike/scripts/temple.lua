-- The mountaintop temple (design 0052): a place taller than it is wide, climbed from the
-- mountain's snowy flank at its foot, through the temple's halls, to a shrine at its top.
-- It is laid out by the floor's generator with a shape of its own (D4): 3 rooms across and
-- 8 up, of temple_rooms.lua, its path climbing, and its search rising as far as the
-- guild's amulet lifts the player (design 0053, D6). At the shrine, the adventurer
-- chooses one of three blessings, for the rest of their life (D5).
--
-- What the mountain makes of the temple, its materials and its snow, is its setting
-- (design 0071, D4): place.settings.mountain, drawn by place.draw().

local floor = require("floor")
local place = require("place")
local random = require("random")
local temple_rooms = require("temple_rooms")
local magic = require("magic")

local temple = {}

temple.shape = { across = 3, down = 8, rooms = temple_rooms, path = "up", rise = 8 }
temple.chunks = { x = 8, y = 12 } -- 512 by 768 cells: the rooms, and rock to their right
temple.stream = 0x52000 -- the layout's own random numbers, apart from any floor's
temple.threat = 2 -- the monsters and items are those of a dungeon's floor this deep
temple.worth = 150 -- a blessing, in the honours (design 0051, D2)

-- The mountain (D6), the temple's setting (design 0071, D4): its flank outdoors at the
-- foot, with snow, and the halls of stone above.
temple.mountain = place.settings.mountain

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
    return (temple.shape.down - temple.mountain.outdoors.rows) * floor.rows * floor.tile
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
    local r = random.new(seed, temple.stream + 0x10000)
    local drawn = place.draw(layout, temple.mountain, r)
    local info = { items = drawn.items, monsters = drawn.monsters, flank = drawn.edge }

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
