-- The world's days (design 0050, D4, D5, D10): once a game day, at 06:00, every dungeon's
-- and every settlement's summary is stepped by the rules below, whether or not the
-- player is there. A trouble that starts posts a job on its settlement's board (D6); one
-- that fills has its cost. What a player would want to know goes in the news.
--
-- A trouble: { kind = "rescue", "recover" or "clear", clock, size, dungeon, job, who }.
-- A job, in index.jobs by its id: { id, kind, settlement, dungeon, floor, reward, due,
-- who or thing, count and slain for a clear, taker (the adventurer's number), done,
-- placed }.

local random = require("random")
local map = require("map")

local days = {}

-- Where a day's step tells the world's history what happened (design 0051, D2): a
-- function of a line, set for the length of a catch_up, or nil.
local record

-- The adventurer's reputation, for the tower's grace (design 0072, D5): set for the
-- length of a catch_up.
local renown = 0

-- The rules' numbers (D5): tuning is editing these.
days.rules = {
    threat_every = 3, -- days for a dungeon's threat to grow by 1
    threat_max = 10,
    slain_per_threat = 5, -- monsters slain on a dungeon's floors to take 1 off its threat
    threat_per_safety = 3, -- the threat near a settlement that costs it 1 safety a day
    safe = 3, -- a neighbour safer than this trades with a settlement
    eaten = 1, -- stores a settlement uses up a day
    raid_takes = 3, -- stores a raid takes when its clock fills
    lost_takes = 2, -- stores lost when a recover trouble's clock fills
    fill_chance = 0.5, -- that an open trouble fills a segment in a day
    start_chance = 0.3, -- that a settlement less than safe starts a trouble in a day
    troubles = 3, -- the most a settlement has open
    sizes = { 4, 6, 8 }, -- a trouble's clock
    deadline = { 5, 15 }, -- days to do a job
    news = 10, -- the lines a settlement keeps
    catch_up = 30, -- the most days stepped one by one; past it, one step does the rest
    -- The necromancer's blight (design 0072, D5, D7).
    blight_grace = 30, -- the day the grace ends, if no adventurer is renowned enough first
    blight_renown = 300, -- the reputation that ends it: "a veteran"
    blight_spread = 0.3, -- that a clean tile beside the blight is taken in a day
    blight_clear = 0.6, -- that a blighted tile beside a clean one clears, once he is slain
    lift_reward = 200, -- the guild's job to slay him
}

-- The day of a time on the clock: it turns at 06:00. The clock starts at 08:00 of day 0.
function days.of(clock)
    return math.floor((clock - 6 * 60) / (24 * 60))
end

local function clamp(v, lo, hi)
    return math.max(lo, math.min(hi, v))
end

-- Keys of a table in order, for steps that don't depend on pairs' order.
local function sorted(t)
    local out = {}
    for k in pairs(t) do
        out[#out + 1] = k
    end
    table.sort(out)
    return out
end

-- A line of news in the settlement `s` (D10); told to its neighbours the next day unless
-- it was heard from one.
function days.tell(s, day, text, heard)
    table.insert(s.news, 1, { day = day, text = text })
    while #s.news > days.rules.news do
        table.remove(s.news)
    end
    if not heard then
        s.told[#s.told + 1] = text
    end
end

local things = { "ledger", "locket", "ring", "seal", "pipe", "spoon", "bell", "brooch" }

-- A job for the trouble, on the board of `s` (D6).
local function post(index, s, trouble, day, r)
    local job = { id = index.next_job, kind = trouble.kind, settlement = s.number,
                  dungeon = trouble.dungeon, floor = r:int(1, 4),
                  due = day + r:int(days.rules.deadline[1], days.rules.deadline[2]) }
    index.next_job = index.next_job + 1
    if job.kind == "rescue" then
        job.who = trouble.who
        job.reward = 30 + 20 * job.floor
    elseif job.kind == "recover" then
        job.thing = trouble.who:match("^(%a+)") .. "'s " .. r:pick(things)
        job.reward = 20 + 15 * job.floor
    else
        local threat = index.dungeons[job.dungeon].threat
        job.count = 3 + math.floor(threat / 2)
        job.slain = 0
        job.reward = 10 * job.count
    end
    index.jobs[job.id] = job
    trouble.job = job.id
    return job
end

-- Where a job's floor is: "floor 3 of dungeon 2", or its first level, floor 0, where a
-- dead adventurer's remains may lie (design 0051).
local function on_floor(job)
    return (job.floor == 0 and "the first level" or ("floor " .. job.floor)) .. " of dungeon "
        .. job.dungeon
end

-- The job's words, for the board and the news.
function days.describe(job)
    if job.kind == "rescue" then
        return "Find " .. job.who .. ", lost on " .. on_floor(job)
    elseif job.kind == "recover" then
        return "Bring back " .. job.thing .. ", lost on " .. on_floor(job)
    elseif job.kind == "lift" then
        return "Lift the blight: slay the necromancer"
    end
    return "Slay " .. job.count .. " of dungeon " .. job.dungeon .. "'s monsters"
end

-- A villager at home, alive, to be lost.
local function at_home(s, r)
    local home = {}
    for _, p in ipairs(s.named) do
        if p.alive and not p.lost then
            home[#home + 1] = p
        end
    end
    return #home > 0 and r:pick(home) or nil
end

-- A new trouble in `s`, from its threats: monsters from the most threatening dungeon
-- near it, a villager lost or a thing lost on the way to one.
local function start(index, s, day, r)
    if #s.near == 0 then
        return
    end
    local worst = s.near[1]
    for _, n in ipairs(s.near) do
        if index.dungeons[n.dungeon].threat > index.dungeons[worst.dungeon].threat then
            worst = n
        end
    end
    local trouble = { clock = 0, size = r:pick(days.rules.sizes) }
    local roll = r:next()
    local person = at_home(s, r)
    if index.dungeons[worst.dungeon].threat >= 3 and roll < 0.4 then
        trouble.kind, trouble.dungeon = "clear", worst.dungeon
    elseif person and roll < 0.75 then
        trouble.kind, trouble.dungeon, trouble.who = "rescue", r:pick(s.near).dungeon, person.name
        person.lost = true
    else
        local owner = at_home(s, r) or s.named[1]
        trouble.kind, trouble.dungeon, trouble.who = "recover", r:pick(s.near).dungeon, owner.name
    end
    s.troubles[#s.troubles + 1] = trouble
    local job = post(index, s, trouble, day, r)
    days.tell(s, day, days.describe(job) .. ": the guild pays " .. job.reward .. " gold.")
end

local function person_named(s, name)
    for _, p in ipairs(s.named) do
        if p.name == name then
            return p
        end
    end
end

-- A trouble whose clock is full has its cost (D5), and closes.
local function cost(index, s, trouble, day, r)
    if trouble.kind == "rescue" then
        local p = person_named(s, trouble.who)
        if p then
            p.alive = false
            s.people = s.people - 1
        end
        days.tell(s, day, trouble.who .. " was never found.")
        if record then
            record({ kind = "lost", day = day, place = s.name, text = trouble.who .. " of " .. s.name
                .. " was lost in dungeon " .. trouble.dungeon .. " and never found." })
        end
    elseif trouble.kind == "recover" then
        s.stores = clamp(s.stores - days.rules.lost_takes, 0, 10)
        days.tell(s, day, "Without " .. (index.jobs[trouble.job] and index.jobs[trouble.job].thing
            or "what was lost") .. ", " .. s.name .. " is poorer.")
    else
        s.stores = clamp(s.stores - days.rules.raid_takes, 0, 10)
        local p = at_home(s, r)
        if p then
            p.alive = false
            s.people = s.people - 1
        end
        local text = "Monsters from dungeon " .. trouble.dungeon .. " raided " .. s.name
            .. (p and (": " .. p.name .. " was killed.") or ".")
        days.tell(s, day, text)
        if record then
            record({ kind = "raid", day = day, place = s.name, text = text })
        end
    end
    if trouble.job then
        index.jobs[trouble.job] = nil
    end
end

-- Closes the trouble whose job is done (D6), as the guild pays for it.
function days.settle(index, job)
    local s = index.settlements[job.settlement]
    for i, t in ipairs(s.troubles) do
        if t.job == job.id then
            table.remove(s.troubles, i)
            break
        end
    end
    if job.kind == "rescue" then
        local p = person_named(s, job.who)
        if p then
            p.lost = nil
        end
    elseif job.kind == "clear" then
        local d = index.dungeons[job.dungeon]
        d.threat = math.max(0, d.threat - 2)
    end
    index.jobs[job.id] = nil
end

local function step_dungeon(index, number, d, day)
    if index.won[number] then
        d.threat = math.max(0, d.threat - 1) -- its amulet is out: it quietens
        return
    end
    if day % days.rules.threat_every == 0 then
        d.threat = math.min(days.rules.threat_max, d.threat + 1)
    end
    while d.slain >= days.rules.slain_per_threat do
        d.slain = d.slain - days.rules.slain_per_threat
        d.threat = math.max(0, d.threat - 1)
    end
end

-- The tiles beside tile `i`, by index: across and down, on the map (design 0049).
local map_width, map_height = map.width, map.height
local function beside(i)
    local x, y = (i - 1) % map_width, math.floor((i - 1) / map_width)
    local out = {}
    if x > 0 then
        out[#out + 1] = i - 1
    end
    if x < map_width - 1 then
        out[#out + 1] = i + 1
    end
    if y > 0 then
        out[#out + 1] = i - map_width
    end
    if y < map_height - 1 then
        out[#out + 1] = i + map_width
    end
    return out
end

-- Whether the settlement numbered `n` is on a blighted tile (design 0072, D6).
local function blighted(index, n)
    local tower = index.tower
    return tower ~= nil and tower.towns[n] ~= nil and tower.blight[tower.towns[n]] ~= nil
end
days.blighted = blighted

-- The nearest settlement to the tower, by number: whose news says the grace has ended.
local function nearest_town(tower)
    local best, best_d
    local tx, ty = (tower.tile - 1) % map_width, math.floor((tower.tile - 1) / map_width)
    for _, n in ipairs(sorted(tower.towns)) do
        local i = tower.towns[n]
        local d = math.abs((i - 1) % map_width - tx) + math.abs(math.floor((i - 1) / map_width) - ty)
        if not best_d or d < best_d then
            best, best_d = n, d
        end
    end
    return best
end

-- The blight's day (design 0072, D5, D7): the grace ends when the adventurer is renowned
-- enough or the world old enough, and then the blight spreads from the tower's tile, a
-- tile's edge at a time, until the necromancer is slain; then it recedes. Each tile is
-- judged on the day's start, so their order doesn't matter. Settlements newly blighted or
-- cleared have their news, and the first blighted has the guild's job to lift it.
local function step_tower(index, day)
    local tower, rules = index.tower, days.rules
    if not tower.woke and not tower.slain then
        if renown < rules.blight_renown and day < rules.blight_grace then
            return
        end
        tower.woke = day
        tower.blight[tower.tile] = day
        local s = index.settlements[nearest_town(tower)]
        if s then
            days.tell(s, day, "Something stirs in the necromancer's tower.")
        end
        return
    end
    if not tower.woke then -- slain in the grace: the blight never starts
        return
    end
    local r = random.mixed(index.seed, 0x72100 + day)
    local turn = {}
    if not tower.slain then
        for _, i in ipairs(tower.tiles) do
            if not tower.blight[i] then
                local near = false
                for _, j in ipairs(beside(i)) do
                    near = near or tower.blight[j] ~= nil
                end
                if near and r:next() < rules.blight_spread then
                    turn[#turn + 1] = i
                end
            end
        end
        for _, i in ipairs(turn) do
            tower.blight[i] = day
        end
    else
        for _, i in ipairs(tower.tiles) do
            if tower.blight[i] then
                local edge = false
                for _, j in ipairs(beside(i)) do
                    edge = edge or tower.blight[j] == nil
                end
                if edge and r:next() < rules.blight_clear then
                    turn[#turn + 1] = i
                end
            end
        end
        for _, i in ipairs(turn) do
            tower.blight[i] = nil
        end
    end
    for _, n in ipairs(sorted(tower.towns)) do
        local s = index.settlements[n]
        local now = blighted(index, n)
        if s and now ~= (s.blighted == true) then
            s.blighted = now or nil
            days.tell(s, day, now and ("The blight has reached " .. s.name .. ".")
                or ("The blight has left " .. s.name .. "."))
            if record then
                record({ kind = now and "blighted" or "healed", day = day, place = s.name,
                         text = now and ("The necromancer's blight reached " .. s.name .. ".")
                             or ("The blight left " .. s.name .. ".") })
            end
            if now and not tower.job then
                local job = { id = index.next_job, kind = "lift", settlement = n,
                              reward = rules.lift_reward }
                index.next_job = index.next_job + 1
                index.jobs[job.id] = job
                tower.job = job.id
                days.tell(s, day, days.describe(job) .. ": the guild pays " .. job.reward .. " gold.")
            end
        end
    end
end

local function step_settlement(index, s, day, r)
    local rules = days.rules
    local threat = 0
    for _, n in ipairs(s.near) do
        threat = threat + index.dungeons[n.dungeon].threat
    end
    -- A blighted settlement loses a point more (design 0072, D6).
    local blight = blighted(index, s.number) and 1 or 0
    s.safety = clamp(s.safety + 1 - math.floor(threat / rules.threat_per_safety) - blight, 0, 10)
    local trade = 0
    for _, n in ipairs(s.neighbours) do
        -- A blighted neighbour doesn't trade, whatever its safety (design 0072, D6).
        if index.settlements[n].safety > rules.safe and not blighted(index, n) then
            trade = trade + 1
        end
    end
    -- A trouble whose job is done waits for the guild to pay, and to close it (settle): it
    -- does no more harm, and its clock stops.
    local function dealt_with(t)
        local job = t.job and index.jobs[t.job]
        return job ~= nil and job.done
    end
    local raided = 0
    for _, t in ipairs(s.troubles) do
        if t.kind == "clear" and not dealt_with(t) then
            raided = raided + 1
        end
    end
    s.stores = clamp(s.stores + math.min(trade, 2) - rules.eaten - raided, 0, 10)
    if s.stores == 0 then
        s.stores = 1 -- a settlement scrapes by: the rules don't empty one
    end

    -- Troubles fill, and a full one has its cost.
    local i = 1
    while i <= #s.troubles do
        local t = s.troubles[i]
        -- Drawn for each trouble, done or not, so that the draws of the others don't move.
        if (r:next() < rules.fill_chance or s.safety == 0) and not dealt_with(t) then
            t.clock = t.clock + 1
        end
        if t.clock >= t.size then
            cost(index, s, t, day, r)
            table.remove(s.troubles, i)
        else
            i = i + 1
        end
    end
    if #s.troubles < rules.troubles
        and (s.safety == 0 or r:next() < rules.start_chance * (1 - s.safety / 10)) then
        start(index, s, day, r)
    end
end

-- One day's step of the world (D4): the news told yesterday reaches the neighbours, jobs
-- past their day lapse, then every dungeon, then every settlement.
local function step(index, day)
    for _, n in ipairs(sorted(index.settlements)) do
        local s = index.settlements[n]
        for _, text in ipairs(s.told) do
            for _, m in ipairs(s.tells or {}) do
                days.tell(index.settlements[m], day, "From " .. s.name .. ": " .. text, true)
            end
        end
        s.told = {}
    end
    for _, id in ipairs(sorted(index.jobs)) do
        local job = index.jobs[id]
        if not job.done and job.due and job.due < day then
            local s = index.settlements[job.settlement]
            for _, t in ipairs(s.troubles) do
                if t.job == id then
                    t.job = nil
                    t.clock = t.clock + 1
                end
            end
            index.jobs[id] = nil
            days.tell(s, day, "The guild gave up on this: " .. days.describe(job) .. ".")
            if record and job.taker then
                record({ kind = "lapsed", day = day, run = job.taker, who = job.taker_name, place = s.name,
                         text = (job.taker_name or "An adventurer") .. " let a job of "
                             .. s.name .. "'s lapse: " .. days.describe(job) .. "." })
            end
        end
    end
    for _, n in ipairs(sorted(index.dungeons)) do
        step_dungeon(index, n, index.dungeons[n], day)
    end
    if index.tower then
        step_tower(index, day)
    end
    for _, n in ipairs(sorted(index.settlements)) do
        step_settlement(index, index.settlements[n], day, random.new(index.seed, day * 64 + n))
    end
end

-- Steps every day the clock has crossed since the last step: the first catch_up of them
-- one by one, and the rest in one. Returns how many steps were taken. `told`, if given,
-- is called with each line for the world's history (design 0051). `reputation`, the
-- adventurer's, if there is one, for the tower's grace (design 0072, D5).
function days.catch_up(index, told, reputation)
    record = told
    renown = reputation or 0
    local now = days.of(index.clock)
    index.day = index.day or now
    local steps = 0
    for day = index.day + 1, now do
        if day - index.day <= days.rules.catch_up or day == now then
            step(index, day)
            steps = steps + 1
        end
    end
    index.day = now
    record = nil
    return steps
end

return days
