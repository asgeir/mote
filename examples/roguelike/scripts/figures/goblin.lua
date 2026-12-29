-- A goblin's figure (design 0043, D9): 8 cells by 14 over a capsule of 6 by 14, drawn facing
-- right: green, with a pointed ear, a long nose and a loincloth.

local figure = {
    " g ggg  ",
    "  ggggg ",
    "  gggegg",
    "  gggg  ",
    "   gg   ",
    " gggggg ",
    " gggggg ",
    "  gggg  ",
    "  llll  ",
    "  llll  ",
    "  g  g  ",
    "  g  g  ",
    "  g  g  ",
    " gg gg  ",
}

local function frame(rows, arms)
    local out = {}
    for i, row in ipairs(figure) do
        out[i] = rows[i] or row
    end
    for _, at in ipairs(arms) do
        local row = out[at[1]]
        out[at[1]] = row:sub(1, at[2] - 1) .. "g" .. row:sub(at[2] + 1)
    end
    return out
end

local down = { { 7, 1 }, { 8, 1 }, { 9, 1 }, { 7, 8 }, { 8, 8 }, { 9, 8 } }
local up = { { 4, 1 }, { 5, 1 }, { 6, 1 }, { 4, 8 }, { 5, 8 }, { 6, 8 } }

return {
    width = 8,
    height = 14,
    legend = { g = "goblin skin", l = "leather", e = "eye" },
    frames = {
        stand = frame({}, down),
        walk1 = frame({ [12] = " g    g ", [13] = "g      g", [14] = "g      g" }, down),
        walk2 = frame({ [12] = "  g g   ", [13] = "  g g   ", [14] = " gg g   " }, down),
        jump = frame({ [13] = "  gg gg ", [14] = "        " }, up),
        fall = frame({ [13] = " g    g ", [14] = "gg    gg" }, up),
        bite = frame({ [2] = "  gggggg", [3] = "  gggeg " }, { { 6, 8 }, { 7, 8 }, { 8, 1 } }),
    },
    animations = {
        stand = { frames = { "stand" } },
        walk = { frames = { { "walk1", event = "step" }, "walk2" }, stride = 3, play = "loop" },
        jump = { frames = { "jump" } },
        fall = { frames = { "fall" } },
        swim = { frames = { "jump", "stand" }, ticks = 12 },
        attack = { frames = { "bite" }, ticks = 10, play = "once" },
    },
}
