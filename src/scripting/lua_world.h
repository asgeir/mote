#pragma once

#include <mote/world.h>

#include <sol/forward.hpp>

#include <map>
#include <string>

namespace mote {

/// The worlds the scripts saved, by name (design 0016, D2). The scripts' host owns them,
/// so a reload keeps them.
using SavedWorlds = std::map<std::string, World::Saved, std::less<>>;

/// Makes the global table `world` in `lua` (design 0006, D8): `world`'s functions, with
/// materials by name. Each checks its arguments and raises a Lua error naming the
/// function and the argument; a C++ exception becomes a Lua error with its message.
/// world.save, world.load and world.forget keep their worlds in `saves`.
void bind_world(sol::state_view lua, World &world, SavedWorlds &saves);

/// Where the scripts' on_ui() is: the `ui` table's functions work only inside it.
struct UiFrame
{
    bool active = false; ///< In on_ui(), within a Dear ImGui frame.
    bool window_open = false; ///< ui.window() began a window, to end.
};

/// Makes the global table `ui` in `lua` (design 0009, D6): windows, text, bars and
/// buttons, drawn by Dear ImGui. Each raises a Lua error outside on_ui(), and the ones
/// that draw, before ui.window().
void bind_ui(sol::state_view lua, UiFrame &frame);

} // namespace mote
