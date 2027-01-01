#pragma once

// The user's input as Sonde's input tools take it (design 0065, D3), for "show me" and
// `sonde record`: Sonde turns the events reported into tool calls. Only with Sonde.

#if MOTE_WITH_SONDE

#  include <sonde/threadport.h>

#  include <SDL3/SDL_events.h>

#  include <optional>

namespace mote {

/// `event` as the surface "window" would have taken it, the reverse of what Sonde's input
/// does: the pointer in the window's points, a key by SDL's name for it, a gamepad's button
/// or axis by SDL's. None for what isn't input, and for a key's repeats. A gamepad's
/// events are gamepad 0: the caller keeps those of one gamepad.
std::optional<Sonde::InputEvent> reported(const SDL_Event &event);

} // namespace mote

#endif
