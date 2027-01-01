-- The guild and its jobs (design 0050, D6, D7, D9): the guildmaster who gives and pays
-- them, the villagers, what a job puts on a dungeon's floor, and how one is done.
--
-- The world is keep.world; the adventurer is `game`, whose `jobs` lists the ids of the
-- jobs they took. keep.board is the settlement whose board the player has open.

local creatures = require("creatures")
local items = require("items")
local amulet = require("amulet")
local days = require("days")
local history = require("history")
local gear = require("gear")
local magic = require("magic")

local guild = {}

guild.most = 3 -- jobs an adventurer holds at once (D7)

local person = { material = "flesh", width = 6, height = 14, step = 4, max_speed = 45, figure = "person" }

creatures.kinds.guildmaster = {
    name = "guildmaster",
    def = person,
    side = "people", gold = 0, verb = "hits",
    health = 80, reach = 3, harm = 12, sight = 200, darkvision = 10, flee = 0, drop = 14,
    mind = { goals = { "kill", "rest" }, actions = { "chase", "strike", "wait" } },
}

-- A villager (D9): flees what would hurt it, follows the player who found it, and
-- otherwise walks about its street.
creatures.kinds.villager = {
    name = "villager",
    def = person,
    side = "people", gold = 5, verb = "hits",
    health = 20, reach = 3, harm = 3, sight = 140, darkvision = 10, flee = 1000, drop = 14,
    mind = { goals = { "survive", "follow", "rest" }, actions = { "flee", "keep_up", "wander", "wait" } },
}

local function here()
    return keep.world
end

local function settlement_of(number)
    return here().index.settlements[number]
end

-- The guildmaster: opens the board, pays for the jobs done, and records the deeds not yet
-- told to a guild (design 0054, D7).
creatures.kinds.guildmaster.talk = function(game, _, c)
    if c.grudges.player then
        return "The guildmaster: \"Get out of my hall!\""
    end
    keep.board = c.settlement
    local paid = guild.pay(game, c.settlement)
    if paid then
        return paid
    end
    return "The guildmaster: \"Here is what " .. settlement_of(c.settlement).name .. " needs.\""
end

-- What a retired adventurer says of themself (design 0051, D8): their title (design 0054,
-- D6), their greatest deed, and their jobs, from the history.
local function retired_words(name, run, title)
    local lines = history.of(here().history or {}, run)
    local best, jobs = nil, 0
    for _, line in ipairs(lines) do
        if line.kind == "job" then
            jobs = jobs + 1
        elseif line.said and line.confirmed ~= false and (not best or line.worth > best.worth) then
            best = line
        end
    end
    local said = best and ("On day " .. (best.day + 1) .. " I " .. best.said .. ".")
        or "I have done my share."
    if jobs > 0 then
        said = said .. " I did " .. jobs .. (jobs == 1 and " job" or " jobs") .. " for the guild, too."
    end
    return name .. (title and (", " .. title) or "") .. ": \"" .. said .. " Now I rest.\""
end

-- A villager: one lost comes along; one at home says what is new, and an adventurer who
-- retired here what they did.
creatures.kinds.villager.talk = function(game, _, c)
    local name = c.named or "The villager"
    if c.grudges.player then
        return name .. ": \"Help! Leave me alone!\""
    end
    if c.lost then
        c.leader, c.side, c.waiting = "player", "player", nil
        return name .. ": \"You found me! Take me home, please.\""
    end
    local s = c.settlement and settlement_of(c.settlement)
    for _, p in ipairs(s and s.named or {}) do
        if p.name == c.named and p.retired then
            return retired_words(name, p.retired, p.title)
        end
    end
    local line = s and s.news[1]
    if line then
        return name .. ": \"Have you heard? " .. line.text .. "\""
    end
    return name .. ": \"Good day to you.\""
end

-- Takes the job for the adventurer, if they hold fewer than the most.
function guild.take(game, id)
    local job = here().index.jobs[id]
    game.jobs = game.jobs or {}
    if not job or job.taker then
        return "That job is taken."
    end
    local held = 0
    for _, j in ipairs(game.jobs) do
        if here().index.jobs[j] then
            held = held + 1
        end
    end
    if held >= guild.most then
        return "You hold " .. guild.most .. " jobs already."
    end
    job.taker, job.taker_name = game.run, game.name
    game.jobs[#game.jobs + 1] = id
    return "You take the job: " .. days.describe(job) .. "."
end

-- The jobs the adventurer holds, which still stand.
function guild.held(game)
    local out = {}
    for _, id in ipairs(game.jobs or {}) do
        local job = here().index.jobs[id]
        if job and job.taker == game.run then
            out[#out + 1] = job
        end
    end
    return out
end

-- Whether the pack holds the job's thing.
local function carried(game, job)
    for slot = 1, items.slots do
        local item = game.pack[slot]
        if item and item.class == "keepsake" and item.job == job.id then
            return slot
        end
    end
end

-- Pays for the jobs of this settlement the adventurer has done (D7): a rescue whose
-- villager came home, a recovery whose thing they carry, a clearing whose monsters are
-- slain. A job is a deed the guild records as it pays (design 0054, D7), and the
-- adventurer's other deeds not yet told to a guild are recorded too. Returns what the
-- guildmaster says, or nil if there was nothing to pay or record.
function guild.pay(game, number)
    local total, count = 0, 0
    for _, job in ipairs(guild.held(game)) do
        if job.settlement == number then
            local slot = job.kind == "recover" and carried(game, job)
            if slot then
                game.pack[slot] = nil
                job.done = true
            end
            if job.done then
                total, count = total + job.reward, count + 1
                days.settle(here().index, job)
                local s = settlement_of(number)
                days.tell(s, days.of(here().index.clock),
                    (game.name or "An adventurer") .. " did this: " .. days.describe(job) .. ".")
                history.add(here(), { kind = "job", run = game.run, who = game.name, place = s.name,
                    worth = job.reward, confirmed = true,
                    text = game.name .. " did this for " .. s.name .. ": " .. days.describe(job) .. "." })
            end
        end
    end
    local told, worth = history.confirm(here(), game.run)
    if count == 0 and told == 0 then
        return nil
    end
    game.gold = game.gold + total
    local said = {}
    if count > 0 then
        said[#said + 1] = "Well done. " .. total .. " gold, as promised."
    end
    if told > 0 then
        said[#said + 1] = "I have recorded " .. (told == 1 and "your deed" or ("your " .. told .. " deeds"))
            .. ": your name is worth " .. worth .. " more to the guild."
    end
    return "The guildmaster: \"" .. table.concat(said, " ") .. "\""
end

-- On arriving in a settlement: a lost villager who came along is home, and their job
-- done.
function guild.arrive(game, number)
    for id, c in pairs(game.creatures) do
        if c.lost and c.settlement == number and c.leader == "player" then
            local job = here().index.jobs[c.job]
            if job then
                job.done = true
            end
            c.lost, c.job, c.leader, c.side = nil, nil, nil, "people"
            local s = settlement_of(number)
            for _, p in ipairs(s.named) do
                if p.name == c.named then
                    p.lost = nil
                end
            end
            game.message = c.named .. " is home. The guildmaster will pay you."
        end
    end
end

-- On a dungeon's floor, made or read: what its jobs lost there is put at one of its
-- marks, once; and a villager or a thing whose job is gone is taken away (D6).
function guild.place(game, dungeon, depth)
    local index = here().index
    for id, c in pairs(game.creatures) do
        if c.lost and c.leader ~= "player" and not index.jobs[c.job] then
            creatures.forget(game, id)
            world.remove_body(id)
        end
    end
    for id, item in pairs(game.amulets) do
        if item.class == "keepsake" and not index.jobs[item.job] then
            game.amulets[id] = nil
            world.remove_body(id)
        end
    end
    local marks = game.floor and game.floor.monsters or {}
    for _, jid in ipairs((function()
        local ids = {}
        for k in pairs(index.jobs) do
            ids[#ids + 1] = k
        end
        table.sort(ids)
        return ids
    end)()) do
        local job = index.jobs[jid]
        if job.dungeon == dungeon and job.floor == depth and not job.placed
            and (job.kind == "rescue" or job.kind == "recover") and #marks > 0 then
            local m = marks[(jid * 7) % #marks + 1]
            if job.kind == "rescue" then
                creatures.spawn(game, "villager", m.x, m.y,
                    { named = job.who, settlement = job.settlement, lost = true, job = jid })
            else
                amulet.spawn(game.amulets, { class = "keepsake", kind = "keepsake", labelled = true,
                    name = job.thing, job = jid, home = settlement_of(job.settlement).name },
                    m.x, m.y)
            end
            job.placed = true
        end
    end
end

-- A creature died (creatures.on_die): one of the dungeon's monsters counts toward its
-- threat, and toward the clearing jobs the adventurer holds for it.
function guild.died(game, c)
    if not here() then
        return
    end
    local index = here().index
    if c.lost then -- the villager to be rescued is dead: the job can't be done
        local job = index.jobs[c.job]
        local s = settlement_of(c.settlement)
        for _, p in ipairs(s.named) do
            if p.name == c.named then
                p.alive, p.lost = false, nil
                s.people = s.people - 1
            end
        end
        if job then
            days.settle(index, job)
            days.tell(s, days.of(index.clock), c.named .. " died in dungeon " .. job.dungeon .. ".")
        end
        return
    end
    if not game.dungeon or c.side ~= "monsters" then
        return
    end
    local d = index.dungeons[game.dungeon]
    if d then
        d.slain = d.slain + 1
    end
    for _, job in ipairs(guild.held(game)) do
        if job.kind == "clear" and job.dungeon == game.dungeon and not job.done then
            job.slain = job.slain + 1
            if job.slain >= job.count then
                job.done = true
                game.message = "Enough of dungeon " .. job.dungeon .. "'s monsters are slain: the "
                    .. "guild of " .. settlement_of(job.settlement).name .. " will pay you."
            end
        end
    end
end

-- The adventurer's run is over: their jobs go back on the board (D7).
function guild.release(game)
    for _, job in ipairs(guild.held(game)) do
        job.taker, job.taker_name = nil, nil
        if job.kind == "clear" then
            job.slain, job.done = 0, nil
        end
    end
    game.jobs = {}
end

-- The time a job has left: "4 days left", or none for one with no deadline (design 0051,
-- D7).
function guild.left(job, index)
    if not job.due then
        return "no deadline"
    end
    return (job.due - days.of(index.clock)) .. " days left"
end

-- The job to bring a dead adventurer's remains home (design 0051, D7): on the board of
-- their home, `number`, for the remains on floor `depth` of dungeon `dungeon`; paid as a
-- recovery of that depth, with no deadline. Returns the job.
function guild.remains_job(index, number, name, dungeon, depth)
    local job = { id = index.next_job, kind = "recover", settlement = number, dungeon = dungeon,
                  floor = depth, thing = "the remains of " .. name, placed = true,
                  reward = 20 + 15 * math.max(depth, 1) }
    index.next_job = index.next_job + 1
    index.jobs[job.id] = job
    return job
end

-- The board's window (D7), for on_ui: the settlement's jobs, the adventurer's, the news,
-- and retiring (design 0054, D1). Returns what was asked, for the next tick:
-- { what = "take", id }, { what = "pay" }, { what = "retire" }, { what = "retire_yes" },
-- { what = "retire_no" }, { what = "records" } or { what = "close" }. `retiring` is true
-- while the window asks whether to retire.
function guild.window(game, number, retiring)
    local index = here().index
    local s = index.settlements[number]
    local asked
    ui.window("The guild of " .. s.name, 340, 10)
    -- The tome has a tab of its own, where a scroll's spell is copied too (design 0057,
    -- D6, D7; design 0064, D3).
    if ui.tabs("guild", { "Guild", "Tome" }) == "Tome" then
        asked = magic.window(game, true, items.slots)
    else
        ui.text(days.of(index.clock) >= 0 and ("Day " .. (days.of(index.clock) + 1)) or "")
        local any = false
        local ids = {}
        for id in pairs(index.jobs) do
            ids[#ids + 1] = id
        end
        table.sort(ids)
        for _, id in ipairs(ids) do
            local job = index.jobs[id]
            if job.settlement == number then
                any = true
                ui.text(days.describe(job) .. ". " .. job.reward .. " gold, " .. guild.left(job, index) .. ".")
                if job.taker == game.run then
                    ui.text(job.done and "    Done: talk to the guildmaster to be paid." or "    Yours.")
                elseif job.taker then
                    ui.text("    Taken.")
                elseif ui.button("Take job " .. id) then
                    asked = { what = "take", id = id }
                end
            end
        end
        if not any then
            ui.text("No jobs today.")
        end
        if ui.button("Be paid for the jobs done") then
            asked = { what = "pay" }
        end
        -- Mending (design 0055, D7): what is worn, its wear taken away, for gold.
        local levels, cost = gear.mend_cost(game)
        if levels > 0 and ui.button("Mend what you wear, " .. cost .. " gold") then
            asked = { what = "mend" }
        end
        ui.text("News:")
        for i = 1, math.min(5, #s.news) do
            ui.text("  Day " .. (s.news[i].day + 1) .. ": " .. s.news[i].text)
        end
        ui.text("The world's honours:")
        history.honours_text(index.honours or {})
        history.retired_text(index.retired)
        if retiring then
            local reputation, untold = history.reputation(here().history, game.run)
            reputation = reputation + untold
            local home = game.home and index.settlements[game.home]
            ui.text("Retire " .. game.name .. " here, as " .. history.title(reputation, home and home.name)
                .. ", with a "
                .. "reputation of " .. reputation .. "? Deeds not yet recorded will be.")
            if ui.button("Yes, retire here") then
                asked = { what = "retire_yes" }
            end
            if ui.button("No, not yet") then
                asked = { what = "retire_no" }
            end
        elseif ui.button("Retire here") then
            asked = { what = "retire" }
        end
        if ui.button("The guild's records") then
            asked = { what = "records" }
        end
    end
    if ui.button("Close") then
        asked = { what = "close" }
    end
    return asked
end

return guild
