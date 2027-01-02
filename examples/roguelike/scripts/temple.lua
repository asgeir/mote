-- The mountaintop temple (design 0052): a place taller than it is wide, climbed from the
-- mountain's snowy flank at its foot, through the temple's halls, to a shrine at its top.
-- It is laid out by the floor's generator with a shape of its own (D4): 3 rooms across and
-- 8 up, of temple_rooms.lua, its path climbing, and its search rising as far as the
-- guild's amulet lifts the player (design 0053, D6). At the shrine, the adventurer
-- chooses one of three blessings, for the rest of their life (D5).
--
-- What the mountain makes of the temple, its materials and its snow, is its setting
-- (design 0071, D4): place.settings.mountain, drawn by place.draw(). Where the temple's
-- site on the map is hills, it stands on a volcano instead, as the fire temple (design
-- 0081, D1): place.settings.volcano, with pools of lava and vents that pour it (D2).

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

-- The vents (design 0081, D2): each pours a cell of lava every `every` ticks while the
-- player is in the temple, and all stop while the place holds more than `budget` cells of
-- lava that hasn't set, counted every `counted` ticks. 0080's timing put a tick at 24 ms
-- in a Debug build with 2,400 cells of lava flowing.
temple.vent = { every = 2, budget = 2000, counted = 60 }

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

-- The row of cells where the flank starts: below it is outdoors. The volcano's flank is
-- as deep as the mountain's.
function temple.flank_top()
    return (temple.shape.down - temple.mountain.outdoors.rows) * floor.rows * floor.tile
end

-- The setting a temple place is drawn in: "mountain" or "volcano" (the map's `setting`).
function temple.setting(p)
    return place.settings[p and p.setting or "mountain"]
end

-- The shrine at the top: an altar of gold, low enough to step onto, under a lamp.
local function shrine(x, y)
    world.fill_rect(x - 4, y - 3, x + 3, y - 1, "gold")
    world.fill_rect(x - 1, y - 24, x, y - 23, "pitch")
end

-- Makes the temple in a cleared world, from its seed, in `setting` (temple.setting's; the
-- mountain if nil). Returns what the game keeps of it: where the player starts, which is
-- the way out, the shrine, the marks for items and monsters, and on the volcano its vents,
-- in cells.
function temple.make(seed, setting)
    setting = setting or temple.mountain
    world.clear(temple.chunks.x, temple.chunks.y)
    local layout = temple.layout(seed)
    local r = random.new(seed, temple.stream + 0x10000)
    local drawn = place.draw(layout, setting, r)
    local info = { items = drawn.items, monsters = drawn.monsters, flank = drawn.edge,
                   setting = setting.name }
    if setting == place.settings.volcano then
        info.vents = drawn.vents
    end

    local sx, sy = floor.feet(layout.start.c, layout.start.r)
    info.start = { x = sx, y = sy }
    floor.archway(sx, sy)
    local ax, ay = floor.feet(layout.stairs.c, layout.stairs.r)
    info.shrine = { x = ax, y = ay }
    shrine(ax, ay)
    return info
end

-- A tick of the vents (design 0081, D2), while the player is in the temple: `info` is
-- what temple.make returned, kept with the place, and `state` the game's own table for
-- whether they are shut, not kept: after a load they count again at once.
function temple.pour(info, state)
    if not info.vents or #info.vents == 0 then
        return
    end
    local tick = world.tick()
    if state.counted == nil or tick - state.counted >= temple.vent.counted then
        state.counted = tick
        state.shut = world.count("lava", { loose = true }) > temple.vent.budget
    end
    if state.shut or tick % temple.vent.every ~= 0 then
        return
    end
    for _, v in ipairs(info.vents) do
        -- One cell a vent, below its tile's top, if the air there is free: lava that has
        -- built up to the vent, or a character standing in it, stops it.
        local x = v.x + math.floor(tick / temple.vent.every) % 2 - 1
        if world.material_at(x, v.y) == "air" and world.body_at(x, v.y) == 0 then
            world.fill_rect(x, v.y, x, v.y, "lava")
        end
    end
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
