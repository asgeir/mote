-- A lit bolt that leaves fire and sparks, and blasts where it hits (the Effects bay).
return {
    { projectile = {
        speed = 160, gravity = 0.05, lifetime = 120,
        light = { colour = { r = 1, g = 0.55, b = 0.2 }, radius = 30 },
        trail = {
            { every = 3, spawn = { material = "fire", chance = 0.5 } },
            { emit = { particle = "spark", n = 1, spread = 15 } },
        },
        on_hit = "blast", on_end = "blast",
    } },
}
