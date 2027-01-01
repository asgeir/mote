-- The sword (design 0009, D5): a swing is a quarter circle round the player, toward the
-- pointer, swept over a few ticks. Each tick it cuts bodies within a small circle on the
-- arc, and pushes what it finds away. The terrain and characters aren't cut, but for the
-- lost city's vines (design 0071, D5), which it cuts where it sweeps. Each weapon
-- (design 0055, D2) sweeps its own: `weapon` is gear.weapon's numbers, the sword's below
-- if none is given.

local sword = {}

sword.reach = 8 -- from the player's centre to the arc, in cells: just clear of them
sword.width = 2 -- the cut's radius: a cut, not a hole
sword.ticks = 8 -- the swing's length
sword.speed = 40 -- what it gives a body it hits, in cells a second, spread over the swing

-- Whether a swing is still sweeping.
function sword.on(swing)
    return swing ~= nil and swing.tick < (swing.ticks or sword.ticks)
end

-- A new swing toward `angle` (radians, y downwards) with `weapon`, or the swing that is on.
function sword.start(swing, angle, weapon)
    if sword.on(swing) then
        return swing
    end
    weapon = weapon or sword
    return { tick = 0, angle = angle, reach = weapon.reach, width = weapon.width,
             ticks = weapon.ticks, speed = weapon.speed }
end

-- The vine cells within `radius` of (x, y) become air (design 0071, D5): no other cells.
function sword.cut_vines(x, y, radius)
    for cy = y - radius, y + radius do
        for cx = x - radius, x + radius do
            if (cx - x) ^ 2 + (cy - y) ^ 2 <= radius * radius
                and world.material_at(cx, cy) == "vine" then
                world.fill_rect(cx, cy, cx, cy, "air")
            end
        end
    end
end

-- One tick of a swing by the character `self`. Returns the characters it hit this tick.
function sword.update(swing, self)
    if not sword.on(swing) then
        return {}
    end
    local ticks = swing.ticks or sword.ticks
    local reach, width = swing.reach or sword.reach, swing.width or sword.width
    local me = world.character(self)
    if not me then
        swing.tick = ticks
        return {}
    end
    local quarter = math.pi / 2
    local a = swing.angle - quarter / 2 + quarter * swing.tick / (ticks - 1)
    local dx, dy = math.cos(a), math.sin(a)
    -- At its reach from the torso's middle, a cell above the capsule's (design 0058, D5).
    local x = math.floor(me.x + dx * reach + 0.5)
    local y = math.floor(me.y - 1 + dy * reach + 0.5)
    swing.tick = swing.tick + 1
    swing.x, swing.y = x, y

    world.cut_circle(x, y, width)
    sword.cut_vines(x, y, width)
    local hit = {}
    for _, id in ipairs(world.bodies_in(x, y, width)) do
        if id ~= self then
            local body = world.body(id)
            local push = body.mass * (swing.speed or sword.speed) / ticks
            world.push_body(id, dx * push, dy * push)
            if body.character then
                hit[#hit + 1] = id
            end
        end
    end
    return hit
end

return sword
