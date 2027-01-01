-- A world's folder (design 0049, D8, D9): worlds/<name>/, with
--   map:     the tiles, plain data, written once when the world is made (D4);
--   index:   plain data, written last: the clock, each place's world file and what of it
--            lives in Lua, where the party is, and the adventurer, or none;
--   places/: a world file a place, the map's among them;
--   history: plain data, the world's history (design 0051), written before the index
--            when it has new lines.
--
-- A place is left by design 0048's order: its world to a new file, then the index naming
-- it, then its old file removed. A crash at any moment leaves an index whose files are
-- whole; on opening, `saves.tidy` removes the files the index doesn't name.

local map = require("map")
local settlement = require("settlement")
local days = require("days")
local history = require("history")

local worlds = {}

worlds.root = "worlds"

function worlds.folder(name)
    return worlds.root .. "/" .. name
end

-- The worlds kept, newest first: each one's folder, name, clock, and whether an
-- adventurer is in it.
function worlds.list()
    local out = {}
    for _, entry in ipairs(saves.list(worlds.root)) do
        if entry.kind == "folder" then
            local index = saves.read_data(entry.name .. "/index")
            if index then
                out[#out + 1] = { folder = entry.name, name = index.name, clock = index.clock,
                                  adventurer = index.adventurer ~= nil }
            end
        end
    end
    return out
end

-- Writes the index: after the place files it names.
function worlds.write_index(w)
    return saves.write_data(w.folder .. "/index", w.index)
end

-- The world as it is, written as the place `place` left, with `kept`, what of it lives
-- in Lua. The world's history goes before it, if it has new lines (design 0051, D3), and
-- the index after it, with what the caller set in it. The file's name, or nil and a
-- message, with the place's files as they were.
function worlds.leave(w, place, kept)
    local wrote, why = history.write(w)
    if not wrote then
        return nil, why
    end
    local file, err = saves.write_world(w.folder .. "/places/" .. place)
    if not file then
        return nil, err
    end
    local was = w.index.places[place]
    w.index.places[place] = { file = file, kept = kept }
    local ok, failed = worlds.write_index(w)
    if not ok then
        w.index.places[place] = was
        saves.remove(file)
        return nil, failed
    end
    if was then
        saves.remove(was.file)
    end
    return file
end

-- The place `place` read into the world, if it was ever left: what of it lives in Lua (or
-- an empty table), or nil if it is new and is to be made.
function worlds.enter(w, place)
    local p = w.index.places[place]
    if not p then
        return nil
    end
    assert(saves.read_world(p.file))
    return p.kept or {}
end

-- A new world from the seed (D3): its map made and drawn, and written with its index.
function worlds.create(seed)
    -- Timed by `sonde marks --legs lua.world.start,lua.world.done` (design 0064, D2).
    mark("lua.world.start", seed)
    local t = map.make(seed)
    local s = t.seed
    local name = map.name(s)
    while saves.read_data(worlds.folder(name) .. "/index") do -- a name taken: the next
        s = s + 1
        name = map.name(s)
    end
    local w = { folder = worlds.folder(name), map = t,
                index = { version = 1, name = name, seed = t.seed, clock = 8 * 60, ticks = 0,
                          places = {}, found = {}, won = {}, adventurers = 0 } }
    settlement.summaries(w) -- design 0050
    settlement.tower(w) -- design 0072
    w.index.day = days.of(w.index.clock)
    history.read(w)
    assert(saves.write_data(w.folder .. "/map", t))
    map.draw(t)
    assert(worlds.leave(w, "map"))
    mark("lua.world.done", seed)
    return w
end

-- A world read from its folder, with the files its index doesn't name tidied away; or nil
-- and a message.
function worlds.open(folder)
    local index, err = saves.read_data(folder .. "/index")
    if not index then
        return nil, err
    end
    local t, failed = saves.read_data(folder .. "/map")
    if not t then
        return nil, failed
    end
    local keep = {}
    for _, p in pairs(index.places) do
        keep[#keep + 1] = p.file
    end
    saves.tidy(folder .. "/places", keep)
    map.settle(t) -- a world made before design 0050: its camps are settlements
    local w = { folder = folder, map = t, index = index }
    settlement.summaries(w)
    settlement.tower(w) -- a world made before design 0072: its tower's blight
    index.day = index.day or days.of(index.clock)
    history.read(w)
    return w
end

-- The clock as text: "day 3, 14:05". The day turns at 06:00, as the guild's and the
-- history's days do (days.of): from midnight to then is still the day before.
function worlds.time(minutes)
    local day = days.of(minutes) + 1
    local m = minutes % (24 * 60)
    return ("day %d, %02d:%02d"):format(day, math.floor(m / 60), m % 60)
end

return worlds
