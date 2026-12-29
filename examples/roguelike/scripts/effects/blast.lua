-- A fire bolt's blast: it carves a few cells of brick or stone and more of anything
-- softer, throws some of it, leaves some fire, and pushes what is near away.
return {
    { explode = { radius = 9, strength = 60, push = 50, throw = 0.3, throw_speed = 90,
                  leave = { material = "fire", chance = 0.15 } } },
    { emit = { particle = "spark", n = 40, vy = -20, spread = 90 } },
    { light = { colour = { r = 1, g = 0.75, b = 0.45 }, radius = 80, ticks = 14 } },
    { signal = "shake" },
}
