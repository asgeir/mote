#pragma once

#include <sol/forward.hpp>

namespace mote {

class Scripts;

/// Makes the global `saves` in `lua` (design 0046, D2): write, read, list, remove and
/// write_settings. `scripts` must outlive the state.
void bind_saves(sol::state_view lua, Scripts &scripts);

} // namespace mote
