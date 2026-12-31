-- The world's history (design 0051): a line for each thing worth remembering, with its
-- day, kept whole in a file of its own in the world's folder (D2, D3); the ten worthiest
-- deeds, its honours, in the index; and the chronicle that shows them (D4).
--
-- A line: { day, kind, run, who, place, text, worth, confirmed }. `run` is the
-- adventurer's number, or nil for a line about the world's settlements; `worth` is above 0
-- for a deed (D2): a job done is worth its gold, an amulet carried out 100 a point of the
-- dungeon's threat.
--
-- A deed counts only once a guild records it (design 0054, D7): it is added with
-- `confirmed = false`, and `history.confirm` confirms an adventurer's at a guild. One
-- never confirmed, of an adventurer who died, is a rumour. A line with no `confirmed`,
-- from a world made before design 0054, counts as confirmed. Reputation is the sum of an
-- adventurer's confirmed deeds (design 0054, D6).

local days = require("days")

local history = {}

history.honoured = 10 -- the deeds the index keeps (D2)
history.per_threat = 100 -- a win's worth, a point of its dungeon's threat (D2)
history.retired_kept = 10 -- the retired adventurers the index keeps (design 0054, D6)
-- The titles of the retired (design 0054, D6): the least reputation for each.
history.titles = {
    { 1500, "a legend" },
    { 700, "a hero of their home" },
    { 300, "a veteran" },
    { 100, "an adventurer of the guild" },
    { 0, "a sellsword" },
}

local function file(folder)
    return folder .. "/history"
end

-- Whether the line counts toward reputation and the honours: a deed a guild recorded.
local function counted(line)
    return line.worth > 0 and line.confirmed ~= false
end

-- The world's history read from its folder: none for a world made before design 0051.
-- A world made before design 0054 has its roll of the retired filled from it.
function history.read(w)
    w.history = saves.read_data(file(w.folder)) or {}
    w.history_unwritten = false
    w.index.honours = w.index.honours or {}
    if not w.index.retired then
        w.index.retired = {}
        for _, line in ipairs(w.history) do
            if line.kind == "retired" and line.run then
                local reputation = history.reputation(w.history, line.run)
                history.enrol(w.index, { run = line.run, name = line.who, home = line.place,
                                         title = history.title(reputation, line.place),
                                         reputation = reputation })
            end
        end
    end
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
-- A deed is unconfirmed unless `line.confirmed` is true (design 0054, D7).
function history.add(w, line)
    line.day = line.day or days.of(w.index.clock)
    line.worth = line.worth or 0
    if line.worth > 0 and line.confirmed ~= true then
        line.confirmed = false
    end
    w.history = w.history or {}
    w.history[#w.history + 1] = line
    w.history_unwritten = true
    if counted(line) then
        honour(w.index, line)
    end
    return line
end

-- A guild records the adventurer `run`'s deeds not yet confirmed (design 0054, D7): each
-- counts from now, and goes in the honours. Returns how many, and their worth.
function history.confirm(w, run)
    local count, worth = 0, 0
    for _, line in ipairs(w.history or {}) do
        if line.run == run and line.confirmed == false then
            line.confirmed = true
            honour(w.index, line)
            count, worth = count + 1, worth + line.worth
        end
    end
    if count > 0 then
        w.history_unwritten = true
    end
    return count, worth
end

-- The adventurer `run`'s reputation, the worth of their confirmed deeds, and the worth of
-- those not yet told to a guild (design 0054, D6, D7).
function history.reputation(lines, run)
    local reputation, untold = 0, 0
    for _, line in ipairs(lines or {}) do
        if line.run == run and line.worth > 0 then
            if counted(line) then
                reputation = reputation + line.worth
            else
                untold = untold + line.worth
            end
        end
    end
    return reputation, untold
end

-- The title a reputation earns on retiring (design 0054, D6), with `home`, the name of the
-- adventurer's home, if given, in place of "their home".
function history.title(reputation, home)
    local title = history.titles[#history.titles][2]
    for _, t in ipairs(history.titles) do
        if reputation >= t[1] then
            title = t[2]
            break
        end
    end
    return home and (title:gsub("their home", home)) or title
end

-- Puts a retired adventurer on the index's roll, which keeps the ten with the most
-- reputation, ties to the earlier (design 0054, D6). `entry` is
-- { run, name, home, title, reputation }.
function history.enrol(index, entry)
    index.retired = index.retired or {}
    local list = index.retired
    local at = #list + 1
    for i, r in ipairs(list) do
        if entry.reputation > r.reputation then
            at = i
            break
        end
    end
    if at <= history.retired_kept then
        table.insert(list, at, entry)
        while #list > history.retired_kept do
            table.remove(list)
        end
    end
end

-- A line as the chronicle shows it: a deed not confirmed is a rumour if its adventurer
-- died, and not yet told if they live (design 0054, D7).
function history.told(line, ended)
    if line.confirmed ~= false then
        return line.text
    end
    if ended == "killed" then
        return "It is rumoured that " .. line.text
    end
    return line.text .. " (not yet told to a guild)"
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
-- setting out to the last line, how it ended ("killed", "retired" or nil, still out) and
-- their reputation, the worth of their confirmed deeds.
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
            if counted(line) then
                a.worth = a.worth + line.worth
            end
            if line.kind == "killed" or line.kind == "retired" then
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
    -- Tabs (design 0064, D3): the one shown is drawn, and told, so that c.tab follows it.
    local keys = { Adventurers = "adventurers", ["The world"] = "world", Honours = "honours" }
    local tab = keys[ui.tabs("history", { "Adventurers", "The world", "Honours" })]
    if tab ~= c.tab then
        asked = { what = "tab", tab = tab }
    end
    if tab == "adventurers" then
        local list = history.adventurers(c.lines)
        if #list == 0 then
            ui.text("No adventurer has set out yet.")
        end
        for _, a in ipairs(list) do
            local ended = a.ended == "killed" and "killed" or (a.ended == "retired" and "retired"
                or "still out")
            local lived = a.last - a.first + 1
            local label = a.name .. ": " .. lived .. (lived == 1 and " day, " or " days, ") .. ended
                .. (a.worth > 0 and (", reputation " .. a.worth) or "")
            if ui.button((c.run == a.run and "> " or "  ") .. label) then
                asked = { what = "run", run = a.run }
            end
            if c.run == a.run then
                for _, line in ipairs(history.of(c.lines, a.run)) do
                    ui.text("    Day " .. (line.day + 1) .. ": " .. history.told(line, a.ended))
                end
            end
        end
    elseif tab == "world" then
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
        history.retired_text(c.retired)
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

-- The roll of the retired as lines of text (design 0054, D6).
function history.retired_text(retired)
    ui.text("The guild's roll of the retired:")
    if #(retired or {}) == 0 then
        ui.text("No one has retired yet.")
    end
    for i, r in ipairs(retired or {}) do
        ui.text(i .. ". " .. r.name .. ", " .. r.title .. ", retired to " .. r.home .. " (" .. r.reputation .. ")")
    end
end

-- What a chronicle shows of the world `w`, which may be one not opened, by its folder:
-- read from its files.
function history.chronicle(name, folder, lines, honours, retired)
    if not lines then
        local index = saves.read_data(folder .. "/index") or {}
        lines = saves.read_data(file(folder)) or {}
        honours, retired = index.honours or {}, index.retired
    end
    return { name = name, lines = lines, honours = honours or {}, retired = retired or {},
             tab = "adventurers" }
end

return history
