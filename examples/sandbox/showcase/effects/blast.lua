-- The bolt's blast, and the one in the sand: it throws some of what it carves, and
-- leaves a little fire.
return {
    { explode = { radius = 12, strength = 70, push = 60, throw = 0.35, throw_speed = 100,
                  leave = { material = "fire", chance = 0.1 } } },
    { emit = { particle = "spark", n = 50, vy = -20, spread = 100 } },
    { light = { colour = { r = 1, g = 0.75, b = 0.45 }, radius = 90, ticks = 16 } },
}
