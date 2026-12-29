-- A bomblet's pop.
return {
    { explode = { radius = 5, strength = 25, throw = 0.3, throw_speed = 60 } },
    { emit = { particle = "spark", n = 12, vy = -10, spread = 40 } },
    { light = { colour = { r = 1, g = 0.75, b = 0.45 }, radius = 40, ticks = 8 } },
}
