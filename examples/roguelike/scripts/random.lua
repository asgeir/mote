-- A floor's own random numbers (design 0011, D4): xorshift32, seeded from the world's seed
-- and the depth, so a floor is the same however the player got to it. math.random is
-- left for the game's moment-to-moment randomness.

local random = {}
random.__index = random

local two32 = 4294967296

local function step(x)
    x = bit.bxor(x, bit.lshift(x, 13))
    x = bit.bxor(x, bit.rshift(x, 17))
    return bit.bxor(x, bit.lshift(x, 5))
end

-- A generator for the seed (a whole number up to 2^53) and the depth.
function random.new(seed, depth)
    local x = bit.tobit(seed % two32)
    x = bit.bxor(x, bit.tobit(math.floor(seed / two32)))
    x = bit.bxor(x, bit.tobit(depth * 0x9E3779B9 % two32))
    if x == 0 then
        x = 0x6D2B79F5
    end
    local r = setmetatable({ x = x }, random)
    for _ = 1, 8 do -- stir: nearby seeds start far apart
        r:next()
    end
    return r
end

-- A number in [0, 1).
function random:next()
    self.x = step(self.x)
    return (self.x % two32) / two32
end

-- A whole number from lo to hi, both included.
function random:int(lo, hi)
    return lo + math.floor(self:next() * (hi - lo + 1))
end

-- One of the list's items.
function random:pick(list)
    return list[self:int(1, #list)]
end

return random
