-- The necromancer's figure (design 0072, D4): 8 cells by 18 over a capsule of 8 by 18, as
-- the goblin chief is tall, drawn facing right: a hooded robe to the ground, a pale face
-- and bony hands.

local figure = {
    "  rrrr  ",
    " rrrrrr ",
    " rrbbbr ",
    " rrbebb ",
    " rrbbbr ",
    "  rrrr  ",
    " rrrrrr ",
    "rrrrrrrr",
    "rrrrrrrr",
    "rrrrrrrr",
    " rrrrrr ",
    " rrrrrr ",
    " rrrrrr ",
    " rrrrrr ",
    " rrrrrr ",
    "rrrrrrrr",
    "rrrrrrrr",
    "rr    rr",
}

local function frame(rows, hands)
    local out = {}
    for i, row in ipairs(figure) do
        out[i] = rows[i] or row
    end
    for _, at in ipairs(hands) do
        local row = out[at[1]]
        out[at[1]] = row:sub(1, at[2] - 1) .. "b" .. row:sub(at[2] + 1)
    end
    return out
end

local low = { { 10, 8 }, { 10, 1 } }
local high = { { 7, 8 }, { 6, 8 }, { 10, 1 } }

return {
    width = 8,
    height = 18,
    legend = { r = "robe", b = "bone", e = "eye" },
    frames = {
        stand = frame({}, low),
        walk1 = frame({ [17] = "rrrrrrr ", [18] = "rr   rr " }, low),
        walk2 = frame({ [17] = " rrrrrrr", [18] = " rr   rr" }, low),
        cast = frame({}, high),
    },
    animations = {
        stand = { frames = { "stand" } },
        walk = { frames = { { "walk1", event = "step" }, "walk2" }, stride = 3, play = "loop" },
        jump = { frames = { "stand" } },
        fall = { frames = { "stand" } },
        swim = { frames = { "stand" } },
        attack = { frames = { "cast" }, ticks = 14, play = "once" },
    },
}
