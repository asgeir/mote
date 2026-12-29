-- The player's figure (design 0043): 8 cells by 16 over its capsule of 6 by 16, drawn facing
-- right. Each frame is the figure below with some rows changed and its arms put in.

local figure = {
    "  eeee  ",
    " eeffff ",
    "  fffef ",
    "  ffff  ",
    "   ff   ",
    " cccccc ",
    " cccccc ",
    " cccccc ",
    "  cccc  ",
    "  cccc  ",
    "  eeee  ",
    "  cccc  ",
    "  c  c  ",
    "  f  f  ",
    "  f  f  ",
    "  e  e  ",
}

-- The figure with `rows` (by row, from 1) in place of its own, and flesh at each of `arms`,
-- { row, column } from 1.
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

local down = { { 7, 1 }, { 8, 1 }, { 9, 1 }, { 7, 8 }, { 8, 8 }, { 9, 8 } }
local fore = { { 7, 8 }, { 8, 8 }, { 8, 1 }, { 9, 1 }, { 10, 1 } } -- the front arm forward
local back = { { 7, 1 }, { 8, 1 }, { 8, 8 }, { 9, 8 }, { 10, 8 } }
local up = { { 4, 1 }, { 5, 1 }, { 6, 1 }, { 4, 8 }, { 5, 8 }, { 6, 8 } }
local apart = { [13] = "  c  c  ", [14] = " f    f ", [15] = "f      f", [16] = "e      e" }
local passing = { [13] = "  c  c  ", [14] = "  f  f  ", [15] = "  f f   ", [16] = "  e ee  " }

return {
    width = 8,
    height = 16,
    legend = { f = "flesh", c = "cloth", e = "eye" },
    frames = {
        stand = frame({}, down),
        walk1 = frame(apart, fore),
        walk2 = frame(passing, down),
        walk3 = frame(apart, back),
        walk4 = frame(passing, down),
        jump = frame({ [15] = "  ff ff ", [16] = "        " }, up),
        fall = frame({ [15] = " f    f ", [16] = " e    e " }, { { 5, 1 }, { 6, 1 }, { 5, 8 }, { 6, 8 } }),
        swim = frame(apart, up),
        windup = frame({}, { { 3, 1 }, { 4, 1 }, { 5, 1 }, { 7, 8 }, { 8, 8 }, { 9, 8 } }),
        strike = frame({ [6] = " ccccccf", [7] = " ccccccf" }, { { 7, 1 }, { 8, 1 }, { 9, 1 } }),
    },
    animations = {
        stand = { frames = { "stand" } },
        -- A footstep's sound as each foot lands (design 0044).
        walk = { frames = { { "walk1", event = "step" }, "walk2", { "walk3", event = "step" }, "walk4" },
                 stride = 3 },
        jump = { frames = { "jump" } },
        fall = { frames = { "fall" } },
        swim = { frames = { "swim", "stand" }, ticks = 10 },
        -- F's swing (design 0009, D5): the sword cuts from its "hit", as the arm comes down.
        attack = { frames = { "windup", { "strike", event = "hit", ticks = 8 } }, ticks = 3,
                   play = "once" },
    },
}
