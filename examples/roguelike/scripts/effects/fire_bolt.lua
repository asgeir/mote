-- The scroll of fire bolts (design 0040): a bolt that flies toward the pointer, lit, with
-- a trail of fire and sparks, and blasts where it hits or ends.
return {
    { projectile = {
        speed = 180, gravity = 0.1, lifetime = 90,
        light = { colour = { r = 1, g = 0.55, b = 0.2 }, radius = 30 },
        trail = {
            { every = 3, spawn = { material = "fire", chance = 0.5 } },
            { emit = { particle = "spark", n = 1, spread = 15 } },
        },
        on_hit = "blast", on_end = "blast",
    } },
}
