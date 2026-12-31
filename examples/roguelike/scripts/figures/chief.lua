-- A goblin chief's figure (design 0054, D4): 10 cells by 18 over a capsule of 8 by 18,
-- drawn facing right: a goblin larger, with a gold crown and a leather jerkin.

local figure = {
    "   c c c  ",
    "   ccccc  ",
    "  gggggg  ",
    " g gggggg ",
    "   ggggegg",
    "   gggggg ",
    "    ggg   ",
    "  llllllll",
    "  llllllll",
    "  llllllll",
    "   llllll ",
    "   llllll ",
    "   gg  gg ",
    "   gg  gg ",
    "   gg  gg ",
    "   gg  gg ",
    "   gg  gg ",
    "  ggg ggg ",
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

local down = { { 8, 2 }, { 9, 2 }, { 10, 2 }, { 11, 2 }, { 8, 1 }, { 11, 1 } }
local up = { { 5, 2 }, { 6, 2 }, { 7, 2 }, { 5, 1 }, { 6, 10 } }

return {
    width = 10,
    height = 18,
    legend = { g = "goblin skin", l = "leather", e = "eye", c = "gold" },
    frames = {
        stand = frame({}, down),
        walk1 = frame({ [16] = "  gg   gg ", [17] = " gg     gg", [18] = " g      g " }, down),
        walk2 = frame({ [16] = "   gg gg  ", [17] = "   gg gg  ", [18] = "  ggg gg  " }, down),
        jump = frame({ [17] = "   ggggg  ", [18] = "          " }, up),
        fall = frame({ [17] = "  gg   gg ", [18] = " ggg   ggg" }, up),
        bite = frame({ [4] = " g ggggggg", [5] = "   gggggge" }, { { 8, 10 }, { 9, 10 }, { 10, 10 } }),
    },
    animations = {
        stand = { frames = { "stand" } },
        walk = { frames = { { "walk1", event = "step" }, "walk2" }, stride = 4, play = "loop" },
        jump = { frames = { "jump" } },
        fall = { frames = { "fall" } },
        swim = { frames = { "jump", "stand" }, ticks = 12 },
        attack = { frames = { "bite" }, ticks = 12, play = "once" },
    },
}
