-- One of the scroll of fire's flames: it flies about twelve cells, leaving fire.
return {
    { projectile = {
        speed = 150, lifetime = 5,
        trail = { { every = 2, spawn = { material = "fire", radius = 1, chance = 0.7 } } },
        on_hit = "flame_burst", on_end = "flame_burst",
    } },
}
