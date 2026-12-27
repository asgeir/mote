#pragma once

#include <mote/materials.h>

namespace roguelike {

/// The standard materials, and the roguelike's own: flesh, which characters are made of
/// (design 0008). It is a solid a little lighter than water, with no reactions: it floats
/// in water and sinks in oil.
mote::Materials materials();

} // namespace roguelike
