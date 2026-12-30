-- Value noise for the world map (design 0049, D3), as Red Blob Games's "Making maps with
-- noise functions" uses it: a lattice of random values, smoothly mixed between, and
-- octaves of it summed with halving amplitudes. Its own random numbers, so making a
-- map leaves math.random as it was.

local random = require("random")

local noise = {}
noise.__index = noise

local size = 256 -- the lattice repeats after this many points each way

-- A noise field for the seed; `which` tells apart fields of one seed (height, wetness).
function noise.new(seed, which)
    local r = random.new(seed, 0x20000 + which)
    local values, order = {}, {}
    for i = 0, size - 1 do
        values[i] = r:next()
        order[i] = i
    end
    for i = size - 1, 1, -1 do -- shuffled, so the lattice's rows and columns don't line up
        local j = r:int(0, i)
        order[i], order[j] = order[j], order[i]
    end
    return setmetatable({ values = values, order = order }, noise)
end

local function smooth(t)
    return t * t * (3 - 2 * t)
end

function noise:point(x, y)
    local o = self.order
    return self.values[o[(o[x % size] + y) % size]]
end

-- The field at (x, y), from 0 to 1: one point of the lattice a unit apart.
function noise:at(x, y)
    local x0, y0 = math.floor(x), math.floor(y)
    local tx, ty = smooth(x - x0), smooth(y - y0)
    local a, b = self:point(x0, y0), self:point(x0 + 1, y0)
    local c, d = self:point(x0, y0 + 1), self:point(x0 + 1, y0 + 1)
    local top, bottom = a + (b - a) * tx, c + (d - c) * tx
    return top + (bottom - top) * ty
end

-- Octaves summed: each twice the frequency and half the amplitude of the last, divided
-- by the amplitudes' sum, so the result stays from 0 to 1.
function noise:octaves(x, y, count)
    local sum, amplitude, total, frequency = 0, 1, 0, 1
    for _ = 1, count do
        sum = sum + amplitude * self:at(x * frequency, y * frequency)
        total = total + amplitude
        amplitude = amplitude / 2
        frequency = frequency * 2
    end
    return sum / total
end

return noise
