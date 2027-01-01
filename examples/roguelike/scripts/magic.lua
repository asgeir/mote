-- Magic (design 0057): a tome of spells, each runes put together, built into an effect
-- (design 0040); mana to cast them; runes learnt at the hearts of places.
--
-- A spell is { form = "bolt", element = "fire", modifiers = { "further" } } (D3). The
-- tome is { pages = { spell or false, ... }, open = n }, outside the pack (D1); the runes
-- an adventurer knows are a set, game.runes (D8).

local random = require("random")

local magic = {}

magic.pages = 5 -- the tome's (D1)
magic.max_modifiers = 2 -- a spell's (D3)

-- The runes (D4), in the order the tome's window offers them. A form's and an element's
-- `cost` add up to the spell's (D5): a bolt of fire costs 25, a burst of fire 40.
magic.forms = {
    bolt = { cost = 15, said = "a bolt" },
    burst = { cost = 30, said = "a burst" },
}
magic.form_order = { "bolt", "burst" }

-- Each element is something the grid already does: its material, spawned where the
-- spell acts; its light's colour; its particles; and the harm a bolt of it does to what
-- it hits, besides what its material does after (fire burns, acid eats).
magic.elements = {
    fire = { cost = 10, material = "fire", chance = 0.6, particle = "spark",
             colour = { r = 1, g = 0.55, b = 0.2 }, harm = 4 },
    water = { cost = 5, material = "water", chance = 1, particle = "drip",
              colour = { r = 0.35, g = 0.55, b = 1 }, harm = 0 },
    stone = { cost = 15, material = "stone", chance = 1, particle = "shard",
              colour = { r = 0.75, g = 0.72, b = 0.68 }, harm = 6, heavy = true },
    acid = { cost = 15, material = "acid", chance = 0.8, particle = "drip",
             colour = { r = 0.55, g = 1, b = 0.3 }, harm = 2 },
    -- A light that lasts, for seeing in the dark, and harm to nothing.
    light = { cost = 5, particle = "mote", colour = { r = 1, g = 0.95, b = 0.8 }, harm = 0,
              lasts = 1200 },
}
magic.element_order = { "fire", "water", "stone", "acid", "light" }

magic.modifiers = {
    further = { said = "far-flying" }, -- a bolt flies twice as far
    wider = { said = "wide" }, -- twice the cells, a burst twice the radius
    twice = { said = "twin" }, -- cast twice, a moment apart
}
magic.modifier_order = { "further", "wider", "twice" }

magic.modifier_cost = 1.5 -- each modifier multiplies a spell's cost (D5)
magic.iron_cost = 1.25 -- and each piece of iron worn
magic.mana = 100 -- the meter's (D5)
magic.fill = 100 / (20 * 60) -- full again in 20 seconds, a tick
magic.copy_price = 30 -- a scroll copied into the tome at a guild (D6)
magic.twice_after = 15 -- ticks between a twin spell's two casts

-- The runes every adventurer knows, and the page they set out with (D2).
magic.starting_runes = { "bolt", "fire" }

function magic.is_form(rune)
    return magic.forms[rune] ~= nil
end

function magic.is_element(rune)
    return magic.elements[rune] ~= nil
end

function magic.is_modifier(rune)
    return magic.modifiers[rune] ~= nil
end

-- Every rune, forms first, then elements, then modifiers.
function magic.all_runes()
    local all = {}
    for _, list in ipairs({ magic.form_order, magic.element_order, magic.modifier_order }) do
        for _, r in ipairs(list) do
            all[#all + 1] = r
        end
    end
    return all
end

function magic.spell(form, element, modifiers)
    return { form = form, element = element, modifiers = modifiers or {} }
end

-- A new adventurer's tome and runes (D2).
function magic.new_tome()
    local pages = {}
    for n = 1, magic.pages do
        pages[n] = false
    end
    pages[1] = magic.spell("bolt", "fire")
    return { pages = pages, open = 1 }
end

function magic.new_runes()
    local runes = {}
    for _, r in ipairs(magic.starting_runes) do
        runes[r] = true
    end
    return runes
end

-- The spell's name, as the HUD and the tome say it: "a bolt of fire", "a wide twin burst
-- of acid".
function magic.name(spell)
    if not spell then
        return "(empty)"
    end
    local words = {}
    for _, m in ipairs(magic.modifier_order) do
        for _, has in ipairs(spell.modifiers) do
            if has == m then
                words[#words + 1] = magic.modifiers[m].said
            end
        end
    end
    words[#words + 1] = spell.form
    return "a " .. table.concat(words, " ") .. " of " .. spell.element
end

local function has(spell, modifier)
    for _, m in ipairs(spell.modifiers) do
        if m == modifier then
            return true
        end
    end
    return false
end

-- How many pieces of iron are worn (design 0055).
local function iron_worn(worn)
    local n = 0
    for _, item in pairs(worn or {}) do
        if item.material == "iron" then
            n = n + 1
        end
    end
    return n
end

-- What the spell costs to cast, in mana (D5): its form's and element's, times 1.5 for
-- each modifier, times 1.25 for each piece of iron worn. Rounded to a whole point.
function magic.cost(spell, worn)
    local cost = magic.forms[spell.form].cost + magic.elements[spell.element].cost
    cost = cost * magic.modifier_cost ^ #spell.modifiers
    cost = cost * magic.iron_cost ^ iron_worn(worn)
    return math.floor(cost + 0.5)
end

-- The effect's name: one for each spell, whoever casts it.
function magic.effect_name(spell)
    local mods = {}
    for _, m in ipairs(magic.modifier_order) do
        if has(spell, m) then
            mods[#mods + 1] = m
        end
    end
    return "spell:" .. spell.form .. ":" .. spell.element .. ":" .. table.concat(mods, "+")
end

-- What the spell does where it acts: its element's material, sparks and a flash, or a
-- light that lasts.
local function acting(e, wide)
    local parts = {}
    if e.material then
        parts[#parts + 1] = { spawn = { material = e.material, radius = wide and 5 or 3,
                                        chance = e.chance } }
    end
    parts[#parts + 1] = { emit = { particle = e.particle, n = wide and 16 or 8, vy = -20,
                                   spread = 40 } }
    if e.lasts then
        parts[#parts + 1] = { light = { colour = e.colour, radius = wide and 110 or 70,
                                        ticks = e.lasts } }
    else
        parts[#parts + 1] = { light = { colour = e.colour, radius = 40, ticks = 10 } }
    end
    return parts
end

-- A projectile of the element, flying `lifetime` ticks, acting where it hits or ends.
local function projectile(e, lifetime, hit, angle)
    local trail = { { emit = { particle = e.particle, n = 1, spread = 15 } } }
    if e.material and e.material ~= "stone" then
        trail[#trail + 1] = { every = 4, spawn = { material = e.material, chance = 0.3 } }
    end
    return { projectile = {
        speed = 180, gravity = e.heavy and 0.4 or 0.1, lifetime = lifetime, angle = angle,
        light = { colour = e.colour, radius = 24 },
        trail = trail,
        on_hit = hit, on_end = hit,
    } }
end

-- The spell's effects, by name: the spell itself, and what its projectiles play where
-- they hit (D3). All its projectiles are the spell's own effect's, so what they hit is
-- heard with the effect's id, which says who cast it.
function magic.effects(spell)
    local e = magic.elements[spell.element]
    local name = magic.effect_name(spell)
    local wide = has(spell, "wider")
    local hit = name .. ":hit"
    local parts = {}
    if spell.form == "bolt" then
        parts[1] = projectile(e, has(spell, "further") and 90 or 45, hit)
    elseif e.lasts then -- a burst of light: a light about the caster
        parts[1] = { light = { colour = e.colour, radius = wide and 160 or 100, ticks = e.lasts } }
        parts[2] = { emit = { particle = e.particle, n = 30, spread = 180 } }
    else -- a burst: short flights all round the caster, each acting where it stops
        local n = wide and 16 or 10
        local lifetime = (wide and 10 or 5) * (has(spell, "further") and 2 or 1)
        for k = 0, n - 1 do
            parts[#parts + 1] = projectile(e, lifetime, name .. ":puff", 2 * math.pi * k / n)
        end
    end
    if has(spell, "twice") then
        local again = #parts
        for k = 1, again do
            local copy = {}
            for key, v in pairs(parts[k]) do
                copy[key] = v
            end
            copy.at = magic.twice_after
            parts[#parts + 1] = copy
        end
    end
    local puff = {
        { spawn = { material = e.material, radius = wide and 2 or 1, chance = e.chance } },
        { emit = { particle = e.particle, n = 4, vy = -20, spread = 30 } },
    }
    if not e.material then
        table.remove(puff, 1)
    end
    return {
        [name] = parts,
        [hit] = acting(e, wide),
        [name .. ":puff"] = puff,
    }
end

-- The spell an effect's name stands for, as effect_name makes it; nil for another name.
function magic.spell_of(name)
    local form, element, mods = name:match("^spell:(%a+):(%a+):([%a+]*)$")
    if not form then
        return nil
    end
    local modifiers = {}
    for m in mods:gmatch("[^+]+") do
        modifiers[#modifiers + 1] = m
    end
    return { form = form, element = element, modifiers = modifiers }
end

-- Defines the spell's effects, once each (D3), and notes its name in the table
-- magic.remember was given.
local defined = {}
local noted
function magic.define(spell)
    local name = magic.effect_name(spell)
    if not defined[name] then
        for n, def in pairs(magic.effects(spell)) do
            world.define_effect(n, def)
        end
        defined[name] = true
    end
    if noted then
        noted[name] = true
    end
    return name
end

-- Notes each spell defined from now on in `names`, a table kept with the world, and
-- defines again those already in it. Effects aren't written with a world, only what is
-- in flight: a bolt cast before the game was quit hits, when the world is read again,
-- only if its spell is defined.
function magic.remember(names)
    noted = names
    local sorted = {}
    for name in pairs(names) do
        sorted[#sorted + 1] = name
    end
    table.sort(sorted)
    for _, name in ipairs(sorted) do
        local spell = magic.spell_of(name)
        if spell then
            magic.define(spell)
        end
    end
end

-- Forgets what was defined, so a reload defines it again.
function magic.reset()
    defined = {}
end

-- The spell of an effect's name, for the harm its hits do; nil if it isn't a spell.
function magic.element_of(effect_name)
    local element = effect_name:match("^spell:%a+:(%a+):")
    return element and magic.elements[element] and element or nil
end

-- Casts `spell` from the hand of the character `by` (design 0058, D5), toward `angle`, if
-- `mana` holds its cost. Returns the mana left and the effect's id, or nil and why not.
function magic.cast(game, spell, by, angle, mana, worn)
    local cost = magic.cost(spell, worn)
    if cost > mana then
        return nil, "Not enough mana: " .. magic.name(spell) .. " costs " .. cost .. "."
    end
    local x, y = require("creatures").hand(game, by, angle)
    if not x then
        return nil, "No one to cast it."
    end
    local name = magic.define(spell)
    local id = world.play(name, x, y, { angle = angle, by = by })
    if id == 0 then
        return nil, "The spell fizzles."
    end
    return mana - cost, id
end

-- The rune a place teaches (D6): drawn from the world's seed and the place's key, one the
-- starting tome doesn't have; by random.mixed, so each place's is its own draw. With `others`, the keys of other places, one none of them
-- teaches, if any is left (design 0071, D6); else drawn as it would be without them.
function magic.place_rune(seed, key, others)
    local pool = {}
    for _, r in ipairs(magic.all_runes()) do
        local starting = false
        for _, s in ipairs(magic.starting_runes) do
            starting = starting or s == r
        end
        if not starting then
            pool[#pool + 1] = r
        end
    end
    if others then
        local taught = {}
        for _, k in ipairs(others) do
            taught[magic.place_rune(seed, k)] = true
        end
        local left = {}
        for _, r in ipairs(pool) do
            if not taught[r] then
                left[#left + 1] = r
            end
        end
        if #left > 0 then
            pool = left
        end
    end
    return random.mixed(seed, 0x57000 + key):pick(pool)
end

-- A scroll's spell, if the runes can make it (D6): the scroll of fire is a burst of
-- fire, and the scroll of fire bolts a bolt.
magic.scroll_spells = {
    fire = magic.spell("burst", "fire"),
    fire_bolt = magic.spell("bolt", "fire"),
}

-- The runes known, in the window's order.
function magic.known(runes, list)
    local out = {}
    for _, r in ipairs(list or magic.all_runes()) do
        if runes[r] then
            out[#out + 1] = r
        end
    end
    return out
end

-- The next of `list` after `current`, among the runes known; the first after none.
local function next_known(runes, list, current)
    local known = magic.known(runes, list)
    if #known == 0 then
        return nil
    end
    for i, r in ipairs(known) do
        if r == current then
            return known[i % #known + 1]
        end
    end
    return known[1]
end

-- The modifiers' choices, among those known: none, each alone, and each two together.
local function modifier_choices(runes)
    local known = magic.known(runes, magic.modifier_order)
    local choices = { {} }
    for i = 1, #known do
        choices[#choices + 1] = { known[i] }
    end
    for i = 1, #known do
        for j = i + 1, #known do
            choices[#choices + 1] = { known[i], known[j] }
        end
    end
    return choices
end

local function same(a, b)
    if #a ~= #b then
        return false
    end
    for i = 1, #a do
        if a[i] ~= b[i] then
            return false
        end
    end
    return true
end

-- Writing a page (D7): the next form, element or set of modifiers the runes allow. An
-- empty page gets the first form and element known. Returns the page's new spell.
function magic.write(tome, runes, page, what)
    local spell = tome.pages[page]
    if not spell then
        local form = next_known(runes, magic.form_order, nil)
        local element = next_known(runes, magic.element_order, nil)
        if not form or not element then
            return nil
        end
        spell = magic.spell(form, element)
    elseif what == "form" then
        spell = magic.spell(next_known(runes, magic.form_order, spell.form) or spell.form,
                            spell.element, spell.modifiers)
    elseif what == "element" then
        spell = magic.spell(spell.form,
                            next_known(runes, magic.element_order, spell.element) or spell.element,
                            spell.modifiers)
    elseif what == "modifiers" then
        local choices = modifier_choices(runes)
        local at = 0
        for i, c in ipairs(choices) do
            if same(c, spell.modifiers) then
                at = i
            end
        end
        spell = magic.spell(spell.form, spell.element, choices[at % #choices + 1])
    elseif what == "erase" then
        spell = false
    end
    tome.pages[page] = spell
    return spell
end

-- The tome's window (D7), at a guild or a shrine: each page and what can change it, and
-- the scrolls in the pack that can be copied in, at a guild. Returns what was asked.
function magic.window(game, at_guild, slots)
    local asked
    ui.text("Your tome. Runes known: " .. table.concat(magic.known(game.runes), ", ") .. ".")
    for n = 1, magic.pages do
        local spell = game.tome.pages[n]
        ui.text(n .. ". " .. magic.name(spell)
            .. (spell and (", " .. magic.cost(spell, game.worn) .. " mana") or ""))
        if spell then
            if ui.button("Page " .. n .. ": form") then
                asked = { what = "write", page = n, change = "form" }
            end
            if ui.button("Page " .. n .. ": element") then
                asked = { what = "write", page = n, change = "element" }
            end
            if ui.button("Page " .. n .. ": modifiers") then
                asked = { what = "write", page = n, change = "modifiers" }
            end
            if ui.button("Page " .. n .. ": erase") then
                asked = { what = "write", page = n, change = "erase" }
            end
        elseif ui.button("Page " .. n .. ": write") then
            asked = { what = "write", page = n, change = "new" }
        end
    end
    if at_guild then
        for slot = 1, slots do
            local item = game.pack[slot]
            if item and item.class == "scroll" and magic.scroll_spells[item.kind] and not item.owner
                and ui.button("Copy " .. magic.name(magic.scroll_spells[item.kind]) .. " from slot "
                    .. slot .. ", " .. magic.copy_price .. " gold") then
                asked = { what = "copy", slot = slot }
            end
        end
    end
    return asked
end

-- Copies the scroll in `slot` into the tome's first empty page, for gold (D6).
function magic.copy(game, slot)
    local item = game.pack[slot]
    local spell = item and item.class == "scroll" and magic.scroll_spells[item.kind]
    if not spell then
        return "There is no scroll to copy there."
    end
    local page
    for n = 1, magic.pages do
        if not page and not game.tome.pages[n] then
            page = n
        end
    end
    if not page then
        return "Your tome has no empty page."
    end
    if game.gold < magic.copy_price then
        return "Copying it is " .. magic.copy_price .. " gold, and you have " .. game.gold .. "."
    end
    game.gold = game.gold - magic.copy_price
    game.pack[slot] = nil
    game.tome.pages[page] = magic.spell(spell.form, spell.element)
    return "The guild's scribe copies " .. magic.name(spell) .. " onto page " .. page
        .. ", for " .. magic.copy_price .. " gold. The scroll crumbles."
end

-- Learns `runes` (a list); returns those new to the adventurer.
function magic.learn(game, runes)
    local new = {}
    for _, r in ipairs(runes) do
        if not game.runes[r] then
            game.runes[r] = true
            new[#new + 1] = r
        end
    end
    return new
end

-- Mana fills again, each tick (D5).
function magic.tick(mana)
    return math.min(magic.mana, (mana or magic.mana) + magic.fill)
end

return magic
