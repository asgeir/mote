-- The people's figure (design 0043, D9): 8 cells by 14 over a capsule of 6 by 14, drawn
-- facing right: an adventurer or a shopkeeper in leather.

local figure = {
    "  eeee  ",
    " eeffff ",
    "  fffef ",
    "  ffff  ",
    " llllll ",
    " llllll ",
    " llllll ",
    "  llll  ",
    "  eeee  ",
    "  llll  ",
    "  l  l  ",
    "  f  f  ",
    "  f  f  ",
    "  e  e  ",
}

local function frame(rows, arms)
    local out = {}
    for i, row in ipairs(figure) do
        out[i] = rows[i] or row
    end
    for _, at in ipairs(arms) do
        local row = out[at[1]]
        out[at[1]] = row:sub(1, at[2] - 1) .. "f" .. row:sub(at[2] + 1)
    end
    return out
end

local down = { { 6, 1 }, { 7, 1 }, { 8, 1 }, { 6, 8 }, { 7, 8 }, { 8, 8 } }
local up = { { 3, 1 }, { 4, 1 }, { 5, 1 }, { 3, 8 }, { 4, 8 }, { 5, 8 } }
local apart = { [11] = "  l  l  ", [12] = " f    f ", [13] = "f      f", [14] = "e      e" }
local passing = { [11] = "  l  l  ", [12] = "  f  f  ", [13] = "  f f   ", [14] = "  e ee  " }

return {
    width = 8,
    height = 14,
    legend = { f = "flesh", l = "leather", e = "eye" },
    frames = {
        stand = frame({}, down),
        walk1 = frame(apart, { { 6, 8 }, { 7, 8 }, { 7, 1 }, { 8, 1 }, { 9, 1 } }),
        walk2 = frame(passing, down),
        walk3 = frame(apart, { { 6, 1 }, { 7, 1 }, { 7, 8 }, { 8, 8 }, { 9, 8 } }),
        jump = frame({ [13] = "  ff ff ", [14] = "        " }, up),
        fall = frame({ [13] = " f    f ", [14] = " e    e " }, up),
        strike = frame({ [5] = " lllllff", [6] = " llllll " }, { { 6, 1 }, { 7, 1 }, { 8, 1 } }),
    },
    animations = {
        stand = { frames = { "stand" } },
        walk = { frames = { { "walk1", event = "step" }, "walk2", { "walk3", event = "step" }, "walk2" },
                 stride = 3 },
        jump = { frames = { "jump" } },
        fall = { frames = { "fall" } },
        swim = { frames = { "jump", "stand" }, ticks = 10 },
        attack = { frames = { "strike" }, ticks = 10, play = "once" },
    },
}
