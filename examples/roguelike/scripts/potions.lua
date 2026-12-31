-- Potions (design 0009): each is a material and a stain. Drunk, it stains the drinker at
-- once; thrown, it is a glass bottle that shatters on what it hits, fast enough, and
-- spills its material there. A bottle lying on a floor is the same body (design 0012).

local potions = {}

potions.kinds = {
    { name = "water", material = "water", stain = "wet", harm = 0 },
    { name = "oil", material = "oil", stain = "oiled", harm = 0 },
    { name = "acid", material = "acid", stain = "acid", harm = 15 },
    { name = "poison", material = "poison_gas", stain = "poisoned", harm = 5 },
    -- Design 0020: it widens the drinker's darkvision for a while.
    { name = "darkvision", material = "elixir", stain = "darkvision", harm = 0 },
}

-- The kind of the name.
function potions.kind(name)
    for _, k in ipairs(potions.kinds) do
        if k.name == name then
            return k
        end
    end
    return nil
end

potions.speed = 120 -- a throw, in cells a second
potions.shatters = 30 -- a hit at least this fast breaks a bottle, in cells a second
potions.shards = 14 -- the glass that flies off a broken bottle, as visual particles
potions.spill = 4 -- the radius of what a broken bottle spills

potions.bottle = { " g ", "ggg", "ggg", "ggg" }
local glass = { g = "glass" }

-- A bottle of the item standing with its foot's middle at (x, y), recorded in `bottles`,
-- the bottles in the world by id, and watched so that it breaks. Returns its id, or 0.
function potions.spawn(bottles, item, x, y)
    local id = world.spawn_body(math.floor(x) - 1, math.floor(y) - #potions.bottle, potions.bottle, glass)
    if id ~= 0 then
        world.watch_hits(id, potions.shatters)
        item.cells = world.body(id).cells
        bottles[id] = item
    end
    return id
end

-- Fills the air within `radius` of (x, y) with `material`, leaving the rest as it is.
local function spill(x, y, radius, material)
    x, y = math.floor(x), math.floor(y)
    for cy = y - radius, y + radius do
        for cx = x - radius, x + radius do
            local dx, dy = cx - x, cy - y
            if dx * dx + dy * dy <= radius * radius and world.material_at(cx, cy) == "air" then
                world.spawn_circle(cx, cy, 0, material)
            end
        end
    end
end

-- Breaks the bottle `id` of `bottles` at (x, y): it shatters, and spills its potion a
-- little above, so that a liquid lands rather than fills the floor. Returns its item.
function potions.break_bottle(bottles, id, x, y)
    local item = bottles[id]
    bottles[id] = nil
    world.shatter_body(id)
    -- Glass flies off it (design 0025, D10), only to look at: the shards that stay are
    -- the bottle's own cells.
    world.emit(x, y, "shard", potions.shards, { vy = -12, spread = 14 })
    spill(x, y - potions.spill, potions.spill, potions.kind(item.kind).material)
    return item
end

-- A watched body's hit: a bottle in `bottles` breaks. Returns its item, or nil if it
-- wasn't a bottle.
function potions.on_hit(bottles, e)
    if not bottles[e.body] then
        return nil
    end
    return potions.break_bottle(bottles, e.body, e.x, e.y)
end

-- Drinking a potion of `kind`: its stain at once, and its harm.
function potions.drink(kind, stains)
    stains[kind.stain] = 1
    if kind.stain == "wet" then
        stains.burning = 0
    end
    return kind.harm
end

return potions
