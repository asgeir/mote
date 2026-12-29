-- An acid slime's figure (design 0043, D9): 8 cells by 8 over a capsule of 6 by 8, drawn
-- facing right. It squashes and stretches as it creeps.

return {
    width = 8,
    height = 8,
    legend = { s = "slime", e = "eye" },
    frames = {
        stand = {
            "        ",
            "        ",
            "  ssss  ",
            " ssssss ",
            " sssese ",
            "ssssssss",
            "ssssssss",
            "ssssssss",
        },
        squash = {
            "        ",
            "        ",
            "        ",
            "  ssss  ",
            " ssssese",
            "ssssssss",
            "ssssssss",
            "ssssssss",
        },
        stretch = {
            "        ",
            "  ssss  ",
            " ssssss ",
            " sssese ",
            " ssssss ",
            " ssssss ",
            "ssssssss",
            " ssssss ",
        },
        tall = {
            "  ssss  ",
            " ssssss ",
            " sssese ",
            " ssssss ",
            "  ssss  ",
            "  ssss  ",
            "  ssss  ",
            "   ss   ",
        },
    },
    animations = {
        stand = { frames = { "stand", "squash" }, ticks = 30, play = "ping_pong" },
        walk = { frames = { "squash", "stand", "stretch" }, stride = 2, play = "ping_pong" },
        jump = { frames = { "tall" } },
        fall = { frames = { "stretch" } },
        attack = { frames = { "tall", "squash" }, ticks = 6, play = "once" },
    },
}
