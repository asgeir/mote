#pragma once

#include <mote/materials.h>

namespace roguelike {

/// The standard materials, and the roguelike's own:
/// - flesh, which characters are made of (design 0008): a solid a little lighter than
///   water, with no reactions, so it floats in water and sinks in oil;
/// - glass, for potion bottles, and poison gas, for a poison potion's cloud (design 0009);
/// - paper, for scrolls (design 0012), which fire turns to flame and acid eats;
/// - slime, for acid slimes (design 0013), which acid doesn't eat.
mote::Materials materials();

} // namespace roguelike
