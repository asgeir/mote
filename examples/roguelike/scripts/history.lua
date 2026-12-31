-- The world's history (design 0051): a line for each thing worth remembering, with its
-- day, kept whole in a file of its own in the world's folder (D2, D3); the ten worthiest
-- deeds, its honours, in the index; and the chronicle that shows them (D4).
--
-- A line: { day, kind, run, who, place, text, worth }. `run` is the adventurer's number,
-- or nil for a line about the world's settlements; `worth` is above 0 for a deed (D2):
-- a job done is worth its gold, a win 100 a point of the dungeon's threat.

local days = require("days")

local history = {}

history.honoured = 10 -- the deeds the index keeps (D2)
history.per_threat = 100 -- a win's worth, a point of its dungeon's threat (D2)

local function file(folder)
    return folder .. "/history"
end

-- The world's history read from its folder: none for a world made before design 0051.
function history.read(w)
    w.history = saves.read_data(file(w.folder)) or {}
    w.history_unwritten = false
    w.index.honours = w.index.honours or {}
end

-- Writes the history, if it has new lines, before the index (D3). True, or nil and a
-- message.
function history.write(w)
    if not w.history_unwritten then
        return true
    end
    local ok, err = saves.write_data(file(w.folder), w.history)
    if ok then
        w.history_unwritten = false
    end
    return ok, err
end

-- A deed in the honours, which keep the worthiest, ties to the earlier.
local function honour(index, line)
    local list = index.honours
    local at = #list + 1
    for i, h in ipairs(list) do
        if line.worth > h.worth then
            at = i
            break
        end
    end
    if at <= history.honoured then
        table.insert(list, at, { day = line.day, who = line.who, text = line.text,
                                 worth = line.worth })
        while #list > history.honoured do
            table.remove(list)
        end
    end
end

-- Adds a line to `w`'s history: `line` has kind and text, and day (today if none), run,
-- who, place and worth where they apply. Returns the line.
function history.add(w, line)
    line.day = line.day or days.of(w.index.clock)
    line.worth = line.worth or 0
    w.history = w.history or {}
    w.history[#w.history + 1] = line
    w.history_unwritten = true
    if line.worth > 0 then
        honour(w.index, line)
    end
    return line
end

-- What the adventurer `run` did, in order.
function history.of(lines, run)
    local out = {}
    for _, line in ipairs(lines) do
        if line.run == run then
            out[#out + 1] = line
        end
    end
    return out
end

-- The adventurers in the history, newest first: each one's run, name, home, the days from
-- setting out to the last line, how it ended ("killed", "won" or nil, still out) and the
-- worth of their deeds.
function history.adventurers(lines)
    local by, out = {}, {}
    for _, line in ipairs(lines) do
        if line.run then
            local a = by[line.run]
            if not a then
                a = { run = line.run, name = line.who, home = line.place, first = line.day,
                      worth = 0 }
                by[line.run] = a
                out[#out + 1] = a
            end
            a.last = line.day
            a.worth = a.worth + line.worth
            if line.kind == "killed" or line.kind == "won" then
                a.ended = line.kind
            end
        end
    end
    table.sort(out, function(a, b)
        return a.run > b.run
    end)
    return out
end

local function dated(line)
    return "Day " .. (line.day + 1) .. ": " .. line.text
end

-- The chronicle's window (D4), for on_ui. `c` is what it shows, kept in keep.chronicle:
-- { name, lines, honours, tab = "adventurers", "world" or "honours", run }. Returns what
-- was asked, for the next tick: { what = "tab", tab }, { what = "run", run } or
-- { what = "close" }.
function history.window(c)
    local asked
    ui.window("The history of " .. c.name, 340, 230)
    for _, tab in ipairs({ { "adventurers", "Adventurers" }, { "world", "The world" },
                           { "honours", "Honours" } }) do
        if ui.button((c.tab == tab[1] and "> " or "  ") .. tab[2]) then
            asked = { what = "tab", tab = tab[1] }
        end
    end
    if c.tab == "adventurers" then
        local list = history.adventurers(c.lines)
        if #list == 0 then
            ui.text("No adventurer has set out yet.")
        end
        for _, a in ipairs(list) do
            local ended = a.ended == "killed" and "killed" or (a.ended == "won" and "won"
                or "still out")
            local lived = a.last - a.first + 1
            local label = a.name .. ": " .. lived .. (lived == 1 and " day, " or " days, ") .. ended .. (a.worth > 0 and (", deeds worth " .. a.worth) or "")
            if ui.button((c.run == a.run and "> " or "  ") .. label) then
                asked = { what = "run", run = a.run }
            end
            if c.run == a.run then
                for _, line in ipairs(history.of(c.lines, a.run)) do
                    ui.text("    " .. dated(line))
                end
            end
        end
    elseif c.tab == "world" then
        local any = false
        for i = #c.lines, 1, -1 do
            local line = c.lines[i]
            if not line.run then
                any = true
                ui.text(dated(line))
            end
        end
        if not any then
            ui.text("Nothing has happened yet.")
        end
    else
        history.honours_text(c.honours)
    end
    if ui.button("Close the history") then
        asked = { what = "close" }
    end
    return asked
end

-- The honours as lines of text, for the chronicle and the guild's window.
function history.honours_text(honours)
    if #honours == 0 then
        ui.text("No deeds yet.")
    end
    for i, h in ipairs(honours) do
        ui.text(i .. ". " .. dated(h) .. " (" .. h.worth .. ")")
    end
end

-- What a chronicle shows of the world `w`, which may be one not opened, by its folder:
-- read from its files.
function history.chronicle(name, folder, lines, honours)
    if not lines then
        local index = saves.read_data(folder .. "/index") or {}
        lines = saves.read_data(file(folder)) or {}
        honours = index.honours or {}
    end
    return { name = name, lines = lines, honours = honours or {}, tab = "adventurers" }
end

return history
