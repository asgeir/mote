-- A rat's figure (design 0043, D9): 8 cells by 6 over a capsule of 4 by 6, drawn facing
-- right: long and low, with a pink tail behind.

return {
    width = 8,
    height = 6,
    legend = { u = "fur", f = "flesh", e = "eye" },
    frames = {
        stand = {
            "     u  ",
            "    uuu ",
            "f uuuuue",
            " fuuuuu ",
            "  u  u  ",
            "  u  u  ",
        },
        walk1 = {
            "     u  ",
            "    uuu ",
            "f uuuuue",
            " fuuuuu ",
            " u    u ",
            "u      u",
        },
        walk2 = {
            "     u  ",
            "    uuu ",
            "f uuuuue",
            " fuuuuu ",
            "   uu   ",
            "   uu   ",
        },
        leap = {
            "    uu  ",
            "  uuuuue",
            "fuuuuuu ",
            "  u   u ",
            " u     u",
            "        ",
        },
        bite = {
            "      u ",
            "     uuu",
            "f uuuuue",
            " fuuuuuu",
            "  u  u  ",
            "  u  u  ",
        },
    },
    animations = {
        stand = { frames = { "stand" } },
        walk = { frames = { { "walk1", event = "step" }, "walk2" }, stride = 2 },
        jump = { frames = { "leap" } },
        fall = { frames = { "leap" } },
        attack = { frames = { "bite" }, ticks = 8, play = "once" },
    },
}
