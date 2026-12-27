-- The sword (design 0009, D5): a swing is a quarter circle round the player, toward the
-- pointer, swept over a few ticks. Each tick it cuts bodies within a small circle on the
-- arc, and pushes what it finds away. The terrain and characters aren't cut.

local sword = {}

sword.reach = 8 -- from the player's centre to the arc, in cells: just clear of them
sword.width = 2 -- the cut's radius: a cut, not a hole
sword.ticks = 8 -- the swing's length
sword.speed = 40 -- what it gives a body it hits, in cells a second, spread over the swing

-- A new swing from (x, y), toward `angle` (radians, y downwards), or nil if one is on.
function sword.start(swing, angle)
    if swing and swing.tick < sword.ticks then
        return swing
    end
    return { tick = 0, angle = angle }
end

-- One tick of a swing by the character `self`. Returns the characters it hit this tick.
function sword.update(swing, self)
    if not swing or swing.tick >= sword.ticks then
        return {}
    end
    local me = world.character(self)
    if not me then
        swing.tick = sword.ticks
        return {}
    end
    local quarter = math.pi / 2
    local a = swing.angle - quarter / 2 + quarter * swing.tick / (sword.ticks - 1)
    local dx, dy = math.cos(a), math.sin(a)
    local x = math.floor(me.x + dx * sword.reach + 0.5)
    local y = math.floor(me.y + dy * sword.reach + 0.5)
    swing.tick = swing.tick + 1
    swing.x, swing.y = x, y

    world.cut_circle(x, y, sword.width)
    local hit = {}
    for _, id in ipairs(world.bodies_in(x, y, sword.width)) do
        if id ~= self then
            local body = world.body(id)
            local push = body.mass * sword.speed / sword.ticks
            world.push_body(id, dx * push, dy * push)
            if body.character then
                hit[#hit + 1] = id
            end
        end
    end
    return hit
end

return sword
