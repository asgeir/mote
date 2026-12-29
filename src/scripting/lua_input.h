#pragma once

#include <sol/forward.hpp>

namespace mote {

class Input;

/// Makes the global `input` in `lua` (design 0045, D2): define, down, pressed, released,
/// value, bind, bindings, listen and pads. `input` must outlive the state.
void bind_input(sol::state_view lua, Input &input);

} // namespace mote
