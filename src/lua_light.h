#pragma once

#include <sol/forward.hpp>

namespace mote {

class World;

/// Adds light and sight to Lua (design 0020): to the global table `world`, which
/// bind_world() makes first, add_light, move_light, remove_light, light_at, set_ambient,
/// ambient and sees; and the global `sight`, the player's sight and memory. Each checks
/// its arguments and raises a Lua error naming the function and the argument.
void bind_light(sol::state_view lua, World &world);

} // namespace mote
