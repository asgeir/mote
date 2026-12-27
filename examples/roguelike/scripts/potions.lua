-- Potions (design 0009): each is a material and a stain. Drunk, it stains the drinker at
-- once; thrown, it is a glass bottle that shatters on what it hits, fast enough, and
-- spills its material there.

local potions = {}

potions.kinds = {
    { name = "water", material = "water", stain = "wet", harm = 0 },
    { name = "oil", material = "oil", stain = "oiled", harm = 0 },
    { name = "acid", material = "acid", stain = "acid", harm = 15 },
    { name = "poison", material = "poison_gas", stain = "poisoned", harm = 5 },
}

potions.speed = 120 -- a throw, in cells a second
potions.shatters = 30 -- a hit at least this fast breaks a bottle, in cells a second
potions.spill = 4 -- the radius of what a broken bottle spills

local bottle = { " g ", "ggg", "ggg", "ggg" }
local glass = { g = "glass" }

-- Throws a bottle of `kind` from the character `self`, toward `angle`, and records it in
-- `bottles`, the bottles in flight by id. Returns its id. A throw is never steeper down
-- than a little below level, so that the bottle starts clear of the floor.
function potions.throw(bottles, kind, self, angle)
    local me = world.character(self)
    local dx, dy = math.cos(angle), math.sin(angle)
    if dy > 0.3 then
        dx, dy = (dx < 0 and -1 or 1) * math.sqrt(1 - 0.09), 0.3
    end
    -- Clear of the thrower's capsule, so that it doesn't hit them at once.
    local x = math.floor(me.x + dx * 8 - 1)
    local y = math.floor(me.y + dy * 12 - 2)
    local id = world.spawn_body(x, y, bottle, glass)
    if id == 0 then
        return 0
    end
    local b = world.body(id)
    world.push_body(id, dx * potions.speed * b.mass, dy * potions.speed * b.mass)
    world.watch_hits(id, potions.shatters)
    bottles[id] = kind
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

-- A watched body's hit: a bottle in `bottles` breaks, and spills its potion. Returns the
-- potion's kind, or nil if it wasn't a bottle.
function potions.on_hit(bottles, e)
    local kind = bottles[e.body]
    if not kind then
        return nil
    end
    bottles[e.body] = nil
    world.shatter_body(e.body)
    -- A little above where it hit, so that a liquid lands rather than fills the floor.
    spill(e.x, e.y - potions.spill, potions.spill, kind.material)
    return kind
end

-- Drinking `kind`: its stain at once, and its harm.
function potions.drink(kind, stains)
    stains[kind.stain] = 1
    if kind.stain == "wet" then
        stains.burning = 0
    end
    return kind.harm
end

return potions
