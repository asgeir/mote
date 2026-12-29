-- The cluster shell breaking: five bomblets, fanned round its way.
return {
    { effect = { name = "bomblet", count = 5, spread = math.pi * 1.6 } },
    { light = { colour = { r = 1, g = 0.8, b = 0.5 }, radius = 50, ticks = 8 } },
}
