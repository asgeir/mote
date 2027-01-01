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

-- The low 32 bits of a * b, for whole numbers from 0 to 2^32 - 1: in halves, so no product
-- passes 2^53, where a double stops being exact.
local function times(a, b)
    local lo, hi = a % 65536, math.floor(a / 65536)
    return (lo * b + (hi * b % 65536) * 65536) % two32
end

local function unsigned(x)
    return x % two32
end

-- MurmurHash3's finaliser: every bit of x stirs every bit of the answer.
local function fmix(x)
    x = unsigned(bit.bxor(x, bit.rshift(x, 16)))
    x = times(x, 0x85EBCA6B)
    x = unsigned(bit.bxor(x, bit.rshift(x, 13)))
    x = times(x, 0xC2B2AE35)
    return unsigned(bit.bxor(x, bit.rshift(x, 16)))
end

-- A generator for the seed and the key whose draws don't follow from other keys'.
-- random.new(seed, depth) starts from the seed XOR a number from the depth, and xorshift
-- is linear, so the first draws of two depths differ by the same bits whatever the seed:
-- a single pick for one depth agrees with another's in every world, or in none. Here the
-- seed and the key are hashed together first.
function random.mixed(seed, key)
    local h = fmix(unsigned(key))
    h = fmix(unsigned(bit.bxor(h, bit.tobit(math.floor(seed / two32) % two32))))
    h = fmix(unsigned(bit.bxor(h, bit.tobit(seed % two32))))
    return random.new(h, 0)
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
