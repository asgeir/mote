-- A mind (design 0017): goals, a planner, and actions that run as small hierarchical
-- state machines. Shared by every kind of creature; what a kind wants and can do is
-- data in its table.
--
-- A mind is plain data, to keep (design 0010): { goal, plan, path }, where `plan` is a
-- list of action names and `path` the running state, from the top: { "awake",
-- "throw", "aiming" }. The facts it plans over are named booleans, filled by the
-- creature's senses each think (D3).
--
-- An action is a table:
--   needs  facts that must be true to start it
--   gives  facts it makes true
--   cost   what it costs the plan
--   start  its first state
--   states its states, by name: each { run = function(s) ... end, on = { event = f } }
-- A state's run returns nil to stay, another state's name, "done" or "failed". An event
-- goes to the running state first, then up to its action, then to "awake" (D6).

local mind = {}

mind.max_actions = 6 -- the longest plan
mind.max_searched = 256 -- the most states the planner looks at

-- The facts as a key: the names of the true ones, in order.
local function key(facts)
    local names = {}
    for name, v in pairs(facts) do
        if v then
            names[#names + 1] = name
        end
    end
    table.sort(names)
    return table.concat(names, ",")
end

local function holds(facts, wanted)
    for name, v in pairs(wanted) do
        if (facts[name] or false) ~= v then
            return false
        end
    end
    return true
end

-- How many wanted facts don't hold yet: A*'s guess, never more than the cost, as every
-- action costs at least 1.
local function missing(facts, wanted)
    local n = 0
    for name, v in pairs(wanted) do
        if (facts[name] or false) ~= v then
            n = n + 1
        end
    end
    return n
end

-- The cheapest list of action names, from `facts` to `wanted`, over `names` (in the kind's
-- order) from `actions`; nil if none is found within the bounds (D5). Ties go to the plan
-- found first, so the same facts give the same plan.
function mind.plan(facts, wanted, names, actions)
    local open = { { facts = facts, cost = 0, guess = missing(facts, wanted), plan = {}, n = 0 } }
    local best = { [key(facts)] = 0 }
    local searched, order = 0, 0
    while #open > 0 and searched < mind.max_searched do
        -- The node with the least cost and guess; the earliest found of equal ones.
        local at = 1
        for i = 2, #open do
            local a, b = open[i], open[at]
            if a.cost + a.guess < b.cost + b.guess
                or (a.cost + a.guess == b.cost + b.guess and a.n < b.n) then
                at = i
            end
        end
        local node = table.remove(open, at)
        searched = searched + 1
        if holds(node.facts, wanted) then
            return node.plan
        end
        if #node.plan < mind.max_actions then
            for _, name in ipairs(names) do
                local action = actions[name]
                if holds(node.facts, action.needs) then
                    local next = {}
                    for k, v in pairs(node.facts) do
                        next[k] = v
                    end
                    for k, v in pairs(action.gives) do
                        next[k] = v
                    end
                    local cost = node.cost + action.cost
                    local k = key(next)
                    if not best[k] or cost < best[k] then
                        best[k] = cost
                        local plan = { unpack(node.plan) }
                        plan[#plan + 1] = name
                        order = order + 1
                        open[#open + 1] = { facts = next, cost = cost, guess = missing(next, wanted),
                            plan = plan, n = order }
                    end
                end
            end
        end
    end
    return nil
end

-- The goals the kind has, most relevant first, with their relevance: each goal is
-- { wants = facts, relevance = function(facts, s) -> number }; 0 isn't relevant (D4).
local function ranked(kind_goals, goals, facts, s)
    local list = {}
    for i, name in ipairs(kind_goals) do
        local r = goals[name].relevance(facts, s)
        if r > 0 then
            list[#list + 1] = { name = name, relevance = r, i = i }
        end
    end
    table.sort(list, function(a, b)
        if a.relevance ~= b.relevance then
            return a.relevance > b.relevance
        end
        return a.i < b.i
    end)
    return list
end

-- Starts the plan's first action.
local function begin(m, actions)
    local name = m.plan[1]
    if name then
        m.path = { "awake", name, actions[name].start }
    else
        m.path = { "awake" }
    end
end

-- Plans again: the most relevant goal a plan reaches, and its plan.
local function replan(m, facts, s, kind, goals, actions)
    for _, g in ipairs(ranked(kind.goals, goals, facts, s)) do
        local plan = mind.plan(facts, goals[g.name].wants, kind.actions, actions)
        if plan and #plan > 0 then
            m.goal, m.plan = g.name, plan
            begin(m, actions)
            return true
        end
    end
    m.goal, m.plan, m.path = nil, {}, { "awake" }
    return false
end

-- What the top state, "awake", does with an event that nothing below it handled: being
-- hurt, or a goal more relevant than the one pursued, means planning again.
local awake = {
    hurt = function()
        return "replan"
    end,
    goal_changed = function()
        return "replan"
    end,
}

-- The event goes up the path, from the running state, until something handles it (D6).
local function dispatch(m, event, s, actions)
    local action = actions[m.path[2]]
    if action then
        local state = action.states[m.path[3]]
        if state and state.on and state.on[event] then
            return state.on[event](s)
        end
        if action.on and action.on[event] then
            return action.on[event](s)
        end
    end
    return awake[event] and awake[event](s)
end

-- One think (design 0017's "Design"): the facts, the goal, planning when it must (D5),
-- and the running state. `events` is a list of names, such as "hurt". `s` is what the
-- states get: the creature, what it sees, and `m`, its record.
function mind.think(m, facts, events, s, kind, goals, actions)
    m.plan = m.plan or {}
    m.path = m.path or { "awake" }
    local must = #m.plan == 0
    -- The goal that leads now: if another leads than the one pursued, that's an event.
    local lead = ranked(kind.goals, goals, facts, s)[1]
    if lead and lead.name ~= m.goal then
        events[#events + 1] = "goal_changed"
    end
    for _, event in ipairs(events) do
        if dispatch(m, event, s, actions) == "replan" then
            must = true
        end
    end
    -- Between actions: the next starts if its needs hold now, or the mind plans again.
    if not must and m.path[2] == nil then
        local next = actions[m.plan[1]]
        if next and holds(facts, next.needs) then
            begin(m, actions)
        else
            must = true
        end
    end
    if must and not replan(m, facts, s, kind, goals, actions) then
        return
    end
    local action = actions[m.path[2]]
    if not action then
        return
    end
    local result = action.states[m.path[3]].run(s)
    if result == "done" or result == "failed" then
        table.remove(m.plan, 1)
        if result == "failed" then
            m.plan = {} -- plan again at the next think
        end
        m.path = { "awake" } -- the next action starts at the next think, from fresh facts
    elseif result then
        m.path[3] = result
    end
end

return mind
