-- The chaos test of the Lua API (design 0073): the runner. tests/test_chaos.cpp drives it,
-- a call at a time: chaos.next() makes a call as a line of plain Lua, chaos.run() makes
-- it, and chaos.check() says whether the world is still whole. api.lua says what each
-- function takes.

chaos = {}
local api = require("api")

-- The test's own generator (D3's Design, step 1): xorshift32, so the calls depend on the
-- test's seed alone, not on math.random or the world's.
local state = 1
local function next32()
    state = bit.bxor(state, bit.lshift(state, 13))
    state = bit.bxor(state, bit.rshift(state, 17))
    state = bit.bxor(state, bit.lshift(state, 5))
    return bit.band(state, 0x7fffffff)
end
local function below(n) -- 1 to n
    return next32() % n + 1
end
local function chance(p)
    return next32() / 0x7fffffff < p
end
local function between(a, b)
    return a + (b - a) * (next32() / 0x7fffffff)
end
local function pick(list)
    return list[below(#list)]
end

-- The names the world has, handed in by the test as comma-separated args.
local function split(s)
    local out = {}
    for name in (s or ""):gmatch("[^,]+") do
        out[#out + 1] = name
    end
    return out
end

-- What earlier calls made, for later calls to use (D3): ids by pool, and names defined.
local pools = { body = {}, character = {}, trigger = {}, effect = {}, light = {}, sound = {},
                saved = {}, figure = {}, effect_name = {}, world_file = {}, data = {} }

-- Lua text for a value, so that a call is a line any script can run.
local function text(v, depth)
    depth = depth or 0
    local t = type(v)
    if t == "nil" then
        return "nil"
    elseif t == "boolean" then
        return tostring(v)
    elseif t == "number" then
        if v ~= v then
            return "(0/0)"
        elseif v == math.huge then
            return "(1/0)"
        elseif v == -math.huge then
            return "(-1/0)"
        elseif v == math.floor(v) and math.abs(v) < 2 ^ 53 then
            return string.format("%d", v)
        end
        return string.format("%.17g", v)
    elseif t == "string" then
        return string.format("%q", v)
    elseif t == "table" then
        if v.__lua then
            return v.__lua
        end
        if depth > 6 then
            return "{}"
        end
        local parts, n = {}, #v
        for i = 1, n do
            parts[#parts + 1] = text(v[i], depth + 1)
        end
        local keys = {}
        for k in pairs(v) do
            if not (type(k) == "number" and k >= 1 and k <= n and k == math.floor(k)) then
                keys[#keys + 1] = k
            end
        end
        table.sort(keys, function(a, b) return tostring(a) < tostring(b) end)
        for _, k in ipairs(keys) do
            local key = (type(k) == "string" and k:match("^[%a_][%w_]*$")) and k
                or ("[" .. text(k, depth + 1) .. "]")
            parts[#parts + 1] = key .. " = " .. text(v[k], depth + 1)
        end
        return "{ " .. table.concat(parts, ", ") .. " }"
    end
    return "nil"
end

-- A value written as Lua that isn't data: a function, a coroutine, an engine object.
local function code(lua)
    return { __lua = lua }
end

-- Wrong values any argument may be given (D1): the wrong type, nothing, numbers at the
-- edges, names nobody defined, tables that are empty or hold the wrong things.
local wrong = {
    function() return nil end,
    function() return true end,
    function() return 0 / 0 end,
    function() return math.huge end,
    function() return -math.huge end,
    function() return 1e308 end,
    function() return -1e308 end,
    function() return 2 ^ 31 end,
    function() return -2 ^ 31 end,
    function() return 2 ^ 53 end,
    function() return -1 end,
    function() return 0.5 end,
    function() return "" end,
    function() return "no such thing" end,
    function() return {} end,
    function() return { x = "x", y = {} } end,
    function() return { 1, "two", {} } end,
    function() return code("function() end") end,
    function() return code("coroutine.create(function() end)") end,
    function() return code("sight") end,
    function() return code("camera") end,
    function() return code("string.rep('x', 100000)") end,
}

-- A table made wrong a little: one field taken away, or given a wrong value.
local function spoil(t)
    if type(t) ~= "table" or t.__lua then
        return pick(wrong)()
    end
    local keys = {}
    for k in pairs(t) do
        keys[#keys + 1] = k
    end
    table.sort(keys, function(a, b) return tostring(a) < tostring(b) end)
    if #keys == 0 then
        return pick(wrong)()
    end
    local copy = {}
    for k, v in pairs(t) do
        copy[k] = v
    end
    local k = pick(keys)
    if chance(0.3) then
        copy[k] = nil
    elseif type(copy[k]) == "table" and chance(0.5) then
        copy[k] = spoil(copy[k])
    else
        copy[k] = pick(wrong)()
    end
    return copy
end

local W, H -- the world's size, read at each call
local names -- the entries' names, sorted, so a seed picks the same calls
local materials, solids, coatings, particles = {}, {}, {}, {}
local eases = { "linear", "in", "out", "in_out" }
local actions = { "walk", "jump", "throw" }

local function id_from(pool)
    local list = pools[pool]
    if #list == 0 or chance(0.1) then
        return below(40) -- an id that may never have been
    end
    return pick(list)
end

local function colour()
    return { r = between(0, 1), g = between(0, 1), b = between(0, 1) }
end
local function speed()
    return { vx = between(-200, 200), vy = between(-200, 200), spread = between(0, 3) }
end

-- How to make a right value of each kind (D1); api.lua names them.
local right
right = {
    x = function() return math.floor(between(-8, W + 8)) end,
    y = function() return math.floor(between(-8, H + 8)) end,
    fx = function() return between(-8, W + 8) end,
    fy = function() return between(-8, H + 8) end,
    radius = function() return math.floor(between(0, 24)) end,
    size = function() return math.floor(between(1, 24)) end,
    n = function() return math.floor(between(0, 20)) end,
    chance = function() return between(0, 1) end,
    fraction = function() return between(0, 1) end,
    amount = function() return math.floor(between(0, 6)) end,
    seconds = function() return between(0, 2) end,
    angle = function() return between(-math.pi, math.pi) end,
    number = function() return between(-100, 100) end,
    degrees = function() return between(-300, 2000) end, -- some below absolute zero
    positive = function() return between(0.01, 100) end,
    impulse = function() return between(-300, 300) end,
    bits = function() return below(15) end,
    throttle = function() return between(-1, 1) end,
    bool = function() return chance(0.5) end,
    dir = function() return chance(0.5) and 1 or -1 end,
    chunks = function() return below(4) end,
    scale = function() return between(0.5, 8) end,
    material = function() return pick(materials) end,
    solid = function() return pick(solids) end,
    coating = function() return pick(coatings) end,
    particle = function() return pick(particles) end,
    body = function() return id_from("body") end,
    character = function() return id_from("character") end,
    trigger = function() return id_from("trigger") end,
    effect = function() return id_from("effect") end,
    light = function() return id_from("light") end,
    sound = function() return id_from("sound") end,
    saved = function() return #pools.saved > 0 and chance(0.8) and pick(pools.saved) or pick({ "a", "b", "c" }) end,
    name = function() return pick({ "a", "b", "c" }) end,
    figure = function() return #pools.figure > 0 and chance(0.8) and pick(pools.figure) or "f" .. below(3) end,
    effect_name = function() return #pools.effect_name > 0 and chance(0.8) and pick(pools.effect_name) or "e" .. below(3) end,
    animation = function() return pick({ "stand", "walk", "jump", "fall", "swing", "nope" }) end,
    action = function() return pick(actions) end,
    binding = function() return pick({ "key:A", "key:Space", "key:A-", "pad:south", "pad:left_x", "mouse:left" }) end,
    bindings = function() return { right.binding(), right.binding() } end,
    ease = function() return pick(eases) end,
    colour = colour,
    speed = speed,
    point = function() return { x = right.fx(), y = right.fy() } end,
    rect = function() return { x0 = right.x(), y0 = right.y(), x1 = right.x(), y1 = right.y() } end,
    text = function() return pick({ "Health", "", "a longer line of text", "%d %s" }) end,
    label = function() return pick({ "One", "Two", "Three" }) end,
    labels = function() return { "One", "Two", "Three" } end,
    key = function() return pick({ "x", "y", "k" }) end,
    world_file = function() return #pools.world_file > 0 and chance(0.8) and pick(pools.world_file) or "w.1" end,
    data_name = function() return pick({ "d1", "d2", "dir/d3" }) end,
    folder = function() return pick({ "", "dir", "../up" }) end,
    plain = function() return { n = between(0, 9), s = "text", list = { 1, 2, 3 } } end,
    info = function() return { place = "here", depth = below(5) } end,
    keep_list = function() return { "w.1" } end,
    sound_name = function() return pick({ "hit", "music/theme", "nope" }) end,
    sound_opts = function() return { x = right.fx(), y = right.fy(), gain = between(0, 2), pitch = between(0.5, 2), loop = chance(0.2), range = between(10, 400) } end,
    music_opts = function() return { fade = right.seconds() } end,
    bus_name = function() return pick({ "master", "effects", "music", "new" }) end,
    bus_fields = function() return { volume = between(0, 1), low_pass = between(0, 1) } end,
    legend = function() return { w = pick(solids), s = pick(solids) } end,
    rows = function() return pick({ { "ww", "ww" }, { "wsw", "s.s", "wsw" }, { "w" } }) end,
    stencil = function() return pick({ { "# #", " # " }, { "..#", "#.." } }) end,
    char_def = function() return { material = pick(solids), width = below(4) + 3, height = below(8) + 6, step = below(4) } end,
    trigger_def = function()
        if chance(0.5) then
            return { x0 = right.x(), y0 = right.y(), x1 = right.x(), y1 = right.y() }
        end
        return { x = right.x(), y = right.y(), radius = right.size(), materials = { pick(materials) }, at_least = below(4) }
    end,
    effect_def = function()
        return pick({
            { { light = { radius = right.size(), ticks = below(10) } } },
            { { spawn = { material = pick(materials), radius = below(3) } }, { signal = "s" } },
            { { projectile = { speed = between(10, 200), lifetime = below(60), on_hit = right.effect_name() } } },
            { { explode = { radius = below(6) } } },
            { { emit = { particle = pick(particles), n = below(10) } } },
        })
    end,
    figure_def = function()
        return { width = 2, height = 2, legend = { w = pick(solids) },
                 frames = { a = { "ww", "ww" }, b = { "w ", " w" } },
                 animations = { stand = { frames = { "a" } }, walk = { frames = { "a", { "b", ticks = below(12) } }, play = pick({ "loop", "ping_pong", "once" }) } } }
    end,
    play_opts = function() return pick({ { vx = right.number(), vy = right.number() }, { angle = right.angle(), speed = right.positive() }, { by = right.body() } }) end,
    cast_filter = function() return { mask = right.bits(), ignore = right.body() } end,
    light_def = function() return { x = right.fx(), y = right.fy(), colour = colour(), radius = right.size(), flicker = { amount = between(0, 1), rate = between(0, 10) } } end,
    sees_options = function() return { darkvision = right.radius() } end,
    backdrops = function() return { { image = "sky.png", scroll = { x = between(0, 1), y = between(0, 1) }, texel = below(3) } } end,
    input_defs = function() return { walk = { axis = true, bind = { "key:A-", "key:D" } }, jump = { bind = { "key:Space" } }, throw = { bind = { "key:Q" }, dead_zone = between(0, 1) } } end,
    viewpoint = function() return { x = right.fx(), y = right.fy(), radius = right.radius(), seconds = chance(0.5) and right.seconds() or nil, through_walls = chance(0.5) } end,
    target = function() return chance(0.5) and right.body() or right.point() end,
    follow = function() return chance(0.2) and nil or (chance(0.5) and right.body() or right.point()) end,
    dead_zone = function() return { width = between(0, 1), height = between(0, 1) } end,
    limits = function() return chance(0.2) and nil or right.rect() end,
    shaking = function() return { distance = right.radius(), angle = between(0, 30), frequency = between(0, 30), decay = between(0, 3) } end,
    sway = function() return { distance = right.radius(), angle = between(0, 30), period = between(0.1, 10) } end,
    look = function() return { exposure = between(0, 4), glow = between(0, 2), saturation = between(0, 2), contrast = between(0, 2), tint = colour(), vignette = { strength = between(0, 1), from = between(0, 1), softness = between(0, 1), colour = colour() } } end,
    shots = function() return { { pan = right.point(), seconds = right.seconds(), ease = right.ease() }, { zoom = right.scale(), seconds = right.seconds() }, { hold = right.seconds() } } end,
    outside = function() return pick({ "remembered", "dimmed" }) end,
    count_options = function() return { loose = chance(0.5) } end,
    any = function() return pick(wrong)() end,
}

-- Kinds with wrong values of their own, in place of the list above. world.clear's sizes
-- are wrong only as the engine refuses them (D7): a size it takes can be gigabytes.
local wrong_of = {
    chunks = { function() return 0 end, function() return -1 end, function() return 0 / 0 end },
}

-- A value of the kind: right, or with a chance (1 in 4, D3's Design, step 2) wrong.
local function value(kind)
    local optional = kind:sub(-1) == "?"
    if optional then
        kind = kind:sub(1, -2)
    end
    local make = assert(right[kind], "api.lua names a kind the runner lacks: " .. kind)
    local v = make()
    if chance(0.25) then
        if wrong_of[kind] then
            return pick(wrong_of[kind])()
        end
        if type(v) == "table" and not v.__lua and chance(0.6) then
            return spoil(v)
        end
        return pick(wrong)()
    end
    return v
end

local self_objects = { camera = true, sight = true }

-- Every function and method the scripts can reach, as design 0073's D2 lists them.
function chaos.reachable()
    local out = {}
    local function is_c(f)
        return type(f) == "function" and not pcall(string.dump, f)
    end
    for _, t in ipairs({ "world", "input", "saves", "sound", "ui" }) do
        for k, v in pairs(_G[t]) do
            if is_c(v) then
                out[#out + 1] = t .. "." .. k
            end
        end
    end
    if is_c(mark) then
        out[#out + 1] = "mark"
    end
    for t in pairs(self_objects) do
        for k, v in pairs(getmetatable(_G[t])) do
            if type(v) == "function" and not k:find("^__") then
                out[#out + 1] = t .. ":" .. k
            end
        end
    end
    table.sort(out)
    return out
end

-- The names reachable with no entry, and the entries with nothing reachable: "" if none.
function chaos.compare()
    local seen, problems = {}, {}
    for _, name in ipairs(chaos.reachable()) do
        seen[name] = true
        if not api[name] then
            problems[#problems + 1] = "no entry for " .. name
        end
    end
    for name in pairs(api) do
        if not seen[name] then
            problems[#problems + 1] = "an entry for " .. name .. ", which the scripts can't reach"
        end
    end
    table.sort(problems)
    return table.concat(problems, "; ")
end

-- The entries marked `fails`, which no call can get through, comma-separated.
function chaos.fails_only()
    local out = {}
    for name, entry in pairs(api) do
        if entry.fails then
            out[#out + 1] = name
        end
    end
    table.sort(out)
    return table.concat(out, ",")
end

-- A world with something in it (D3's Design): terrain, bodies, a character, a light, a
-- trigger; and the names the calls use.
local function seeded(seed)
    state = seed % 0x7fffffff
    if state == 0 then
        state = 1
    end
    materials, solids = split(args.materials), split(args.solids)
    coatings, particles = split(args.coatings), split(args.particles)
    input.define(right.input_defs())
    names = {}
    for name in pairs(api) do
        names[#names + 1] = name
    end
    table.sort(names)
end

function chaos.setup(seed)
    seeded(seed)
    world.fill_rect(0, 100, world.width() - 1, world.height() - 1, "stone")
    world.fill_rect(40, 80, 80, 99, "sand")
    world.fill_rect(120, 90, 160, 99, "water")
    for _, x in ipairs({ 30, 90, 200 }) do
        local id = world.spawn_box(x, 60, 6, 6, pick(solids))
        if id ~= 0 then
            pools.body[#pools.body + 1] = id
        end
    end
    local c = world.spawn_character(100, 99, { material = pick(solids) })
    if c ~= 0 then
        pools.character[#pools.character + 1] = c
        pools.body[#pools.body + 1] = c
    end
    pools.light[#pools.light + 1] = world.add_light({ x = 50, y = 50, radius = 30 })
    pools.trigger[#pools.trigger + 1] = world.add_trigger({ x0 = 10, y0 = 90, x1 = 60, y1 = 99 })
    world.define_effect("e1", { { light = { radius = 8, ticks = 4 } } })
    pools.effect_name[#pools.effect_name + 1] = "e1"
    world.define_figure("f1", right.figure_def())
    pools.figure[#pools.figure + 1] = "f1"
end

-- After a save read (ScriptStatus::reads): this file has run again, and what it held is
-- gone.
-- The names come back, and the bodies from the world; the rest start empty.
function chaos.resume(seed)
    seeded(seed)
    local w, h = world.width(), world.height()
    for _, id in ipairs(world.bodies_in(w / 2, h / 2, math.max(w, h))) do
        pools.body[#pools.body + 1] = id
        if world.character(id) then
            pools.character[#pools.character + 1] = id
        end
    end
end

-- The next call, as its entry's name and a line of Lua: "world.spawn_box\tworld.spawn_box(…)".
function chaos.next()
    W, H = world.width(), world.height()
    local name = pick(names)
    local entry = api[name]
    local object, member = name:match("^(%a+):([%w_]+)$")
    local line
    if entry.prop then
        local v = value(entry.args[1])
        if entry.prop == "ro" or chance(0.3) then
            line = "return " .. object .. "." .. member
        else
            line = object .. "." .. member .. " = " .. text(v)
        end
    else
        local list = {}
        for i, kind in ipairs(entry.args) do
            list[i] = value(kind)
        end
        local n = #entry.args
        -- Optional arguments left off the end, sometimes; an extra one, rarely.
        while n > 0 and entry.args[n]:sub(-1) == "?" and chance(0.5) do
            n = n - 1
        end
        if chance(0.05) and not entry.exact then
            n = n + 1
            list[n] = pick(wrong)()
        end
        local parts = {}
        for i = 1, n do
            parts[i] = text(list[i])
        end
        local call
        if object then
            -- A method: with a colon, mostly; with a dot and no object, or on the wrong
            -- object, sometimes, as a script gets it wrong.
            local roll = below(10)
            if roll == 1 then
                call = object .. "." .. member .. "(" .. table.concat(parts, ", ") .. ")"
            elseif roll == 2 then
                table.insert(parts, 1, text(pick(wrong)()))
                call = object .. "." .. member .. "(" .. table.concat(parts, ", ") .. ")"
            else
                call = object .. ":" .. member .. "(" .. table.concat(parts, ", ") .. ")"
            end
        else
            call = name .. "(" .. table.concat(parts, ", ") .. ")"
        end
        line = "return " .. call
        -- Most ui functions draw in a window: begin one first, mostly.
        if entry.ui and name ~= "ui.window" and chance(0.9) then
            line = 'ui.window("Chaos", 0, 0) ' .. line
        end
    end
    return name .. "\t" .. (entry.ui and "ui" or "") .. "\t" .. line
end

-- Makes the call `line`, for the entry `name`: "ok", or "error" and the message. What it
-- gives joins its pool.
function chaos.run(name, line)
    local chunk, err = loadstring(line, "=chaos")
    if not chunk then
        return "bad line: " .. err
    end
    local results = { pcall(chunk) }
    if not results[1] then
        return "error\t" .. tostring(results[2])
    end
    local entry = api[name]
    local got = results[2]
    if entry.gives and type(got) == "number" and got ~= 0 then
        local list = pools[entry.gives]
        list[#list + 1] = got
        if entry.gives == "character" then
            pools.body[#pools.body + 1] = got
        end
    elseif entry.gives and type(got) == "string" then
        local list = pools[entry.gives]
        list[#list + 1] = got
    elseif entry.names then -- the name it was given joins its pool: world.save("a")
        local given = line:match('%("([^"]*)"')
        if given then
            local list = pools[entry.names]
            list[#list + 1] = given
        end
    end
    return "ok"
end

-- A call of a ui function, made in on_ui (D7): the test sets it and draws a frame.
chaos.ui_call = nil
chaos.ui_result = nil
function on_ui()
    if chaos.ui_call then
        chaos.ui_result = chaos.run(chaos.ui_call[1], chaos.ui_call[2])
        chaos.ui_call = nil
    end
end

local function finite(v)
    return type(v) == "number" and v == v and v > -1e300 and v < 1e300
end

-- Whether the world is whole (D4, invariants 5 and 6): "" if it is, or what isn't.
-- `cells` counts every material, the slow part, so the test asks for it now and then.
function chaos.check(cells)
    local bad = {}
    local w, h = world.width(), world.height()
    for _, id in ipairs(world.bodies_in(w / 2, h / 2, math.max(w, h))) do
        local b = world.body(id)
        if b then
            for _, k in ipairs({ "x", "y", "angle", "vx", "vy", "spin" }) do
                if not finite(b[k]) then
                    bad[#bad + 1] = "body " .. id .. "'s " .. k .. " is " .. tostring(b[k])
                end
            end
        end
    end
    for _, id in ipairs(world.lights()) do
        local l = world.light(id)
        for _, v in ipairs({ l.x, l.y, l.radius, l.colour.r, l.colour.g, l.colour.b }) do
            if not finite(v) then
                bad[#bad + 1] = "light " .. id .. " isn't finite"
            end
        end
    end
    local a = world.ambient()
    for _, k in ipairs({ "r", "g", "b" }) do
        if not finite(a[k]) then
            bad[#bad + 1] = "the ambient light's " .. k .. " is " .. tostring(a[k])
        end
    end
    for _, p in ipairs({ { 1, 1 }, { w / 2, h / 2 }, { w - 2, h - 2 } }) do
        local vx, vy = world.wind_at(p[1], p[2])
        if not (finite(vx) and finite(vy)) then
            bad[#bad + 1] = "the wind at " .. p[1] .. ", " .. p[2]
        end
    end
    local v = camera.view
    for _, k in ipairs({ "x", "y", "width", "height", "scale" }) do
        if not finite(v[k]) then
            bad[#bad + 1] = "the camera's view " .. k .. " is " .. tostring(v[k])
        end
    end
    if cells then
        local total = 0
        for _, m in ipairs(materials) do
            total = total + world.count(m)
        end
        if total ~= w * h then
            bad[#bad + 1] = "the cells add up to " .. total .. ", not " .. (w * h)
        end
    end
    return table.concat(bad, "; ")
end
