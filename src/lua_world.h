#pragma once

#include <sol/forward.hpp>

namespace mote {

class World;

/// Makes the global table `world` in `lua` (design 0006, D8): `world`'s functions, with
/// materials by name. Each checks its arguments and raises a Lua error naming the
/// function and the argument; a C++ exception becomes a Lua error with its message.
void bind_world(sol::state_view lua, World &world);

} // namespace mote
