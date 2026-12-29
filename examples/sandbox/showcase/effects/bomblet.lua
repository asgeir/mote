-- One bomblet: it bounces once, and pops.
return {
    { projectile = {
        speed = 70, gravity = 1, lifetime = 60, bounces = 1,
        light = { colour = { r = 1, g = 0.6, b = 0.3 }, radius = 14 },
        trail = { { every = 2, emit = { particle = "spark", n = 1, spread = 6 } } },
        on_hit = "pop", on_end = "pop",
    } },
}
