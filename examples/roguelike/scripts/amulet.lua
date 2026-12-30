-- The amulet (design 0016, D1, D5): one, lying where the deepest floor's stairs would be.
-- Carried back up to the first level, it wins the run. It is an item of its own class,
-- picked up, used and thrown as any item, and always known.

local amulet = {}

amulet.depth = 5 -- the deepest floor: it has no stairs down
amulet.item = { class = "amulet", kind = "amulet", labelled = true }
amulet.shape = { " gg ", "gggg", "gggg", " gg " }
local gold = { g = "gold" }
-- A keepsake (design 0050, D6): a thing a settlement lost, lying as the amulet does, and
-- kept in the same list, but of its own class and look.
amulet.keepsake = { "www", "www" }
local wood = { w = "wood" }

-- The amulet, or a keepsake, lying with its foot's middle at (x, y), recorded in
-- `lying`, the amulets in the world by id. Returns its id, or 0.
function amulet.spawn(lying, item, x, y)
    local shape = item.class == "keepsake" and amulet.keepsake or amulet.shape
    local id = world.spawn_body(math.floor(x) - 2, math.floor(y) - #shape, shape,
        item.class == "keepsake" and wood or gold)
    if id ~= 0 then
        lying[id] = item
    end
    return id
end

-- Throws it from the character `self`, toward `angle`: small and heavy, it goes a short way.
function amulet.throw(lying, item, self, angle)
    local me = world.character(self)
    local dx, dy = math.cos(angle), math.min(math.sin(angle), 0.3)
    local id = amulet.spawn(lying, item, me.x + dx * 9, me.y + 4)
    if id ~= 0 then
        local b = world.body(id)
        world.push_body(id, dx * 30 * b.mass, dy * 30 * b.mass)
    end
    return id
end

-- Whether the pack holds it.
function amulet.carried(pack)
    for slot = 1, 9 do
        if pack[slot] and pack[slot].class == "amulet" then
            return true
        end
    end
    return false
end

return amulet
