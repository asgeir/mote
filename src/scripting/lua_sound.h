#pragma once

#include <sol/forward.hpp>

#include <filesystem>

namespace mote {

class Sound;

/// Makes the global `sound` in `lua` (design 0044, D9): play, stop, move, music, bus,
/// listener and load. A sound or piece not yet defined is read from the scripts' own
/// `sounds/NAME.lua` or `music/NAME.lua` when first named, if there is one (D5, D6).
/// `sound` must outlive the state.
void bind_sound(sol::state_view lua, Sound &sound, const std::filesystem::path &folder);

} // namespace mote
