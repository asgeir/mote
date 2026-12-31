-- Equipment (design 0055): what the adventurer wields and wears. A piece is an item of
-- class "weapon", "armour" or "cloak", plain data as items are (design 0012):
--
--   { class = "weapon", kind = "sword", material = "iron", enchant = 1,
--     property = "fire", erosion = 0, worn = 0, known = false }
--
-- `enchant` is from -1 to +3 (D5), `property` one of gear.properties or nil, `erosion`
-- the levels of wear from 0 to 3 (D7), and `worn` the ticks it has been worn, which make
-- it known at a minute (D6). What is worn is `game.worn`: { weapon, armour, cloak }, out
-- of the pack (D1).

local gear = {}

gear.slots = { "weapon", "armour", "cloak" }

-- The weapons (D2): each a swing of its own, as sword.lua sweeps it. `reach` from the
-- wielder's centre, `width` the cut's radius, `ticks` the swing's length, `speed` the push
-- it gives a body over the swing, in cells a second, and `harm` a hit's.
gear.weapons = {
    dagger = { reach = 6, width = 1, ticks = 5, harm = 12, speed = 25 },
    sword = { reach = 8, width = 2, ticks = 8, harm = 20, speed = 40 },
    axe = { reach = 9, width = 3, ticks = 12, harm = 30, speed = 60 },
}
gear.weapon_order = { "dagger", "sword", "axe" }
gear.per_enchant = 4 -- a weapon's harm a point of enchantment (D2)

-- Armour (D3): what each takes off a blow, and what it is made of. A cloak takes nothing
-- unless enchanted; it is cloth or leather (D4).
gear.armours = {
    leather = { protection = 2, material = "leather" },
    mail = { protection = 4, material = "iron" },
}

-- What each costs in a shop (D9), by kind and material, not enchantment (D6).
gear.prices = {
    weapon = { dagger = 15, sword = 40, axe = 60 },
    armour = { leather = 30, mail = 90 },
    cloak = { cloak = 20 },
}

-- The properties (D5), by class; each a stain the game has.
gear.properties = {
    weapon = { "fire", "venom" },
    armour = { "warding", "healthy", "proofed" },
    cloak = { "warding", "healthy", "proofed" },
}
-- What a weapon's property sets on what it hits.
gear.stains = { fire = "burning", venom = "poisoned" }

gear.learn_ticks = 3600 -- a minute of play worn (D6)
gear.wear_ticks = 300 -- five seconds of burning or acid, a level of wear (D7)
gear.max_wear = 3
gear.mend_price = 15 -- a level, at a guild (D7)

function gear.is(item)
    return item ~= nil and (item.class == "weapon" or item.class == "armour" or item.class == "cloak")
end

-- A new piece, unknown.
function gear.new(class, kind, material, enchant, property)
    return { class = class, kind = kind, material = material, enchant = enchant or 0,
             property = property, erosion = 0, worn = 0, known = false }
end

-- The sword every adventurer sets out with (D9): +0, and known.
function gear.starting_sword()
    local s = gear.new("weapon", "sword", "iron", 0)
    s.known = true
    return s
end

-- A piece drawn at `level` (D5, D9), by `r`: a weapon, armour or a cloak, a third each;
-- mail from level 3; enchantment from -1 to +3, likelier higher deeper; and a property
-- with a chance of level / 20, at most a half.
function gear.draw(r, level)
    level = math.max(0, level or 0)
    local class = gear.slots[r:int(1, 3)]
    local kind, material
    if class == "weapon" then
        kind, material = gear.weapon_order[r:int(1, 3)], "iron"
    elseif class == "armour" then
        kind = (level >= 3 and r:next() < 0.5) and "mail" or "leather"
        material = gear.armours[kind].material
    else
        kind, material = "cloak", r:next() < 0.5 and "cloth" or "leather"
    end
    local most = level >= 7 and 3 or level >= 4 and 2 or level >= 2 and 1 or 0
    local enchant = 0
    local roll = r:next()
    if roll < 0.1 then
        enchant = -1
    elseif most > 0 and roll < 0.55 then
        enchant = r:int(1, most)
    end
    local property
    if r:next() < math.min(0.5, level / 20) then
        property = r:pick(gear.properties[class])
    end
    return gear.new(class, kind, material, enchant, property)
end

function gear.price(item)
    local p = gear.prices[item.class]
    return p and p[item.kind]
end

-- Its enchantment as it counts (D7, as decided: A′): wear takes from a bonus, never below
-- +0; a -1 piece stays -1.
function gear.enchant(item)
    if item.enchant <= 0 then
        return item.enchant
    end
    return math.max(0, item.enchant - (item.erosion or 0))
end

-- What wears it: fire burns cloth and leather, acid corrodes iron (D7).
local function wear_by(item)
    return item.material == "iron" and "acid" or "burning"
end

local wear_words = {
    burning = { "burnt", "very burnt", "thoroughly burnt" },
    acid = { "corroded", "very corroded", "thoroughly corroded" },
}
local kind_words = {
    weapon = { dagger = "dagger", sword = "sword", axe = "axe" },
    armour = { leather = "leather coat", mail = "coat of mail" },
}
local property_words = { fire = "of fire", venom = "of venom", warding = "of warding",
                         healthy = "of the healthy" }

-- The name to show (D6): "a sword", "a corroded coat of mail" while unknown; "a +2 sword
-- of fire", "a proofed -1 cloth cloak" once known.
function gear.name(item)
    local words = {}
    if (item.erosion or 0) > 0 then
        words[#words + 1] = wear_words[wear_by(item)][math.min(item.erosion, 3)]
    end
    if item.known and item.property == "proofed" then
        words[#words + 1] = "proofed"
    end
    if item.known then
        words[#words + 1] = (item.enchant >= 0 and "+" or "") .. item.enchant
    end
    if item.class == "cloak" then
        words[#words + 1] = item.material .. " cloak"
    else
        words[#words + 1] = kind_words[item.class][item.kind]
    end
    if item.known and property_words[item.property] then
        words[#words + 1] = property_words[item.property]
    end
    local text = table.concat(words, " ")
    return (text:match("^[aeiou]") and "an " or "a ") .. text
end

-- What the worn armour and cloak take off a blow (D3).
function gear.protection(game)
    local worn = game.worn or {}
    local total = 0
    if worn.armour then
        total = total + gear.armours[worn.armour.kind].protection + gear.enchant(worn.armour)
    end
    if worn.cloak then
        total = total + gear.enchant(worn.cloak)
    end
    return total
end

-- A blow's harm to the player, less their armour, and at least 1 (D3).
function gear.blow(game, harm)
    if harm <= 0 then
        return harm
    end
    return math.max(1, harm - gear.protection(game))
end

-- The wielded weapon's numbers (D2): its kind's, and a hit's harm with its enchantment.
function gear.weapon(game)
    local w = game.worn and game.worn.weapon
    local k = gear.weapons[w and w.kind or "sword"]
    local harm = k.harm + gear.per_enchant * (w and gear.enchant(w) or 0)
    return { reach = k.reach, width = k.width, ticks = k.ticks, speed = k.speed,
             harm = math.max(1, harm), stain = w and gear.stains[w.property] }
end

-- What the worn pieces do to stains (D4, D5): `cloak` while one is worn, and the
-- properties `warding` and `healthy`, for stains.update.
function gear.against_stains(game)
    local worn = game.worn or {}
    local out = { cloak = worn.cloak ~= nil }
    for _, slot in ipairs({ "armour", "cloak" }) do
        local p = worn[slot] and worn[slot].property
        if p == "warding" or p == "healthy" then
            out[p] = true
        end
    end
    return out
end

-- Wears `item` from the pack's `slot` (D1): what was worn there goes into that slot. Returns
-- a message.
function gear.wear(game, slot)
    local item = game.pack[slot]
    game.worn = game.worn or {}
    local was = game.worn[item.class]
    game.worn[item.class] = item
    game.pack[slot] = was
    local verb = item.class == "weapon" and "wield" or "put on"
    local text = "You " .. verb .. " " .. gear.name(item) .. "."
    if was then
        text = text .. " " .. gear.name(was):gsub("^%l", string.upper) .. " goes in your pack ("
            .. slot .. ")."
    end
    return text
end

-- The piece of the worn that wears from `stain` (D4, D7): fire burns the cloak, else
-- leather armour; acid corrodes mail unless a cloak covers it, else the weapon. A proofed
-- piece shields what is beneath and doesn't wear. Returns the slot, or nil.
local function wearing(worn, stain)
    if stain == "burning" then
        if worn.cloak then
            return "cloak"
        elseif worn.armour and worn.armour.material ~= "iron" then
            return "armour"
        end
        return nil
    end
    if worn.armour and worn.armour.material == "iron" and not worn.cloak then
        return "armour"
    elseif worn.weapon and worn.weapon.material == "iron" then
        return "weapon"
    end
    return nil
end

-- Each tick of play (D6, D7): what is worn is learnt at a minute, and burning and acid
-- wear it. Returns a message, or nil.
function gear.tick(game)
    local worn = game.worn
    if not worn then
        return nil
    end
    local message
    for _, slot in ipairs(gear.slots) do
        local item = worn[slot]
        if item and not item.known then
            item.worn = (item.worn or 0) + 1
            if item.worn >= gear.learn_ticks then
                item.known = true
                message = "You know your " .. slot .. " now: " .. gear.name(item) .. "."
            end
        end
    end
    game.wearing = game.wearing or { burning = 0, acid = 0 }
    for _, stain in ipairs({ "burning", "acid" }) do
        if game.stains[stain] > 0 then
            game.wearing[stain] = game.wearing[stain] + 1
            if game.wearing[stain] >= gear.wear_ticks then
                game.wearing[stain] = 0
                local slot = wearing(worn, stain)
                local item = slot and worn[slot]
                if item and item.property ~= "proofed" and item.erosion < gear.max_wear then
                    item.erosion = item.erosion + 1
                    if slot == "cloak" and item.erosion >= gear.max_wear then
                        worn.cloak = nil
                        message = "Your cloak burns away."
                    else
                        message = "Your " .. slot .. " is " .. wear_words[stain][item.erosion] .. "."
                    end
                end
            end
        end
    end
    return message
end

-- What mending the worn costs at a guild (D7): its levels of wear, and the gold.
function gear.mend_cost(game)
    local levels = 0
    for _, slot in ipairs(gear.slots) do
        local item = game.worn and game.worn[slot]
        if item then
            levels = levels + (item.erosion or 0)
        end
    end
    return levels, levels * gear.mend_price
end

-- Mends what is worn, for gold. Returns the guildmaster's words.
function gear.mend(game)
    local levels, cost = gear.mend_cost(game)
    if levels == 0 then
        return "The guildmaster: \"Your gear is sound.\""
    elseif game.gold < cost then
        return "The guildmaster: \"Mending that is " .. cost .. " gold, and you have " .. game.gold .. ".\""
    end
    game.gold = game.gold - cost
    for _, slot in ipairs(gear.slots) do
        local item = game.worn[slot]
        if item then
            item.erosion = 0
        end
    end
    return "The guildmaster has your gear mended, for " .. cost .. " gold."
end

-- ---- How it is seen (D8) ----

-- The player's figure (figures/player.lua), with its tunic in the armour's material and a
-- cloak down its back. Its tunic is rows 6 to 10; the cloak hangs from its shoulders in
-- the cells its arms leave free.
local torso_rows = { [6] = true, [7] = true, [8] = true, [9] = true, [10] = true }
local cloak_cells = { { 6, 1 }, { 7, 1 }, { 8, 1 }, { 9, 1 }, { 10, 1 }, { 11, 1 }, { 12, 1 },
                      { 9, 2 }, { 10, 2 }, { 12, 2 } }
local defined = {}

-- The figure's name for what is worn: "player:iron:cloth", "player:cloth:none".
function gear.figure_name(game)
    local worn = game.worn or {}
    local torso = worn.armour and worn.armour.material or "cloth"
    local cloak = worn.cloak and worn.cloak.material or "none"
    return "player:" .. torso .. ":" .. cloak
end

local function define(name, torso, cloak)
    local base = require("figures.player")
    local def = { width = base.width, height = base.height, legend = {}, frames = {},
                  animations = base.animations }
    for k, v in pairs(base.legend) do
        def.legend[k] = v
    end
    def.legend.t = torso
    if cloak ~= "none" then
        def.legend.k = cloak
    end
    for frame, rows in pairs(base.frames) do
        local out = {}
        for i, row in ipairs(rows) do
            out[i] = torso_rows[i] and row:gsub("c", "t") or row
        end
        if cloak ~= "none" then
            for _, at in ipairs(cloak_cells) do
                local row = out[at[1]]
                if row:sub(at[2], at[2]) == " " then
                    out[at[1]] = row:sub(1, at[2] - 1) .. "k" .. row:sub(at[2] + 1)
                end
            end
        end
        def.frames[frame] = out
    end
    world.define_figure(name, def)
    defined[name] = true
end

-- Gives the player the figure of what they wear, defining it the first time.
function gear.dress(game)
    if not game.player then
        return
    end
    local name = gear.figure_name(game)
    if not defined[name] then
        local torso, cloak = name:match("^player:([^:]+):([^:]+)$")
        define(name, torso, cloak)
    end
    world.set_figure(game.player, name)
end

return gear
