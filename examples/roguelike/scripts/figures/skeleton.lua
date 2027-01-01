-- A skeleton's figure (design 0072, D4): 8 cells by 14 over a capsule of 6 by 14, drawn
-- facing right: bone, with the dark of its eyes and the gaps between its ribs.

local figure = {
    "  bbbb  ",
    " bbebeb ",
    "  bbbb  ",
    "   bb   ",
    " bbbbbb ",
    " b bb b ",
    " bbbbbb ",
    "  b  b  ",
    "  bbbb  ",
    "  b  b  ",
    "  b  b  ",
    "  b  b  ",
    "  b  b  ",
    " bb bb  ",
}

local function frame(rows, arms)
    local out = {}
    for i, row in ipairs(figure) do
        out[i] = rows[i] or row
    end
    for _, at in ipairs(arms) do
        local row = out[at[1]]
        out[at[1]] = row:sub(1, at[2] - 1) .. "b" .. row:sub(at[2] + 1)
    end
    return out
end

local down = { { 6, 1 }, { 7, 1 }, { 8, 1 }, { 6, 8 }, { 7, 8 }, { 8, 8 } }
local up = { { 3, 1 }, { 4, 1 }, { 5, 1 }, { 3, 8 }, { 4, 8 }, { 5, 8 } }

return {
    width = 8,
    height = 14,
    legend = { b = "bone", e = "eye" },
    frames = {
        stand = frame({}, down),
        walk1 = frame({ [12] = " b    b ", [13] = "b      b", [14] = "b      b" }, down),
        walk2 = frame({ [12] = "  b b   ", [13] = "  b b   ", [14] = " bb b   " }, down),
        jump = frame({ [13] = "  bb bb ", [14] = "        " }, up),
        fall = frame({ [13] = " b    b ", [14] = "bb    bb" }, up),
        strike = frame({ [5] = " bbbbbbb", [6] = " b bb b " }, { { 6, 1 }, { 7, 1 }, { 8, 1 } }),
    },
    animations = {
        stand = { frames = { "stand" } },
        walk = { frames = { { "walk1", event = "step" }, "walk2" }, stride = 3, play = "loop" },
        jump = { frames = { "jump" } },
        fall = { frames = { "fall" } },
        swim = { frames = { "jump", "stand" }, ticks = 12 },
        attack = { frames = { "strike" }, ticks = 10, play = "once" },
    },
}
