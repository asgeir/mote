-- The Bodies bay's walker (design 0043): 8 cells by 16 of wood, with stone for its eye,
-- its belt and its feet, drawn facing right.

local figure = {
    "   ww   ",
    "  wwww  ",
    "  wwwsw ",
    "  wwww  ",
    "   ww   ",
    " wwwwww ",
    " wwwwww ",
    " wwwwww ",
    "  wwww  ",
    "  wwww  ",
    "  ssss  ",
    "  wwww  ",
    "  w  w  ",
    "  w  w  ",
    "  w  w  ",
    "  s  s  ",
}

-- The figure with `rows` (by row, from 1) in place of its own, and arms at `arms`,
-- { row, column } from 1.
local function frame(rows, arms)
    local out = {}
    for i, row in ipairs(figure) do
        out[i] = rows[i] or row
    end
    for _, at in ipairs(arms) do
        local row = out[at[1]]
        out[at[1]] = row:sub(1, at[2] - 1) .. "w" .. row:sub(at[2] + 1)
    end
    return out
end

local down = { { 7, 1 }, { 8, 1 }, { 9, 1 }, { 7, 8 }, { 8, 8 }, { 9, 8 } }
local up = { { 4, 1 }, { 5, 1 }, { 6, 1 }, { 4, 8 }, { 5, 8 }, { 6, 8 } }
local apart = { [13] = "  w  w  ", [14] = " w    w ", [15] = "w      w", [16] = "s      s" }
local passing = { [13] = "  w  w  ", [14] = "  w  w  ", [15] = "  w w   ", [16] = "  s ss  " }

return {
    width = 8,
    height = 16,
    legend = { w = "wood", s = "stone" },
    frames = {
        stand = frame({}, down),
        walk1 = frame(apart, { { 7, 8 }, { 8, 8 }, { 8, 1 }, { 9, 1 }, { 10, 1 } }),
        walk2 = frame(passing, down),
        walk3 = frame(apart, { { 7, 1 }, { 8, 1 }, { 8, 8 }, { 9, 8 }, { 10, 8 } }),
        jump = frame({ [15] = "  ww ww ", [16] = "        " }, up),
        fall = frame({ [15] = " w    w ", [16] = " s    s " }, up),
    },
    animations = {
        stand = { frames = { "stand" } },
        walk = { frames = { "walk1", "walk2", "walk3", "walk2" }, stride = 3 },
        jump = { frames = { "jump" } },
        fall = { frames = { "fall" } },
    },
}
