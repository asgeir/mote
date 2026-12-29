-- The scroll of fire (design 0040): flames thrown out all round the reader, each leaving
-- fire behind it and bursting where it stops, a flash, and a shake of the camera.
return {
    { effect = { name = "flame", count = 16, spread = math.pi * 2 * 15 / 16 } },
    { light = { colour = { r = 1, g = 0.6, b = 0.25 }, radius = 70, ticks = 20 } },
    { signal = "shake" },
}
