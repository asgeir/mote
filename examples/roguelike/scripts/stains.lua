-- Stains and health (design 0009), after Noita's: what the player touches stains them,
-- time wears stains off, and the stains act on each other and on health.
--
-- Each stain is an amount from 0 to 1. Touching what makes one fills it in a second;
-- it wears off in five, unless its rule says otherwise.

local stains = {}

-- The stains, in the order the HUD shows them.
stains.names = { "wet", "oiled", "burning", "acid", "poisoned", "darkvision" }

-- What makes each, by material.
local makes = {
    water = "wet",
    oil = "oiled",
    acid = "acid",
    poison_gas = "poisoned",
    elixir = "darkvision",
}
-- Lava and its crust burn as fire does (design 0081, D3).
local hot = { fire = true, embers = true, lava = true, ["held lava"] = true, ["lava crust"] = true }
-- And lava harms by touching it, on top: health a second while it is touched (D3).
local molten = { lava = true, ["held lava"] = true }
stains.molten = 30

local tick = 1 / 60
local fill = tick -- a second to fill
local wear = tick / 5 -- five to wear off
-- Darkvision (design 0020) wears off in a minute.
local wears = { darkvision = tick / 60 }

-- Health lost a second, by stain, while it is on: Noita's fire takes 2% a second; ours is
-- quicker, as a level is short.
local harm = { burning = 5, acid = 4, poisoned = 2 }

function stains.new()
    local s = {}
    for _, name in ipairs(stains.names) do
        s[name] = 0
    end
    return s
end

local function clamp(v)
    return math.max(0, math.min(1, v))
end

-- A blessing of the temple (design 0052, D5) takes a stain's harm away; the stain is on
-- as before.
local spared = { fireproof = "burning", poisonproof = "poisoned" }

-- What a cloak does (design 0055, D4): the stains from what its wearer touches fill at
-- half the rate, and fire catches at half; water, oil and darkvision as before. Warding
-- and the healthy (D5) halve burning's and poison's harm.
local cloaked = { acid = true, poisoned = true }
local halved = { warding = "burning", healthy = "poisoned" }

-- One tick for a character: `touching` is world.character(id).touching, `blessing` the
-- temple's, if any, and `worn` what the player's gear does (gear.against_stains), if any.
-- Returns the health lost.
function stains.update(s, touching, blessing, worn)
    worn = worn or {}
    local touched = {}
    for material, cells in pairs(touching) do
        if makes[material] then
            touched[makes[material]] = true
        end
        if hot[material] then
            touched.hot = true
        end
        if molten[material] then
            touched.molten = true
        end
    end

    for _, name in ipairs(stains.names) do
        if touched[name] then
            s[name] = clamp(s[name] + ((worn.cloak and cloaked[name]) and fill / 2 or fill))
        elseif name ~= "burning" then
            s[name] = clamp(s[name] - (wears[name] or wear))
        end
    end

    -- Fire: wet stops it and is dried by it; otherwise it catches at once.
    if touched.hot then
        if s.wet > 0 then
            s.wet = clamp(s.wet - 2 * fill)
        else
            s.burning = math.max(s.burning, worn.cloak and 0.5 or 1)
        end
    end
    -- Oil keeps it burning longer; water and acid put it out. Oil doesn't: it burns.
    s.burning = clamp(s.burning - (s.oiled > 0 and tick / 8 or tick / 3))
    if touched.wet or touched.acid then
        s.burning = 0
    end
    -- Water washes acid off.
    if touched.wet then
        s.acid = clamp(s.acid - 2 * fill)
    end

    -- In order, with ipairs: pairs() would add them in an order that changes between
    -- runs, and the sum could differ in its last bit.
    local lost = 0
    for _, name in ipairs(stains.names) do
        if harm[name] and s[name] > 0 and spared[blessing] ~= name then
            local half = (worn.warding and halved.warding == name) or (worn.healthy and halved.healthy == name)
            lost = lost + harm[name] * tick * (half and 0.5 or 1)
        end
    end
    -- Lava's touch (design 0081, D3): spared as burning is, and halved by warding.
    if touched.molten and spared[blessing] ~= "burning" then
        lost = lost + stains.molten * tick * (worn.warding and 0.5 or 1)
    end
    return lost
end

-- The stains that are on, by name, in the order of stains.names.
function stains.on(s)
    local on = {}
    for _, name in ipairs(stains.names) do
        if s[name] > 0 then
            on[#on + 1] = name
        end
    end
    return on
end

return stains
