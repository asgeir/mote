-- A lobbed shell that breaks into five bomblets, which bounce once and pop.
return {
    { projectile = {
        speed = 120, gravity = 0.5, lifetime = 40,
        trail = { { emit = { particle = "spark", n = 1, spread = 10 } } },
        on_hit = "bomblets", on_end = "bomblets",
    } },
}
