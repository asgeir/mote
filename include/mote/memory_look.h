#pragma once

#include <mote/materials.h>

namespace mote {

/// How remembered cells are drawn (design 0026, D7; design 0020, D8): in the view, by the
/// look, and on the minimap, by its own (design 0079, D1).
struct Memory
{
    float dim = 0.35f; ///< Their light, times this.
    float grey = 0.6f; ///< From their colour (0) to grey (1).
    Colour tint = { 1, 1, 1 };
};

} // namespace mote
