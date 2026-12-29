-- Where a flame stops: a puff of fire, and sparks.
return {
    { spawn = { material = "fire", radius = 2, chance = 0.6 } },
    { emit = { particle = "spark", n = 6, vy = -20, spread = 30 } },
}
